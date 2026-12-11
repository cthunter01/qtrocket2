#!/usr/bin/env bash
# Regenerates the generated files of QtRocket's util/ExpressionParser and custom expressions (see README.md):
#   tables  src/util/ExpressionParserTables.h              JavaCharacterTables.java, from the JDK alone
#   parity  tests/core/util/ExpressionParserParityCases.h  ExpressionParserDumper.java, from OpenRocket's
#                                                          ExpressionParser on parity-inputs.txt
#   custom  tests/core/simulation/customexpression/CustomExpressionParityCases.h and
#           tests/data/goldens/custom-expressions/replay-<example>.json
#                                                          CustomExpressionDumper.java, from OpenRocket's custom
#                                                          expressions on custom-expression-inputs.txt
#
# Usage:
#   tools/openrocket-expression-parser/generate.sh [--check] [tables|parity|custom|all]   (default: all)
#
# Every file is written into a work directory first (the headers formatted with clang-format, the repository's
# .clang-format) and compared with the committed one byte for byte: an equal file leaves the committed one as it
# is, another one replaces it (and a committed replay-*.json the part no longer writes is removed). --check
# compares only: the exit status is 1 when a file differs.
#
# Environment:
#   JAVA, JAVAC           the java and javac executables (default: on PATH); they must be Java 17
#   CLANG_FORMAT          the clang-format executable (default: on PATH)
#   OPENROCKET_DIR        (parity, custom) the OpenRocket checkout (default: "openrocket" next to the main working
#                         tree of the QtRocket repository); it should be at the commit of
#                         tests/data/goldens/manifest.json, which the replays record
#   OPENROCKET_CLASSPATH  (parity, custom) the runtime class path of OpenRocket's core (its compiled classes and
#                         resources and the jars of its dependencies). When it is not set, the script runs, as
#                         tools/openrocket-test-documents/generate.sh does:
#                           1. ./gradlew :core:classes in the checkout (incremental: the classes match
#                              the checked-out sources)
#                           2. ./gradlew --init-script <tmp> :core:qtrocketPrintRuntimeClasspath (a task
#                              defined only in a temporary init script; OpenRocket's build files are
#                              not changed)
#
# The custom part runs on Linux only: it loads OpenRocket's example designs with OpenRocket's test bootstrap
# (ServicesForTesting, compiled from the checkout's test sources), whose preferences live in a java.util.prefs
# store that only Linux's implementation keeps in the work directory, and reads data/motors/initial_motors.db
# and data/examples, nothing of the user's.
set -euo pipefail

check=false
what=all
for argument in "$@"; do
    case "${argument}" in
        --check) check=true ;;
        tables | parity | custom | all) what="${argument}" ;;
        *)
            echo "usage: $0 [--check] [tables|parity|custom|all]" >&2
            exit 1
            ;;
    esac
done

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "${here}/../.." && pwd)"
java="${JAVA:-java}"
javac="${JAVAC:-javac}"
clang_format="${CLANG_FORMAT:-clang-format}"

if [[ "${what}" == custom || "${what}" == all ]] && [[ "$(uname -s)" != Linux ]]; then
    echo "error: the custom part runs on Linux only: $(uname -s) ignores java.util.prefs.userRoot" >&2
    exit 1
fi

# The character data is JDK 17's (Unicode 13.0), and OpenRocket's releases bundle Java 17.
java_version="$("${java}" -XshowSettings:properties -version 2>&1 |
    sed -n 's/^ *java\.specification\.version = //p')"
if [[ "${java_version}" != 17 ]]; then
    echo "error: ${java} is Java ${java_version:-(unknown)}; the files are written with Java 17 (set JAVA)" >&2
    exit 1
fi

work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT
out="${work}/out"
mkdir -p "${work}/classes" "${out}"

# The files this run writes, relative to the repository; each is in ${out} at the same path.
written=()

# Writes standard input to ${out}/$1 ($1 a path in the repository), formatted as the repository formats it.
write_formatted() {
    local target="$1"
    mkdir -p "$(dirname "${out}/${target}")"
    "${clang_format}" --assume-filename="${repo}/${target}" > "${out}/${target}"
    written+=("${target}")
}

if [[ "${what}" == tables || "${what}" == all ]]; then
    "${javac}" -encoding UTF-8 -nowarn -d "${work}/classes" "${here}/JavaCharacterTables.java"
    "${java}" -Dfile.encoding=UTF-8 -cp "${work}/classes" JavaCharacterTables > "${work}/tables.h"
    write_formatted src/util/ExpressionParserTables.h < "${work}/tables.h"
fi

if [[ "${what}" != tables ]]; then
    # The main working tree of the QtRocket repository (a worktree's common git directory is the main one's .git).
    main_tree="$(dirname "$(git -C "${repo}" rev-parse --path-format=absolute --git-common-dir)")"
    openrocket="${OPENROCKET_DIR:-${main_tree}/../openrocket}"
    openrocket="$(cd "${openrocket}" && pwd)"
    if [[ ! -f "${openrocket}/core/src/main/java/info/openrocket/core/util/ExpressionParser.java" ]]; then
        echo "error: ${openrocket} is not an OpenRocket checkout (set OPENROCKET_DIR)" >&2
        exit 1
    fi

    classpath="${OPENROCKET_CLASSPATH:-}"
    if [[ -z "${classpath}" ]]; then
        (cd "${openrocket}" && ./gradlew -q :core:classes)
        cat > "${work}/classpath.init.gradle" <<'GRADLE'
