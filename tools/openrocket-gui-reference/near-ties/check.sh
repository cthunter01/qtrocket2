#!/usr/bin/env bash
# The near-tie check of the GUI reference scenarios' optimizations (see ../README.md, "Determinism"): a scenario of
# version 6 whose Rocket optimization dialog runs a stability optimization (no flight) records OpenRocket's path,
# which QtRocket's exit test replays; a decision of the optimizer between two values within the last bits of each
# other could go another way in QtRocket, whose stability differs from OpenRocket's in the last bits, and two
# identical runs of the tool would not show it. So each case (a <scenario>.json beside this script) is checked as
# tools/openrocket-analysis' optimizer family checks its cases ("Near ties" in its README): ScenarioCase runs
# OpenRocket's optimizer lazily on the case, replays its decisions and prints the smallest margin of a decision and
# of a stability limit, and the case fails unless it ends with "NO NEAR TIE". Its output is committed as
# <scenario>.txt (the steps, the optimum, the lazy count of evaluations QtRocket's exit test pins, the margins).
#
#   tools/openrocket-gui-reference/near-ties/check.sh [--check]
#
# A case file names its scenario, the design its open step opens, the index of its optimizationSetup step, that
# step's edits as scenario.json holds them, and ScenarioCase's arguments, the same settings in the probe's form (the
# simulation's index, the goal, the sought value and the limits in calibers, NaN for a limit not ticked, and per
# modifier its component's name, its name and the range typed in cm); the script fails when the scenario's open file
# or optimizationSetup steps are no longer the case's: a scenario that changes its case changes the case file too,
# and its output is checked again. Without --check the script writes each case's output into <scenario>.txt; with
# --check it writes nothing and compares (<scenario>.txt: same or DIFFERS; the exit status is 1 when one differs).
#
# Environment (as tools/openrocket-analysis/generate.sh, whose optimizer family's sources it compiles with
# ScenarioCase):
#   OPENROCKET_DIR        the OpenRocket checkout (default: "openrocket" next to the main working tree of the QtRocket
#                         repository), at the commit of tests/data/goldens/manifest.json
#   JAVA, JAVAC           the java and javac executables (default: on PATH); they must be Java 17
#   OPENROCKET_CLASSPATH  the runtime class path of OpenRocket's swing module (its compiled classes and resources,
#                         core's, and the jars of their dependencies). When it is not set, the script builds the
#                         GUI reference tool's own Gradle project (../build.gradle, with OpenRocket's wrapper and -p on
#                         that directory: nothing is written into the checkout) and takes its class path.
#
# Requires Linux (java.util.prefs reads its store from the work directory there only) and python3. The probe reads
# QtRocket's data/ (the bundled motors and presets) and the scenario's design; it runs headless, without a display,
# with a home directory, a java.util.prefs store and a temporary directory of its own. A case takes a few seconds.
set -euo pipefail

check=false
for argument in "$@"; do
    case "$argument" in
    --check) check=true ;;
    *)
        echo "usage: $(basename "${BASH_SOURCE[0]}") [--check]   (see the head of the script)" >&2
        exit 2
        ;;
    esac
done
if [[ "$(uname -s)" != Linux ]]; then
    echo "error: the probe runs on Linux only: $(uname -s) ignores java.util.prefs.userRoot" >&2
    exit 1
fi

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tool="$(dirname "$here")"
repo="$(cd "$tool/../.." && pwd)"
main_tree="$(dirname "$(git -C "$repo" rev-parse --path-format=absolute --git-common-dir)")"
openrocket="${OPENROCKET_DIR:-$main_tree/../openrocket}"
openrocket="$(cd "$openrocket" && pwd)"
java="${JAVA:-java}"
javac="${JAVAC:-javac}"
services="$openrocket/core/src/test/java/info/openrocket/core/ServicesForTesting.java"
uuids="$repo/tools/openrocket-gui-pins/shared/probe/DeterministicUuids.java"
analysis="$repo/tools/openrocket-analysis"

if [[ ! -f "$services" ]]; then
    echo "error: $openrocket is not an OpenRocket checkout (set OPENROCKET_DIR)" >&2
    exit 1
fi
if ! command -v python3 > /dev/null; then
    echo "error: python3 is not on PATH" >&2
    exit 1
fi
# Double.toString changed in JDK 19 (JDK-4511638): the output is written as Java 17 writes its doubles.
java_version="$("$java" -XshowSettings:properties -version 2>&1 |
    sed -n 's/^ *java\.specification\.version = //p')"
if [[ "$java_version" != 17 ]]; then
    echo "error: $java is Java ${java_version:-(unknown)}; the output is made with Java 17 (set JAVA)" >&2
    exit 1
fi
if ! git -C "$openrocket" diff --quiet HEAD --; then
    echo "error: the OpenRocket checkout has modified tracked files" >&2
    exit 1
fi

