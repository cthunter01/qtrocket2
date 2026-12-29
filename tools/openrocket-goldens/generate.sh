#!/usr/bin/env bash
# Regenerates tests/data/goldens from a local OpenRocket checkout. See README.md.
#
#   tools/openrocket-goldens/generate.sh [--only <input name>]...
#   tools/openrocket-goldens/generate.sh --presets
#
# "--presets" runs PresetDumper alone: it rewrites presets/presets.json, the preset golden, and its entry in
# manifest.json (which must have one), and nothing else; a full run writes the same bytes. The environment
# variables of the scratch dumps (STABLE_EXAMPLES, UUID_SALT, LAST_BIT) do not change it and are refused with it,
# and so are ALLOW_DIRTY's dirty checkout and a checkout at other commits than the manifest records (whose other
# entries stay).
#
# Environment:
#   OPENROCKET_DIR   the OpenRocket checkout (default: "openrocket" next to the QtRocket repository)
#   JAVA             the java executable (default: java on PATH); it must be Java 17
#   OPENROCKET_CLASSPATH  the run-time class path of OpenRocket's swing module, built from the checkout's HEAD: the
#                    harness is then compiled against it with javac, and Gradle is never started (no daemon is left).
#                    When it is not set, OpenRocket's Gradle wrapper builds the harness and OpenRocket's core; set but
#                    empty is an error (harness_classpath.sh)
#   JAVAC            the javac executable for OPENROCKET_CLASSPATH (default: javac on PATH), of Java 17
#   ALLOW_DIRTY=1    accept an OpenRocket checkout with modified, untracked or ignored source files, or a
#                    preset submodule that is not at its recorded commit (manifest.json records "dirty")
#   GOLDENS_OUT      write into this directory instead of tests/data/goldens (a scratch copy of the data)
#   STABLE_EXAMPLES  what is written of the stable-step set (<input>/stable/) of the example-* inputs:
#                    "documents" (the default, which is the committed data: the simulation documents without
#                    the time series of their branches), "full" (with the time series, as the set of the
#                    testrocket-* inputs is always written) or "none"
#   UUID_SALT        seed the component ids differently (any text), to measure how reproducible OpenRocket's
#                    results are for the test rockets
#   LAST_BIT         perturb every simulation run in the last bit (a pattern such as "both-away" or
#                    "all-random-a", see README.md), to measure the same for the designs loaded from files,
#                    whose component ids the salt cannot change
#
# STABLE_EXAMPLES other than "documents", UUID_SALT and LAST_BIT need GOLDENS_OUT naming another directory
# than tests/data/goldens, because such a dump is never the committed data.
#
# "--only <input name>" is the only argument: everything else GoldenDumper takes is set here, from the
# checkout and the environment.
#
# The checkout is only read: OpenRocket's core (and the shape providers of the Swing module's 2D rocket
# figure, swing/.../gui/rocketfigure, and the quality settings of its 3D view, swing/.../gui/figure3d/scene/
# properties/GraphicsQualitySettings.java, which InteropCheck reads) is compiled into
# tools/openrocket-goldens/build, or with OPENROCKET_CLASSPATH taken from there.
# motors.json (and tools/openrocket-goldens/motors/) are produced by motors/dump-motors.sh, not here.
set -euo pipefail

