#!/usr/bin/env bash
# Regenerates the interchange goldens (tests/data/goldens/interchange/<family>/, see README.md) from OpenRocket's own
# exports: runs the program of each family against OpenRocket's compiled classes and writes what it exports.
#
# Usage:
#   tools/openrocket-interchange/generate.sh [--check] [family...]
#
# The families (all of them when none is named), one directory each beside this script:
#   svg-export       the SVG parts export (SvgExportGoldens)
#   rocksim-export   the RockSim export (RockSimExportGoldens, over the copies of OpenRocket's export sources that
#                    rocksim-export/fixes.py edits)
#
# Every file is written into the work directory first and compared with the committed one byte for byte: an equal
# file leaves the committed one as it is, another one replaces it, and a committed file the family no longer writes
# is removed (with the directories it leaves empty). The programs write the same bytes on every run. --check compares
# only: the exit status is 1 when a file differs, is missing or is stale.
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
#   INTERCHANGE_WORK      keep the work files (the classes, the files, the logs) in this directory instead of a
#                         temporary one (a temporary one is also kept when the script fails)
#
# Requires Linux and python3. The programs read QtRocket's data/ (data/motors/initial_motors.db and data/components,
# OpenRocket's bundled databases byte for byte, which the script checks against the digests the goldens' manifest
# records, and data/examples) and nothing of the user's: they run headless, with a home directory, a java.util.prefs
# store and a temporary directory of their own in the work directory. They compile tools/openrocket-analysis'
# shared/ sources (AnalysisEnvironment: OpenRocket set up as the goldens' harness sets it up, with its settling of the
# automatic dimensions; AnalysisJson: the JSON writer) and tools/openrocket-gui-pins' DeterministicUuids with their
# own. A family takes a few seconds.
set -euo pipefail

all_families=(svg-export rocksim-export)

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
    echo "error: the programs run on Linux only: $(uname -s) ignores java.util.prefs.userRoot and writes other" \
        "line ends" >&2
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
analysis_shared="${repo}/tools/openrocket-analysis/shared"
manifest="${repo}/tests/data/goldens/manifest.json"

if [[ ! -f "${services}" ]]; then
    echo "error: ${openrocket} is not an OpenRocket checkout (set OPENROCKET_DIR)" >&2
    exit 1
fi
if ! command -v python3 > /dev/null; then
    echo "error: python3 is not on PATH" >&2
    exit 1
fi

# Double.toString changed in JDK 19 (JDK-4511638), and the SVG serializer is the JDK's: the files are made with
# Java 17.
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

# QtRocket's copies of OpenRocket's bundled databases: the files whose digests the goldens' manifest records.
python3 -I - "${repo}" "${manifest}" <<'PYTHON'
import hashlib, json, sys
repo, manifest = sys.argv[1], sys.argv[2]
with open(manifest, encoding="utf-8") as f:
    databases = json.load(f)["databases"]
def sha256(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()
problems = []
if sha256(repo + "/data/motors/initial_motors.db") != databases["motorDatabaseSha256"]:
    problems.append("data/motors/initial_motors.db")
for name, digest in databases["presetFileSha256"].items():
    try:
        if sha256(repo + "/data/components/" + name) != digest:
            problems.append("data/components/" + name)
    except OSError:
        problems.append("data/components/" + name + " (missing)")
if problems:
    sys.exit("error: not the databases of the goldens' manifest: " + ", ".join(problems))
PYTHON

if [[ -n "${INTERCHANGE_WORK:-}" ]]; then
    mkdir -p "${INTERCHANGE_WORK}"
    work="$(cd "${INTERCHANGE_WORK}" && pwd)"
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

# Compiles OpenRocket's test bootstrap class (from its test sources, not copied), the seeded UUIDs of
# tools/openrocket-gui-pins, tools/openrocket-analysis' shared sources and a family's, then runs the family's main
# class headless with a fixed locale, time zone and encoding (the line separator is Linux's "\n", the only system the
# script runs on, which the programs check), a fresh home directory and java.util.prefs store (nothing written to the
# user's home), SQLite's native library and every other temporary file in the family's work directory, and no display.
# $1: the family; $2: its main class; the rest: its arguments after <repo> <out> <work>. The sources of
# ${extra_sources}, when a family has set it, are compiled with them (generated ones: a family's own are those of its
# directory).
extra_sources=()
run_family() {
    local family="$1" main_class="$2"
    shift 2
    local dir="${work}/${family}"
    rm -rf "${dir}"
    mkdir -p "${dir}/classes" "${dir}/tmp" "${dir}/prefs" "${dir}/home" "${dir}/out"
    echo "running ${main_class}" >&2
    "${javac}" --release 17 -encoding UTF-8 -nowarn -proc:none -cp "${classpath}" -d "${dir}/classes" \
        "${services}" "${uuids}" "${analysis_shared}"/*.java "${here}/${family}"/*.java \
        ${extra_sources[@]+"${extra_sources[@]}"} 2> "${dir}/javac.log" || {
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
examples=()
while IFS= read -r input; do
    examples+=("${input}")
done < <(python3 -I -c '
import json, sys
with open(sys.argv[1], encoding="utf-8") as f:
    for i in json.load(f)["inputs"]:
        if i["kind"] == "example":
            print("example=" + i["name"] + "=" + i["source"])
' "${manifest}")
if ((${#examples[@]} != 16)); then
    echo "error: the manifest lists ${#examples[@]} examples, not 16" >&2
    exit 1
fi

status=0
# Compares the tree of files a family wrote into $2 with the committed directory $1 (relative to the repository).
compare_tree() {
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
        if [[ "${check}" != true ]]; then
            find "${repo}/${committed}" -mindepth 1 -type d -empty -delete
        fi
    fi
}

for family in "${families[@]}"; do
    extra_sources=()
    case "${family}" in
        svg-export)
            run_family svg-export interchange.SvgExportGoldens "${commit}" "${build_version}" "${dirty}" \
                "${examples[@]}"
            ;;
        rocksim-export)
            # The copies of OpenRocket's export sources with QtRocket's fixes behind their switches, and the table
            # of the fixes, which the program puts into the manifest.
            copies="${work}/rocksim-export-sources"
            rm -rf "${copies}"
            python3 -I "${here}/rocksim-export/fixes.py" "${openrocket}" "${copies}"
            extra_sources=("${copies}"/*.java)
            run_family rocksim-export interchange.RockSimExportGoldens "${commit}" "${build_version}" "${dirty}" \
                "${copies}/fixes.txt" "${examples[@]}"
            ;;
    esac
    compare_tree "tests/data/goldens/interchange/${family}" "${work}/${family}/out"
done
exit "${status}"
