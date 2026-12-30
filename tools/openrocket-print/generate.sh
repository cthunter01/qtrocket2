#!/usr/bin/env bash
# Regenerates the print goldens (tests/data/goldens/print/<family>/, see README.md) from OpenRocket's own printing
# code: runs the program of each family against OpenRocket's compiled classes and writes its files.
#
# Usage:
#   tools/openrocket-print/generate.sh [--check] [family...]
#
# The families (all of them when none is named), one directory each beside this script:
#   print-templates   the templates, the fin marking guide, the rule and their page layouts (PrintTemplatesGoldens),
#                     with QtRocket's fixes of OpenRocket's bugs 192-198 and 209 made by copies of OpenRocket's
#                     sources that print-templates/fixes.py edits
#   print-report      the design report and the parts detail, read back from the PDF OpenRocket writes
#                     (PrintReportGoldens), with QtRocket's fixes of OpenRocket's bugs 230, 232-234, 237, 238 and
#                     254 made by copies of OpenRocket's sources that print-report/fixes.py edits
#   monte-carlo-report  the Monte Carlo report, read back from the PDF OpenRocket writes (MonteCarloReportGoldens),
#                     of analyses flown here (the four cases of tools/openrocket-analysis' family monte-carlo among
#                     them, which must come out as their committed goldens) and of results made by hand, with
#                     QtRocket's fixes of OpenRocket's bugs 159, 208 and 240-243 made by copies of OpenRocket's
#                     sources that monte-carlo-report/fixes.py edits, and what the report's charts show, read off
#                     OpenRocket's chart objects (never drawn); it compiles tools/openrocket-analysis' shared/ and
#                     monte-carlo/ sources and print-report's ReportJson
#
# Every file is written into the work directory first and compared with the committed file byte for byte: an equal
# file leaves the committed one as it is, another one replaces it, and a committed file the family no longer writes
# is removed. The programs write the same on every run. --check compares only: the exit status is 1 when a file
# differs, is missing or is stale.
#
# Environment (as tools/openrocket-analysis/generate.sh):
#   OPENROCKET_DIR        the OpenRocket checkout (default: "openrocket" next to the main working tree of the
#                         QtRocket repository), at the commit of tests/data/goldens/manifest.json, which the files
#                         record
#   JAVA, JAVAC           the java and javac executables (default: on PATH); they must be Java 17
#   OPENROCKET_CLASSPATH  the runtime class path of OpenRocket's swing module (its compiled classes and resources,
#                         core's, and the jars of their dependencies), built from the checkout's HEAD (its
#                         build.properties says which commit). When it is not set, the script runs
#                           1. ./gradlew :swing:classes in the checkout (incremental)
#                           2. ./gradlew --init-script <tmp> :swing:qtrocketPrintRuntimeClasspath (a task defined
#                              only in a temporary init script; OpenRocket's build files are not changed)
#   ALLOW_DIRTY=1         accept an OpenRocket checkout with modified tracked files
#   ALLOW_OTHER_COMMIT=1  accept a checkout at another commit than the manifest's, or classes built from another
#                         commit than the checkout's HEAD (the files record what was used)
#   PRINT_WORK            keep the work files (the classes, the files, the logs) in this directory instead of a
#                         temporary one (a temporary one is also kept when the script fails)
#
# Requires Linux and python3. The programs read QtRocket's data/ (data/motors/initial_motors.db, OpenRocket's bundled
# motor database byte for byte, which the script checks against the digest the goldens' manifest records, and
# data/examples) and nothing of the user's: they run headless, with a home directory, a java.util.prefs store and a
# temporary directory of their own in the work directory (only Linux's java.util.prefs implementation reads that
# store from there). The family print-templates takes about fifteen seconds, print-report about three minutes,
# monte-carlo-report about two minutes.
set -euo pipefail

all_families=(print-templates print-report monte-carlo-report)

check=false
families=()
for argument in "$@"; do
    if [[ "${argument}" == --check ]]; then
        check=true
    elif [[ " ${all_families[*]} " == *" ${argument} "* ]]; then
        families+=("${argument}")
    else
        echo "usage: $(basename "${BASH_SOURCE[0]}") [--check] [family...]   (families: ${all_families[*]})" >&2
        exit 2
    fi
