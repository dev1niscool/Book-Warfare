#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $PackageDirectory,
    [string] $LogDirectory = (Join-Path $PSScriptRoot '../Saved/Smoke'),
    [ValidateRange(10, 600)] [int] $TimeoutSeconds = 120
)

$ErrorActionPreference = 'Stop'
$package = (Resolve-Path -LiteralPath $PackageDirectory).Path
if ($env:OS -eq 'Windows_NT') {
    $binaryDirectory = Join-Path $package 'BookWarfare/Binaries/Win64'
    $binaryNames = @('BookWarfare.exe', 'BookWarfare-Win64-Development.exe')
} elseif ($IsLinux) {
    $binaryDirectory = Join-Path $package 'BookWarfare/Binaries/Linux'
    $binaryNames = @('BookWarfare', 'BookWarfare-Linux-Development')
} else {
    throw 'The packaged smoke test requires Windows or Linux.'
}
$binary = $binaryNames | ForEach-Object { Join-Path $binaryDirectory $_ } |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $binary) { throw "Missing the Development game executable in $binaryDirectory" }

$logs = (New-Item -ItemType Directory -Path (Join-Path $LogDirectory ([Guid]::NewGuid().ToString('N'))) -Force).FullName
$common = '-nullrhi -nosound -unattended -nopause -nosplash -forcelogflush -NoSteam'
$owned = New-Object 'System.Collections.Generic.List[object]'
$geometry = 'Campus survey ready: [1-9][0-9]* tiles'
$welcome = '(?i)Welcomed by server'
$positiveBots = 'BookWarfare: [1-9][0-9]* bots ready'
$round = 'BookWarfare: round [1-9][0-9]* started at '
$duelOpen = 'BookWarfare: duel lobby opened'
$countdown = 'BookWarfare: duel countdown started'
$duelStart = 'BookWarfare: duel started \(2 humans, 0 bots\)'
$localDuel = "(?s)$geometry.*?BookWarfare: local duel survey reported ready.*?BookWarfare: local duel field active"

function Get-LoopbackPort {
    $probe = [Net.Sockets.UdpClient]::new([Net.IPEndPoint]::new([Net.IPAddress]::Loopback, 0))
    try { return $probe.Client.LocalEndPoint.Port } finally { $probe.Dispose() }
}

function Start-Game {
    param([string] $Stage, [string] $Role, [string] $GameUrl, [string] $ExtraArgs = '', [switch] $DuelControl)
    $folder = Join-Path $logs $Stage
    $user = (New-Item -ItemType Directory -Path (Join-Path $folder "$Role-User") -Force).FullName
    $file = Join-Path $folder "$Role.log"
    $control = Join-Path $user 'duel-control.txt'
    if ($DuelControl) { $ExtraArgs += ' -BWDuelSmokeControl="{0}"' -f $control }
    $arguments = '"{0}" {1} {2} -ABSLOG="{3}" -UserDir="{4}"' -f $GameUrl, $common, $ExtraArgs, $file, $user
    # Launch the inner executable so teardown owns the actual game, including on Windows.
    $process = Start-Process -FilePath $binary -WorkingDirectory $package -ArgumentList $arguments -PassThru
    $game = [pscustomobject]@{ Process = $process; Log = $file; Control = $control; Closed = $false }
    $owned.Add($game)
    return $game
}

function Stop-Game($Game) {
    if (!$Game -or $Game.Closed) { return }
    $process = $Game.Process
    if (-not $process.HasExited) {
        try { $process.Kill() } catch { if (-not $process.HasExited) { throw } }
    }
    if (-not $process.WaitForExit(10000)) { throw "Could not stop smoke process $($process.Id)" }
    $process.Dispose()
    $Game.Closed = $true
}

function Get-GameLog($Game) {
    if (Test-Path -LiteralPath $Game.Log) {
        return [string](Get-Content -LiteralPath $Game.Log -Raw -ErrorAction SilentlyContinue)
    }
    return ''
}

