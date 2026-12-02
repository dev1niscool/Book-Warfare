"""Exercise the Windows release launchers from outside a checkout, without installing Unreal."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
WINDOWS = os.name == "nt"


def check():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--powershell-core", type=Path, help="optional local PowerShell Core comparison on Linux")
    core = parser.parse_args().powershell_core
    if WINDOWS:
        powershell = Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"
    elif core:
        powershell = core.resolve()
    else:
        parser.error("run on Windows for the release test or pass --powershell-core on Linux")
    options = [str(powershell), "-NoLogo", "-NoProfile", "-NonInteractive"]
    edition = subprocess.check_output(options + ["-Command",
        '"{0}/{1}.{2}" -f $PSVersionTable.PSEdition,$PSVersionTable.PSVersion.Major,$PSVersionTable.PSVersion.Minor'],
        text=True).strip()
    if WINDOWS and edition != "Desktop/5.1":
        raise AssertionError(f"Expected Windows PowerShell Desktop/5.1, got {edition}")

    with tempfile.TemporaryDirectory(prefix="Book Warfare startup ") as temp:
        work = Path(temp)
        repo, engine, cwd = work / "Game source", work / "Fake UE", work / "Unrelated directory"
        cwd.mkdir()
        for name in ("Build-and-Play.cmd", "Build-Windows.ps1", "BookWarfare.uproject", "Scripts/Test-PackagedGame.ps1",
                     "Content/Python/prepare_campus_assets.py"):
            target = repo / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, target)

        batch = engine / "Engine/Build/BatchFiles"
        batch.mkdir(parents=True)
        (batch.parent / "Build.version").write_text(json.dumps({"MajorVersion": 5, "MinorVersion": 5, "PatchVersion": 4}))
        (batch / "RunUAT.bat").touch()
        editor = engine / "Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
        editor.parent.mkdir(parents=True)
        editor.touch()
        build = batch / "Build.bat"
        marker = "BW_TEST: compiler reached"
        # PowerShell can expand an 8.3 temp-directory alias to its long name.
        # Check the actual file while retaining the original argument boundaries.
        validator = work / "check compiler arguments.py"
        validator.write_text(
            "import os, sys\nfrom pathlib import Path\n"
            "target, project = sys.argv[1:]\n"
            "option, separator, path = project.partition('=')\n"
            "assert target == 'BookWarfareEditor' and (option, separator) == ('-Project', '=')\n"
            "assert Path(path).samefile(os.environ['BW_TEST_PROJECT']), path\n",
            encoding="ascii",
        )
        if WINDOWS:
            build.write_text('@echo off\n"%BW_TEST_PYTHON%" "%BW_TEST_VALIDATOR%" "%~1" "%~4"\n'
                             'if errorlevel 1 exit /b 72\n'
                             f'echo {marker}\nexit /b 73\n', encoding="ascii")
        else:
            build.write_text('#!/bin/sh\n"$BW_TEST_PYTHON" "$BW_TEST_VALIDATOR" "$1" "$4" || exit 72\n'
                             f'echo "{marker}"\nexit 73\n')
            build.chmod(0o755)
        env = {**os.environ, "OS": "Windows_NT", "UE_ROOT": str(engine),
               "BW_TEST_PYTHON": sys.executable, "BW_TEST_VALIDATOR": str(validator),
               "BW_TEST_PROJECT": str(repo / "BookWarfare.uproject")}

        def intentional_failure(command, markers, environment=env):
            process = subprocess.run(command, cwd=cwd, env=environment, stdin=subprocess.DEVNULL,
                                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                     errors="replace", timeout=60)
            if process.returncode == 0 or not all(word in process.stdout for word in markers):
                raise AssertionError(f"Unexpected exit {process.returncode}:\n{process.stdout}")
            return process.stdout

        build_file = options + ["-ExecutionPolicy", "RemoteSigned", "-File", str(repo / "Build-Windows.ps1")]
        # The double-click launcher uses a separate Windows PowerShell process and preserves its failure code.
        command = (f'"{os.environ["ComSpec"]}" /d /c call "{repo / "Build-and-Play.cmd"}" <nul' if WINDOWS else build_file)
        intentional_failure(command, [marker, "code 73"])
        default_output = repo / "Saved/Builds"
        assert len(list(default_output.glob("*/Reports/Automation"))) == 1

        explicit_output = work / "Selected build output"
        intentional_failure(build_file + ["-EngineRoot", str(engine), "-OutputRoot", str(explicit_output)],
                            [marker, "code 73"], {**env, "UE_ROOT": str(work / "Missing engine")})
        assert len(list(explicit_output.glob("*/Reports/Automation"))) == 1
        assert len(list(default_output.glob("*/Reports/Automation"))) == 1

        # Let the compiler finish and substitute only the editor process.
        # It records a log at the real -AbsLog argument or exits before creating one.
        build.write_text("@exit /b 0\n" if WINDOWS else "#!/bin/sh\nexit 0\n", encoding="ascii")
        material_fixture = work / "simulate material editor.ps1"
        material_fixture.write_text(r"""
