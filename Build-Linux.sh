#!/usr/bin/env bash
set -euo pipefail

project_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
project="$project_dir/BookWarfare.uproject"
engine_root=${UE_ROOT:-}
output_root="$project_dir/Saved/Builds"
test_only=false
smoke=false
play=false

usage() {
    cat <<'HELP'
Usage: ./Build-Linux.sh [--engine-root DIR] [--output-root DIR] [--test-only | --smoke] [--play]
  --engine-root DIR  Extracted UE 5.5 installation. Defaults to UE_ROOT or UnrealEditor on PATH.
  --output-root DIR  Store each run in a new subdirectory here (default: Saved/Builds).
  --test-only        Compile the editor target and run the BookWarfare automation tests.
  --smoke            Also run the packaged multiplayer checks (requires pwsh).
  --play             Start the packaged game after a successful build.
HELP
}

fail() { printf 'Book Warfare: %s\n' "$*" >&2; exit 1; }
while (($#)); do
    case "$1" in
        --engine-root|--output-root)
            [[ -n "${2:-}" && $2 != --* ]] || fail "Missing directory for $1."
            if [[ $1 == --engine-root ]]; then engine_root=$2; else output_root=$2; fi
            shift 2 ;;
        --test-only) test_only=true; shift ;;
        --smoke) smoke=true; shift ;;
        --play) play=true; shift ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; fail "Unknown option $1." ;;
    esac
done
[[ $(uname -s) == Linux && $(uname -m) == x86_64 ]] || fail 'Run this on x86-64 Linux.'
if [[ $test_only == true && ( $play == true || $smoke == true ) ]]; then
    fail '--test-only stops before packaging. Combine --smoke and --play with a full build.'
fi
if [[ $smoke == true ]]; then
    command -v pwsh >/dev/null || fail '--smoke needs PowerShell 7 (pwsh on PATH).'
fi

if [[ -z $engine_root ]]; then
    editor_on_path=$(command -v UnrealEditor || true)
    [[ -n $editor_on_path ]] || fail 'Set UE_ROOT or pass --engine-root pointing to an extracted Unreal Engine 5.5 installation.'
    editor_on_path=$(realpath -- "$editor_on_path")
    engine_root=$(dirname -- "$editor_on_path")/../../..
fi
[[ -d $engine_root ]] || fail "Missing engine directory: $engine_root"
engine_root=$(cd -- "$engine_root" && pwd -P)
build="$engine_root/Engine/Build/BatchFiles/Linux/Build.sh"
uat="$engine_root/Engine/Build/BatchFiles/RunUAT.sh"
editor="$engine_root/Engine/Binaries/Linux/UnrealEditor"
if [[ -x "$engine_root/Engine/Binaries/Linux/UnrealEditor-Cmd" ]]; then
    editor="$engine_root/Engine/Binaries/Linux/UnrealEditor-Cmd"
fi
[[ -x $editor ]] || fail "Missing executable Unreal Editor at $editor"
[[ -f $build ]] || fail "Missing $build"
if [[ $test_only == false ]]; then
    [[ -f $uat ]] || fail "Missing $uat"
fi
python3 - "$engine_root/Engine/Build/Build.version" <<'PY'
import json
import sys
from pathlib import Path

path = Path(sys.argv[1])
if not path.is_file():
    raise SystemExit(f"Engine build information missing at {path}")
version = json.loads(path.read_text(encoding="utf-8-sig"))
if version.get("MajorVersion") != 5 or version.get("MinorVersion", 0) < 5:
    raise SystemExit("Book Warfare targets Unreal 5.5. Select UE 5.5 or a compatible newer 5.x installation.")
print("Using Unreal {}.{}.{}".format(version["MajorVersion"], version["MinorVersion"], version["PatchVersion"]))
PY