function Wait-Game {
    param($Game, [string] $Pattern, [string] $Event, [int] $Count = 1, [int] $After = 0, [switch] $AllowLoggedExit)
    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    do {
        $content = Get-GameLog $Game
        if ($content -match '(?im)Fatal error:|Critical error:') { throw "$Event failed. See $($Game.Log)" }
        $tail = $content.Substring([Math]::Min($After, $content.Length))
        $found = [regex]::Matches($tail, $Pattern).Count -ge $Count
        if ($Game.Process.HasExited -and !($AllowLoggedExit -and $found)) {
            throw "$Event failed with process exit $($Game.Process.ExitCode). See $($Game.Log)"
        }
        if ($found) { return }
        Start-Sleep -Milliseconds 100
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Timed out waiting for $Event. See $($Game.Log)"
}

function Send-DuelControl($Game, [string] $Verb) {
    # The opt-in Development client forwards these verbs to the same ready/leave actions as the menu.
    $deadline = [DateTime]::UtcNow.AddSeconds(2)
    do {
        try {
            [IO.File]::WriteAllText($Game.Control, $Verb, [Text.UTF8Encoding]::new($false))
            return
        } catch [IO.IOException] {
            # A Windows read handle may briefly deny writes while the game polls the file.
            if ([DateTime]::UtcNow -ge $deadline) { throw }
            Start-Sleep -Milliseconds 20
        }
    } while ($true)
}

function Assert-CampusBeforeRound($Game, [int] $Players, [int] $After) {
    $log = Get-GameLog $Game
    $events = $log.Substring([Math]::Min($After, $log.Length))
    $confirmation = [regex]::Match($events, "BookWarfare: duel campus confirmed by $Players/$Players players\b")
    $clock = [regex]::Match($events, $round)
    $kickoff = [regex]::Match($events, 'BookWarfare: duel started \(')
    # Use the first clock/start events so a second pair of lines cannot hide a premature kickoff.
    if (!$confirmation.Success -or !$clock.Success -or !$kickoff.Success -or
        $confirmation.Index -ge $clock.Index -or $confirmation.Index -ge $kickoff.Index) {
        throw "The round clock requires campus confirmation from $Players/$Players players before kickoff. See $($Game.Log)"
    }
}

function Test-TeamMatch {
    $port = Get-LoopbackPort
    $server = Start-Game 'Team' 'Host' '/Engine/Maps/Entry?listen?Playlist=Team' "-port=$port -MULTIHOME=127.0.0.1"
    Wait-Game $server $geometry 'team host campus'
    Wait-Game $server $positiveBots 'possessed team bots'
    Wait-Game $server $round 'team round start'
    Wait-Game $server 'BookWarfare: human joined' 'local team host'

    $client = Start-Game 'Team' 'Client' "127.0.0.1:$port"
    Wait-Game $client $welcome 'team client network welcome'
    Wait-Game $server 'BookWarfare: human joined' 'second team player login' -Count 2
    Wait-Game $client $geometry 'remote team campus'
    $knockout = 'BookWarfare: first mascot kill \([^\r\n]+ vs [^\r\n]+\)'
    Wait-Game $server $knockout 'server mascot knockout'
    Wait-Game $client 'BookWarfare: client received team score \((?:[1-9][0-9]*, [0-9]+|0, [1-9][0-9]*)\)' 'replicated score'
    Wait-Game $server "(?s)$knockout.*?BookWarfare: mascot respawned\b" 'mascot respawn after knockout'
    Stop-Game $client
    Stop-Game $server
    Write-Host 'Team match passed with two players, bot scoring, replication and respawn.'
}

function Test-DuelRoom {
    $port = Get-LoopbackPort
    $address = "127.0.0.1:$port"
    $server = Start-Game 'Duel' 'Host' '/Engine/Maps/Entry?listen?Playlist=Duel' "-port=$port -MULTIHOME=127.0.0.1" -DuelControl
    Wait-Game $server $duelOpen 'initial duel room'
    Wait-Game $server 'BookWarfare: duel seats 1/2, ready 0/2' 'single unready host'
    Send-DuelControl $server 'ready'
    Wait-Game $server 'BookWarfare: duel seats 1/2, ready 1/2' 'host ready while alone'

    $guest = Start-Game 'Duel' 'Guest' $address -DuelControl
    Wait-Game $guest $welcome 'duel guest network welcome'
    Wait-Game $guest 'BookWarfare: local duel room waiting' 'replicated waiting room on guest'
    Wait-Game $server 'BookWarfare: duel seats 2/2, ready 1/2' 'both seats and one ready player'

    $overflow = Start-Game 'Duel' 'Full' $address
    Wait-Game $server 'BookWarfare: duel join refused' 'server refusal of the third player'
    Wait-Game $overflow '(?i)Duel room is full' 'full-room reason delivered to third player' -AllowLoggedExit
    if ((Get-GameLog $overflow) -match $welcome) { throw "The third duel player received a network welcome. See $($overflow.Log)" }
    Stop-Game $overflow
    $fieldStarted = "$positiveBots|$geometry|$round|BookWarfare: duel started"
    if ((Get-GameLog $server) -match "$countdown|$fieldStarted") {
        throw "The duel began loading or playing before both contestants were ready. See $($server.Log)"
    }

    Send-DuelControl $guest 'ready'
    Wait-Game $server $countdown 'first ready countdown'
    Wait-Game $guest 'BookWarfare: local duel room countdown' 'replicated countdown on guest'
    $beforeCancel = (Get-GameLog $server).Length
    $beforeGuestCancel = (Get-GameLog $guest).Length
    Send-DuelControl $guest 'unready'
    Wait-Game $server 'BookWarfare: duel countdown cancelled' 'countdown cancellation' -After $beforeCancel
    Wait-Game $server 'BookWarfare: duel seats 2/2, ready 1/2' 'guest readiness revoked' -After $beforeCancel
    Wait-Game $guest 'BookWarfare: local duel room waiting' 'replicated countdown cancellation' -After $beforeGuestCancel
    if ((Get-GameLog $server) -match $fieldStarted) {
        throw "The cancelled countdown entered the field. See $($server.Log)"
    }
    $beforeResume = (Get-GameLog $server).Length
    $beforeGuestResume = (Get-GameLog $guest).Length
    Send-DuelControl $guest 'ready'
    Wait-Game $server $countdown 'second ready countdown' -After $beforeResume
    Wait-Game $server $duelStart 'two human contestants and zero bots at kickoff' -After $beforeResume
    Assert-CampusBeforeRound $server 2 $beforeResume
    Wait-Game $server $geometry 'duel host campus' -After $beforeResume
    Wait-Game $guest $localDuel 'guest campus decode, acknowledgement and replicated active duel' -After $beforeGuestResume

    $beforeLeave = (Get-GameLog $server).Length
    Send-DuelControl $guest 'leave'
    Wait-Game $server $duelOpen 'return to room after guest departure' -After $beforeLeave
    Wait-Game $server 'BookWarfare: duel seats 1/2, ready 0/2' 'released seat and cleared host readiness' -After $beforeLeave
    Stop-Game $guest

    $beforeReplacement = (Get-GameLog $server).Length
    $replacement = Start-Game 'Duel' 'Replacement' $address
    Wait-Game $replacement $welcome 'replacement guest network welcome'
    Wait-Game $server 'BookWarfare: duel seats 2/2, ready 0/2' 'free seat accepted a new unready guest' -After $beforeReplacement
    if ((Get-GameLog $server) -match $positiveBots) { throw "A bot joined the private duel. See $($server.Log)" }
    Stop-Game $replacement
    Stop-Game $server
    Write-Host 'Private duel passed with full-room rejection, a cancelled countdown, a human-only match and reuse of the departed seat.'
}

function Test-PracticeDuel {
    $practice = Start-Game 'Practice' 'Player' '/Engine/Maps/Entry?Playlist=DuelPractice' -DuelControl
    Wait-Game $practice $duelOpen 'practice duel room'
    Wait-Game $practice 'BookWarfare: duel seats 2/2, ready 1/2' 'one ready practice opponent'
    $beforePractice = (Get-GameLog $practice).Length
    Send-DuelControl $practice 'ready'
    Wait-Game $practice $countdown 'practice countdown'
    Wait-Game $practice 'BookWarfare: duel started \(1 humans, 1 bots\)' 'one player and one bot at practice kickoff' -After $beforePractice
    Assert-CampusBeforeRound $practice 1 $beforePractice
    Wait-Game $practice $localDuel 'practice campus decode, acknowledgement and active duel' -After $beforePractice
    Stop-Game $practice
    Write-Host 'Practice duel passed with one player and one bot.'
}

try {
    Test-TeamMatch
    Test-DuelRoom
    Test-PracticeDuel
    Write-Host "Packaged multiplayer smoke passed. Logs: $logs"
} finally {
    $cleanupErrors = @()
    for ($index = $owned.Count-1; $index -ge 0; --$index) {
        try { Stop-Game $owned[$index] } catch { $cleanupErrors += $_.Exception.Message }
    }
    if ($cleanupErrors.Count) { throw ($cleanupErrors -join [Environment]::NewLine) }
}
