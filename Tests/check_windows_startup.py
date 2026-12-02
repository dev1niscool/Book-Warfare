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
        for name in ("Build-and-Play.cmd", "Build-Windows.ps1", "BookWarfare.uproject", "Scripts/Test-PackagedGame.ps1"):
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
    print(f"{edition}: build and smoke launchers honored default and explicit paths from a separate working directory.")


if __name__ == "__main__":
    check()
