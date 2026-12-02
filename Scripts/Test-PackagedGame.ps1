#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $PackageDirectory,
    [string] $LogDirectory,
    [ValidateRange(10, 600)] [int] $TimeoutSeconds = 120
)

$ErrorActionPreference = 'Stop'
if (-not $LogDirectory) {
    $LogDirectory = Join-Path $PSScriptRoot '../Saved/Smoke'
}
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
    # The sequence distinguishes consecutive uses of the same in-game action.
    $request = "$Verb $([Guid]::NewGuid().ToString('N'))"
    $deadline = [DateTime]::UtcNow.AddSeconds(2)
    do {
        try {
            [IO.File]::WriteAllText($Game.Control, $request, [Text.UTF8Encoding]::new($false))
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

function Wait-TravelState($Game, [string] $State) {
    $after = (Get-GameLog $Game).Length
    Send-DuelControl $Game $State
    $cast = if ($State.EndsWith('ride')) { 'blocked' } else { 'enabled' }
    Wait-Game $Game "BookWarfare smoke: observed $State, casting $cast" $State -After $after
}

function Test-DuelTravel($Server, $Guest) {
    # One rider is controlled by a remote client and one by the listen host.
    foreach ($rider in @($Guest, $Server)) {
        $observer = if ($rider -eq $Guest) { $Server } else { $Guest }
        Send-DuelControl $rider 'ride'
        Wait-TravelState $observer 'peer-ride'
        Wait-TravelState $rider 'self-ride'
        if ($rider -eq $Guest) {
            $after = (Get-GameLog $Server).Length
            Send-DuelControl $Server 'track-peer'
            Wait-Game $Server 'BookWarfare smoke: tracking remote rider' 'remote start position' -After $after
            Send-DuelControl $Guest 'drive'
            Send-DuelControl $Server 'peer-moved'
            Wait-Game $Server 'BookWarfare smoke: remote rider traveled one metre' 'authoritative movement from guest input' -After $after
        }
        if ($rider -eq $Server) {
            $after = (Get-GameLog $Server).Length
            Send-DuelControl $Server 'cast'
            Wait-Game $Server 'BookWarfare smoke: cast created 0 bolt' 'mounted cast was blocked' -After $after
        }
        Send-DuelControl $rider 'walk'
        Wait-TravelState $observer 'peer-walk'
        Wait-TravelState $rider 'self-walk'
    }
    $after = (Get-GameLog $Server).Length
    Send-DuelControl $Server 'cast'
    Wait-Game $Server 'BookWarfare smoke: cast created 1 bolt' 'dismounted cast launched' -After $after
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

    Test-DuelTravel $server $guest

    $beforeLeave = (Get-GameLog $server).Length
    Send-DuelControl $guest 'leave'
    Wait-Game $server $duelOpen 'return to room after guest departure' -After $beforeLeave
    Wait-Game $server 'BookWarfare: duel seats 1/2, ready 0/2' 'released seat and cleared host readiness' -After $beforeLeave
    Stop-Game $guest

    $beforeReplacement = (Get-GameLog $server).Length
    $replacement = Start-Game 'Duel' 'Replacement' $address -DuelControl
    Wait-Game $replacement $welcome 'replacement guest network welcome'
    Wait-Game $server 'BookWarfare: duel seats 2/2, ready 0/2' 'free seat accepted a new unready guest' -After $beforeReplacement
    Wait-Game $replacement $geometry 'existing campus streamed to the replacement guest'
    $beforeRematch = (Get-GameLog $server).Length
    $beforeGuestRematch = (Get-GameLog $replacement).Length
    Send-DuelControl $server 'ready'
    Wait-Game $server 'BookWarfare: duel seats 2/2, ready 1/2' 'host ready for rematch' -After $beforeRematch
    Send-DuelControl $replacement 'ready'
    Wait-Game $server $duelStart 'new guest entered the retained campus' -After $beforeRematch
    Wait-Game $replacement '(?s)BookWarfare: local duel survey reported ready.*?BookWarfare: local duel field active' 'replacement guest acknowledged the retained campus' -After $beforeGuestRematch
    Assert-CampusBeforeRound $server 2 $beforeRematch
    if ([regex]::Matches((Get-GameLog $server), $geometry).Count -ne 1) {
        throw "The host rebuilt the campus during a room return or rematch. See $($server.Log)"
    }
    if ((Get-GameLog $server) -match $positiveBots) { throw "A bot joined the private duel. See $($server.Log)" }
    Stop-Game $replacement
    Stop-Game $server
    Write-Host 'Duel passed with two human riders, cast gating, a cancelled countdown and a replacement guest on the retained campus.'
}

function Test-PracticeDuel {
    $practice = Start-Game 'Practice' 'Player' '/Engine/Maps/Entry' -DuelControl
    Send-DuelControl $practice 'practice'
    Wait-Game $practice 'BookWarfare smoke: starting practice from the front menu' 'ordinary standalone menu'
    Wait-Game $practice $duelOpen 'practice duel room'
    Wait-Game $practice 'BookWarfare: duel seats 2/2, ready 1/2' 'one ready practice opponent'
    $beforePractice = (Get-GameLog $practice).Length
    Send-DuelControl $practice 'ready'
    Wait-Game $practice $countdown 'practice countdown'
    Wait-Game $practice 'BookWarfare: duel started \(1 humans, 1 bots\)' 'one player and one bot at practice kickoff' -After $beforePractice
    Assert-CampusBeforeRound $practice 1 $beforePractice
    Wait-Game $practice $localDuel 'practice campus decode, acknowledgement and active duel' -After $beforePractice
    Wait-Game $practice '(?s)BookWarfare: first mascot kill.*?BookWarfare: mascot respawned' 'practice bot scored and its human opponent returned' -After $beforePractice
    Stop-Game $practice
    Write-Host 'The front menu started a one-bot practice duel with scoring and respawn.'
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
