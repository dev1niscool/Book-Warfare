"""Exercise Unreal's Python entrypoints and the Linux launcher with simulated editor APIs.

The tests run production scripts. The fixture supplies no Unreal subsystem, imported
mesh, compiled shader, or cooked asset, so native editor and package checks remain separate.
"""
import importlib.util
import json
import os
from pathlib import Path
import platform
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch


ROOT = Path(__file__).resolve().parents[1]
PYTHON = ROOT / "Content/Python"
READY = "BookWarfare campus assets ready."


def load_script(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


class PythonEntrypoints(unittest.TestCase):
    def test_ready_marker_after_success_or_verified_cache_hit(self):
        with tempfile.TemporaryDirectory(prefix="Book project ") as folder:
            root = Path(folder)
            scripts = root / "Scripts"
            scripts.mkdir()
            for name in ("build_campus_materials", "build_campus_foliage"):
                shutil.copy(ROOT / "Scripts" / (name + ".py"), scripts)
            art = root / "Art/CampusSurfaces/Maps"
            art.mkdir(parents=True)
            (art / "Sample.png").write_bytes(b"fixture for the source digest")
            ue = Mock()
            ue.Paths.project_dir.return_value = str(root)
            ue.Paths.convert_relative_path_to_full.side_effect = lambda value: value
            ue.EditorAssetLibrary.does_asset_exist.return_value = True
            wrapper = PYTHON / "prepare_campus_assets.py"
            original_path = list(sys.path)
            with patch.dict(sys.modules, {"unreal": ue}), patch.object(sys, "path", original_path.copy()):
                for name in ("build_campus_materials", "build_campus_foliage"):
                    sys.modules.pop(name, None)
                materials = load_script("build_campus_materials", scripts / "build_campus_materials.py")
                foliage = load_script("build_campus_foliage", scripts / "build_campus_foliage.py")
                with patch.object(materials, "import_texture") as texture, patch.object(materials, "master"), \
                        patch.object(foliage, "build_foliage_meshes") as build_meshes:
                    runpy.run_path(str(wrapper), run_name="__main__")
                    texture.assert_called_once_with(art / "Sample.png")
                    build_meshes.assert_called_once_with()
                    self.assertEqual(ue.log.call_args.args, (READY,))

                # Reopen in a fresh Python import context. The real cache code
                # must accept its own marker and find the project's Scripts path.
                del sys.modules["build_campus_materials"], sys.modules["build_campus_foliage"]
                sys.path[:] = original_path
                ue.log.reset_mock()
                ue.AssetImportTask.side_effect = AssertionError("Cache hit attempted an import")
                runpy.run_path(str(wrapper), run_name="__main__")
                ue.AssetImportTask.assert_not_called()
                ue.log.assert_called_once_with(READY)
                self.assertEqual(Path(sys.modules["build_campus_materials"].__file__).parent, scripts)

                # An existing digest alone is insufficient when cook assets are missing.
                ue.EditorAssetLibrary.does_asset_exist.return_value = False
                ue.AssetImportTask.side_effect = RuntimeError("fixture failed to import")
                ue.log.reset_mock()
                with self.assertRaisesRegex(RuntimeError, "fixture failed to import"):
                    runpy.run_path(str(wrapper), run_name="__main__")
                self.assertNotIn((READY,), [entry.args for entry in ue.log.call_args_list])

    def test_startup_only_prepares_after_interactive_editor_is_ready(self):
        ue = Mock()
        wrapper = Mock()
        callbacks = {}
        ue.register_slate_post_tick_callback.side_effect = lambda callback: callbacks.setdefault("tick", callback)
        ue.unregister_slate_post_tick_callback.side_effect = lambda handle: callbacks.pop("tick")
        with patch.dict(sys.modules, {"unreal": ue, "prepare_campus_assets": wrapper}):
            for command in ("-Unattended", "-RuN=Cook", "-ExecutePythonScript=prepare_campus_assets.py"):
                with self.subTest(command=command):
                    ue.SystemLibrary.get_command_line.return_value = command
                    runpy.run_path(str(PYTHON / "init_unreal.py"))
                    ue.register_slate_post_tick_callback.assert_not_called()
                    wrapper.prepare.assert_not_called()

            ue.SystemLibrary.get_command_line.return_value = "BookWarfare.uproject"
            runpy.run_path(str(PYTHON / "init_unreal.py"))
            ue.register_slate_post_tick_callback.assert_called_once()
            ue.get_editor_subsystem.return_value = None
            callbacks["tick"](0.016)
            wrapper.prepare.assert_not_called()
            ue.get_editor_subsystem.return_value = object()
            registry = ue.AssetRegistryHelpers.get_asset_registry.return_value
            registry.is_loading_assets.return_value = True
            callbacks["tick"](0.016)
            wrapper.prepare.assert_not_called()
            registry.is_loading_assets.return_value = False
            callbacks["tick"](0.016)
            wrapper.prepare.assert_called_once_with()
            self.assertFalse(callbacks)


# The stub only records process arguments and emits a log/report. Running the
# real Build-Linux.sh keeps its path resolution, exit status and log checks active.
STUB_EDITOR = '''#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
args = sys.argv[1:]
def option(flag):
    return next(v.split("=", 1)[1] for v in args if v.startswith(flag + "="))
with open(os.environ["BW_MOCK_TRACE"], "a") as trace:
    trace.write(json.dumps({"cwd": str(Path.cwd()), "args": args}) + "\\n")
if any(v.startswith("-ExecutePythonScript=") for v in args):
    contents = os.environ["BW_MOCK_MATERIAL_LOG"]
    if contents:
        Path(option("-AbsLog")).write_text(contents)
    sys.exit(int(os.environ["BW_MOCK_EDITOR_STATUS"]))
if "-ExecCmds=Automation RunTests BookWarfare" not in args:
    sys.exit(87)
report = {"tests": [{"fullTestPath": "BookWarfare.Mock", "state": "Success"}]}
(Path(option("-ReportExportPath")) / "index.json").write_text(json.dumps(report))
'''


@unittest.skipUnless(platform.system() == "Linux" and platform.machine() == "x86_64", "x86-64 Linux launcher")
class LinuxEntrypoint(unittest.TestCase):
    def test_launcher_uses_current_run_process_and_log(self):
        with tempfile.TemporaryDirectory(prefix="Book Warfare fixtures ") as folder:
            work = Path(folder)
            project = work / "Project with spaces"
            py_dir = project / "Content/Python"
            py_dir.mkdir(parents=True)
            launcher = project / "Build-Linux.sh"
            shutil.copy(ROOT / launcher.name, launcher)
            shutil.copy(PYTHON / "prepare_campus_assets.py", py_dir)
            uproject = project / "BookWarfare.uproject"
            uproject.write_text('{"FileVersion":3}')
            engine = work / "UE with spaces"
            compiler = engine / "Engine/Build/BatchFiles/Linux/Build.sh"
            compiler.parent.mkdir(parents=True)
            compiler.write_text("#!/bin/sh\nexit 0\n")
            (engine / "Engine/Build/Build.version").write_text(json.dumps(
                {"MajorVersion": 5, "MinorVersion": 5, "PatchVersion": 4}))
            binaries = engine / "Engine/Binaries/Linux"
            binaries.mkdir(parents=True)
            for name in ("UnrealEditor", "UnrealEditor-Cmd"):
                binary = binaries / name
                binary.write_text(STUB_EDITOR)
                binary.chmod(0o755)
            output = work / "Run reports"
            trace = work / "editor-invocations.jsonl"
            ready_line = "LogPython: " + READY + "\n"
            scenarios = [
                ("generated assets", 0, "LogPython: Display: " + READY + "\n", True),
                ("previous success must not count", 0, "", False),
                ("same words on another channel", 0, "LogInit: " + READY + "\n", False),
                ("editor error after success message", 37, ready_line, False),
                ("cache hit", 0, ready_line, True),
            ]
            previous_logs = set()
            for label, status, text, success in scenarios:
                with self.subTest(label=label):
                    trace.write_text("")
                    result = subprocess.run(["bash", str(launcher), "--engine-root", str(engine),
                                             "--output-root", str(output), "--test-only"], cwd=work,
                        env={**os.environ, "BW_MOCK_TRACE": str(trace), "BW_MOCK_MATERIAL_LOG": text,
                             "BW_MOCK_EDITOR_STATUS": str(status)}, timeout=20, capture_output=True, text=True)
                    self.assertEqual(result.returncode == 0, success, result.stdout + result.stderr)
                    calls = [json.loads(line) for line in trace.read_text().splitlines()]
                    self.assertEqual(len(calls), 2 if success else 1)
                    args = calls[0]["args"]
                    self.assertEqual(Path(calls[0]["cwd"]), py_dir)
                    self.assertIn(str(uproject), args)
                    self.assertIn("-ExecutePythonScript=prepare_campus_assets.py", args)
                    for option in ("-unattended", "-nullrhi", "-RenderOffScreen"):
                        self.assertIn(option, args)
                    self.assertFalse(any(a.lower().startswith("-run=") for a in args))
                    log = Path(next(a.removeprefix("-AbsLog=") for a in args if a.startswith("-AbsLog=")))
                    self.assertEqual(log.parent.parent.parent, output)
                    self.assertNotIn(log, previous_logs)
                    previous_logs.add(log)
                    if success:
                        self.assertIn("-ExecCmds=Automation RunTests BookWarfare", calls[1]["args"])
                    else:
                        self.assertIn(str(log), result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