mkdir -p -- "$output_root"
output_root=$(cd -- "$output_root" && pwd -P)
output=$(mktemp -d -- "$output_root/Linux-$(date -u +%Y%m%d-%H%M%SZ)-XXXXXX")
reports="$output/Reports"
automation="$reports/Automation"
mkdir -p -- "$automation"
printf 'Building BookWarfareEditor. Output directory: %s\n' "$output"
bash "$build" BookWarfareEditor Linux Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE

printf 'Preparing native campus materials and foliage for cooking.\n'
material_log="$reports/Materials.log"
(
    cd -- "$project_dir/Content/Python"
    timeout --kill-after=15s 30m "$editor" "$project" -ExecutePythonScript=prepare_campus_assets.py \
        -unattended -nullrhi -RenderOffScreen -nosound -nosplash -nopause -NoP4 "-AbsLog=$material_log"
) || fail "Material preparation failed. See $material_log"
grep -Eq 'LogPython: (Display: )?BookWarfare campus assets ready\.[[:space:]]*$' "$material_log" ||
    fail "The editor exited without confirming material preparation. See $material_log"

printf 'Running BookWarfare automation tests under NullRHI. Editor log: %s\n' "$automation/Editor.log"
timeout --kill-after=15s 30m "$editor" "$project" -unattended -nullrhi -nosound -nosplash -nopause -NoP4 \
    '-ExecCmds=Automation RunTests BookWarfare' '-TestExit=Automation Test Queue Empty' \
    "-ReportExportPath=$automation" "-AbsLog=$automation/Editor.log"

python3 - "$automation/index.json" <<'PY'
import json
import sys
from pathlib import Path

path = Path(sys.argv[1])
if not path.is_file():
    raise SystemExit(f"Unreal did not write the automation report: {path}")
report = json.loads(path.read_text(encoding="utf-8-sig"))
tests = [test for test in report.get("tests", []) if test.get("fullTestPath", "").startswith("BookWarfare.")]
incomplete = [test["fullTestPath"] for test in tests if test.get("state") != "Success"]
if not tests or incomplete or report.get("failed", 0):
    raise SystemExit(f"Unreal reported {len(tests)} project tests, {len(incomplete)} incomplete or failed. See {path}")
print(f"{len(tests)} BookWarfare automation tests passed. Report: {path}")
PY
[[ $test_only == false ]] || exit 0

printf 'Cooking, staging and packaging Linux Development.\n'
bash "$uat" BuildCookRun "-project=$project" -platform=Linux -clientconfig=Development \
    -build -cook -stage -pak -package -archive "-archivedirectory=$output" -unattended -nop4 -utf8output
package="$output/Linux"
mkdir -p -- "$package/Credits"
cp -- "$project_dir/Content/Campus/SurfaceSources.json" "$package/Credits/PhotographicSurfaces.json"
cp -- "$project_dir/Art/CampusSurfaces/Foliage/SOURCES.md" "$package/Credits/Foliage.md"
launcher="$package/BookWarfare.sh"
[[ -x $launcher ]] || fail "Missing executable package launcher: $launcher"
if [[ ! -x "$package/BookWarfare/Binaries/Linux/BookWarfare" && ! -x "$package/BookWarfare/Binaries/Linux/BookWarfare-Linux-Development" ]]; then
    fail "Missing game executable under $package/BookWarfare/Binaries/Linux."
fi
pak_found=false
for pak in "$package/BookWarfare/Content/Paks/"*.pak; do
    if [[ -s $pak ]]; then pak_found=true; break; fi
done
[[ $pak_found == true ]] || fail "Missing cooked game content in $package."

if [[ $smoke == true ]]; then
    pwsh -NoProfile -File "$project_dir/Scripts/Test-PackagedGame.ps1" -PackageDirectory "$package" -LogDirectory "$reports/Multiplayer"
fi
printf 'Play: %s\nShare the entire folder: %s\nTest reports: %s\n' "$launcher" "$package" "$reports"
if [[ $play == true ]]; then
    cd -- "$package"
    exec "$launcher"
fi
