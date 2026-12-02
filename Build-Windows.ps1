#requires -Version 5.1
[CmdletBinding()]
param(
    [string] $EngineRoot = $env:UE_ROOT,
    [string] $OutputRoot,
    [switch] $SkipSmoke,
    [switch] $Play
)

$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') {
    throw 'Build-Windows.ps1 requires a Windows PC with Unreal Engine and the Win64 C++ toolchain.'
}
if (-not $OutputRoot) {
    $OutputRoot = Join-Path $PSScriptRoot 'Saved/Builds'
}

$project = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot 'BookWarfare.uproject')).Path
$association = (Get-Content -LiteralPath $project -Raw | ConvertFrom-Json).EngineAssociation
if (-not $EngineRoot) {
    $launcherInstall = Get-ItemProperty -LiteralPath "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$association" -ErrorAction SilentlyContinue
    $sourceInstalls = Get-ItemProperty -LiteralPath 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $candidates = @($launcherInstall.InstalledDirectory, $sourceInstalls.$association, (Join-Path $env:ProgramFiles "Epic Games/UE_$association"))
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath (Join-Path $candidate 'Engine/Build/Build.version'))) {
            $EngineRoot = $candidate
            break
        }
    }
}
if (-not $EngineRoot) {
    throw "Unreal $association was not found. Install it or pass -EngineRoot 'D:\Epic\UE_$association'."
}

$EngineRoot = (Resolve-Path -LiteralPath $EngineRoot).Path
$version = Get-Content -LiteralPath (Join-Path $EngineRoot 'Engine/Build/Build.version') -Raw | ConvertFrom-Json
if (($version.MajorVersion -ne 5) -or ($version.MinorVersion -lt 5)) {
    throw 'Book Warfare requires Unreal Engine 5.5 or a compatible newer 5.x installation.'
}
Write-Host "Using Unreal $($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion) at $EngineRoot"
$build = Join-Path $EngineRoot 'Engine/Build/BatchFiles/Build.bat'
$editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$uat = Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat'
foreach ($tool in @($build, $editor, $uat)) {
    if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) { throw "Missing build tool: $tool" }
}

$runId = "$(Get-Date -Format 'yyyyMMdd-HHmmss')-$([Guid]::NewGuid().ToString('N').Substring(0, 6))"
# New runs get separate reports and archives so a stale package or report cannot pass a later build.
$output = (New-Item -ItemType Directory -Path (Join-Path $OutputRoot $runId) -Force).FullName
$report = (New-Item -ItemType Directory -Path (Join-Path $output 'Reports/Automation') -Force).FullName
Write-Host "Building BookWarfareEditor. Output directory: $output"
& $build BookWarfareEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw "BookWarfareEditor build exited with code $LASTEXITCODE." }

Write-Host 'Preparing native campus materials and foliage for cooking.'
$materialLog = Join-Path $output 'Reports/Materials.log'
$prepareArgs = '"{0}" -ExecutePythonScript=prepare_campus_assets.py -unattended -nullrhi -RenderOffScreen -nosound -nosplash -nopause -NoP4 -AbsLog="{1}"' -f $project,$materialLog
$prepare = Start-Process -FilePath $editor -ArgumentList $prepareArgs -WorkingDirectory (Join-Path $PSScriptRoot 'Content/Python') -PassThru
try {
    if (-not $prepare.WaitForExit(1800000)) {
        $prepare.Kill()
        throw "Material preparation timed out. See $materialLog"
    }
    $prepareExitCode = $prepare.ExitCode
} finally {
    $prepare.Dispose()
}
# Full-editor Python errors can leave a zero process exit code. Check this run's own log.
$materialReady = (Test-Path -LiteralPath $materialLog -PathType Leaf) -and
    (Select-String -LiteralPath $materialLog -Pattern 'LogPython: (?:Display: )?BookWarfare campus assets ready\.\s*$' -Quiet -ErrorAction SilentlyContinue)
