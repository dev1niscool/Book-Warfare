#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $PackageDirectory,
    [string] $LogDirectory = (Join-Path $PSScriptRoot '../Saved/Smoke'),
    [ValidateRange(10, 600)] [int] $TimeoutSeconds = 120
)

$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'The packaged smoke test requires Windows.' }

# Launch the real game process so that cleanup owns only the two instances started here.
$package = (Resolve-Path -LiteralPath $PackageDirectory).Path
$binaryDirectory = Join-Path $package 'BookWarfare/Binaries/Win64'
$binary = @('BookWarfare.exe', 'BookWarfare-Win64-Development.exe') |
    ForEach-Object { Join-Path $binaryDirectory $_ } |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } |
    Select-Object -First 1
if (-not $binary) { throw "Could not find the Development game executable in $binaryDirectory" }

$logs = (New-Item -ItemType Directory -Path (Join-Path $LogDirectory ([Guid]::NewGuid().ToString('N'))) -Force).FullName
$hostLog = Join-Path $logs 'Host.log'
$clientLog = Join-Path $logs 'Client.log'
$hostUser = (New-Item -ItemType Directory -Path (Join-Path $logs 'HostUser')).FullName
$clientUser = (New-Item -ItemType Directory -Path (Join-Path $logs 'ClientUser')).FullName
$portProbe = New-Object System.Net.Sockets.UdpClient ([Net.IPEndPoint]::new([Net.IPAddress]::Loopback, 0))
try { $port = $portProbe.Client.LocalEndPoint.Port } finally { $portProbe.Dispose() }

function Wait-ForGameLog {
    param([Diagnostics.Process] $Process, [string] $File, [string] $Pattern, [string] $Event, [int] $Count = 1)
    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    do {
        if ($Process.HasExited) { throw "$Event failed: process exited with code $($Process.ExitCode). Logs: $logs" }
        if (Test-Path -LiteralPath $File) {
            $content = [string](Get-Content -LiteralPath $File -Raw -ErrorAction SilentlyContinue)
            if ($content -match '(?im)Fatal error:|Critical error:') { throw "$Event failed. See $File" }
            if ([regex]::Matches($content, $Pattern).Count -ge $Count) { return }
        }
        Start-Sleep -Milliseconds 400
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Timed out waiting for $Event. See $File"
}

$common = '-nullrhi -nosound -unattended -nopause -nosplash -forcelogflush -NoSteam'
$serverProcess = $null
$clientProcess = $null
try {
    $hostArgs = '"/Engine/Maps/Entry?listen" -port={0} -MULTIHOME=127.0.0.1 {1} -ABSLOG="{2}" -UserDir="{3}"' -f $port, $common, $hostLog, $hostUser
    $serverProcess = Start-Process -FilePath $binary -ArgumentList $hostArgs -PassThru
    Wait-ForGameLog $serverProcess $hostLog 'Campus survey ready: [1-9][0-9]* tiles' 'host campus geometry'
    Wait-ForGameLog $serverProcess $hostLog 'BookWarfare: [1-9][0-9]* bots ready' 'possessed bots'
    Wait-ForGameLog $serverProcess $hostLog 'BookWarfare: round [1-9][0-9]* started at ' 'round start'
    Wait-ForGameLog $serverProcess $hostLog 'BookWarfare: human joined' 'local host player'

    $clientArgs = '127.0.0.1:{0} {1} -ABSLOG="{2}" -UserDir="{3}"' -f $port, $common, $clientLog, $clientUser
    $clientProcess = Start-Process -FilePath $binary -ArgumentList $clientArgs -PassThru
    Wait-ForGameLog $clientProcess $clientLog '(?i)Welcomed by server' 'client network welcome'
    Wait-ForGameLog $serverProcess $hostLog 'BookWarfare: human joined' 'second player login' 2
    Wait-ForGameLog $clientProcess $clientLog 'Campus survey ready: [1-9][0-9]* tiles' 'client campus geometry'
    # Both human players are idle. The server must credit a bot for defeating a rival book.
    $firstKnockout = 'BookWarfare: first mascot kill \([^\r\n]+ vs [^\r\n]+\)'
    Wait-ForGameLog $serverProcess $hostLog $firstKnockout 'server mascot knockout'
    Wait-ForGameLog $clientProcess $clientLog 'BookWarfare: client received team score \((?:[1-9][0-9]*, [0-9]+|0, [1-9][0-9]*)\)' 'replicated client score'
    # A spawn during startup does not prove a defeated book can rejoin the match.
    Wait-ForGameLog $serverProcess $hostLog "(?s)$firstKnockout.*?BookWarfare: mascot respawned\b" 'mascot respawn after knockout'
    if ($clientProcess.HasExited) { throw "Client exited during handshake. See $clientLog" }
    Write-Host "Packaged multiplayer smoke passed with a listen host, bots and a second player. Logs: $logs"
} finally {
    foreach ($process in @($clientProcess, $serverProcess)) {
        if ($process) {
            if (-not $process.HasExited) { $process.Kill() }
            $process.Dispose()
        }
    }
}