# GoldenDumper takes the last value of an option it is given twice, so an argument passed through could
# replace what this script checks (the output directory, the salt, the perturbation, the examples'
# stable-step set).
only=()
presets_only=false
usage() {
    echo "usage: $(basename "${BASH_SOURCE[0]}") [--only <input name>]..." >&2
    echo "       $(basename "${BASH_SOURCE[0]}") --presets" >&2
    echo "       (see the head of the script for the environment variables)" >&2
    exit 2
}
if [[ $# == 1 && "$1" == --presets ]]; then
    presets_only=true
    shift
fi
while (($# > 0)); do
    if [[ "$1" != --only || $# -lt 2 || -z "$2" || "$2" == --* ]]; then
        usage
    fi
    only+=(--only "$2")
    shift 2
done

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
# The main working tree of the QtRocket repository (a worktree's common git directory is the main one's .git).
main_tree="$(dirname "$(git -C "$repo" rev-parse --path-format=absolute --git-common-dir)")"
openrocket="${OPENROCKET_DIR:-$main_tree/../openrocket}"
openrocket="$(cd "$openrocket" && pwd)"
java="${JAVA:-java}"

if [[ ! -f "$openrocket/core/src/main/java/info/openrocket/core/startup/Application.java" ]]; then
    echo "error: $openrocket is not an OpenRocket checkout (set OPENROCKET_DIR)" >&2
    exit 1
fi

# The goldens are generated with Java 17: Double.toString, which writes every number, changed in JDK 19
# (shortest representation, JDK-4511638), so another JDK would rewrite committed values.
java_version="$("$java" -XshowSettings:properties -version 2>&1 |
    sed -n 's/^ *java\.specification\.version = //p')"
if [[ "$java_version" != 17 ]]; then
    echo "error: $java is Java ${java_version:-(unknown)}; the goldens are generated with Java 17 (set JAVA)" >&2
    exit 1
fi

# The checkout must be exactly the recorded commits: no modified tracked file; no untracked or ignored file
# among what the build compiles or packages (build.gradle keeps the two ignored copies that OpenRocket's own
# build leaves in core/src/main/resources off the class path); the preset submodule initialized, at the
# commit the superproject records, and unmodified.
submodule_path=core/resources-src/datafiles/openrocket-database
sources=(core/src/main/java core/src/main/resources core/build.gradle core/libs
    core/src/test/java/info/openrocket/core/ServicesForTesting.java
    swing/src/main/java/info/openrocket/swing/gui/rocketfigure
    swing/src/main/resources/META-INF/services/info.openrocket.swing.gui.rocketfigure.RocketComponentShapeService
    swing/src/main/java/info/openrocket/swing/gui/figure3d/scene/properties/GraphicsQualitySettings.java)
ignored_copies='^!! core/src/main/resources/(ReleaseNotes\.md|datafiles/components/database/)'
problems=()
if ! git -C "$openrocket" diff --quiet HEAD --; then
    problems+=("modified tracked files")
fi
unexpected="$(git -C "$openrocket" status --porcelain --ignored --untracked-files=all -- "${sources[@]}" |
    grep -Ev "$ignored_copies" || true)"
if [[ -n "$unexpected" ]]; then
    problems+=("untracked or ignored files among the sources:"$'\n'"$unexpected")
fi
submodule_state="$(git -C "$openrocket" submodule status -- "$submodule_path")"
if [[ "${submodule_state:0:1}" != " " ]]; then
    problems+=("the preset submodule is not initialized at its recorded commit (git submodule update --init)")
elif [[ -n "$(git -C "$openrocket/$submodule_path" status --porcelain --ignored --untracked-files=all)" ]]; then
    problems+=("the preset submodule has local changes")
fi
dirty=false
if ((${#problems[@]} > 0)); then
    for problem in "${problems[@]}"; do
        echo "OpenRocket checkout: $problem" >&2
    done
    if [[ "${ALLOW_DIRTY:-0}" != 1 ]]; then
        echo "error: the goldens would not match the recorded commits (ALLOW_DIRTY=1 overrides)" >&2
        exit 1
    fi
    dirty=true
fi
commit="$(git -C "$openrocket" rev-parse HEAD)"
# The commit the superproject records for the submodule (what a checkout of $commit gives).
preset_commit="$(git -C "$openrocket" rev-parse "HEAD:$submodule_path")"

echo "OpenRocket: $openrocket @ $commit (presets @ $preset_commit)" >&2

committed="$repo/tests/data/goldens"
out="${GOLDENS_OUT:-$committed}"
uuid_salt="${UUID_SALT:-}"
last_bit="${LAST_BIT:-}"
stable_examples="${STABLE_EXAMPLES:-documents}"
case "$stable_examples" in
documents | full | none) ;;
*)
    echo "error: STABLE_EXAMPLES is documents (the default), full or none, not $stable_examples" >&2
    exit 2
    ;;
esac
if [[ "$presets_only" == true && ( -n "$uuid_salt" || -n "$last_bit" || "$stable_examples" != documents ) ]]; then
    echo "error: --presets writes the preset golden alone; UUID_SALT, LAST_BIT and STABLE_EXAMPLES do not apply" >&2
    exit 2
fi
# What makes a dump that is never the committed data.
scratch_only=()
if [[ -n "$uuid_salt" ]]; then
    scratch_only+=("UUID_SALT (other component ids)")
fi
if [[ -n "$last_bit" ]]; then
    scratch_only+=("LAST_BIT (runs perturbed in the last bit)")
fi
if [[ "$stable_examples" != documents ]]; then
    scratch_only+=("STABLE_EXAMPLES=$stable_examples (another stable-step set of the examples)")
fi
# "-ef": the same directory under whatever name (a relative path, a symbolic link); false for a directory
# that does not exist yet, which cannot be the committed one.
if ((${#scratch_only[@]} > 0)) && [[ -z "${GOLDENS_OUT:-}" || "$out" -ef "$committed" ]]; then
    for setting in "${scratch_only[@]}"; do
        echo "error: $setting gives a dump that is never the committed data;" >&2
    done
    echo "       set GOLDENS_OUT to a scratch directory for it (not $committed)" >&2
    exit 1
fi
recorded="$(sed -n 's/^ *"openrocket": {"commit": "\([0-9a-f]*\)".*/\1/p' "$committed/manifest.json" 2>/dev/null || true)"
if [[ -n "$recorded" && "$recorded" != "$commit" ]]; then
    echo "warning: the committed goldens come from OpenRocket $recorded, the checkout is at $commit;" >&2
    echo "         check out $recorded (and run git submodule update --init) to reproduce them" >&2
fi
# "--presets" rewrites one entry of the manifest and keeps the others, which say where the whole data come
# from (the commits, "dirty"): the preset golden must come from that same clean checkout, into a directory
# whose manifest has the entry to replace. Checked before anything is built or written.
if [[ "$presets_only" == true ]]; then
    manifest="$out/manifest.json"
    if [[ ! -f "$manifest" ]] || ! grep -q '^ "presets": {' "$manifest"; then
        echo "error: --presets replaces the \"presets\" entry of $manifest, which has none;" >&2
        echo "       copy the committed manifest.json into GOLDENS_OUT or run the full generate.sh" >&2
        exit 1
    fi
    out_commit="$(sed -n 's/^ *"openrocket": {"commit": "\([0-9a-f]*\)".*/\1/p' "$manifest")"
    out_preset_commit="$(sed -n 's/^ *"openrocket": {.*"presetDatabaseCommit": "\([0-9a-f]*\)".*/\1/p' "$manifest")"
    out_dirty="$(sed -n 's/^ *"openrocket": {.*"dirty": \(true\|false\).*/\1/p' "$manifest")"
    if [[ "$dirty" == true || "$out_dirty" != false || "$out_commit" != "$commit" ||
        "$out_preset_commit" != "$preset_commit" ]]; then
        echo "error: --presets keeps the rest of $manifest, which records OpenRocket ${out_commit:-(none)}" >&2
        echo "       (presets ${out_preset_commit:-(none)}, dirty ${out_dirty:-(none)}); the checkout is at $commit" >&2
        echo "       (presets $preset_commit, dirty $dirty): regenerate the presets from that clean checkout, or run" >&2
        echo "       the full generate.sh" >&2
        exit 1
    fi
fi

# Build the harness: with javac over OPENROCKET_CLASSPATH, or with Gradle when it is not set.
source "$here/harness_classpath.sh"
set_harness_classpath "$here" "$openrocket"

work="$here/build/work"
mkdir -p "$out" "$work"
out="$(cd "$out" && pwd)"

# A fixed locale, time zone and encoding; headless AWT (OpenRocket's core touches java.awt.geom).
if [[ "$presets_only" == true ]]; then
    "$java" -Djava.awt.headless=true -Duser.language=en -Duser.country=US -Duser.timezone=UTC \
        -Dfile.encoding=UTF-8 \
        -cp "$harness_classpath" info.qtrocket.goldens.PresetDumper \
        --openrocket "$openrocket" --out "$out"
    exit 0
fi
"$java" -Djava.awt.headless=true -Duser.language=en -Duser.country=US -Duser.timezone=UTC \
    -Dfile.encoding=UTF-8 \
    -cp "$harness_classpath" info.qtrocket.goldens.GoldenDumper \
    --openrocket "$openrocket" --examples "$repo/data/examples" --legacy "$repo/tests/data/ork" \
    --rocksim "$repo/tests/data/rkt" \
    --out "$out" --work "$work" \
    --commit "$commit" --preset-commit "$preset_commit" --dirty "$dirty" \
    --stable-examples "$stable_examples" --uuid-salt "$uuid_salt" --last-bit "$last_bit" \
    ${only[@]+"${only[@]}"}

echo "Golden data size:" >&2
du -sh "$out" >&2