if ($prepareExitCode -ne 0 -or -not $materialReady) {
    if (Test-Path -LiteralPath $materialLog -PathType Leaf) {
        # Skip indented Python frames so the exception remains visible after a long traceback.
        $diagnostics = 'LogPython(?:ScriptCommandlet)?:\s*Error:[ \t]?\S|Traceback \(most recent call last\)|^\s*[\w.]+(?:Error|Exception):|\bLog\w+:\s*Fatal:|LowLevelFatalError|(?:Critical|Fatal) error[:!]|Unhandled Exception:|Assertion failed:'
        Select-String -LiteralPath $materialLog -Pattern $diagnostics -ErrorAction SilentlyContinue |
            Select-Object -First 4 -ExpandProperty Line | ForEach-Object { Write-Host $_ }
    }
    if ($prepareExitCode -ne 0) { throw "Material preparation exited with code $prepareExitCode. See $materialLog" }
    throw "The editor exited without confirming material preparation. See $materialLog"
}

Write-Host 'Running BookWarfare Unreal automation tests.'
$editorLog = Join-Path $report 'Editor.log'
$editorArguments = '"{0}" -unattended -nullrhi -nosound -nopause -nosplash -NoP4 -ExecCmds="Automation RunTests BookWarfare" -TestExit="Automation Test Queue Empty" -ReportExportPath="{1}" -AbsLog="{2}"' -f $project, $report, $editorLog
$testProcess = Start-Process -FilePath $editor -ArgumentList $editorArguments -PassThru
try {
    if (-not $testProcess.WaitForExit(1800000)) { throw "Editor tests timed out. See $editorLog" }
    if ($testProcess.ExitCode -ne 0) { throw "Editor tests exited with code $($testProcess.ExitCode). See $editorLog" }
} finally {
    if (-not $testProcess.HasExited) { $testProcess.Kill() }
    $testProcess.Dispose()
}

$reportFile = Join-Path $report 'index.json'
if (-not (Test-Path -LiteralPath $reportFile -PathType Leaf)) { throw "Missing Unreal test report. See $editorLog" }
$results = Get-Content -LiteralPath $reportFile -Raw | ConvertFrom-Json
$ours = @($results.tests | Where-Object { $_.fullTestPath -like 'BookWarfare.*' })
$incomplete = @($ours | Where-Object { $_.state -ne 'Success' })
if (($ours.Count -eq 0) -or ($incomplete.Count -gt 0) -or ($results.failed -gt 0)) {
    throw "BookWarfare test suite reported $($ours.Count) tests, $($incomplete.Count) incomplete or failed. See $reportFile"
}
Write-Host "$($ours.Count) Unreal automation tests passed."

Write-Host 'Cooking, staging and packaging Win64 Development.'
& $uat BuildCookRun "-project=$project" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -package -prereqs -archive "-archivedirectory=$output" -unattended -nop4 -utf8output
if ($LASTEXITCODE -ne 0) { throw "RunUAT exited with code $LASTEXITCODE." }
$package = Join-Path $output 'Windows'
$credits = (New-Item -ItemType Directory -Path (Join-Path $package 'Credits') -Force).FullName
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Content/Campus/SurfaceSources.json') -Destination (Join-Path $credits 'PhotographicSurfaces.json')
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Art/CampusSurfaces/Foliage/SOURCES.md') -Destination (Join-Path $credits 'Foliage.md')
$launcher = Join-Path $package 'BookWarfare.exe'
if (-not (Test-Path -LiteralPath $launcher -PathType Leaf)) { throw "Missing packaged launcher: $launcher" }
$paks = @(Get-ChildItem -Path (Join-Path $package 'BookWarfare/Content/Paks/*.pak') -File | Where-Object Length -gt 0)
if ($paks.Count -eq 0) { throw 'Missing cooked game content in archived package.' }

if (-not $SkipSmoke) {
    & (Join-Path $PSScriptRoot 'Scripts/Test-PackagedGame.ps1') -PackageDirectory $package -LogDirectory (Join-Path $output 'Reports/Multiplayer')
}
Write-Host "Play: $launcher"
Write-Host "Share the entire folder: $package"
Write-Host "Test reports: $(Join-Path $output 'Reports')"
if ($Play) {
    Start-Process -FilePath $launcher -WorkingDirectory $package
}