cases=("$here"/*.json)
if [[ ! -e "${cases[0]}" ]]; then
    echo "error: no case file in $here" >&2
    exit 1
fi

work="$(mktemp -d)"
# Kept when the script fails, so that the messages' paths (a log, a differing output) exist.
trap 'rc=$?; if ((rc == 0)); then rm -rf "$work"; else echo "the work files: $work" >&2; fi' EXIT

classpath="${OPENROCKET_CLASSPATH:-}"
if [[ -z "$classpath" ]]; then
    "$openrocket/gradlew" --quiet --console=plain -p "$tool" -PopenrocketDir="$openrocket" guiReferenceClasspath
    classpath="$(cat "$tool/build/gui-reference-classpath.txt")"
fi

# The probe with the optimizer family's sources (package analysis), OpenRocket's test bootstrap class (from its test
# sources, not copied) and the seeded UUIDs of tools/openrocket-gui-pins.
mkdir -p "$work/classes"
"$javac" --release 17 -encoding UTF-8 -nowarn -proc:none -cp "$classpath" -d "$work/classes" \
    "$services" "$uuids" "$analysis"/shared/*.java "$analysis"/optimizer/*.java "$here/ScenarioCase.java" \
    2> "$work/javac.log" || {
    cat "$work/javac.log" >&2
    exit 1
}

status=0
for case_file in "${cases[@]}"; do
    name="$(basename "$case_file" .json)"
    # The case's scenario must still run the case: its open file and its optimizationSetup steps. Prints the design
    # and the probe's arguments, one per line.
    arguments_text="$(python3 -I - "$repo" "$case_file" <<'PYTHON'
import json, sys
repo, case_file = sys.argv[1], sys.argv[2]
with open(case_file, encoding="utf-8") as f:
    case = json.load(f)
with open(repo + "/tests/data/goldens/gui/" + case["scenario"] + "/scenario.json", encoding="utf-8") as f:
    steps = json.load(f)["steps"]
problems = []
if steps[0].get("step") != "open" or steps[0].get("file") != case["design"]:
    problems.append("its open step opens " + str(steps[0].get("file")) + ", the case " + case["design"])
setups = [i for i, step in enumerate(steps) if step.get("step") == "optimizationSetup"]
if setups != [case["step"]]:
    problems.append("its optimizationSetup steps are " + str(setups) + ", the case's " + str([case["step"]]))
elif steps[case["step"]]["edits"] != case["edits"]:
    problems.append("the edits of its step " + str(case["step"]) + " are not the case's")
if sum(1 for step in steps if step.get("step") == "startOptimization") != 1:
    problems.append("it has not exactly one startOptimization step")
if problems:
    sys.exit("error: the scenario " + case["scenario"] + " no longer runs the case of " + case_file + ": "
             + "; ".join(problems) + " (change the case file with the scenario and check it again)")
print(repo + "/" + case["design"])
for argument in case["arguments"]:
    print(argument)
PYTHON
    )"
    mapfile -t arguments <<< "$arguments_text"
    dir="$work/$name"
    # The java.util.prefs store's directories made beforehand: java.util.prefs logs their creation with the time.
    mkdir -p "$dir/tmp" "$dir/prefs/.java/.userPrefs" "$dir/prefs/.systemPrefs" "$dir/home"
    echo "checking $name" >&2
    env -u DISPLAY -u WAYLAND_DISPLAY "$java" -Xmx2g -Djava.awt.headless=true \
        -Duser.language=en -Duser.country=US -Duser.timezone=UTC -Dfile.encoding=UTF-8 \
        -Duser.home="$dir/home" \
        -Djava.util.prefs.userRoot="$dir/prefs" -Djava.util.prefs.systemRoot="$dir/prefs" \
        -Djava.io.tmpdir="$dir/tmp" -Dorg.sqlite.tmpdir="$dir/tmp" \
        -Dlogback.configurationFile="$repo/tools/openrocket-gui-pins/logback.xml" \
        -cp "$work/classes:$classpath" analysis.ScenarioCase "$repo" "$dir/tmp" "${arguments[@]}" \
        > "$dir/output.txt" 2>&1 || {
        echo "error: ScenarioCase failed on $name (its output: $dir/output.txt)" >&2
        tail -n 20 "$dir/output.txt" >&2
        exit 1
    }
    if [[ "$(tail -n 1 "$dir/output.txt")" != "NO NEAR TIE" ]]; then
        echo "error: the case of $name has a near tie: choose another (its output: $dir/output.txt)" >&2
        tail -n 4 "$dir/output.txt" >&2
        exit 1
    fi
    committed="$here/$name.txt"
    if [[ "$check" == true ]]; then
        if [[ -f "$committed" ]] && cmp -s "$dir/output.txt" "$committed"; then
            echo "$name.txt: same"
        else
            echo "$name.txt: DIFFERS ($dir/output.txt)"
            status=1
        fi
    elif [[ ! -f "$committed" ]] || ! cmp -s "$dir/output.txt" "$committed"; then
        cp "$dir/output.txt" "$committed"
        echo "wrote $committed" >&2
    fi
done
exit "$status"
