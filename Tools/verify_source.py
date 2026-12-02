"""Check the Unreal project and its staged campus data without installing the editor."""

import configparser
from collections import Counter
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
    configured = {"Action": {}, "Axis": {}}
    for kind, properties in re.findall(r'^\s*\+(Action|Axis)Mappings\s*=\s*\(([^)]+)\)', inputs, re.MULTILINE):
        fields = {
            field: value.strip().strip('"')
            for field, value in re.findall(r'(\w+)\s*=\s*("[^"]*"|[^,]+)', properties)
        }
        name = fields.get(kind + "Name", "")
        require(name, f"Input mapping has no {kind.lower()} name: {properties}")
        keys = configured[kind].setdefault(name, set())
        key = fields.get("Key", "")
        if key and key != "None" and (kind == "Action" or float(fields.get("Scale", "1")) != 0):
            keys.add(key)
    for kind, used in bindings.items():
        names = configured[kind].keys()
        for name in sorted(used - names):
            PROBLEMS.append(f"{kind} binding {name} has no configured input")
        for name in sorted(names - used):
            PROBLEMS.append(f"Configured {kind.lower()} {name} has no C++ input binding")
        for name in sorted(names & used):
            require(configured[kind][name], f"{kind} binding {name} has no usable key")
    print(f"Examined {len(headers)} headers, {len(units)} translation units and "
          f"{sum(map(len, bindings.values()))} input bindings.")


def check_street_lights(module):
    profiles = {"Cobra": "Cobrahead", "Acorn": "Acorn", "Teardrop": "1907 teardrop"}
    row_pattern = re.compile(
        r'\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*EStreetHead::(\w+)\s*,'
        r'\s*([12])\s*\}\s*,\s*//\s*(\S+)\s*'
    )
    poles, heads = Counter(), Counter()
    identifiers, coordinates = set(), set()
    source = module / "BWCampusFixturesData.inl"
    for line_number, line in enumerate(source.read_text(encoding="utf-8").splitlines(), start=1):
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        row = row_pattern.fullmatch(line)
        if not row:
            PROBLEMS.append(f"{source.name}:{line_number} is not a valid pole record")
            continue
        east, south, heading = map(int, row.group(1, 2, 3))
        profile, count, pole = row.group(4, 5, 6)
        require(profile in profiles, f"Pole {pole} has unknown lamp profile {profile}")
        require(-180 <= heading <= 180, f"Pole {pole} heading falls outside -180 to 180 degrees")
        require(all(-(2 ** 31) <= cm < 2 ** 31 for cm in (east, south)), f"Pole {pole} exceeds int32 coordinates")
        require(pole not in identifiers, f"Repeated municipal pole ID {pole}")
        require((east, south) not in coordinates, f"Duplicate pole position {east}, {south}")
        identifiers.add(pole)
        coordinates.add((east, south))
        poles[profile] += 1
        heads[profile] += int(count)

    credits = (ROOT / "Content/Campus/SOURCES.md").read_text(encoding="utf-8")
    table = re.search(r'^\|\s*Recorded head type\s*\|[^\n]*\n((?:\|[^\n]*(?:\n|$))+)', credits, re.MULTILINE)
    rows = table.group(1) if table else ""
    counts = re.findall(r'^\|\s*([^|\n]+?)\s*\|\s*(\d+)\s*\|\s*(\d+)\s*\|\s*$',
                        rows.replace("*", "").replace(",", ""), re.MULTILINE)
    documented = {name: (int(pole_count), int(head_count)) for name, pole_count, head_count in counts}
    measured = {label: (poles[profile], heads[profile]) for profile, label in profiles.items()}
    measured["Total"] = (sum(poles.values()), sum(heads.values()))
    for label, tally in measured.items():
        require(documented.get(label) == tally,
                f"Street-light table has {tally[0]} poles and {tally[1]} heads for {label}; "
                f"SOURCES.md gives {documented.get(label)}")
    print(f"Examined {len(identifiers):,} municipal poles and {sum(heads.values()):,} lamp heads.")


def main():
    descriptor = json.loads((ROOT / "BookWarfare.uproject").read_text(encoding="utf-8"))
    modules = [m["Name"] for m in descriptor["Modules"] if m["Type"] == "Runtime"]
    if len(modules) != 1:
        raise ValueError("Expected the Book Warfare runtime module in the project descriptor")
    module = check_project(modules[0])
    check_sources(module)
    check_street_lights(module)
    if PROBLEMS:
        print("\n".join(PROBLEMS), file=sys.stderr)
        return 1
    return subprocess.run([sys.executable, str(ROOT / "Tools/export_campus.py"), "--verify"],
                          cwd=ROOT, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
