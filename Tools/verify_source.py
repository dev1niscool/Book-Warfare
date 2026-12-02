"""Check the Unreal project and its staged campus data without installing the editor."""

import configparser
import json
import re
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
PROBLEMS = []


def require(condition, message):
    if not condition:
        PROBLEMS.append(message)


def check_project(module_name):
    source = ROOT / "Source" / module_name
    for path in (
        source / f"{module_name}.Build.cs",
        ROOT / "Source" / f"{module_name}.Target.cs",
        ROOT / "Source" / f"{module_name}Editor.Target.cs",
    ):
        require(path.is_file(), f"Missing Unreal build target or module rules: {path.relative_to(ROOT)}")

    config = configparser.ConfigParser(interpolation=None, strict=False)
    config.read(ROOT / "Config/DefaultEngine.ini", encoding="utf-8")
    maps = config["/Script/EngineSettings.GameMapsSettings"]
    cooking = (ROOT / "Config/DefaultGame.ini").read_text(encoding="utf-8")
    cooked_maps = set(re.findall(r'^\+MapsToCook=\(FilePath="([^"]+)"\)', cooking, re.MULTILINE))
    for key in ("EditorStartupMap", "GameDefaultMap", "ServerDefaultMap"):
        value = maps[key]
        if key != "EditorStartupMap":
            require(value in cooked_maps, f"{key} points to {value}, missing from MapsToCook")
        if value.startswith("/Game/"):
            asset = ROOT / "Content" / (value.removeprefix("/Game/") + ".umap")
            require(asset.is_file(), f"Missing game-owned entry map: {asset.relative_to(ROOT)}")
    require(re.search(r'^\+DirectoriesToAlwaysStageAsUFS=\(Path="Campus"\)', cooking, re.MULTILINE),
            "Packaged builds need to stage Content/Campus")
    for key in ("GlobalDefaultGameMode", "GlobalDefaultServerGameMode"):
        require(maps[key].startswith(f"/Script/{module_name}."), f"Bad game module in {key}")
        mode = maps[key].rsplit(".", 1)[-1]
        require((source / f"{mode}.h").is_file(), f"Configured game mode {mode} has no header")
    return source


def check_sources(module):
    bindings = {"Action": set(), "Axis": set()}
    headers = list(module.rglob("*.h"))
    units = list(module.rglob("*.cpp"))
    for path in headers + units:
        body = path.read_text(encoding="utf-8")
        display = path.relative_to(ROOT)
        includes = re.findall(r'^\s*#\s*include\s+"([^"]+)"', body, re.MULTILINE)
        if re.search(r'^\s*U(?:CLASS|STRUCT|ENUM|INTERFACE)\s*\(', body, re.MULTILINE):
            require(includes and includes[-1] == path.stem + ".generated.h",
                    f"{display} must include its own generated header last")
        for include in includes:
            if Path(include).name.startswith("BW") and not include.endswith(".generated.h"):
                require((path.parent / include).is_file() or (module / include).is_file(),
                        f"{display} includes missing project header {include}")
        for kind, name in re.findall(r'\bBind(Action|Axis)\s*\(\s*(?:TEXT\()?\s*"([^"]+)"', body):
            bindings[kind].add(name)
    inputs = (ROOT / "Config/DefaultInput.ini").read_text(encoding="utf-8")
    for kind, used in bindings.items():
        configured = set(re.findall(rf'^\+{kind}Mappings=\({kind}Name="([^"]+)"', inputs, re.MULTILINE))
        for name in sorted(used - configured):
            PROBLEMS.append(f"{kind} binding {name} has no configured input")
        for name in sorted(configured - used):
            PROBLEMS.append(f"Configured {kind.lower()} {name} has no C++ input binding")
    print(f"Examined {len(headers)} headers, {len(units)} translation units and "
          f"{sum(map(len, bindings.values()))} input bindings.")


def main():
    descriptor = json.loads((ROOT / "BookWarfare.uproject").read_text(encoding="utf-8"))
    modules = [m["Name"] for m in descriptor["Modules"] if m["Type"] == "Runtime"]
    if len(modules) != 1:
        raise ValueError("Expected the Book Warfare runtime module in the project descriptor")
    check_sources(check_project(modules[0]))
    if PROBLEMS:
        print("\n".join(PROBLEMS), file=sys.stderr)
        return 1
    return subprocess.run([sys.executable, str(ROOT / "Tools/export_campus.py"), "--verify"],
                          cwd=ROOT, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