done
if ((${#families[@]} == 0)); then
    families=("${all_families[@]}")
fi
if [[ "$(uname -s)" != Linux ]]; then
    echo "error: the programs run on Linux only: $(uname -s) ignores java.util.prefs.userRoot" >&2
    exit 1
fi

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "${here}/../.." && pwd)"
# The main working tree of the QtRocket repository (a worktree's common git directory is the main one's .git).
main_tree="$(dirname "$(git -C "${repo}" rev-parse --path-format=absolute --git-common-dir)")"
openrocket="${OPENROCKET_DIR:-${main_tree}/../openrocket}"
openrocket="$(cd "${openrocket}" && pwd)"
java="${JAVA:-java}"
javac="${JAVAC:-javac}"
services="${openrocket}/core/src/test/java/info/openrocket/core/ServicesForTesting.java"
uuids="${repo}/tools/openrocket-gui-pins/shared/probe/DeterministicUuids.java"
manifest="${repo}/tests/data/goldens/manifest.json"

if [[ ! -f "${services}" ]]; then
    echo "error: ${openrocket} is not an OpenRocket checkout (set OPENROCKET_DIR)" >&2
    exit 1
fi
if ! command -v python3 > /dev/null; then
    echo "error: python3 is not on PATH" >&2
    exit 1
fi

# Double.toString changed in JDK 19 (JDK-4511638): the files are written as Java 17 writes their doubles.
java_version="$("${java}" -XshowSettings:properties -version 2>&1 |
    sed -n 's/^ *java\.specification\.version = //p')"
if [[ "${java_version}" != 17 ]]; then
    echo "error: ${java} is Java ${java_version:-(unknown)}; the files are made with Java 17 (set JAVA)" >&2
    exit 1
fi

# The checkout: no modified tracked file.
commit="$(git -C "${openrocket}" rev-parse HEAD)"
dirty=false
if ! git -C "${openrocket}" diff --quiet HEAD --; then
    echo "OpenRocket checkout: modified tracked files" >&2
    if [[ "${ALLOW_DIRTY:-0}" != 1 ]]; then
        echo "error: the files would not match the checkout's commit (ALLOW_DIRTY=1 overrides)" >&2
        exit 1
    fi
    dirty=true
fi
# The files record the commit, and their tests expect the manifest's: another commit needs a decision.
recorded="$(sed -n 's/^ *"openrocket": {"commit": "\([0-9a-f]*\)".*/\1/p' "${manifest}" 2>/dev/null || true)"
if [[ -n "${recorded}" && "${recorded}" != "${commit}" ]]; then
    echo "OpenRocket checkout: at ${commit}; the goldens come from ${recorded}" >&2
    if [[ "${ALLOW_OTHER_COMMIT:-0}" != 1 ]]; then
        echo "error: check out ${recorded} (ALLOW_OTHER_COMMIT=1 overrides)" >&2
        exit 1
    fi
fi
echo "OpenRocket: ${openrocket} @ ${commit}" >&2

# QtRocket's copy of OpenRocket's bundled motor database: the file whose digest the goldens' manifest records.
python3 -I - "${repo}" "${manifest}" <<'PYTHON'
import hashlib, json, sys
repo, manifest = sys.argv[1], sys.argv[2]
with open(manifest, encoding="utf-8") as f:
    databases = json.load(f)["databases"]
with open(repo + "/data/motors/initial_motors.db", "rb") as f:
    if hashlib.sha256(f.read()).hexdigest() != databases["motorDatabaseSha256"]:
        sys.exit("error: data/motors/initial_motors.db is not the database of the goldens' manifest")
PYTHON

if [[ -n "${PRINT_WORK:-}" ]]; then
    mkdir -p "${PRINT_WORK}"
    work="$(cd "${PRINT_WORK}" && pwd)"
else
    work="$(mktemp -d)"
    # Kept when the script fails, so that the messages' paths (a program's log, a differing file) exist.
    trap 'rc=$?; if ((rc == 0)); then rm -rf "${work}"; else echo "the work files: ${work}" >&2; fi' EXIT
fi

classpath="${OPENROCKET_CLASSPATH:-}"
if [[ -z "${classpath}" ]]; then
    (cd "${openrocket}" && ./gradlew -q :swing:classes)
    cat > "${work}/classpath.init.gradle" <<'GRADLE'
allprojects {
    afterEvaluate { project ->
        if (project.path == ':swing') {
            project.tasks.register('qtrocketPrintRuntimeClasspath') {
                def classpath = project.sourceSets.main.runtimeClasspath
                doLast {
                    println 'QTROCKET_CP=' + classpath.asPath
                }
            }
        }
    }
}
GRADLE
    classpath="$("${openrocket}/gradlew" -p "${openrocket}" -q --init-script "${work}/classpath.init.gradle" \
        :swing:qtrocketPrintRuntimeClasspath | sed -n 's/^QTROCKET_CP=//p')"
    if [[ -z "${classpath}" ]]; then
        echo "error: could not get OpenRocket's swing runtime classpath from Gradle" >&2
        exit 1
    fi
fi

# The classes must be built from the checkout's HEAD: OpenRocket's build stamps the short commit hash into core's
# build.properties (build.version=<version>-SNAPSHOT-<hash>).
build_version="$(python3 -I "${repo}/tools/openrocket-gui-pins/shared/build_version.py" "${classpath}")" || {
    echo "error: no build.properties with a build.version on the class path" >&2
    exit 1
}
build_hash="${build_version##*-SNAPSHOT-}"
if [[ "${build_hash}" == "${build_version}" || ! "${build_hash}" =~ ^[0-9a-f]{7,40}$ ||
    "${commit}" != "${build_hash}"* ]]; then
    echo "OpenRocket classes: build.version=${build_version}, the checkout is at ${commit}" >&2
    if [[ "${ALLOW_OTHER_COMMIT:-0}" != 1 ]]; then
        echo "error: the classes are not built from the checkout's HEAD (rebuild them, or ALLOW_OTHER_COMMIT=1)" >&2
        exit 1
    fi
fi

# Compiles the shared sources, a family's, its extra sources and OpenRocket's test bootstrap class (from its test
# sources, not copied) with the seeded UUIDs of tools/openrocket-gui-pins, then runs the family's main class headless
# with a fixed locale, time zone and encoding, a fresh home directory and java.util.prefs store (nothing written to
# the user's home), SQLite's native library and every other temporary file in the family's work directory, and no
# display. $1: the family; $2: its main class; then its extra sources, each a directory (every .java file in it) or
# one .java file, up to an argument "--"; the rest: the program's arguments after <repo> <out> <work>.
run_family() {
    local family="$1" main_class="$2"
    shift 2
    local dir="${work}/${family}"
    local sources=("${services}" "${uuids}" "${here}"/shared/*.java "${here}/${family}"/*.java)
    while [[ "$1" != -- ]]; do
        if [[ -d "$1" ]]; then
            sources+=("$1"/*.java)
        else
            sources+=("$1")
        fi
        shift
    done
    shift
    rm -rf "${dir}"
    mkdir -p "${dir}/classes" "${dir}/tmp" "${dir}/prefs" "${dir}/home" "${dir}/out"
    echo "running ${main_class}" >&2
    "${javac}" --release 17 -encoding UTF-8 -nowarn -proc:none -cp "${classpath}" -d "${dir}/classes" \
        "${sources[@]}" 2> "${dir}/javac.log" || {
        cat "${dir}/javac.log" >&2
        exit 1
    }
    env -u DISPLAY -u WAYLAND_DISPLAY "${java}" -Xmx2g -Djava.awt.headless=true \
        -Duser.language=en -Duser.country=US -Duser.timezone=UTC -Dfile.encoding=UTF-8 \
        -Duser.home="${dir}/home" \
        -Djava.util.prefs.userRoot="${dir}/prefs" -Djava.util.prefs.systemRoot="${dir}/prefs" \
        -Djava.io.tmpdir="${dir}/tmp" -Dorg.sqlite.tmpdir="${dir}/tmp" \
        -Dlogback.configurationFile="${repo}/tools/openrocket-gui-pins/logback.xml" \
        -cp "${dir}/classes:${classpath}" "${main_class}" "${repo}" "${dir}/out" "${dir}/tmp" "$@" \
        > "${dir}/${family}.log" 2>&1 || {
        echo "error: ${main_class} failed (its log: ${dir}/${family}.log)" >&2
        tail -n 20 "${dir}/${family}.log" >&2
        exit 1
    }
}

# The examples of the goldens' manifest, in its order, as the programs take them: example=<name>=<file in the
# repository>.
inputs=()
while IFS= read -r input; do
    inputs+=("${input}")
done < <(python3 -I -c '
import json, sys
with open(sys.argv[1], encoding="utf-8") as f:
    for i in json.load(f)["inputs"]:
        if i["kind"] == "example":
            print("example=" + i["name"] + "=" + i["source"])
' "${manifest}")
if ((${#inputs[@]} != 16)); then
    echo "error: the manifest lists ${#inputs[@]} examples, not 16" >&2
    exit 1
fi

status=0
# Compares the files a family wrote into $2 (its subdirectories too) with the committed directory $1 (relative to
# the repository).
compare_files() {
    local committed="$1" generated="$2"
    local path relative file
    while IFS= read -r -d '' path; do
        relative="${path#"${generated}"/}"
        file="${committed}/${relative}"
        if [[ -f "${repo}/${file}" ]] && cmp -s "${repo}/${file}" "${path}"; then
            echo "same: ${file}" >&2
        elif [[ "${check}" == true ]]; then
            echo "DIFFERENT: ${file} (the generated one: ${path})" >&2
            if [[ -f "${repo}/${file}" ]]; then
                diff -u "${repo}/${file}" "${path}" | head -n 20 >&2 || true
            fi
            status=1
        else
            mkdir -p "$(dirname "${repo}/${file}")"
            cp "${path}" "${repo}/${file}"
            echo "wrote: ${file}" >&2
        fi
    done < <(find "${generated}" -type f -print0 | sort -z)
    if [[ -d "${repo}/${committed}" ]]; then
        while IFS= read -r -d '' path; do
            relative="${path#"${repo}/${committed}"/}"
            file="${committed}/${relative}"
            if [[ ! -e "${generated}/${relative}" ]]; then
                if [[ "${check}" == true ]]; then
                    echo "STALE: ${file} (no longer written)" >&2
                    status=1
                else
                    rm -f "${path}"
                    echo "removed: ${file}" >&2
                fi
            fi
        done < <(find "${repo}/${committed}" -type f -print0 | sort -z)
    fi
}

for family in "${families[@]}"; do
    case "${family}" in
        print-templates)
            # QtRocket's fixes of OpenRocket's bugs 192, 193, 195, 196, 197 and 209: copies of OpenRocket's
            # sources, edited behind switches (the fixes' texts in fixes.txt).
            python3 -I "${here}/${family}/fixes.py" "${openrocket}" "${work}/${family}-sources"
            run_family print-templates printgoldens.PrintTemplatesGoldens "${work}/${family}-sources" -- \
                "${work}/${family}-sources/fixes.txt" "${commit}" "${build_version}" "${dirty}" "${inputs[@]}"
            ;;
        print-report)
            # QtRocket's fixes of seven OpenRocket bugs of the design report and the parts detail: copies of
            # OpenRocket's sources, edited behind switches (the fixes' texts in fixes.txt, what is kept as OpenRocket
            # has it in kept.txt), with hooks that record what the PDF does not tell.
            python3 -I "${here}/${family}/fixes.py" "${openrocket}" "${work}/${family}-sources"
            run_family print-report printgoldens.PrintReportGoldens "${work}/${family}-sources" -- \
                "${work}/${family}-sources/fixes.txt" "${work}/${family}-sources/kept.txt" "${commit}" \
                "${build_version}" "${dirty}" "${inputs[@]}"
            ;;
        monte-carlo-report)
            # QtRocket's fixes of six OpenRocket bugs of the Monte Carlo report and its charts: copies of OpenRocket's
            # sources, edited behind switches (the fixes' texts in fixes.txt, what is kept as OpenRocket has it in
            # kept.txt), with hooks that record what the PDF does not tell. The program flies the analyses itself, with
            # tools/openrocket-analysis' own sources of the family monte-carlo (read only), and writes its files in
            # print-report's layout (ReportJson).
            python3 -I "${here}/${family}/fixes.py" "${openrocket}" "${work}/${family}-sources"
            run_family monte-carlo-report info.openrocket.swing.gui.print.MonteCarloReportGoldens \
                "${work}/${family}-sources" "${repo}/tools/openrocket-analysis/shared" \
                "${repo}/tools/openrocket-analysis/monte-carlo" "${here}/print-report/ReportJson.java" -- \
                "${work}/${family}-sources/fixes.txt" "${work}/${family}-sources/kept.txt" "${commit}" \
                "${build_version}" "${dirty}" "${inputs[@]}"
            ;;
    esac
    compare_files "tests/data/goldens/print/${family}" "${work}/${family}/out"
done
exit "${status}"