function Start-Process($FilePath, $ArgumentList, $WorkingDirectory, [switch]$PassThru) {
    if ($ArgumentList -like '*Automation RunTests BookWarfare*') { throw 'BW_TEST: automation reached' }
    $wrapper = Join-Path $WorkingDirectory 'prepare_campus_assets.py'
    if ($ArgumentList -match '(?:^|\s)-run=' -or
        $ArgumentList -notmatch '(?:^|\s)-ExecutePythonScript=prepare_campus_assets\.py(?:\s|$)' -or
        -not (Test-Path -LiteralPath $wrapper -PathType Leaf)) {
        throw 'Expected the full editor with the project material script'
    }
    if ($ArgumentList -notmatch '-AbsLog="([^"]+)"') { throw 'Expected a per-run material log' }
    if ($env:BW_TEST_MATERIAL_LOG) {
        [IO.File]::WriteAllText($Matches[1], $env:BW_TEST_MATERIAL_LOG)
    }
    $process = [pscustomobject]@{ExitCode=[int]$env:BW_TEST_EDITOR_EXIT}
    $process | Add-Member -MemberType ScriptMethod -Name WaitForExit -Value { param($milliseconds) return $true }
    $process | Add-Member -MemberType ScriptMethod -Name Dispose -Value {}
    return $process
}
try {
    & $env:BW_TEST_BUILD_SCRIPT -OutputRoot $env:BW_TEST_OUTPUT
} catch {
    Write-Host $_.Exception.Message
    exit 1
}
""", encoding="ascii")
        material_command = options + ["-ExecutionPolicy", "RemoteSigned", "-File", str(material_fixture)]
        ready = "[2026.12.02-08.17.33:022][  0]LogPython: BookWarfare campus assets ready.\n"
        traceback = ("LogTemp: Display: irrelevant fixture noise\n"
                     "LogPython: Error: Traceback (most recent call last):\n" +
                     "LogPython: Error:   File \"campus.py\", line 19\n" * 12 +
                     "LogPython: Error: AttributeError: fixture object has no attribute 'import_lod'\n")
        material_cases = [
            (37, traceback, ["code 37", "Traceback (most recent call last)", "has no attribute 'import_lod'"]),
            (37, ready + "LogCore: Fatal: shader fixture failed\n", ["code 37", "shader fixture failed"]),
            (37, "", ["code 37"]),
            (0, ready, ["BW_TEST: automation reached"]),
            (0, "", []),  # The previous run's successful log shares the same output root.
            (0, traceback, ["has no attribute 'import_lod'"]),
            (0, "LogInit: Display: BookWarfare campus assets ready.\n", []),
        ]
        run_root = work / "Material tests"
        for code, contents, markers in material_cases:
            previous = set(run_root.glob("*/Reports"))
            text = intentional_failure(material_command, markers, {
                **env, "BW_TEST_BUILD_SCRIPT": str(repo / "Build-Windows.ps1"),
                "BW_TEST_OUTPUT": str(run_root), "BW_TEST_MATERIAL_LOG": contents, "BW_TEST_EDITOR_EXIT": str(code),
            })
            report_dir, = set(run_root.glob("*/Reports")) - previous
            log_path = report_dir / "Materials.log"
            assert log_path.is_file() == bool(contents)
            if "BW_TEST: automation reached" not in markers:
                assert str(log_path) in text or str(log_path.resolve()) in text, text
                assert "Running BookWarfare Unreal automation" not in text, text
            assert "irrelevant fixture noise" not in text
            assert text.count('File "campus.py"') <= 2, text

        package = work / "Packaged game"
        game = package / "BookWarfare/Binaries/Win64/BookWarfare.exe"
        game.parent.mkdir(parents=True)
        if WINDOWS:
            # This executable exits when given Unreal's arguments. Its exit proves the smoke reached Start-Game.
            shutil.copyfile(Path(os.environ["SystemRoot"]) / "System32/whoami.exe", game)
        else:
            game.write_text("#!/bin/sh\nexit 23\n")
            game.chmod(0o755)
        smoke_file = options + ["-ExecutionPolicy", "RemoteSigned", "-File", str(repo / "Scripts/Test-PackagedGame.ps1"),
                                "-PackageDirectory", str(package), "-TimeoutSeconds", "10"]
        default_logs = repo / "Saved/Smoke"
        explicit_logs = work / "Chosen smoke logs"
        for args, logs in (([], default_logs), (["-LogDirectory", str(explicit_logs)], explicit_logs)):
            intentional_failure(smoke_file + args, ["team host campus failed with process exit"])
            assert len(list(logs.glob("*/Team/Host-User"))) == 1
        assert len(list(default_logs.glob("*/Team/Host-User"))) == 1
        assert not (cwd / "Saved").exists()
    print(f"{edition}: verified build and smoke paths and material failure diagnostics, including a missing log.")


if __name__ == "__main__":
    check()