allprojects {
    afterEvaluate { project ->
        if (project.path == ':core') {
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
            :core:qtrocketPrintRuntimeClasspath | sed -n 's/^QTROCKET_CP=//p')"
        if [[ -z "${classpath}" ]]; then
            echo "error: could not get OpenRocket's core runtime classpath from Gradle" >&2
            exit 1
        fi
    fi

    commit="$(git -C "${openrocket}" rev-parse HEAD 2>/dev/null || echo unknown)"
    echo "OpenRocket: ${openrocket} @ ${commit}" >&2
fi

if [[ "${what}" == parity || "${what}" == all ]]; then
    "${javac}" -encoding UTF-8 -nowarn -proc:none -cp "${classpath}" -d "${work}/classes" \
        "${here}/DumperText.java" "${here}/ExpressionParserDumper.java"
    # en_US: the parser takes its decimal separator and minus sign from the default locale.
    "${java}" -Djava.awt.headless=true -Duser.language=en -Duser.country=US -Duser.timezone=UTC \
        -Dfile.encoding=UTF-8 -Dlogback.configurationFile="${here}/logback.xml" \
        -cp "${work}/classes:${classpath}" ExpressionParserDumper "${here}/parity-inputs.txt" > "${work}/parity.h"
    write_formatted tests/core/util/ExpressionParserParityCases.h < "${work}/parity.h"
fi

replays=tests/data/goldens/custom-expressions
if [[ "${what}" == custom || "${what}" == all ]]; then
    services="${openrocket}/core/src/test/java/info/openrocket/core/ServicesForTesting.java"
    mkdir -p "${work}/custom/classes" "${work}/custom/out" "${work}/custom/home" "${work}/custom/prefs" \
        "${work}/custom/tmp"
    "${javac}" -encoding UTF-8 -nowarn -proc:none -cp "${classpath}" -d "${work}/custom/classes" \
        "${services}" "${here}/DumperText.java" "${here}/CustomExpressionDumper.java"
    # Headless, in en_US, with a home directory, a java.util.prefs store and temporary files of its own (SQLite's
    # native library included) and without the desktop's display.
    env -u DISPLAY -u WAYLAND_DISPLAY "${java}" -Xmx2g -Djava.awt.headless=true \
        -Duser.language=en -Duser.country=US -Duser.timezone=UTC -Dfile.encoding=UTF-8 \
        -Duser.home="${work}/custom/home" -Djava.io.tmpdir="${work}/custom/tmp" \
        -Dorg.sqlite.tmpdir="${work}/custom/tmp" \
        -Djava.util.prefs.userRoot="${work}/custom/prefs" -Djava.util.prefs.systemRoot="${work}/custom/prefs" \
        -Dlogback.configurationFile="${here}/logback.xml" \
        -cp "${work}/custom/classes:${classpath}" CustomExpressionDumper "${here}/custom-expression-inputs.txt" \
        "${repo}" "${work}/custom/out" "${commit}"
    write_formatted tests/core/simulation/customexpression/CustomExpressionParityCases.h \
        < "${work}/custom/out/CustomExpressionParityCases.h"
    mkdir -p "${out}/${replays}"
    for replay in "${work}/custom/out"/replay-*.json; do
        cp "${replay}" "${out}/${replays}/"
        written+=("${replays}/$(basename "${replay}")")
    done
fi

status=0
for file in "${written[@]}"; do
    if [[ -f "${repo}/${file}" ]] && cmp -s "${repo}/${file}" "${out}/${file}"; then
        echo "same: ${file}" >&2
    elif [[ "${check}" == true ]]; then
        echo "DIFFERENT: ${file}" >&2
        if [[ -f "${repo}/${file}" ]]; then
            diff -u "${repo}/${file}" "${out}/${file}" | head -n 40 >&2 || true
        fi
        status=1
    else
        mkdir -p "$(dirname "${repo}/${file}")"
        cp "${out}/${file}" "${repo}/${file}"
        echo "wrote: ${file}" >&2
    fi
done
# A replay the custom part no longer writes.
if [[ "${what}" == custom || "${what}" == all ]]; then
    for committed in "${repo}/${replays}"/replay-*.json; do
        [[ -e "${committed}" ]] || continue
        if [[ ! -f "${out}/${replays}/$(basename "${committed}")" ]]; then
            if [[ "${check}" == true ]]; then
                echo "DIFFERENT: ${replays}/$(basename "${committed}") is no longer written" >&2
                status=1
            else
                rm "${committed}"
                echo "removed: ${replays}/$(basename "${committed}")" >&2
            fi
        fi
    done
fi
exit "${status}"
