# The class path of the goldens' harness (GoldenDumper, PresetDumper, InteropCheck, CsvExportDumper), in one place for
# generate.sh and interop.sh, which source this file. It is not run by itself. See README.md, "Regenerating".
#
#   source harness_classpath.sh
#   set_harness_classpath <this directory> <the OpenRocket checkout>    # sets harness_classpath, or ends the script
#
# There are two ways, chosen by OPENROCKET_CLASSPATH:
#
#   unset   OpenRocket's Gradle wrapper builds everything: build.gradle compiles OpenRocket's core and the few Swing
#           sources the harness uses from the checkout, and the harness itself, into build/, and writes the class path
#           into build/goldens-classpath.txt. Gradle leaves a daemon running and looks after its cache.
#   set     The run-time class path of OpenRocket's swing module (its compiled classes and resources, core's, and the
#           jars of their dependencies), built from the checkout's HEAD: OpenRocket's test bootstrap class
#           ServicesForTesting and the harness are compiled against it with javac (JAVAC, default: javac on PATH) into
#           build/classpath-branch/, and nothing else is built. Gradle is never started and leaves no daemon;
#           build/goldens-classpath.txt is neither read nor written. Set but empty is an error, never a reason to
#           start Gradle.

set_harness_classpath() {
    local harness="$1" checkout="$2"
    if [[ -z "${OPENROCKET_CLASSPATH+set}" ]]; then
        # OpenRocket's own Gradle wrapper (no wrapper is vendored here). The project directory is this one, so nothing
        # is written into the checkout.
        # A failure ends the script here, whether it runs under "set -e" or not: the class path of an earlier build
        # must not be taken for this one's.
        "$checkout/gradlew" --quiet --console=plain -p "$harness" -PopenrocketDir="$checkout" goldensClasspath || {
            echo "error: Gradle did not build the harness" >&2
            exit 1
        }
        harness_classpath="$(cat "$harness/build/goldens-classpath.txt")" || exit 1
        return
    fi
    if [[ -z "$OPENROCKET_CLASSPATH" ]]; then
        echo "error: OPENROCKET_CLASSPATH is set but empty; name OpenRocket's class path, or unset it to build with" \
            "Gradle" >&2
        exit 1
    fi

    # Every entry must exist (java and javac pass over one that does not), and none may be empty, which would be the
    # current directory. The added ":" keeps a trailing empty entry, which read would drop.
    local entries entry
    IFS=: read -r -d '' -a entries < <(printf '%s:\0' "$OPENROCKET_CLASSPATH") || true
    for entry in "${entries[@]}"; do
        if [[ -z "$entry" ]]; then
            echo "error: OPENROCKET_CLASSPATH has an empty entry" >&2
            exit 1
        elif [[ ! -e "$entry" ]]; then
            echo "error: OPENROCKET_CLASSPATH names $entry, which does not exist" >&2
            exit 1
        fi
    done

    # The classes must be built from the checkout's HEAD. OpenRocket's build stamps the short commit hash into core's
    # build.properties, and OpenRocket writes that version into creator= of every file it saves: the goldens hold it
    # with a hash of 9 characters (build.gradle fixes the length for the same reason).
    if ! command -v python3 > /dev/null; then
        echo "error: python3 is not on PATH (it reads the build.version of OPENROCKET_CLASSPATH)" >&2
        exit 1
    fi
    local version hash
    version="$(python3 -I "$harness/../openrocket-gui-pins/shared/build_version.py" "$OPENROCKET_CLASSPATH")" || {
        echo "error: OPENROCKET_CLASSPATH holds no build.properties with a build.version" >&2
        exit 1
    }
    hash="$(git -C "$checkout" rev-parse --short=9 HEAD)"
    if [[ "$version" != *"-SNAPSHOT-$hash" ]]; then
        echo "error: the classes of OPENROCKET_CLASSPATH are OpenRocket $version, the checkout is at $hash:" \
            "the version must end in -SNAPSHOT-$hash" >&2
        exit 1
    fi

    # The options of build.gradle: no implicit source path, OpenRocket's own class without its warnings, the harness
    # without any warning.
    local javac="${JAVAC:-javac}" classes="$harness/build/classpath-branch"
    local options=(--release 17 -encoding UTF-8 -sourcepath "")
    rm -rf "$classes"
    mkdir -p "$classes/services" "$classes/harness"
    "$javac" "${options[@]}" -nowarn -cp "$OPENROCKET_CLASSPATH" -d "$classes/services" \
        "$checkout/core/src/test/java/info/openrocket/core/ServicesForTesting.java" || {
        echo "error: ServicesForTesting does not compile" >&2
        exit 1
    }
    "$javac" "${options[@]}" -Xlint:all -Werror -cp "$classes/services:$OPENROCKET_CLASSPATH" \
        -d "$classes/harness" "$harness"/src/main/java/info/qtrocket/goldens/*.java || {
        echo "error: the harness does not compile" >&2
        exit 1
    }
    # The harness's resources first: its logback.xml before OpenRocket's.
    harness_classpath="$harness/src/main/resources:$classes/harness:$classes/services:$OPENROCKET_CLASSPATH"
}
