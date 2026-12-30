#!/usr/bin/env bash
# Regenerates the pin tables of the GUI tests from OpenRocket's own Swing code (see README.md): runs each
# family's Java probe against OpenRocket's compiled classes and turns its transcript into the table.
#
# Usage:
#   tools/openrocket-gui-pins/generate.sh [--check] [<family>...]
#
# The families (all of them when none is named):
#   figure-paint       tests/gui/figure/RocketFigurePaintPins.h
#   rocket-info        tests/gui/figure/RocketInfoPins.h and tests/data/goldens/gui/rocket-info/flight-blocks.json
#                      (the overlay's flight block for each design of OpenDesignsExitGolden, and the estimate's run of
#                      the four that run it)
#   ribbon             tests/gui/widgets/RibbonPins.h
#   rocket-panel       tests/gui/figure/RocketPanelPins.h (the probe runs under xvfb-run)
#   preferences        tests/gui/dialogs/PreferencesPagePins.h (with the steps of the Graphics page's 3D group)
#   scale-figure       the table kFigureRows of tests/gui/figure/ScaleFigureTests.cpp
#   material-binding   the six row and group tables of tests/gui/binding/MaterialBindingTests.cpp
#   material-combo     the groups and searches of tests/gui/widgets/MaterialComboBoxTests.cpp (checked only:
#                      the test assembles its tables by hand, see README.md)
#   component-editing  the ActionsProbe and ClipboardProbe tables of tests/gui/main/ComponentEditingTests.cpp
#   component-drop     the DndProbe table of tests/gui/tree/ComponentDropTests.cpp
#   actions-rules      the table kTranscripts of tests/gui/main/RocketActionsTests.cpp
#   thrust-curves      tests/gui/plot/ThrustCurvePins.h (the probe runs under xvfb-run)
#   flight-config      tests/gui/flightconfig/FlightConfigurationTablePins.h (the tables of the Motors &
#                      Configuration tab) and FlightConfigurationOperationPins.h (its operations; the probe
#                      runs under xvfb-run)
#   motor-chooser      tests/gui/dialogs/motor/MotorChooserPins.h
#   preset-chooser     tests/gui/dialogs/preset/PresetChooserPins.h (its probe runs under xvfb-run), and the
#                      values tests/gui/settings/TableUiPreferencesTests.cpp,
#                      tests/gui/binding/PresetBindingTests.cpp, tests/gui/widgets/PresetComboBoxTests.cpp,
#                      tests/gui/widgets/TableRowTraversalTests.cpp, the ComponentPreset*Tests.cpp of
#                      tests/gui/dialogs/preset/, tests/gui/configdialog/ComponentConfigDialogTests.cpp and
#                      RocketComponentConfigTests.cpp pin by hand (checked only, see README.md; two of their
#                      probes run under xvfb-run, one of them shows the parts library and presses its keys)
#   open-designs       tests/gui/exit/OpenDesignsTabPins.h (the Motors & Configuration tab of each design of
#                      OpenDesignsExitGolden) and OpenDesignsPartsLibraryPins.h (the parts library of each
#                      component of its examples that takes presets; both probes run under xvfb-run)
#   plot-widgets       the values tests/gui/widgets/DataTypeComboBoxTests.cpp, UnitSelectorTests.cpp,
#                      LineStyleComboBoxTests.cpp and ColorChooserButtonTests.cpp pin by hand (checked only,
#                      see README.md)
#   simulation-table   tests/data/goldens/gui/simulation-table/simulation-table.json (the simulations table of
#                      each design of OpenDesignsExitGolden and a new design, two status scenarios and a Copy),
#                      and the values tests/gui/simulation/SimulationColumnVisibilityTests.cpp and
#                      SimulationTableViewTests.cpp pin by hand (checked only, see README.md; both probes run
#                      under xvfb-run)
#   simulation-dialog  tests/data/goldens/gui/simulation-dialog/simulation-dialog.json (the simulation settings dialog
#                      of every simulation of each design of OpenDesignsExitGolden, as the tab's Edit opens it, and
#                      its Cancel; the probe runs under xvfb-run)
#   plot-dialog        the values tests/gui/dialogs/plot/PlotDialogTests.cpp, SimulationPlotDialogTests.cpp,
#                      tests/gui/plot/DataPlotTests.cpp and the plot tab's tests (PlotTypeSelectorTests.cpp,
#                      SimulationPlotTypeSelectorTests.cpp, SimulationPlotPanelTests.cpp of tests/gui/dialogs/plot/)
#                      pin by hand (checked only, see README.md; the probes run under xvfb-run)
#   scale-dialog       tests/data/goldens/gui/scale-dialog/scale-dialog.json (OpenRocket's scale dialog on the
#                      cases of scale-dialog/cases.txt: its states, the steps taken in it, and what its Scale did to
#                      the design's save; the probe runs under xvfb-run)
#   calipers           tests/data/goldens/gui/calipers/snap-targets.json (the snap targets of the design view's
#                      calipers for the examples and two test rockets in the three views, both modes and two
#                      rotations, with QtRocket's fixes of OpenRocket's bugs 86 and 87, and what the calipers'
#                      searches find at each target)
#   design-tab         tests/data/goldens/gui/design-tab/inventory.json (the inventory of OpenRocket's Design tab: the
#                      window's menus, popup and panels, every component kind's configuration dialog, the preferences'
#                      tabs and the dialogs the tab reaches, each entry with its id, kind, keys, text and state, and
#                      the surfaces OpenRocket's 3D views change; the probe runs under xvfb-run, whose GLX must give
#                      OpenGL 3.3 to OpenRocket's 3D view: Mesa's llvmpipe)
#   appearance-panel   tests/data/goldens/gui/appearance-panel/appearance-panel.json (the Appearance tab of every
#                      massive component of each design of OpenDesignsExitGolden, with the dialog's tabs; the probe
#                      runs under xvfb-run)
#   materials          tests/data/goldens/gui/materials/materials.json (OpenRocket's Materials preference page: its
#                      table, its buttons per selection and its sort keys over two designs, the custom material dialog
#                      of each entry point, and the page's, a material combo box's and the preferences dialog's
#                      actions with QtRocket's results where its fixes of OpenRocket's bugs 73-85 change them; the
#                      probe runs under xvfb-run)
#   figure3d-meshes    tests/data/goldens/gui/figure3d-meshes/ (OpenRocket's 3D meshes of each design of
#                      OpenDesignsExitGolden, digested, and of the small cases of figure3d-meshes/cases.txt, dumped, with
#                      QtRocket's fixes of OpenRocket's bugs 104-114 made by copies of OpenRocket's geometry sources that
#                      figure3d-meshes/fixes.py edits; a directory of JSON documents; the probe runs headless)
#   figure3d-materials tests/data/goldens/gui/figure3d-materials/ (the values OpenRocket's material binder binds for
#                      each object of the 3D view of each design of OpenDesignsExitGolden in each of the three modes,
#                      and of the cases of figure3d-materials/cases.txt, with QtRocket's fixes of OpenRocket's bugs
#                      115-117 made by copies of OpenRocket's binder sources that figure3d-materials/fixes.py edits;
#                      the class defaults; a directory of JSON documents; the probe runs headless)
#   figure3d-scene     tests/data/goldens/gui/figure3d-scene/ (OpenRocket's 3D camera after each step of a scripted
#                      sequence and the components its raycaster picks on a grid, for each design of
#                      OpenDesignsExitGolden and the cases of figure3d-scene/cases.txt, the picks on the meshes of
#                      figure3d-meshes' copies with QtRocket's fixes; a directory of JSON documents; the probe runs
#                      headless)
#   optimizer          tests/data/goldens/gui/optimizer/optimizer.json (the simulation modifiers OpenRocket's optimization
#                      services give each example design, with QtRocket's fix of OpenRocket's bug 167 applied by the
#                      generator, the optimizable parameters, and the Rocket optimization dialog over three examples: its
#                      walk and modifier tree before and after three modifiers are added; the dialog's probe runs under
#                      xvfb-run)
#   landing-dispersion tests/data/goldens/gui/landing-dispersion/landing-dispersion.json (OpenRocket's Monte Carlo setup
#                      dialog over the first simulation of each example design, and its results dialog with the metrics
#                      panel over OpenRocket's own result of each case of tools/openrocket-analysis' family monte-carlo,
#                      run again as its MonteCarloGoldens runs it; both probes run under xvfb-run)
#   component-analysis tests/data/goldens/gui/component-analysis/component-analysis.json (OpenRocket's component analysis
#                      dialog over each example design at the three sets of conditions of the core's component analysis
#                      goldens, whose numbers the generator checks the dialog's against; the probe runs under xvfb-run)
#   custom-expressions tests/data/goldens/gui/custom-expressions/ (OpenRocket's Custom Expressions dialog and the
#                      Expression Builder of each row over three designs with custom expressions that OpenRocket made and
#                      saved itself, the plain .ork files beside the table, and the types of a run of one as the
#                      simulation dialog's plot and export tabs list them; a directory; the probe runs under xvfb-run)
#   simulation-extensions tests/data/goldens/gui/simulation-extensions/simulation-extensions.json (OpenRocket's simulation
#                      options tab over the simulations of the example designs that hold extensions: each simulation's
#                      extensions, list rows and "Copy extension" submenu, the dialog of each row's Configure, and the
#                      edits of SimulationExtensionsExitGolden, with QtRocket's fixes of OpenRocket's bugs 136, 139 and
#                      140 applied by the generator; the probe runs under xvfb-run)
#   svg-options-dialog tests/data/goldens/gui/svg-options-dialog/svg-options-dialog.json (OpenRocket's SVG Export Options
#                      dialog over the example "A simple model rocket", made with the first stage and with nothing
#                      selected, with the SVG preferences at their defaults and with the option set "crosshair" of the SVG
#                      export goldens stored, and with numbers stored outside their fields' bounds: its options' rows, tab,
#                      tree and buttons, the options it answers, and the rows selected after Select All and Select None;
#                      the probe runs under xvfb-run)
#   print-dialog       tests/data/goldens/gui/print-dialog/print-dialog.json (OpenRocket's Print or export dialog and its
#                      Print settings dialog: the tree of what can be printed, unstaged and staged, for each example
#                      design, the ticks after some clicks, the two dialogs' walks and states, as OpenRocket has them and
#                      with QtRocket's fixes of OpenRocket's bugs 246 to 249 and 251; the probe runs under xvfb-run)
#   monte-carlo-report-options
#                      tests/data/goldens/gui/monte-carlo-report-options/monte-carlo-report-options.json (OpenRocket's
#                      choice of the Monte Carlo report's simulations over the example "A simple model rocket", its
#                      simulations configured in every way it tells apart: its table as it opens and after ticks and
#                      setup dialogs, and which simulations it then answers; the probe runs under xvfb-run)
#
# Every table is written into the work directory first (a spliced test file into a copy of the committed
# one) and compared with the committed file byte for byte: an equal table leaves the committed file as it
# is, another one replaces it. Every family is reproducible (the figure-paint and rocket-info probes seed
# OpenRocket's UUIDs with shared/probe/DeterministicUuids.java, and every probe runs in the desktop session its
# tables were made in, kde_families below: README.md, "Reproducibility").
# --check compares only: the exit status is 1 when a table differs. scale-figure, material-binding and
# material-combo also compare the values tests pin by hand with their hand-pinned.txt, in either mode, and
# never rewrite it (README.md, "Values pinned by hand"); so do preset-chooser, plot-widgets and plot-dialog.
#
# Environment:
#   OPENROCKET_DIR        the OpenRocket checkout (default: "openrocket" next to the main working tree of the
#                         QtRocket repository), at the commit of tests/data/goldens/manifest.json, which the
#                         headers record, with its preset submodule initialized at the recorded commit
#   JAVA, JAVAC           the java and javac executables (default: on PATH); they must be Java 17
#   OPENROCKET_CLASSPATH  the runtime class path of OpenRocket's swing module (the compiled classes and
#                         resources of core and swing and the jars of their dependencies), built from the
#                         checkout's HEAD (its build.properties says which commit). When it is not set, the
#                         script runs, as tools/openrocket-panel-pins/generate.sh does:
#                           1. ./gradlew :swing:classes in the checkout (incremental: the classes match the
#                              checked-out sources)
#                           2. ./gradlew --init-script <tmp> :swing:qtrocketPrintRuntimeClasspath (a task defined
#                              only in a temporary init script; OpenRocket's build files are not changed)
#   CLANG_FORMAT          the clang-format executable (default: clang-format on PATH)
#   ALLOW_DIRTY=1         accept an OpenRocket checkout with modified tracked files
#   ALLOW_OTHER_COMMIT=1  accept a checkout at another commit than the manifest's, or classes built from
#                         another commit than the checkout's HEAD (the headers record what was used)
#   GUI_PINS_WORK         keep the work files (the probes' transcripts and logs, the classes) in this directory
#                         instead of a temporary one (a temporary one is also kept when the script fails)
#
# Requires Linux (the probes' preferences store is isolated through java.util.prefs.userRoot, which only
# Linux's preferences implementation reads: elsewhere the probes would clear the user's own OpenRocket
# preferences), python3, clang-format (the generators format what they write with the repository's
# .clang-format) and, for rocket-panel, thrust-curves, flight-config, preset-chooser, open-designs,
# simulation-table, simulation-dialog, plot-dialog, scale-dialog, design-tab, appearance-panel, materials,
# optimizer, landing-dispersion, component-analysis, custom-expressions, simulation-extensions,
# svg-options-dialog, print-dialog and monte-carlo-report-options, xvfb-run.
set -euo pipefail

