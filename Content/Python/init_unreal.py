"""Prepare project-generated native assets when a user opens the project directly."""
from pathlib import Path
import sys
import unreal
if '-run=' not in unreal.SystemLibrary.get_command_line().lower():
    sys.path.insert(0,str(Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))/'Scripts'))
    from build_campus_materials import ensure_assets
    ensure_assets()
