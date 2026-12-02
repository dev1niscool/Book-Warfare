"""Build campus assets after the full Unreal Editor has initialized."""
from pathlib import Path
import sys

import unreal


def prepare():
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    sys.path.insert(0, str(project / "Scripts"))
    from build_campus_materials import ensure_assets

    ensure_assets()


if __name__ == "__main__":
    prepare()
    unreal.log("BookWarfare campus assets ready.")