all_families=(figure-paint rocket-info ribbon rocket-panel preferences scale-figure material-binding
    material-combo component-editing component-drop actions-rules thrust-curves flight-config motor-chooser
    preset-chooser open-designs plot-widgets simulation-table simulation-dialog plot-dialog scale-dialog calipers
    design-tab appearance-panel materials figure3d-meshes figure3d-materials figure3d-scene optimizer
    landing-dispersion
    component-analysis
    custom-expressions
    simulation-extensions
    svg-options-dialog
    print-dialog
    monte-carlo-report-options)

check=false
families=()
for argument in "$@"; do
    if [[ "${argument}" == --check ]]; then
        check=true
    elif [[ " ${all_families[*]} " == *" ${argument} "* ]]; then
        families+=("${argument}")
    else
        echo "usage: $(basename "${BASH_SOURCE[0]}") [--check] [<family>...]   (families: ${all_families[*]})" >&2
        exit 2
    fi
done
if ((${#families[@]} == 0)); then
    families=("${all_families[@]}")
fi

# java.util.prefs.userRoot and systemRoot, which give every probe a fresh preferences store, are read by
# Linux's FileSystemPreferences only; macOS keeps the store in a plist and Windows in the registry, where
# the probes' clearPreferences() and storeAndApplyPreferences() would act on the user's own OpenRocket
# preferences. OpenRocket's own debug node (-Dopenrocket.debug.prefs) is no way out: every SwingPreferences
# made under it removes the node the earlier ones hold, and three probes fail.
if [[ "$(uname -s)" != Linux ]]; then
    echo "error: the probes run on Linux only: $(uname -s) ignores java.util.prefs.userRoot, and they would" \
        "clear your own OpenRocket preferences" >&2
    exit 1
fi
if [[ "$(uname -m)" != x86_64 ]]; then
    echo "warning: the committed tables were made on x86_64; HotSpot's Math.sin and cos may differ in the" \
        "last bit on $(uname -m)" >&2
fi

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "${here}/../.." && pwd)"
# The main working tree of the QtRocket repository (a worktree's common git directory is the main one's .git).
main_tree="$(dirname "$(git -C "${repo}" rev-parse --path-format=absolute --git-common-dir)")"
openrocket="${OPENROCKET_DIR:-${main_tree}/../openrocket}"
openrocket="$(cd "${openrocket}" && pwd)"
java="${JAVA:-java}"
javac="${JAVAC:-javac}"
clang_format="${CLANG_FORMAT:-clang-format}"
export CLANG_FORMAT="${clang_format}"
examples="${repo}/data/examples"

services="${openrocket}/core/src/test/java/info/openrocket/core/ServicesForTesting.java"
swing_services="${openrocket}/swing/src/test/java/info/openrocket/swing/ServicesForTesting.java"
motors="${openrocket}/core/src/main/resources/datafiles/thrustcurves/initial_motors.db"
if [[ ! -f "${services}" || ! -f "${swing_services}" || ! -f "${motors}" ]]; then
    echo "error: ${openrocket} is not an OpenRocket checkout (set OPENROCKET_DIR)" >&2
    exit 1
fi
for tool in python3 "${clang_format}"; do
    if ! command -v "${tool}" > /dev/null; then
        echo "error: ${tool} is not on PATH" >&2
        exit 1
    fi
done
for family in rocket-panel thrust-curves flight-config preset-chooser open-designs simulation-table \
    simulation-dialog plot-dialog scale-dialog; do
    if [[ " ${families[*]} " == *" ${family} "* ]] && ! command -v xvfb-run > /dev/null; then
        echo "error: xvfb-run is not on PATH (${family}'s probe needs a display)" >&2
        exit 1
    fi
done
# The families of Milestone 5, run 1, group N, of Milestone 7 and of Milestone 8 that need a display.
for family in design-tab appearance-panel materials optimizer landing-dispersion component-analysis \
    custom-expressions simulation-extensions svg-options-dialog print-dialog monte-carlo-report-options; do
    if [[ " ${families[*]} " == *" ${family} "* ]] && ! command -v xvfb-run > /dev/null; then
        echo "error: xvfb-run is not on PATH (${family}'s probe needs a display)" >&2
        exit 1
    fi
done

# Double.toString, which writes many numbers of the transcripts, changed in JDK 19 (JDK-4511638).
java_version="$("${java}" -XshowSettings:properties -version 2>&1 |
    sed -n 's/^ *java\.specification\.version = //p')"
if [[ "${java_version}" != 17 ]]; then
    echo "error: ${java} is Java ${java_version:-(unknown)}; the pins are made with Java 17 (set JAVA)" >&2
    exit 1
fi

# The checkout: no modified tracked file, and the preset submodule initialized at the commit the
# superproject records (a clone without it makes Gradle run "git submodule update --remote", which moves it).
commit="$(git -C "${openrocket}" rev-parse HEAD)"
problems=()
if ! git -C "${openrocket}" diff --quiet HEAD --; then
    problems+=("modified tracked files")
fi
while IFS= read -r submodule; do
    if [[ -n "${submodule}" && "${submodule:0:1}" != " " ]]; then
        problems+=("a submodule is not initialized at its recorded commit (git submodule update --init):"$'\n'"${submodule}")
    fi
done < <(git -C "${openrocket}" submodule status)
if ((${#problems[@]} > 0)); then
    for problem in "${problems[@]}"; do
        echo "OpenRocket checkout: ${problem}" >&2
    done
    if [[ "${ALLOW_DIRTY:-0}" != 1 ]]; then
        echo "error: the pins would not match the checkout's commit (ALLOW_DIRTY=1 overrides)" >&2
        exit 1
    fi
    commit="${commit}-dirty"
fi
# The headers record the commit, and their tests expect the manifest's: another commit needs a decision.
recorded="$(sed -n 's/^ *"openrocket": {"commit": "\([0-9a-f]*\)".*/\1/p' \
    "${repo}/tests/data/goldens/manifest.json" 2>/dev/null || true)"
if [[ -n "${recorded}" && "${recorded}" != "${commit%-dirty}" ]]; then
    echo "OpenRocket checkout: at ${commit}; the goldens and pins come from ${recorded}" >&2
    if [[ "${ALLOW_OTHER_COMMIT:-0}" != 1 ]]; then
        echo "error: check out ${recorded} (ALLOW_OTHER_COMMIT=1 overrides)" >&2
        exit 1
    fi
fi
echo "OpenRocket: ${openrocket} @ ${commit}" >&2

if [[ -n "${GUI_PINS_WORK:-}" ]]; then
    mkdir -p "${GUI_PINS_WORK}"
    work="$(cd "${GUI_PINS_WORK}" && pwd)"
else
    work="$(mktemp -d)"
    # Kept when the script fails, so that the messages' paths (a probe's log, a differing table) exist.
    trap 'rc=$?; if ((rc == 0)); then rm -rf "${work}"; else echo "the work files: ${work}" >&2; fi' EXIT
fi
out="${work}/out"
rm -rf "${out}"
mkdir -p "${out}"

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

# The classes must be built from the checkout's HEAD: OpenRocket's build stamps the short commit hash into
# core's build.properties (build.version=<version>-SNAPSHOT-<hash>).
build_version="$(python3 -I "${here}/shared/build_version.py" "${classpath}")" || {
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

# The families whose probes run as in a KDE session; the others run outside any desktop session. FlatLaf
# (SystemInfo.isKDE: XDG_CURRENT_DESKTOP holds "KDE", or KDE_FULL_SESSION is set) sizes OpenRocket's UI font by
# the session: its UI scale divides the system font's size (13 for the probes, with their fresh home) by 13 in
# KDE and by 15 elsewhere, so the 14 of OpenRocket's themes/FlatLaf.properties stays 14 in KDE and becomes 12
# elsewhere, at 96 dpi (run_probe's virtual display). A few tables depend on it: rocket-info's RocketInfoPins.h
# was made outside KDE (Milestone 2: the overlay's line 14.5 px, from the font of 10 the UI font of 12 gives; 17.4 px
# in KDE), simulation-table's widths and plot-dialog's hand pins in KDE (Milestone 4). Every other family gives the
# same tables in both (2026-11-25); they run outside KDE. README.md, "Reproducibility".
kde_families=(simulation-table plot-dialog)

# Java sources a family compiles with its probe besides shared/ and its own probe/ (figure3d-meshes and
# figure3d-materials: the copies of OpenRocket's sources that their fixes.py edit; figure3d-scene: figure3d-meshes'
# copies and probe classes); empty but while that family runs.
probe_sources=()

# Runs a probe of a family, its transcript (standard output) into ${work}/<class>.txt, its log into
# ${work}/<class>.log.
#   run_probe <family> <class> headless|xvfb [<argument>...]
run_probe() {
    local family="$1" class="$2" display="$3"
    shift 3
    echo "running ${class} (${family})" >&2
    # The test bootstrap classes of core and swing are compiled from OpenRocket's test sources, not copied.
    rm -rf "${work}/classes/${family}"
    mkdir -p "${work}/classes/${family}"
    "${javac}" --release 17 -encoding UTF-8 -nowarn -proc:none -cp "${classpath}" \
        -d "${work}/classes/${family}" "${services}" "${swing_services}" "${here}"/shared/probe/*.java \
        "${here}/${family}"/probe/*.java ${probe_sources[@]+"${probe_sources[@]}"} \
        2> "${work}/${class}.javac.log" || {
        cat "${work}/${class}.javac.log" >&2
        exit 1
    }
    # A fresh java.util.prefs store and home directory for every probe (OpenRocket's preferences at their
    # defaults, nothing written to the user's home); a fixed locale, time zone and encoding; OpenRocket's
    # motor database; no display but a virtual one of its own; and the desktop session the family's tables
    # were made in, whatever the user's is (kde_families, above).
    rm -rf "${work}/prefs" "${work}/tmp" "${work}/home"
    mkdir -p "${work}/prefs" "${work}/tmp" "${work}/home"
    local -a launcher=() awt=(-Djava.awt.headless=true)
    if [[ "${display}" == xvfb ]]; then
        # xvfb-run sends the command's standard error to its standard output: the probe's goes to its log. The
        # display has 96 dpi on every machine: Xvfb's own default differs (Fedora's has 100), and outside KDE
        # FlatLaf sizes OpenRocket's UI font by it (12 at 96 dpi, 13 at 100).
        launcher=(xvfb-run -a -s "-screen 0 1280x1024x24 -dpi 96" bash -c 'exec "$@" 2>> "$0"' "${work}/${class}.log")
        awt=(-Djava.awt.headless=false)
    fi
    local -a desktop=(-u XDG_CURRENT_DESKTOP -u KDE_FULL_SESSION -u GNOME_DESKTOP_SESSION_ID)
    if [[ " ${kde_families[*]} " == *" ${family} "* ]]; then
        desktop+=(XDG_CURRENT_DESKTOP=KDE)
    fi
    env -u DISPLAY -u WAYLAND_DISPLAY "${desktop[@]}" ${launcher[@]+"${launcher[@]}"} \
        "${java}" -Xmx2g "${awt[@]}" \
        -Duser.language=en -Duser.country=US -Duser.timezone=UTC -Dfile.encoding=UTF-8 \
        -Duser.home="${work}/home" \
        -Djava.util.prefs.userRoot="${work}/prefs" -Djava.util.prefs.systemRoot="${work}/prefs" \
        -Djava.io.tmpdir="${work}/tmp" -Dorg.sqlite.tmpdir="${work}/tmp" \
        -Dlogback.configurationFile="${here}/logback.xml" -Dprobe.motors="${motors}" \
        -cp "${work}/classes/${family}:${classpath}" "probe.${class}" "$@" \
        > "${work}/${class}.txt" 2> "${work}/${class}.log" || {
        echo "error: ${class} failed (its log: ${work}/${class}.log)" >&2
        tail -n 20 "${work}/${class}.log" >&2
        exit 1
    }
}

# Prints the path a family's table is generated into, ${out}/<file name>, after copying the committed file
# there (a generator overwrites a header; a table in test code is spliced into the copy).
#   generated <repository path>
generated() {
    local path="${out}/$(basename "$1")"
    cp "${repo}/$1" "${path}"
    echo "${path}"
}

# Formats a spliced test file as the committed ones are formatted.
#   format <path>
format() {
    "${clang_format}" -i --style="file:${repo}/.clang-format" "$1"
}

# Compares a generated table with the committed one, byte for byte; installs it (unless --check) when they
# differ.
#   finish <repository path>
finish() {
    local file="$1"
    local path="${out}/$(basename "${file}")"
    if cmp -s "${repo}/${file}" "${path}"; then
        echo "same: ${file}" >&2
    elif [[ "${check}" == true ]]; then
        echo "DIFFERENT: ${file} (the generated one: ${path})" >&2
        diff -u "${repo}/${file}" "${path}" | head -n 40 >&2 || true
        status=1
    else
        mkdir -p "$(dirname "${repo}/${file}")"
        cp "${path}" "${repo}/${file}"
        echo "wrote: ${file}" >&2
    fi
}

# Compares a generated directory of tables with the committed one, file by file (also the files only one of them has);
# installs it (unless --check) when they differ, the committed files the generator no longer writes removed.
#   finish_directory <repository path> <generated directory>
finish_directory() {
    local directory="$1" generated="$2"
    local committed="${repo}/${directory}"
    if [[ -d "${committed}" ]] && diff -rq "${committed}" "${generated}" > /dev/null; then
        echo "same: ${directory}" >&2
    elif [[ "${check}" == true ]]; then
        echo "DIFFERENT: ${directory} (the generated one: ${generated})" >&2
        diff -rq "${committed}" "${generated}" 2>&1 | head -n 40 >&2 || true
        status=1
    else
        rm -rf "${committed:?}"
        mkdir -p "$(dirname "${committed}")"
        cp -r "${generated}" "${committed}"
        echo "wrote: ${directory}" >&2
    fi
}

# Checks the lines of a probe's transcript that tests pin by hand (those no table holds) against the
# family's snapshot hand-pinned.txt; never rewrites it (README.md, "Values pinned by hand").
#   check_hand_pins <family> <class> <tests> [--exclude <regex> | --exclude-in <section> <regex>]...
check_hand_pins() {
    local family="$1" class="$2" tests="$3"
    shift 3
    if python3 -I "${here}/shared/check_hand_pins.py" "${work}/${class}.txt" "${here}/${family}/hand-pinned.txt" \
        "${work}/${class}.hand-pinned.txt" "$@"; then
        echo "same: the values ${tests} pin by hand" >&2
    else
        echo "DIFFERENT: the values ${tests} pin by hand: review them, then copy" \
            "${work}/${class}.hand-pinned.txt to ${family}/hand-pinned.txt" >&2
        status=1
    fi
}

status=0
for family in "${families[@]}"; do
    case "${family}" in
    figure-paint)
        run_probe "${family}" FigurePaintProbe headless "${examples}"
        file=tests/gui/figure/RocketFigurePaintPins.h
        python3 -I "${here}/${family}/gen_rocket_figure_paint_pins.py" "${work}/FigurePaintProbe.txt" \
            "$(generated "${file}")" "${commit}"
        ;;
    rocket-info)
        run_probe "${family}" RocketInfoProbe headless "${examples}"
        info=tests/gui/figure/RocketInfoPins.h
        python3 -I "${here}/${family}/gen_rocket_info_pins.py" "${work}/RocketInfoProbe.txt" \
            "$(generated "${info}")" "${commit}"
        finish "${info}"
        # The flight block of the overlay for each design of OpenDesignsExitGolden (the open-designs family's list),
        # with the six presets of the example designs from the bundled presets' directory, the estimate's run of the
        # designs whose estimate runs (their fresh flights' values left out), and the probe's own states. A JSON
        # document, written whole (nothing to copy first).
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/rocket-info-designs.txt"
        run_probe "${family}" RocketInfoFlightProbe headless "${work}/rocket-info-designs.txt" \
            "${repo}/data/components"
        file=tests/data/goldens/gui/rocket-info/flight-blocks.json
        python3 -I "${here}/${family}/gen_rocket_info_flight_pins.py" "${work}/RocketInfoFlightProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    ribbon)
        run_probe "${family}" RibbonProbe headless "${examples}"
        file=tests/gui/widgets/RibbonPins.h
        python3 -I "${here}/${family}/gen_ribbon_pins.py" "${work}/RibbonProbe.txt" "$(generated "${file}")" \
            "${commit}"
        ;;
    rocket-panel)
        # RocketPanel's clicks ask the toolkit for the menu shortcut key, which a headless AWT refuses.
        run_probe "${family}" RocketPanelProbe xvfb "${examples}"
        file=tests/gui/figure/RocketPanelPins.h
        python3 -I "${here}/${family}/gen_rocket_panel_pins.py" "${work}/RocketPanelProbe.txt" \
            "$(generated "${file}")" "${commit}"
        ;;
    preferences)
        run_probe "${family}" PreferencesProbe headless
        file=tests/gui/dialogs/PreferencesPagePins.h
        python3 -I "${here}/${family}/gen_preferences_pins.py" "${work}/PreferencesProbe.txt" \
            "$(generated "${file}")" "${commit}" "${work}/home"
        ;;
    scale-figure)
        run_probe "${family}" ScaleProbe headless "${examples}/A simple model rocket.ork" \
            "${examples}/Two stage high power rocket.ork"
        check_hand_pins "${family}" ScaleProbe "ScaleSelectorTests.cpp and RulerTests.cpp" --exclude '^== figure '
        file=tests/gui/figure/ScaleFigureTests.cpp
        python3 -I "${here}/${family}/figure_rows.py" "${work}/ScaleProbe.txt" > "${work}/ScaleProbe.rows"
        python3 -I "${here}/${family}/splice_figure_rows.py" "${work}/ScaleProbe.rows" "$(generated "${file}")"
        ;;
    material-binding)
        run_probe "${family}" B2Probe headless
        check_hand_pins "${family}" B2Probe "the binding tests (tests/gui/binding)" \
            --exclude-in '^(BULK \(with user and document materials\)|LINE|SURFACE): size=' '^  [0-9]+ ' \
            --exclude-in '^(BULK|LINE|SURFACE) groups:$' '^  [^ ]+: '
        file=tests/gui/binding/MaterialBindingTests.cpp
        python3 -I "${here}/${family}/rows.py" "${work}/B2Probe.txt" > "${work}/B2Probe.rows"
        spliced="$(generated "${file}")"
        python3 -I "${here}/${family}/splice_material_rows.py" "${work}/B2Probe.rows" "${spliced}"
        format "${spliced}"
        ;;
    material-combo)
        run_probe "${family}" B4Probe headless
        python3 -I "${here}/${family}/rows.py" "${work}/B4Probe.txt" > "${work}/B4Probe.rows"
        if python3 -I "${here}/${family}/check_combo_rows.py" "${work}/B4Probe.rows" \
            "${repo}/tests/gui/widgets/MaterialComboBoxTests.cpp"; then
            echo "same: tests/gui/widgets/MaterialComboBoxTests.cpp (its groups and searches)" >&2
        else
            echo "DIFFERENT: tests/gui/widgets/MaterialComboBoxTests.cpp (its groups and searches, from" \
                "${work}/B4Probe.rows: edit the test by hand)" >&2
            status=1
        fi
        check_hand_pins "${family}" B4Probe "MaterialComboBoxTests.cpp and EnumComboBoxTests.cpp" \
            --exclude '^  menu ' --exclude "^search '"
        continue
        ;;
    component-editing)
        run_probe "${family}" ActionsProbe headless
        run_probe "${family}" ClipboardProbe headless
        file=tests/gui/main/ComponentEditingTests.cpp
        spliced="$(generated "${file}")"
        python3 -I "${here}/${family}/gen_component_editing.py" "${here}/${family}/probe/ActionsProbe.java" \
            "${work}/ActionsProbe.txt" "${here}/${family}/probe/ClipboardProbe.java" "${work}/ClipboardProbe.txt" \
            "${spliced}"
        format "${spliced}"
        ;;
    component-drop)
        run_probe "${family}" DndProbe headless
        file=tests/gui/tree/ComponentDropTests.cpp
        spliced="$(generated "${file}")"
        python3 -I "${here}/${family}/gen_component_drop.py" "${here}/${family}/probe/DndProbe.java" \
            "${work}/DndProbe.txt" "${spliced}"
        format "${spliced}"
        ;;
    actions-rules)
        run_probe "${family}" ActionsRulesProbe headless
        file=tests/gui/main/RocketActionsTests.cpp
        spliced="$(generated "${file}")"
        python3 -I "${here}/${family}/gen_actions_rules.py" "${work}/ActionsRulesProbe.txt" "${spliced}"
        format "${spliced}"
        ;;
    thrust-curves)
        # ThrustCurveMotorPlotDialog is a JDialog, which a headless AWT refuses to make (it is never shown).
        run_probe "${family}" ThrustCurvesProbe xvfb
        file=tests/gui/plot/ThrustCurvePins.h
        python3 -I "${here}/${family}/gen_thrust_curve_pins.py" "${work}/ThrustCurvesProbe.txt" \
            "$(generated "${file}")" "${commit}"
        ;;
    flight-config)
        run_probe "${family}" FlightConfigurationTablesProbe headless "${examples}"
        file=tests/gui/flightconfig/FlightConfigurationTablePins.h
        python3 -I "${here}/${family}/gen_flight_configuration_table_pins.py" \
            "${work}/FlightConfigurationTablesProbe.txt" "$(generated "${file}")" "${commit}"
        # Part 2, the operations: OpenRocket's real panels and their modal dialogs, which need a display.
        run_probe "${family}" FlightConfigurationOperationsProbe xvfb "${examples}"
        operations=tests/gui/flightconfig/FlightConfigurationOperationPins.h
        python3 -I "${here}/${family}/gen_flight_configuration_operation_pins.py" \
            "${work}/FlightConfigurationOperationsProbe.txt" "$(generated "${operations}")" "${commit}"
        finish "${operations}"
        ;;
    motor-chooser)
        # OpenRocket's ThrustCurveMotorSelectionPanel is a JPanel: it runs headless (the probe does what
        # MotorChooserDialog, a JDialog, adds to it).
        run_probe "${family}" MotorChooserMountsProbe headless "${examples}"
        file=tests/gui/dialogs/motor/MotorChooserPins.h
        python3 -I "${here}/${family}/gen_motor_chooser_mount_pins.py" "${work}/MotorChooserMountsProbe.txt" \
            "$(generated "${file}")" "${commit}"
        ;;
    preset-chooser)
        # The presets of tests/core/rocket/preset/TestPresetDatabase.h's smallPresetDatabase(), in its order,
        # then the bundled presets' directory (ComponentPresetTableProbe's bundled database).
        presets=("${repo}/tests/data/presets/every-kind.orc" "${repo}/tests/data/presets/legacy.orc"
            "${repo}/data/components/database/estes_ps2.orc")
        run_probe "${family}" PresetGuiProbe headless "${presets[@]}" "${repo}/data/components"
        # The configuration panels need a parent dialog and the parts library is shown (a robot presses
        # its keys): both refused by a headless AWT. Their transcripts follow PresetGuiProbe's in the
        # family's one snapshot.
        run_probe "${family}" ConfigPresetRowProbe xvfb "${presets[@]}"
        run_probe "${family}" PresetShownProbe xvfb "${presets[@]}"
        cat "${work}/PresetGuiProbe.txt" "${work}/ConfigPresetRowProbe.txt" "${work}/PresetShownProbe.txt" \
            > "${work}/PresetHandPins.txt"
        check_hand_pins "${family}" PresetHandPins \
            "TableUiPreferencesTests.cpp, PresetBindingTests.cpp, PresetComboBoxTests.cpp, TableRowTraversalTests.cpp, the ComponentPreset*Tests.cpp of tests/gui/dialogs/preset, ComponentConfigDialogTests.cpp and RocketComponentConfigTests.cpp"
        # The parts library's dialog over the bundled presets: a JDialog, which a headless AWT refuses to make
        # (it is never shown).
        run_probe "${family}" PresetChooserProbe xvfb "${repo}/data/components"
        file=tests/gui/dialogs/preset/PresetChooserPins.h
        python3 -I "${here}/${family}/gen_preset_chooser_pins.py" "${work}/PresetChooserProbe.txt" \
            "$(generated "${file}")" "${commit}"
        ;;
    open-designs)
        # The designs of OpenDesignsExitGolden, in its order; OpenRocket's FlightConfigurationPanel makes a
        # MotorChooserDialog, a JDialog, which a headless AWT refuses to make (it is never shown). The six
        # presets of the example designs come from the bundled presets' directory.
        python3 -I "${here}/${family}/designs.py" "${repo}" > "${work}/open-designs.txt"
        run_probe "${family}" OpenDesignsTabProbe xvfb "${work}/open-designs.txt" "${repo}/data/components"
        tab=tests/gui/exit/OpenDesignsTabPins.h
        python3 -I "${here}/${family}/gen_open_designs_tab_pins.py" "${work}/OpenDesignsTabProbe.txt" \
            "$(generated "${tab}")" "${commit}"
        finish "${tab}"
        # The parts library of each component of the examples that takes presets, over the bundled presets:
        # OpenRocket's ComponentPresetChooserDialog, a JDialog (never shown).
        run_probe "${family}" OpenDesignsPartsLibraryProbe xvfb "${work}/open-designs.txt" "${repo}/data/components"
        file=tests/gui/exit/OpenDesignsPartsLibraryPins.h
        python3 -I "${here}/${family}/gen_open_designs_parts_library_pins.py" \
            "${work}/OpenDesignsPartsLibraryProbe.txt" "$(generated "${file}")" "${commit}"
        ;;
    plot-widgets)
        # Swing's PlotTypeSelector, SimulationPlotTypeSelector, UnitSelector and ColorChooserButton are
        # JPanels and a JButton: they run headless. The tests pin the whole transcript by hand.
        run_probe "${family}" PlotWidgetsProbe headless
        check_hand_pins "${family}" PlotWidgetsProbe \
            "DataTypeComboBoxTests.cpp, UnitSelectorTests.cpp, LineStyleComboBoxTests.cpp and ColorChooserButtonTests.cpp"
        continue
        ;;
    simulation-table)
        # The table view's column chooser, keys and header on OpenRocket's SimulationPanel (its RocketActions
        # need a toolkit, as below): the tests pin the whole transcript by hand.
        run_probe "${family}" SimulationTableViewProbe xvfb "${repo}/data/components" "${examples}"
        check_hand_pins "${family}" SimulationTableViewProbe \
            "SimulationColumnVisibilityTests.cpp and SimulationTableViewTests.cpp"
        # The designs of OpenDesignsExitGolden (the open-designs family's list: the sixteen examples, the 49
        # re-saves and the GUI reference), in its order; OpenRocket's SimulationPanel makes RocketActions, whose
        # key strokes ask the toolkit for the menu shortcut key, which a headless AWT refuses (no window is
        # shown). The six presets of the example designs come from the bundled presets' directory, the
        # scenarios' designs from data/examples.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/simulation-table-designs.txt"
        run_probe "${family}" SimulationTableProbe xvfb "${work}/simulation-table-designs.txt" \
            "${repo}/data/components" "${examples}"
        file=tests/data/goldens/gui/simulation-table/simulation-table.json
        python3 -I "${here}/${family}/gen_simulation_table_pins.py" "${work}/SimulationTableProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    simulation-dialog)
        # The designs of OpenDesignsExitGolden (the open-designs family's list), in its order; OpenRocket's
        # SimulationConfigDialog and the wind editor it opens are JDialogs, which a headless AWT refuses to make
        # (they are never shown). The six presets of the example designs come from the bundled presets' directory.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/simulation-dialog-designs.txt"
        run_probe "${family}" SimulationDialogProbe xvfb "${work}/simulation-dialog-designs.txt" \
            "${repo}/data/components"
        file=tests/data/goldens/gui/simulation-dialog/simulation-dialog.json
        python3 -I "${here}/${family}/gen_simulation_dialog_pins.py" "${work}/SimulationDialogProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    plot-dialog)
        # OpenRocket's SimulationPlotDialog is a JDialog, which a headless AWT refuses to make (it is never
        # shown); its plots are of stored simulations of the examples. Then the plot tab, SimulationPlotPanel,
        # of such flights (in a JFrame that is packed, never shown), whose transcript follows the dialog's in the
        # family's one snapshot. The tests pin the whole transcript by hand.
        run_probe "${family}" PlotDialogProbe xvfb "${examples}"
        run_probe "${family}" PlotTabProbe xvfb "${examples}"
        cat "${work}/PlotTabProbe.txt" >> "${work}/PlotDialogProbe.txt"
        check_hand_pins "${family}" PlotDialogProbe \
            "tests/gui/dialogs/plot/PlotDialogTests.cpp, SimulationPlotDialogTests.cpp, tests/gui/plot/DataPlotTests.cpp and the plot tab's tests of tests/gui/dialogs/plot/"
        continue
        ;;
    scale-dialog)
        # OpenRocket's ScaleDialog is a JDialog, which a headless AWT refuses to make (it is never shown); the
        # cases' designs are files of the repository, the six presets of the example designs come from the
        # bundled presets' directory.
        run_probe "${family}" ScaleDialogProbe xvfb "${here}/${family}/cases.txt" "${repo}" \
            "${repo}/data/components"
        file=tests/data/goldens/gui/scale-dialog/scale-dialog.json
        python3 -I "${here}/${family}/gen_scale_dialog_pins.py" "${work}/ScaleDialogProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    calipers)
        # OpenRocket's RocketFigure and CaliperManager over the examples and two test rockets, headless (the figure
        # is painted into an image, never shown). A JSON document, written whole (nothing to copy first).
        run_probe "${family}" CaliperSnapProbe headless "${examples}"
        file=tests/data/goldens/gui/calipers/snap-targets.json
        python3 -I "${here}/${family}/gen_caliper_snap_pins.py" "${work}/CaliperSnapProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    design-tab)
        # OpenRocket's real BasicFrame over a new design with a component of every kind and over the example with
        # decals: its menus, popup and panels, the configuration dialog of every kind, the preferences' tabs and the
        # dialogs the tab reaches. A window and JDialogs, which a headless AWT refuses (the configuration dialogs,
        # the capture dialog and the caliper popup are shown on xvfb's display). The six presets of the example
        # designs come from the bundled presets' directory. Then (Milestone 6) the design view with 3D disabled, and a
        # window shown on xvfb's display with OpenRocket's live 3D view (LWJGL on xvfb's GLX). A JSON document,
        # written whole (nothing to copy first).
        run_probe "${family}" DesignTabInventoryProbe xvfb "${examples}" "${repo}/data/components"
        file=tests/data/goldens/gui/design-tab/inventory.json
        python3 -I "${here}/${family}/gen_design_tab_pins.py" "${work}/DesignTabInventoryProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    appearance-panel)
        # The designs of OpenDesignsExitGolden (the open-designs family's list), in its order; OpenRocket's
        # configuration dialog of each massive component, a JDialog shown on xvfb's display, and its Appearance tab.
        # The six presets of the example designs come from the bundled presets' directory.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/appearance-panel-designs.txt"
        run_probe "${family}" AppearancePanelProbe xvfb "${work}/appearance-panel-designs.txt" \
            "${repo}/data/components"
        file=tests/data/goldens/gui/appearance-panel/appearance-panel.json
        python3 -I "${here}/${family}/gen_appearance_panel_pins.py" "${work}/AppearancePanelProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    materials)
        # OpenRocket's MaterialEditPanel and CustomMaterialDialog, with real BasicFrames (made, never shown) for the
        # page's in-use checks; the dialogs are JDialogs shown modally (answered from inside their event loops), which
        # a headless AWT refuses. A JSON document, written whole (nothing to copy first).
        run_probe "${family}" MaterialsProbe xvfb
        file=tests/data/goldens/gui/materials/materials.json
        python3 -I "${here}/${family}/gen_materials_pins.py" "${work}/MaterialsProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    figure3d-meshes)
        # OpenRocket's RocketMeshBuilder.buildSnapshot() and its generators (pure CPU work: no GL, no window, so the
        # probe runs headless) over the designs of OpenDesignsExitGolden (the open-designs family's list) and the cases
        # of figure3d-meshes/cases.txt, also built by copies of those sources that fixes.py edits with QtRocket's fixes
        # of OpenRocket's bugs 104-114 (and decision O-M6-13), each fix behind a switch. A directory of JSON documents,
        # written whole.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/figure3d-meshes-designs.txt"
        rm -rf "${work}/figure3d-meshes-sources"
        python3 -I "${here}/${family}/fixes.py" "${openrocket}" "${work}/figure3d-meshes-sources"
        probe_sources=("${work}"/figure3d-meshes-sources/*.java)
        run_probe "${family}" MeshPinsProbe headless "${work}/figure3d-meshes-designs.txt" "${repo}/data/components" \
            "${here}/${family}/cases.txt" "${work}/figure3d-meshes-sources/fixes.txt"
        probe_sources=()
        rm -rf "${out:?}/figure3d-meshes"
        python3 -I "${here}/${family}/gen_figure3d_mesh_pins.py" "${work}/MeshPinsProbe.txt" "${repo}" \
            "${out}/figure3d-meshes" "${commit}"
        finish_directory tests/data/goldens/gui/figure3d-meshes "${out}/figure3d-meshes"
        continue
        ;;
    figure3d-materials)
        # What OpenRocket's DefaultMaterialBinder binds for each object of the 3D view (AppearanceFactory's materials,
        # TransparencyPolicy's classification, GeometryPass's draws) in each display mode, for the designs of
        # OpenDesignsExitGolden and the cases of figure3d-materials/cases.txt: no GL (the binder is a copy whose GL
        # calls record, the textures are read but never uploaded), so the probe runs headless. The copies of the
        # binder and TransparencyPolicy that fixes.py edits carry QtRocket's fixes of OpenRocket's bugs 115-117, each
        # behind a switch. A directory of JSON documents, written whole.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/figure3d-materials-designs.txt"
        rm -rf "${work}/figure3d-materials-sources"
        python3 -I "${here}/${family}/fixes.py" "${openrocket}" "${work}/figure3d-materials-sources"
        probe_sources=("${work}"/figure3d-materials-sources/*.java)
        run_probe "${family}" MaterialPinsProbe headless "${work}/figure3d-materials-designs.txt" \
            "${repo}/data/components" "${here}/${family}/cases.txt" "${work}/figure3d-materials-sources/fixes.txt"
        probe_sources=()
        rm -rf "${out:?}/figure3d-materials"
        python3 -I "${here}/${family}/gen_figure3d_material_pins.py" "${work}/MaterialPinsProbe.txt" "${repo}" \
            "${out}/figure3d-materials" "${commit}"
        finish_directory tests/data/goldens/gui/figure3d-materials "${out}/figure3d-materials"
        continue
        ;;
    figure3d-scene)
        # OpenRocket's 3D scene without GL (Camera, CameraController, Scene, DefaultSceneInputProcessor,
        # DefaultRaycaster: pure CPU work, so the probe runs headless): the camera after each step of a scripted
        # sequence and the components picked on a grid, for the designs of OpenDesignsExitGolden and the cases of
        # figure3d-scene/cases.txt. The picks read the meshes, also built by figure3d-meshes' copies of OpenRocket's
        # sources that its fixes.py edits with QtRocket's fixes (each behind a switch); the probe uses figure3d-meshes'
        # probe classes too (MeshFixes, MeshCases, MeshPinsProbe.settle()). A directory of JSON documents, written whole.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/figure3d-scene-designs.txt"
        rm -rf "${work}/figure3d-scene-sources"
        python3 -I "${here}/figure3d-meshes/fixes.py" "${openrocket}" "${work}/figure3d-scene-sources"
        probe_sources=("${work}"/figure3d-scene-sources/*.java "${here}"/figure3d-meshes/probe/*.java)
        run_probe "${family}" ScenePinsProbe headless "${work}/figure3d-scene-designs.txt" "${repo}/data/components" \
            "${here}/${family}/cases.txt" "${work}/figure3d-scene-sources/fixes.txt"
        probe_sources=()
        rm -rf "${out:?}/figure3d-scene"
        python3 -I "${here}/${family}/gen_figure3d_scene_pins.py" "${work}/ScenePinsProbe.txt" "${repo}" \
            "${out}/figure3d-scene" "${commit}"
        finish_directory tests/data/goldens/gui/figure3d-scene "${out}/figure3d-scene"
        continue
        ;;
    optimizer)
        # OpenRocket's optimization services over the example designs, headless (no widget is made); then its Rocket
        # optimization dialog over three examples, a JDialog, which a headless AWT refuses to make (it is never shown).
        # The six presets of the example designs come from the bundled presets' directory. A JSON document, written
        # whole (nothing to copy first).
        run_probe "${family}" OptimizerModifiersProbe headless "${repo}" "${repo}/data/components"
        run_probe "${family}" OptimizerDialogProbe xvfb "${repo}" "${repo}/data/components" \
            "A simple model rocket.ork" "Two stage high power rocket.ork" "Pods--airframes and winglets.ork"
        file=tests/data/goldens/gui/optimizer/optimizer.json
        python3 -I "${here}/${family}/gen_optimizer_pins.py" "${work}/OptimizerModifiersProbe.txt" \
            "${work}/OptimizerDialogProbe.txt" "${out}/$(basename "${file}")" "${commit}"
        ;;
    landing-dispersion)
        # OpenRocket's Monte Carlo setup dialog over the first simulation of each example design, and its results
        # dialog over OpenRocket's own result of each case of tools/openrocket-analysis' family monte-carlo: JDialogs,
        # which a headless AWT refuses to make (they are never shown). Both probes load the designs in the family
        # optimizer's environment (its OptimizerEnvironment); the results probe runs the cases again as
        # tools/openrocket-analysis' MonteCarloGoldens runs them (its cases(), its AnalysisEnvironment.settle()), and
        # the generator checks their CSV exports against the goldens'. A JSON document, written whole (nothing to copy
        # first).
        probe_sources=("${here}/optimizer/probe/OptimizerEnvironment.java"
            "${repo}/tools/openrocket-analysis/monte-carlo/MonteCarloGoldens.java"
            "${repo}"/tools/openrocket-analysis/shared/*.java)
        run_probe "${family}" LandingDispersionSetupProbe xvfb "${repo}" "${repo}/data/components"
        run_probe "${family}" LandingDispersionResultsProbe xvfb "${repo}" "${repo}/data/components"
        probe_sources=()
        file=tests/data/goldens/gui/landing-dispersion/landing-dispersion.json
        python3 -I "${here}/${family}/gen_landing_dispersion_pins.py" "${work}/LandingDispersionSetupProbe.txt" \
            "${work}/LandingDispersionResultsProbe.txt" "${repo}/tests/data/goldens/analysis/monte-carlo" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    component-analysis)
        # OpenRocket's component analysis dialog over the 16 example designs of designs.py's list (a JDialog, which a
        # headless AWT refuses to make; it is never shown), its numbers checked against the core's component analysis
        # goldens (tools/openrocket-analysis, family component-analysis). A JSON document, written whole.
        python3 -I "${here}/open-designs/designs.py" "${repo}" > "${work}/component-analysis-designs.txt"
        run_probe "${family}" ComponentAnalysisDialogProbe xvfb "${repo}/data/components" \
            "${work}/component-analysis-designs.txt"
        file=tests/data/goldens/gui/component-analysis/component-analysis.json
        python3 -I "${here}/${family}/gen_component_analysis_pins.py" "${work}/ComponentAnalysisDialogProbe.txt" \
            "${repo}/tests/data/goldens/analysis/component-analysis" "${out}/$(basename "${file}")" "${commit}"
        ;;
    custom-expressions)
        # OpenRocket's Custom Expressions dialog (a JDialog, which a headless AWT refuses to make; it is never shown) over
        # three designs with custom expressions that the probe makes, saves with OpenRocket's saver and loads again: the
        # document of each archive as a plain .ork file (with the decal images it names in decals/) beside the table,
        # which the probe writes into the directory it is given; the generator adds the table. A directory, written
        # whole.
        rm -rf "${out:?}/custom-expressions"
        mkdir -p "${out}/custom-expressions"
        run_probe "${family}" CustomExpressionsDialogProbe xvfb "${repo}/data/components" "${examples}" \
            "${out}/custom-expressions"
        python3 -I "${here}/${family}/gen_custom_expressions_pins.py" "${work}/CustomExpressionsDialogProbe.txt" \
            "${out}/custom-expressions/custom-expressions.json" "${commit}"
        finish_directory tests/data/goldens/gui/custom-expressions "${out}/custom-expressions"
        continue
        ;;
    simulation-extensions)
        # OpenRocket's simulation options tab over the simulations of the examples "Simulation extensions" and "Simulation
        # scripting" (made, never shown) and the configurators its Configure buttons open (JDialogs, which a headless AWT
        # refuses to make; shown on the virtual display, a timer closes them), then the exit's edits on a fresh load of
        # "Simulation extensions". A JSON document, written whole.
        run_probe "${family}" SimulationExtensionsProbe xvfb "${repo}/data/components" "${examples}"
        file=tests/data/goldens/gui/simulation-extensions/simulation-extensions.json
        python3 -I "${here}/${family}/gen_simulation_extensions_pins.py" "${work}/SimulationExtensionsProbe.txt" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    svg-options-dialog)
        # OpenRocket's SVG Export Options dialog over the example "A simple model rocket" (a JDialog, which a headless AWT
        # refuses to make; it is never shown), made as File > Export as > SVG makes it with the first stage and with
        # nothing selected, with the SVG preferences at their defaults and with the option set "crosshair" of the SVG
        # export goldens stored, and with nothing selected with the three numbers stored above and below their fields'
        # bounds. The probe loads the design in the family optimizer's environment (its OptimizerEnvironment); the
        # generator checks the stored options and the offered components against the SVG export goldens
        # (tools/openrocket-interchange, family svg-export). A JSON document, written whole (nothing to copy first).
        probe_sources=("${here}/optimizer/probe/OptimizerEnvironment.java")
        run_probe "${family}" SvgOptionsDialogProbe xvfb "${repo}" "${repo}/data/components"
        probe_sources=()
        file=tests/data/goldens/gui/svg-options-dialog/svg-options-dialog.json
        python3 -I "${here}/${family}/gen_svg_options_dialog_pins.py" "${work}/SvgOptionsDialogProbe.txt" \
            "${repo}/tests/data/goldens/interchange/svg-export" "${out}/$(basename "${file}")" "${commit}"
        ;;
    print-dialog)
        # OpenRocket's Print or export dialog (PrintDialog, whose tree RocketPrintTree and CheckTreeManager make) over the
        # example designs, and its Print settings dialog (PrintSettingsDialog): JDialogs, which a headless AWT refuses to
        # make (they are never shown). The probe loads the designs in the family optimizer's environment (its
        # OptimizerEnvironment) and prints each tree, state and walk as OpenRocket has it and with QtRocket's fixes of
        # OpenRocket's bugs 246 to 249 and 251; the generator refuses a table whose two forms differ in anything else.
        # PAPERSIZE: PaperSize.getDefault() would else read this machine's PAPERSIZE, PAPERCONF or /etc/papersize (the
        # paper size after the settings dialog's Reset). A JSON document, written whole (nothing to copy first).
        probe_sources=("${here}/optimizer/probe/OptimizerEnvironment.java")
        PAPERSIZE=A4 run_probe "${family}" PrintDialogProbe xvfb "${repo}" "${repo}/data/components"
        probe_sources=()
        file=tests/data/goldens/gui/print-dialog/print-dialog.json
        python3 -I "${here}/${family}/gen_print_dialog_pins.py" "${work}/PrintDialogProbe.txt" "${examples}" \
            "${out}/$(basename "${file}")" "${commit}"
        ;;
    monte-carlo-report-options)
        # OpenRocket's choice of the Monte Carlo report's simulations (MonteCarloReportOptionsPanel, a panel of the package
        # info.openrocket.swing.gui.dialogs, which the probe reaches through MonteCarloReportOptionsAccess in that package)
        # over the example "A simple model rocket", whose simulations the probe configures and gives hand-made results. The
        # panel is never shown; the Monte Carlo setup dialogs it opens are (JDialogs, on the virtual display), and a timer
        # disposes them. The probe loads the design in the family optimizer's environment (its OptimizerEnvironment). A
        # JSON document, written whole (nothing to copy first).
        probe_sources=("${here}/optimizer/probe/OptimizerEnvironment.java")
        run_probe "${family}" MonteCarloReportOptionsProbe xvfb "${repo}" "${repo}/data/components"
        probe_sources=()
        file=tests/data/goldens/gui/monte-carlo-report-options/monte-carlo-report-options.json
        python3 -I "${here}/${family}/gen_monte_carlo_report_options_pins.py" \
            "${work}/MonteCarloReportOptionsProbe.txt" "${out}/$(basename "${file}")" "${commit}"
        ;;
    esac
    finish "${file}"
done
exit "${status}"
