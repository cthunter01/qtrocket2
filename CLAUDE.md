# QtRocket

C++23 re-implementation of OpenRocket (Java, GPLv3): the Qt-free library `QtRocket_core` (component model,
aerodynamics, mass, flight simulation, `.ork` files, motor database, component presets, CSV export, the 2D
figure's geometry, the 3D view's meshes, scene and materials, and from Milestone 8 the RockSim import and export, the
SVG parts export, the print templates and the printed reports' models), the command-line tool `QtRocket_cli`
(Milestone 1, the headless core) and the Qt 6 Widgets GUI `QtRocket` (`gui/`: Milestone 2, OpenRocket's Design tab;
Milestone 3, the "Motors & Configuration" tab, the motor chooser and the parts library; Milestone 4, the "Flight
simulations" tab, the simulation settings dialog, runs, the design view's flight estimate, the plots and the CSV
export; Milestone 5, the Design tab complete: the Appearance tab with decals, Scale, custom materials, the calipers,
View settings and Capture, the preview in saves, the themes, About and License; Milestone 6, the 3D view on OpenGL:
the design view's three 3D views; Milestone 7, the analysis tools: the component analysis, the rocket optimizer,
custom expressions, the simulation extensions' menu and configurators and the Monte Carlo analysis, with their exit
suites; Milestone 8, the File menu's RockSim import and export, SVG parts export and Print design info, a PDF of
templates and reports; Milestone 9, the packages, Help > Bug report and the splash; `docs/gui-differences.md` lists
what is not planned). Built with CMake presets + Ninja, tested with GoogleTest. Cross-platform: Linux (GCC, Clang),
macOS (Apple Clang) and Windows (MSVC).

## Commands
- Build and test (Clang Debug): `cmake --workflow --preset dev`
- The GUI needs Qt 6.12.1 or newer: where the distribution's Qt is older (Fedora 44 and 45, Debian, Ubuntu), one from
  Qt's installer or aqtinstall (README, "Installing Qt"), its directory in the environment variable
  `CMAKE_PREFIX_PATH` when a build directory is first configured, and `cmake --fresh --preset <p>` after a change of Qt
- Rebuild only: `cmake --build --preset clang-debug`
- Test only: `ctest --preset clang-debug`
- One test: `ctest --preset clang-debug -R 'BodyTube\.'` or
  `build/clang-debug/bin/QtRocket_core_tests --gtest_filter='BodyTube.*'` (the GUI's: `QtRocket_gui_tests`)
- By label: `ctest --preset clang-debug -L golden` (comparisons with OpenRocket's golden data, the GUI's too; the
  core's `MonteCarloGolden` is one ctest test, in one process: `QTROCKET_ONE_PROCESS_SUITE`),
  `-L cli` (the command-line tool run as a program), `-L gui` (the GUI's tests, offscreen, and `gui.opengl`),
  `-L lint` (checks of the source tree: the layers and the boundaries of OpenGL and QPdfWriter, QtTest's macros; and
  of the test programs' ctest names: `lint.ctest-names`, `lint.ctest-names-gui`), `-L gl` (the gl
  suites; `-LE gl` everything but them), `-LE golden` (everything else)
- The gl suites (the 3D view's tests that make an OpenGL context): one ctest test, `gui.opengl` (labels `gui` and
  `gl`), runs every suite whose name contains `OpenGl` (`<Class>OpenGl` for a class: `using ShaderProgramOpenGl =
  OpenGlTest;`; the fixture's own `OpenGlEnvironmentTest`), each in a file whose name contains `OpenGl`, in one
  process; no other suite or file name of the GUI's tests contains `OpenGl`, nor does a GUI class's name (its
  suite's would: `DesktopView3DBackend`, `DefaultSurfaceFormat`). On Linux it runs under `xvfb-run` on the platform
  `QTROCKET_OPENGL_TEST_PLATFORM` (offscreen, its GLX; xcb in `ci-gcc` and `ci-clang`, a real core profile; under
  `tsan` llvmpipe on one thread, `LP_NUM_THREADS=0`, as its own worker threads race where TSan cannot see); by hand:
  `QTROCKET_TEST_OPENGL=1 QT_QPA_PLATFORM=offscreen xvfb-run -a build/clang-debug/bin/QtRocket_gui_tests
  --gtest_filter='*OpenGl*.*'` (without `QT_QPA_PLATFORM` the test program takes offscreen; it keeps Xvfb's
  `DISPLAY` only with `QTROCKET_TEST_OPENGL`); macOS: cocoa with Apple's software renderer (from
  macOS 26 on Qt refuses it in a `QOpenGLWidget`, `GlSupport::qtRefusesWidgets()`: the suites that show one skip);
  Windows:
  `QT_OPENGL=software` (`opengl32sw.dll`, whose Mesa 11.2.2, the same in Qt 6.12.1 as in 6.8.3, gives OpenGL 3.0 without
  the core profile: the suites skip, and CI's Windows job leaves them out). Without a context it skips, and fails where
  `QTROCKET_REQUIRE_OPENGL` is set (Linux CI); `-DQTROCKET_OPENGL_TESTS=OFF` (or that environment variable, OFF, at
  a build directory's first configure) leaves it out
- The tool: `build/clang-debug/bin/QtRocket_cli info "data/examples/A simple model rocket.ork"` (and `--help`); the
  GUI: `build/clang-debug/bin/QtRocket [file...]` (macOS: the bundle `bin/QtRocket.app`, the program in its
  `Contents/MacOS/`)
- Before finishing a change, also run `cmake --workflow --preset tidy` (clang-tidy, warnings are errors; CI runs it
  in two jobs, the workflows `tidy-core`, without the label `gui`, and `tidy-gui`, the label `gui`),
  `cmake --workflow --preset asan` (AddressSanitizer + UBSan; CI splits it the same way, `asan-core` and `asan-gui`)
  and `cmake --workflow --preset ci-gcc` (GCC Release, warnings are errors), then CI's clang-tidy and clang-format
  (section clang-tidy). Run one preset at a time (two runs in one build directory corrupt ninja's log), send the
  output to a log file and grep it: the test suite takes minutes under `dev` and about half an hour under `asan`
- On Windows the presets are `msvc-debug` (workflow `dev-msvc`), `msvc-release` and `ci-msvc`, and cmake must run
  in a Developer PowerShell for VS. `tidy`, `asan`, `tsan` and `coverage` exist on Linux and macOS only
- Formatting is automatic: a Claude Code hook (`.claude/hooks/format-cpp.sh`) runs clang-format on every C/C++
  file right after you edit it; a file written another way (a shell heredoc) needs `clang-format -i`. The pre-commit
  hook (`.githooks/pre-commit`, enabled by `git config core.hooksPath .githooks`) and CI reject unformatted files
- API docs (Doxygen): `cmake --build --preset clang-debug --target docs`, then `build/clang-debug/docs/html/`

Other presets: `clang-release`, `gcc-debug`, `gcc-release`, `tsan`, `coverage`, `ci-gcc`, `ci-clang`, and
`dist-linux`, `dist-macos`, `dist-windows` (the packages, in `build/dist-<os>/package/`; the workflow and build presets
`package-<os>` make them without the tests). Each builds into
`build/<preset>/`; never edit anything under `build/`. A preset is only available on the platforms it supports
(`gcc-*`: Linux; `clang-*`: Linux and macOS; `msvc-*`: Windows); `cmake --list-presets` shows this machine's.

Packages (Milestone 9): an AppImage, a universal disk image and a Windows zip, each with the GUI and Qt 6.12.1, and the
command-line tool's own `QtRocket-cli-<version>-<system>.tar.gz` (Linux, macOS). `cmake/Packaging.cmake`, included last,
takes the system's part from `packaging/<system>/`: `Target.cmake` (included beside each program, before its
`install()`), `Package.cmake` (Qt's deploy step, CPack), the setup scripts and `prove.cmake`. Every `install()` rule has
a component, `gui`, `cli`, `data`, `docs`, `rocketplot_licenses` or `deploy`; `cmake/PackageContents.cmake.in` lists
each package's, `deploy` last (it signs the macOS bundle). The program's identifier is `QTROCKET_APPLICATION_ID`
(`CMakeLists.txt`), written nowhere else. How a program is packaged is `QTROCKET_PACKAGED_AS` (the `dist-*` presets),
which `util/BuildInfo` shows in a bug report; empty is an own build.
- Windows: the zip needs the Qt of `packaging/windows/build-qt.ps1` (without Microsoft's C++ runtime DLLs, which are
  never shipped). Both programs get their icon, version and manifest from `QtRocket.rc.in`, `QtRocket.manifest.in` and
  `Target.cmake`, which `check-resources.ps1` reads back; `READ ME FIRST.txt.in` is the text at the top of the zip.
- macOS: `Info.plist.in` (Qt's own plus the `.ork` type), `QtRocket.icns` (OpenRocket's), the data in
  `Contents/Resources/QtRocket`, the licences in `Contents/Resources/licenses`; `prove.cmake` refuses any other name in
  `Contents`. Ask `otool` for each processor by name (`-arch arm64`, `-arch x86_64`): it shows one half of a file
  otherwise.
- `packaging/ProvePackage.cmake` proves finished packages on a machine without Qt: the data against `data/` byte for
  byte, the licences, Qt's plugins, a start of each program with nothing on the standard error, and once per session or
  desktop with the splash, as a user starts it (`prove_user_start()`). On Linux and macOS it also runs
  `QtRocket_glprobe` (`packaging/glprobe/`, built only with `QTROCKET_DEPLOY_QT`, in no package; `-DGLPROBE`) with the
  Qt of the package: a window drawn with OpenGL 3.2, as a package without Qt's OpenGL plugins starts without a word. No
  proof opens the 3D view itself. CI's clang-tidy does not see the probe: run both versions on it by hand. A new
  plugin, system library or shipped file goes into the lists there.
- `packaging/licenses/` holds the texts of what the packages bring along (its README.md lists them; no licence text is
  edited by hand): `LGPL-3.0.txt`, `QT-THIRD-PARTY-NOTICES.txt`, which `tools/qt-notices/qt_notices.py` writes from the
  parts lists (SBOM) and the source of the Qt that ships and compares with it (`--check --qt <system>=<Qt> [--package
  <directory>]`; its table `UNLISTED` names what Qt's lists leave out), `appimage/`, whose versions `check-appimage.sh`
  compares with the build machine's, and `release-sources.txt`, the sources a release page carries. A new Qt version, a
  new Qt plugin in a package or a new library in the AppImage changes them, `NOTICE` and the script's table `SHIPPED`.
  The first line of `NOTICE` that begins `Copyright (C)` goes into the Windows programs and the macOS bundle.
- The workflow `.github/workflows/package.yml` builds and proves the packages: with all tests weekly, by hand and on
  branches `packaging/...` (which start no CI), the programs alone when the packaging changes
  (`packaging/choose-tests.sh`: a file that decides how a package is made, starts or finds its data goes into its
  list); it publishes nothing.

Releases: the `Release` GitHub workflow (`.github/workflows/release.yml`, whose header explains it) is started by hand,
from main, in two steps. The mode `draft` runs CI, unless it was green for the commit, and the workflow Package, and
makes a draft with every file and no tag. The mode `publish` builds nothing: it checks that draft, attests the packages,
sets the tag `v<project VERSION>` and makes it public. Push nothing to main between the two, and never publish the draft
with the button of GitHub's page, which skips the checks and the attestation. The version is raised in `project()` in
`CMakeLists.txt` (keep `project(QtRocket VERSION x.y.z` on one line: the workflow reads it with sed). The page is
`.github/release-notes.md` (each paragraph on one line, placeholders `@VERSION@` and `@QT_VERSION@`, no other `@`), and
`packaging/check-release-files.sh` checks the files and the page. After a change to any of these, to
`packaging/licenses/release-sources.txt` or to the packages' names run `packaging/release-tests/run.py` (it needs jq and
Python with PyYAML, and reaches no GitHub). Start the workflow or create a tag only when the user asks.

## Layout
- `include/QtRocket/<subsystem>/`: public headers (some subsystems have subdirectories: `file/openrocket/`,
  `file/rocksim/`, `file/rocksim/export/`, `file/svg/`, `simulation/extension/`, ...)
- `src/CMakeLists.txt`: the static library `QtRocket_core` (alias `QtRocket::core`) and its subsystems;
  `src/<subsystem>/CMakeLists.txt` adds the subsystem's sources with `target_sources(QtRocket_core PRIVATE ...)`
- `src/cli/`: `QtRocket_cli_lib` (alias `QtRocket::cli`: the commands, headers in `include/QtRocket/cli/`) and the
  `QtRocket_cli` executable (`main.cpp`). It finds its data by `util/ShippedDataDirectory` (`<directory of the
  program>/../share/QtRocket`; for a program in `<x>.app/Contents/MacOS`, `../Resources/QtRocket`), in the build tree
  (where the target `QtRocket_data` copies `data/`) as in an installed archive; so does the GUI
- `gui/`: the GUI (section GUI): `QtRocket_gui` (alias `QtRocket::gui`), headers in
  `gui/include/QtRocket/gui/<area>/`, sources in `gui/src/<area>/` (a `CMakeLists.txt` per area; a private header
  sits beside its sources and is listed there too, as `figure/CaliperPaintSupport.h`), `gui/resources/`
  (OpenRocket's icons, `icons/README.md` lists them; the 3D view's shaders and textures, section GUI; the licence
  texts, `LICENSE`, `NOTICE`, the component database's, the fonts', the LGPL and Qt's notices, and the fonts of
  `data/fonts/dejavu/` are embedded from where they are), and the program `QtRocket` (`gui/main.cpp`)
- `docs/gui-differences.md`: every difference from OpenRocket's GUI that a user can notice (README links it)
- `tests/core/<subsystem>/`: GoogleTest files, all in `QtRocket_core_tests` (`tests/core/CMakeLists.txt`);
  `tests/core/goldens/` compares with OpenRocket's golden data; `tests/core/cli/` also runs the executable through
  `RunCli.cmake` (`tests/core/cli/CMakeLists.txt`). The helper sources (every `.cpp` there without a `TEST`) form
  the Qt-free library `QtRocket_test_support`, which both test executables link: a new helper goes into its list
- `tests/gui/<area>/`: the GUI's tests, all in `QtRocket_gui_tests` (`tests/gui/CMakeLists.txt`, a `CMakeLists.txt`
  per area); `tests/gui/exit/`: the milestones' exit suites (section GUI); the shared helpers in `tests/gui/`
- `tests/lint/`: the lint tests (`cmake/CheckLayers.cmake`, `cmake/CheckNoQtTestMacros.cmake`,
  `cmake/CheckCtestNames.cmake`), on the source tree and on planted trees and listings that each break one rule
- Test support to reuse, never duplicate (`find tests/core tests/gui -name '*.h'` lists it all):
  - core: `tests/core/TestPaths.h`, `tests/core/TestTempDir.h`, `tests/core/unit/DefaultUnitsGuard.h` and
    `CommaDecimalGlobalLocale.h` (a global C++ locale with a decimal comma, until destroyed),
    `tests/core/rocket/TestRockets.h` (OpenRocket's TestRockets), `tests/core/document/TestDocuments.h` (its 16
    document makers), `tests/core/motor/TestMotorDatabase.h` (the bundled motors, `smallMotorDatabase()`,
    `estesA8Database()`), `tests/core/rocket/preset/TestPresetDatabase.h` (the bundled presets,
    `smallPresetDatabase()`) and `ExamplePresets.h`, `tests/core/simulation/FlightDifferences.h`,
    `SimulationRunnerSupport.h` (held runs with safety nets, polling a runner) and `SimulationRunSupport.h`
    (`stepperMethodTestName()` of a `StepperMethodCase`, `StepperMethodCase.h`'s `kStepperMethodCases`),
    `tests/core/plot/SimulationPlotGoldens.h` (the plot goldens' reader, the GUI's plot tests too) and
    `M7ChartPins.h` (the M7 chart pins' reader: JFreeChart's bins, box statistics and automatic ranges),
    `tests/core/file/DesignFileEnvironment.h`, `DesignFileState.h`, `ExampleOrkFiles.h`, `RecordedOrkFiles.h` and
    `OpenRocketSaverTestMotors.h` in `tests/core/file/openrocket/`, `tests/core/goldens/Golden*.h` (with
    `GoldenGuiReference.h`, the GUI reference's scenarios and records of versions 1 to 6, `guiSimulationStates()`, a
    document's simulations as the records hold them, `GuiDesignTabState`, what the Design tab's steps change besides the
    components, `GuiDesignViewState`, the design view of version 5, `GuiAnalysisToolsState`, what the analysis tools of
    version 6 leave, with `guiCustomExpressions()`, `guiSimulationExtensions()` and `guiLandingDispersionSettings()` (a
    document's in the records' form), `guiAnalysisStepQuestions()` and `kGuiAnalysisToolsToolFixes`, and
    `guiWithSortedDocumentPreferences()`, a save's `<docprefs>` in one order), `GuiReferenceEnvironment.h` and
    `GuiInteropInputs.h` (the inputs of the GUI's interop saves, `guiInteropInputs()`, with the RockSim ones' names
    and files, `kGuiRockSimImportInput`, `guiRockSimExportFile()`, ...), the Milestone 5 gui-pins tables' readers
    `GoldenScaleDialog.h` (the scale dialog's cases), `DesignTabPins.h` (the Design tab's inventory),
    `AppearancePanelPins.h` and `MaterialsPins.h` (with `MaterialsPinChecks.h`: a material or a pin as a state
    line), with `SwingEntryPin.h` and `SwingPinJson.h` (a walked Swing widget, the tables' JSON),
    `tests/core/figure/FigureTestSupport.h`, `ShapePinSupport.h` (with `ShapePins.h`' `pinnedDesignStem()`),
    `DesignPinSupport.h`, `CaliperSnapTestSupport.h`,
    `CaliperSnapPins.h` and `CaliperSnapPinChecks.h` (the calipers' snap targets, `compareCaliperSnapAnswers()`; the
    GUI's caliper tests too), `tests/core/figure3d/Figure3DMeshPins.h`, `Figure3DMaterialPins.h` and
    `Figure3DScenePins.h` with their `*PinChecks.h` (the gui-pins families `figure3d-meshes`, `figure3d-materials`
    and `figure3d-scene`: OpenRocket's 3D meshes, materials, camera and picks with QtRocket's fixes of bugs 104-117;
    the core's generators and the GUI's 3D tests compare with them), `JomlProbeTranscript.h`,
    `Figure3DPreferencesProbeTranscript.h`, `Figure3DMaterialModelProbeTranscript.h` and
    `Figure3DLightProbeTranscript.h` (the transcripts of the probes `joml-math`, `figure3d-preferences`,
    `figure3d-material-model` and `figure3d-light`), the custom expressions' `tests/core/util/Exp4jEngineTranscript.h`
    (the probe `exp4j-engine`) and `CustomExpressionParityCases.h` (generated), `CustomExpressionReplayGoldens.h`
    (`loadCustomExpressionReplay()`) and `CustomExpressionTestSupport.h` (`syntheticFlightTypes()`,
    `syntheticFlightBranch()`, `newDocumentFlightDataTypes()`) in `tests/core/simulation/customexpression/`, the
    component analysis' `tests/core/goldens/GoldenComponentAnalysis.h` (its goldens: the tables at three sets of
    conditions, the sweeps and the export of every input) and `GoldenComponentAnalysisChecks.h`
    (`compareComponentAnalysis()`, `compareCATables()`, `compareCASweep()`, `checkCAWorstTheta()`; the GUI's
    component analysis tests too), `tests/core/componentanalysis/ComponentAnalysisTablesPins.h`,
    `tests/core/util/BigDecimalSweepPins.h` (OpenRocket's own sweep values), `tests/core/file/LimitedBuffer.h`,
    the simulation extensions' `tests/core/simulation/extension/CapturingExtensionOutput.h` (a
    `SimulationExtensionOutput` that keeps the lines, from any thread, with a CSV directory of the test's or none)
    and in its `example/` `StableExtensionFlight.h` (`prepareStableSimpleRocket()`, `flyStableFlight()`,
    `flyStableSimpleRocket()`, `stableFlightDifferences()`), `ExtensionFlightSupport.h` (the extension flight
    scenarios of tier 9a and of Milestone 7), `ExtensionFlightPins.h` (frozen: the lost tier-9a probe's sample)
    and `SimpleRocketExtensionFlightPins.h` (generated by the probe `extension-flights`' `gen_flight_pins.py`),
    `tests/core/file/openrocket/SimulationTestSupport.h`'s `describeDispersion()` (a simulation's
    `MonteCarloSettings` as OpenRocket's probes print them), the optimizer's
    `tests/core/optimization/OptimizerPathTranscript.h` (the probe `optimizer-paths`' transcripts, bit for bit:
    `parseOptimizerPath()`, `RecordingOptimizationController`, `CallableOptimizationFunction`,
    `runOptimizerPath()`, `sameOptimizerPath()`), `RocketOptimizationTestSupport.h` (rows of OpenRocket's
    modifier table, `modifierWithDefaultRange()`, `loadSimpleModelRocketOptimization()`,
    `loadStableSimpleModelRocketOptimization()`, `simpleModelRocketCopyAt()`,
    `relativelyEqualOptimizationValue()`), `OptimizerPins.h` (the gui-pins family `optimizer`: OpenRocket's
    modifiers of the 16 examples, its parameters, its Rocket optimization dialog's walk and modifier tree over
    three examples; `optimizerPins()`) and `tests/core/goldens/GoldenOptimizer.h` (the optimizer goldens:
    `goldenOptimizerManifest()`, `loadGoldenOptimizerCase()`, `setUpGoldenOptimizerCase()`, a case set up as the
    dialog does, `runGoldenOptimizerCase()`, `goldenOptimizerSetupDifferences()`, `goldenOptimizerDifferences()`;
    the GUI's optimizer tests too), the component analysis plot's `tests/core/plot/CAPlotGoldens.h`
    (`goldenCAPlotTable()`, `goldenCAPlotConfiguration()`, `goldenCAPlotSweep()`, `compareCAPlotModel()`; the
    GUI's component analysis plot tests too), the Monte Carlo core's
    `tests/core/simulation/montecarlo/MonteCarloTestSupport.h` (`setStableOptions()` and
    `loadStableExampleSimulation()`: an example's simulation at 0.01 s without turbulence; `flyTrajectory()` and
    `FlownTrajectory::result()`: one trajectory of a landing-dispersion analysis flown on the test's thread as the
    analysis flies it), the Monte Carlo goldens' `tests/core/goldens/GoldenMonteCarlo.h`
    (`loadGoldenMonteCarloCase()`, `setUpGoldenMonteCarloCase()`, `runGoldenMonteCarloCase()`: OpenRocket's samples
    replayed through `MonteCarloAnalysis::runOn()`; `goldenMonteCarloDifferences()`,
    `goldenMonteCarloStatisticsDifferences()`, `goldenMonteCarloCsvDifferences()`; `GoldenMonteCarloCase::result()`,
    OpenRocket's own result), `tests/core/plot/MonteCarloChartsProbeTranscript.h` (the probe `monte-carlo-charts`:
    OpenRocket's Monte Carlo charts of one hand-made result), the optimization plot's
    `tests/core/plot/OptimizationPlotTestSupport.h` (the probe `optimization-plot`'s design, modifiers and histories;
    the GUI's optimization plot tests too), the readers of Milestone 7's gui-pins families of OpenRocket's dialogs
    `tests/core/componentanalysis/ComponentAnalysisDialogPins.h` (`component-analysis`),
    `tests/core/simulation/customexpression/CustomExpressionsDialogPins.h` (`custom-expressions`: three designs
    OpenRocket saved), `tests/core/simulation/extension/SimulationExtensionsDialogPins.h` (`simulation-extensions`:
    the simulation options tab, its configurators and the exit's edits, bugs 136, 139 and 140 fixed) and
    `tests/core/goldens/LandingDispersionPins.h` (`landing-dispersion`: the Monte Carlo setup dialog over the 16
    examples and the results dialog over the monte-carlo goldens' own results), the RockSim import's
    `tests/core/file/rocksim/RockSimHandlerTestSupport.h` (`TestPartHandler<C, Base>`, a RockSim component handler
    of the tests' own on `BaseHandler` or `PositionDependentHandler`, with `file/openrocket/HandlerTestSupport.h`'s
    `HandlerFixture`; `closeElementOf()`, `endHandlerOf()`, `hasChild()`: the calls of OpenRocket's JUnit handler
    tests) and `tests/core/goldens/GoldenRockSim.h` (the goldens' RockSim imports: `loadGoldenRockSimLoad()`,
    `rockSimLoadOf()`, `rockSimFileOf()`, `goldenRockSimImport()`, `rockSimImportNames()`,
    `rockSimImportTestName()`, `importRockSim()`, `importRockSimBytes()`: a `.rkt` imported in the harness's
    environment; `GoldenManifest::findRockSimImport()`), the RockSim export's
    `tests/core/goldens/GoldenRockSimExport.h` (its goldens: `goldenRockSimExportManifest()`,
    `loadGoldenRockSimExportCase()`, `loadSettledGoldenRockSimExportDesign()`, `rockSimExportDesignCases()`,
    `rockSimDigestOf()`, `rockSimTextDifferences()`, line for line with the numbers within a tolerance;
    `expectedRockSimExportWarnings()`, what a design's export warns of; the GUI's exit too) and in
    `tests/core/file/rocksim/export/` `RockSimExportTestSupport.h` (`TestPartDto`, a part of the tests' own;
    `rktTextOf()`, ..., the text of a part, a stage or a design; `rktElementText()`, ..., what an element of it holds),
    `RockSimAttachedPartsTestSupport.h` (`rktDocumentOfATube()`, `rktExportOf()`, a design's text and warnings,
    `rktReimport()`, ...) and `RockSimSimulationTestSupport.h` (an export's motors, separations, deployments and
    simulations: `rktAddMotorMount()`, `rktAddSimulation()`, ..., `rktSimulationsOf()`, ...), the SVG export's
    `tests/core/file/svg/SvgExporterTestSupport.h` (what OpenRocket's SVG exporter JUnit tests read from a sheet
    through java.util.regex, without `std::regex`: `javaSplitLength()`, `svgTextContains()`, `svgPathData()`,
    `svgPathPoints()`, `svgPathExtent()`) and `tests/core/goldens/GoldenSvgExport.h` (the SVG export goldens:
    `goldenSvgExportManifest()`, `loadGoldenSvgExportCase()`, `loadSettledGoldenSvgExportDesign()`,
    `svgDigestOf()`, `svgSheetDifferences()`, a sheet's text with its numbers within a tolerance; the GUI's SVG
    export tests too), the subsystem `print`'s `tests/core/print/PrintableTestSupport.h` (`OutlinePrintable`, a
    printable of a given size that draws its outline, `outlineAt()`), `PrintItemTranscript.h`
    (`itemMatchesTranscript()`, `itemsMatchTranscript()`: `PrintItem`s against the print probes' drawing calls
    within `kTranscriptTolerance`, and the goldens' notation at full precision; `itemsNear()`),
    `PrintTemplateDesigns.h` (`loadSettledPrintDesign()`, a design loaded without presets and settled;
    `noseConesToPrint()`, `transitionsToPrint()`, `finSetsToPrint()`: the print strategies' `goDeep()` orders;
    `makeEdgeRingsDesign()`), `FinMarkingGuidePins.h` (generated by the probe `fin-marking-guide`'s
    `gen_pins.py`: OpenRocket's fin marking guides and the guides with bugs 192, 193 and 209 fixed) and
    `PrintTemplatesGoldens.h` (the `print-templates` goldens' reader: `printTemplatesDesigns()`,
    `loadPrintTemplatesFile()`, `loadPrintTemplatesDesign()`, `printTemplatesPlan()`, the plan of one of its layouts,
    `printTemplatesLines()`, `kPrintTemplatesTolerance`; the GUI's page tests too), its reports'
    `PrintReportGoldens.h` (the `print-report` goldens: `printReportCases()` of a kind, `loadPrintReportCase()`,
    `loadPrintReportDesign()`; `printReportPagesOf()` and `printReportItemsOf()`, a model's pages in the goldens'
    form, and `printReportPageDifferences()` within `kPrintReportPositionTolerance`), `MonteCarloReportGoldens.h` (the
    `monte-carlo-report` goldens: `loadMonteCarloReportCase()`, a case's pages, charts and `MonteCarloReportData`;
    `monteCarloReportChartDifferences()`), `MonteCarloReportTestSupport.h` (results made by hand, without a flight:
    `HandMadeTrajectory`, `handMadeResult()`, `handMadeReportData()`), `DesignReportTestSupport.h`
    (`designReportCaseNamed()`, `loadDesignReportDesign()`, the report's texts on a page:
    `designReportTextsOf()`, `designReportTextAfter()`), `PrintedDesignState.h` (`leavesTheDesignAsItWas()`: a print
    must change nothing of its design; `editAPart()`, `removeMotorsOf()`, `storesAnOldStatus()`) and
    `ReportLayoutProbeTranscript.h` (the probe `report-layout`: `bundledReportMeasurer()`, DejaVu Serif's;
    `reportProbeCase()`, `reportPagesMatchProbe()`, `reportFlowMatchesProbe()`;
    `ReportFlow.EveryCaseOfTheTranscriptIsBuiltByATest` fails for a case of the probe without a test),
    `tests/core/cli/CliRunSupport.h`
  - GUI (`tests/gui/`, namespace `QtRocket::Gui::Test`): `GuiTestSupport.h` (the fixture `GuiTest`;
    `componentNamed()`, a component found by name in tree order), `ExpectedQtMessage.h`, `ScriptedUserPrompts.h`
    (answers queued question by question; `answerSvgExportOptions()` with `svgExportOptionsQuestions()`: an answer
    without a component, or with one not offered, fails the test; `answerRockSimExport()`, the format's warning, after
    the file's questions; `answerMonteCarloRuns()`, the printed report's missing analyses), `HookedUserPrompts.h`,
    `ForwardingUserPrompts.h` (a base for a double that overrides one question), `NextModalDialog.h` (for the widget
    prompts and the dialogs themselves), `OpenGlTestSupport.h` (the gl suites' fixture `OpenGlTest`: an OpenGL 3.2
    core context, or a skip; its `functions()`, `currentGlFunctions()`
    (the area `figure3d`'s `GlFunctions`), `expectNoError()`, `integerState()`, `textureInternalFormat()`,
    `readFramebuffer()`), `FrameCoverage.h` (what a gl suite may check of a frame: uniform
    or not, the drawn bounding box, `boundsWithin()`, and `projectedPixelBounds()`, where the CPU puts points through
    the same matrices), `HeadlessView3DBackend.h` (the tests' 3D backend) and `HeadlessView3DSurface.h` (its
    surface: the frames' plans, `lastFrame()`, `lastCapture()`, failures on request),
    `TestGuiServices.h`, `ManualSimulationExecutor.h` (the tests' `SimulationExecutor`: a job runs on the GUI
    thread in the next turn of the event loop, when the test says, or never; its `threadCount()` is what the test
    sets, `setThreadCount()`, 1 by default), `RecordingSimulationDialogs.h` (the Monte Carlo requests too),
    `RecordingGuardHook.h`, `ScopedApplicationPalette.h`, the doubles of Milestone 5's services in
    `TestGuiServices` (`RecordingExternalLauncher.h`, `ManualDecalFileWatcher.h`: it fires a watch when the test
    says, `fire()`, `fireAll()`, and reads no file, `RecordingThemeController.h`, `RecordingPreferencesOpener.h`),
    `UrlHandlerBackstop.h` (`GuiTestMain.cpp`'s), `ImageReadback.h` (`readImageFile()`, `readImageBytes()`,
    `readClipboardImage()`: an image's format, size and validity, a generated texture's pixels),
    `util/SvgPictures.h` (`svgPictures()`: SVGs plain, compressed and under other names, which no design may show),
    `SavedPreviewChecks.h` (`savedArchiveOf()`, `withSavedPreviewEntry()`, `savedPreviewDifference()`: a GUI save's
    archive, with its preview, against a reference's entries); in the areas
    `app/ManualStartupClock.h` (a `StartupClock` that goes on when the test says, or 10 ms per turn of the event loop
    after `run()`), `configdialog/ConfigDialogTestSupport.h` (the fixture `ConfigDialogTest`, `spacingBefore()`),
    `AppearancePanelPinChecks.h` (a configuration dialog's Appearance tab against the `appearance-panel` pins),
    `widgets/DecalTestSupport.h` (`AppearanceSection`, `copyDecalFixture()`), `dialogs/PreferencesPageTranscript.h`
    (`chooseItem()`), `PreferencesPageWalks.h` (the UI, Materials and Graphics pages' walks against the
    `preferences` pins), `UIPreferencesPanelTestSupport.h`, `DisplaySettingsTestSupport.h` (View settings' walk),
    `HelpDialogTestSupport.h` (closing About and License, their links), `DesignTabSurfaceLines.h` (a `design-tab`
    surface line by line, with QtRocket's changes), `SvgOptionsDialogPins.h` (OpenRocket's SVG options dialog,
    `svgOptionsDialogPins()`) and `SvgOptionsDialogTestSupport.h` (QtRocket's in the pins' lines,
    `svgOptionsDialogLines()`, and its parts, `svgOptionPanelLines()`, `svgOptionsTreeLines()`),
    `main/FileMenusTestSupport.h`, `PrintDialogWatch.h` (the print dialogs shown, each cancelled: for a test in which
    none may open), `widgets/WidgetTestSupport.h` (focus, typing, the wheel), `FakeDataType.h` and
    `FakeDataTypeAdapter.h` (a kind of data type of the tests' own, for the widgets generic over it),
    `figure/RecordingPaintDevice.h` (what is painted, no pixels: each call whole, with its clip beside it, and the
    pictures drawn), `FigureMouse.h`, `FigureElementTestSupport.h` (a figure element painted, the caliper probes'
    projection), `CaliperManagerTestSupport.h` (`CaliperTestFigure`, `CaliperMouseRouter`),
    `RocketPanel3DTestSupport.h` (`scenePointOf()`, `emptyScenePointOf()`: where a click on a 3D view,
    `FigureMouse.h`'s `clickAt()`, picks a component or nothing; `outlinedComponentsOf()`, `overlayPaintOf()`),
    `figure3d/View3DMouse.h` (the 3D view's drags, wheel and keys), `SceneSynchronizerTestSupport.h`
    (`settleSceneEvents()`, `sceneDifferencesFromAFreshBuild()`), `RendererTestSupport.h` (a gl suite's frame:
    `projectedCoveredPixels()`, `sampleOffsetsOf()`, `chainedItsPostProcessing()`), `TextureTestSupport.h`
    (`FakeTextures`: uploads a driver refuses), `MainProgramTestSupport.h` (the main program, its uniforms read back),
    the area print's `print/PaintedItems.h` (what a painter drew against `PrintItem`s: `paintedOn()`,
    `paintedMatches()`, `paintedItemsDifference()` within `kPaintedTolerance`), `PrintPageChecks.h` (a plan's pages
    painted, `paintedPages()`, against the print goldens: `templatePageDifference()`, `reportPageDifference()`,
    `monteCarloReportPageDifference()`; `printedFonts()`, `settledExample()`), `ChartPaintChecks.h` (a painted chart
    of the report: `chartPaintDifference()`, `chartLayoutProblem()`), `PdfReadback.h` (`PdfReadback::read()`: a PDF's
    pages, boxes, information, viewer preferences, fonts and picture count, not what is drawn) and `HandMadePdf.h`
    (small PDFs, whole or damaged), the print dialogs' `dialogs/print/PrintDialogPins.h` (the family `print-dialog`:
    the pins, and a tree's rows, a selection and settings in their lines) and `MonteCarloReportOptionsPins.h`
    (`monte-carlo-report-options`, with `monteCarloReportResult()`, a result made by hand), `tree/TreeViewMouse.h`,
    `exit/FromScratchScenario.h`, `plot/PlotReadback.h` (a plot's series, axes and drawn texts, without pixels; from
    Milestone 7 also bars, boxes, a scatter series' sizes, colours and colour values, the colour scale, shaded spans,
    rectangles, the annotations' legend names, an axis' categories and home range, the aspect ratio and the plot's
    setup: `readSeriesStyle()`, `readBars()`, `readBox()`, `readScatter()`, `readColorScale()`, `readShadedSpans()`,
    `readRects()`, `readAxisScale()`, `readPlotSetup()`),
    `plot/CAPlotGoldenChecks.h` (`compareCAPlotChart()`: a drawn component analysis plot against `ca-plots.json`,
    its model, chart and readout) and `CAPlotTestSupport.h` (`CASweptDesign`, `caThreeRows()`,
    `caThreeRowsModel()`: a hand-made sweep), `dialogs/componentanalysis/ComponentAnalysisTestSupport.h`
    (`CADesignView`: a design and its RocketPanel for a component analysis dialog, `makeDialog()`;
    `caEstesAlphaIIIDocument()`, `caSimpleModelRocketDocument()`), the custom expressions'
    `dialogs/customexpression/CustomExpressionDialogTestSupport.h` (`builderProbeDocument()`, the probe
    `expression-builder`'s design with two expressions; `selectorColumnTexts()`, `selectorTexts()`,
    `selectSelectorRow()`; `designWithExpressions()` and `CustomExpressionsWindow`, a design window over the test
    services with its custom expressions dialog, the design's change events counted) and
    `CustomExpressionColumnChecks.h` (`altitudeExpression()`, `altitudeExpressionProblem()`: a run's custom expression
    column against the flight's altitude, row by row; every custom expression of a test has a symbol of its own, as
    its type goes into the process-wide flight data type registry), the extensions'
    `dialogs/extension/ExtensionConfiguratorTestSupport.h` (`ConfiguratorSimulation`, `configurationWalk()`,
    `numberRowOf()`, `countRowOf()`, `sameConfiguration()`), `dialogs/simulation/SimulationExtensionMenuTestSupport.h`
    (`ExtensionsTab`, `menuWalk()`, `withoutScriptsSubmenu()`, `menuItem()`, `configText()`, `ConfiguratorDialogLog`)
    and `SimulationExtensionMenuPins.h` (the probe `extension-menu`), the optimizer's
    `dialogs/optimization/OptimizationTestSupport.h` (`loadOptimizationExample()` and `loadOptimizationDesign()`: an
    example as the Rocket optimization dialog sees it, its working copy and its modifiers; `optimizationModifierOf()`;
    `optimizationDialogWalk()` and `optimizationPinWalk()`: the dialog against the `optimizer` pins' walk; a run
    heard from its worker's signals as the goldens take it: `OptimizationRunRecord`, `hearOptimizationRun()`,
    `turnUntilTheOptimizationEnds()`), `OptimizationDialogWindows.h` (`OptimizationWindowTest`: an example through
    File > Open with Tools > Rocket optimization answered by `OptimizationRequests` over the windows, `openDesign()`,
    `openExample()` with `OptimizationWindowOptions` (the executor, the estimate, the settings dialog),
    `openTheDialog()`; `goldenOptimumValues()`, `goldenCurrentValues()`, `chosenModifierValuesIn()`,
    `savedOptimizationPathText()`), `OptimizationDialogInput.h` (a golden
    case set up in the dialog as a user does: `setUpTheGoldenCaseAsAUser()`, `startTheRunAsAUser()`) and
    `OptimizationSavePathPins.h` (the probe `optimization-save-path`: OpenRocket's own Save path files), the Monte
    Carlo GUI's `dialogs/simulation/MonteCarloMetricsTestSupport.h` (hand-made results, `goldenMetricsResult()`) and
    `LandingDispersionPinChecks.h` (`monteCarloDialogWalk()`, `landingDispersionSetupMatchesPins()`,
    `landingDispersionResultsMatchPins()`: a Monte Carlo dialog against the `landing-dispersion` pins),
    `EndingExtension.h` (an extension that ends a chosen trajectory by a failure, a cancel or a `BugError`),
    `UnreadableExtension.h` (one whose configuration cannot be read once the test says) and
    `FaultyExecutor.h` (an executor that refuses one job, or reports its end twice),
    `flightconfig/FlightConfigurationTabSupport.h` (the tab in a window of its own),
    `binding/PresetTestSupport.h`, `dialogs/motor/MotorChooserTestSupport.h`,
    `dialogs/preset/PresetTableTestSupport.h`; for the simulations `SimulationRunTestSupport.h`
    (`ExampleDesign`: an example loaded with what its runs need; run requests, listeners that act at a step or
    fail a run, a frozen sample clock), `util/KeyTranslator.h`, `MarkingTranslator.h` (`InstalledMarkingTranslator`:
    every text of `tr()` comes as "[text]", so that one shown without it is found),
    `dialogs/simulation/SimulationDialogWalk.h` (a panel or dialog as the Java probes walk it,
    `expectSameLines()`), `WindEditorTranscript.h`, `SimulationDialogPins.h` and `SimulationDialogPinChecks.h`
    (the settings dialog against the `simulation-dialog` pins), `simulation/SimulationTableTestSupport.h` (an
    example's table under a model tester), `SimulationTablePins.h` and `SimulationTablePinChecks.h` (the table,
    the tab's actions and menus against the `simulation-table` pins), `figure/RocketInfoFlightPins.h` and
    `RocketInfoFlightPinChecks.h` (the flight block), `plot/SimulationPlotGoldenChecks.h` (a simulation plot
    against the core's plot goldens), `dialogs/plot/PlotDialogTestSupport.h`, `PlotPanelTestSupport.h`,
    `exit/OpenDesigns.h` (the 66 designs of the open-design exits, loaded as they load them), `OpenDesignWindows.h`
    (windows opened through File > Open, `openThroughFileOpen()`, or File > Import > RockSim,
    `openThroughFileImport()`; `sizeFigureHolder()` and `figureSizeOf()`: a design view's figure holder sized as a
    user sizes the window), `ScenarioInput.h` (what the scenario drivers do with the widgets as a user
    does: `click()`, `showTab()`, `bringIntoView()`, `typeText()`, `typeValue()`, `setChecked()`,
    `chooseComboItem()`, ...), `SimulationsScenario.h` (the simulations scenario's driver; `simulationsTabState()`,
    the tab as the records hold it; the virtuals `settingsDialogState()` and `extensionEdit()`, which a driver of
    version 6 overrides), `SimulationsPrompts.h` (answers queued for the tab's questions, each given in
    QtRocket's own dialog), `DesignTabScenario.h` (the Design tab scenario's driver, on `SimulationsScenario`;
    `designTabState()`), `DesignTabPrompts.h` (its questions: the scale, custom material, decal selection and
    overwrite dialogs, the yes/no questions and the messages answered in QtRocket's own, the colour and file
    choosers observed and scripted), `DesignView3DScenario.h` (the design view scenario's driver, on
    `DesignTabScenario`; `designViewState()`, the design view as the records of version 5 hold it), `InteropSaves.h`
    (where the interop writers save), `OpenDesignAppearanceChecks.h` (a design's Appearance tabs and same-colour
    selections against the pins), `OpenDesignDecalChecks.h` (its decal images; `exportEveryDecal()` through Save
    decal images), `DesignTabChecklist.h` (`designTabNewDesign()`, QtRocket's walk of a surface, `checkSurface()`
    against the `design-tab` inventory), `DesignTabChecklistTables.h` (what is absent or changed, and why), and
    Milestone 7's `AnalysisExitSupport.h` (what the analysis tools' exits and interop writers share:
    `AnalysisExitServices` with `AnalysisExitOptions`, the services of an exit's windows with a
    `ManualSimulationExecutor`, the program's extensions over a `CapturingExtensionOutput`, and
    `SettingsOnlySimulationDialogs`; `MonteCarloSimulationDialogs`, the Monte Carlo and print exits';
    `RunDialogWithSafetyNet`, `settingsSession()`, `chooseExtensionMenuItem()`),
    `InteropApplication.h` (QtRocket started as `main()` starts it, for an interop writer: `openThroughTheMenu()`,
    `importThroughTheMenu()`, `saveAs()`, `exportRockSim()`, `waitUntilTheExecutorIsIdle()`),
    `AnalysisToolsScenario.h` (the scenario `analysis-tools`' driver, schema version 6, on `DesignTabScenario`; it
    refuses what the tool refuses, as `AnalysisToolsScenarioTest` checks, and checks each edit of the extensions for
    its change events, QtRocket's fix of OpenRocket bug 136; `analysisToolsState()`, what the analysis tools leave as
    the records of version 6 hold it, and its dialogs' `customExpressionsState()`, `builderState()`,
    `selectorState()`, `configuratorState()`, `extensionsPanelState()`, `landingDispersionState()`,
    `componentAnalysisState()` and `optimizationState()`), the pin checks `ComponentAnalysisDialogPinChecks.h`,
    `CustomExpressionsDialogPinChecks.h` and `SimulationExtensionsDialogPinChecks.h` (a dialog against its family's
    pins) and Milestone 8's `PrintExitSupport.h` (the print exits' fixture `PrintExitTest`: what a user does in the
    print flow, `expectAWayOut()`, a click that ends without a print; `printExitDesigns()`, the designs of the print
    goldens; one whose simulations are outdated or without data is named in `printedWithoutUpdate()`)
  - and the `*Support.h`, `*Pins.h`, `*PinChecks.h` and `*Transcript.h` headers beside each subsystem's or area's
    tests. A header of `tests/gui/` never has the relative path of one of `tests/core/` (`print/X.h`): the GUI's tests
    include from both directories
  - the bundled motor and preset databases are read once per test process (the presets take a second and a
    half, several under ASan), never per test; only the tests that start the application as `main()` does
    (`app/`, `exit/`) read them for each `ApplicationContext` (the presets only when a test asks for them);
    models, choosers and `QAbstractItemModelTester` take the small ones
- `tests/data/`: test fixtures (`ork/`, `motors/`, `csv/`, `cli/`, `fin-images/`, `decals/`, `rkt/`: OpenRocket's
  ten RockSim test files and its export's `apocdecals.rkt`, byte for byte, ...) and `goldens/`,
  OpenRocket's results for the 16 examples and the 13 test rockets (generated; never edited by hand), with the GUI
  reference's scenarios `goldens/gui/from-scratch/`, `flight-configurations/`, `multi-stage/`, `simulations/`,
  `design-tab-edits/`, `design-view-3d/` and `analysis-tools/` (each `scenario.json`, the input, is written by hand;
  `design-tab-edits/decals/` holds copies of the images its textures choose, `design-view-3d/decals/` and
  `analysis-tools/decals/` copies of those, placed by hand), `goldens/analysis/` (Milestone 7's analysis goldens,
  `tools/openrocket-analysis`), `goldens/custom-expressions/` (the custom expressions' replay goldens),
  `goldens/rocksim-<file>/` (the RockSim imports of `rkt/`), `goldens/interchange/` (Milestone 8's interchange
  goldens, `svg-export/` and `rocksim-export/`, `tools/openrocket-interchange`; kept byte for byte, `-text` in its
  `.gitattributes`) and `goldens/print/` (Milestone 8's print goldens, `print-templates/`, `print-report/` and
  `monte-carlo-report/`, `tools/openrocket-print`)
- `data/`: the shipped data, installed to `share/QtRocket/`: `motors/initial_motors.db` (OpenRocket's motor
  database) with `metadata.json` (its version), `components/` (the bundled presets, byte for byte: `database/`,
  the Apache-2.0 openrocket-database, and `internal/`, OpenRocket's legacy files), `examples/*.ork` (OpenRocket's 16
  example designs) and `fonts/dejavu/` (the printed pages' fonts, with their LICENSE and README, each byte for byte:
  DejaVu Serif, the reports', as OpenRocket ships it, from which the core reads the widths of their texts, and DejaVu
  Sans, the templates' and the charts', from the fonts' own release)
- `tools/`: the Java programs that write the generated data, mostly from OpenRocket's compiled classes, each with
  a README that says how to run it; never built by CMake or CI. A script that starts OpenRocket's Swing under
  `xvfb-run` gives the display `-dpi 96`: FlatLaf sizes the UI font by it, and Xvfb's default differs between
  systems. `openrocket-goldens/` (`tests/data/goldens/`; its
  `figure-pins/`: the core's figure pin tables; the input kind `rocksim`, `goldens/rocksim-<file>/`:
  OpenRocket's import of `tests/data/rkt/`'s files, its warnings, design and re-save, with QtRocket's fix of bug 221
  as a tool fix, the manifest's `rocksim.toolFixes`; `generate.sh` and `interop.sh` start OpenRocket's Gradle unless
  `OPENROCKET_CLASSPATH` holds the class path of an OpenRocket built from the checkout's commit
  (`harness_classpath.sh`); `figure-pins/generate.sh`, `motors/dump-motors.sh` and
  `openrocket-gui-reference/generate.sh` always start it), `openrocket-test-documents/` (`goldens/test-documents/`),
  `openrocket-gui-reference/` (`goldens/gui/<scenario>/`, the exit scenarios; schema version 3, the scenario
  `simulations`, adds the Flight simulations tab, version 4, the scenario `design-tab-edits`, the Design tab's
  dialogs, version 5, the scenario `design-view-3d`, the design view's 3D views with OpenRocket's own live 3D view
  under xvfb (LWJGL on Mesa's llvmpipe), View settings' 3D settings and the Graphics page, version 6, the scenario
  `analysis-tools`, on version 4's design view, the custom expressions dialog, the simulation extensions, the Monte
  Carlo settings, the component analysis' conditions and a stability optimization with Apply; its `near-ties/`
  (`check.sh [--check]`: the near-tie check of the scenarios' optimizations, `ScenarioCase` on
  `tools/openrocket-analysis`' optimizer sources, a case file `<scenario>.json` checked against the scenario and its
  committed output `<scenario>.txt`);
  `goldens/gui/design-tab/` is the `design-tab` pins family's), `openrocket-gui-pins/` (the GUI tests'
  pin tables, one subdirectory per family; the family `optimizer`, `goldens/gui/optimizer/optimizer.json`, applies
  QtRocket's fix of OpenRocket bug 167; `component-analysis` (its numbers checked against the core's goldens),
  `custom-expressions` (a directory: the table beside three designs OpenRocket saved), `simulation-extensions` (with
  QtRocket's fixes of bugs 136, 139 and 140), `landing-dispersion` (its results probe runs `openrocket-analysis`'
  monte-carlo cases again, their CSV checked against the goldens'), `svg-options-dialog` (OpenRocket's SVG options
  dialog over an example, its stored options and offered components checked against the svg-export goldens),
  `print-dialog` (its "Print or export" and "Print settings" dialogs and the trees of the examples, each as OpenRocket
  has it and with the fixes of bugs 246-249 and 251) and `monte-carlo-report-options` (its choice of the Monte Carlo
  report's simulations); `optimizer/probe/OptimizerEnvironment.java` is compiled by the last four too:
  `generate.sh --check` of the five after a change), `openrocket-panel-pins/` (the configuration panels' pins),
  `openrocket-component-factory/` (`tests/data/component-factory/`), `openrocket-expression-parser/`
  (`src/util/ExpressionParserTables.h` and its parity cases; part `custom`: the custom expressions' parity table and
  `goldens/custom-expressions/`), `openrocket-analysis/` (`tests/data/goldens/analysis/<family>/`, Milestone 7's
  analysis goldens: the families `component-analysis`, `optimizer` (OpenRocket's rocket optimizer run as its dialog
  runs it on 8 cases of the examples, their paths and lazy evaluation lists, each case's decisions replayed and near
  ties refused) and `monte-carlo` (OpenRocket's landing-dispersion analysis, `MonteCarloSimulationRunner`, on 4 cases
  at the stable step: its samples, trajectories, statistics and CSV, compared run by run; a case whose trajectories
  QtRocket cannot fly alike is refused, rules E and T and bug 158); outside GoldenDumper, whose UUID sequence stays;
  `generate.sh [--check] [family]`; its `shared/` sources are compiled by `openrocket-interchange` too, `shared/` and
  `monte-carlo/` by `openrocket-print`'s `monte-carlo-report` and gui-pins' `landing-dispersion`, and
  `AnalysisEnvironment` by `openrocket-plots`: a change there is followed by their `--check`),
  `openrocket-interchange/` (`tests/data/goldens/interchange/<family>/`, Milestone 8's interchange goldens: the
  family `svg-export`, OpenRocket's SVG parts export of the 16 examples and of two synthetic designs it saved,
  settled, with QtRocket's fixes of bugs 187-189 as tool fixes of `SvgPartsSheet`, which without them writes
  `SVGRocketPartsExporter`'s own bytes, and the family `rocksim-export`, OpenRocket's RockSim export of the 16
  examples, of four synthetic designs and of data transfer objects made by hand (`text-rules`), each with what
  OpenRocket's own import makes of it, QtRocket's fixes (bug 183's among them) as switches of
  `rocksim-export/fixes.py`; it compiles `openrocket-analysis`' `shared/` sources and gui-pins' `DeterministicUuids`,
  so a change there is followed by its `--check`; `generate.sh [--check] [family]`: name the family to write, as a bare
  run also rewrites svg-export's manifest, which names the JDK's patch release),
  `openrocket-print/` (`tests/data/goldens/print/<family>/`, Milestone 8's print goldens: the family
  `print-templates`, every template of the 16 examples and of 7 synthetic designs OpenRocket saved, its size,
  fields and drawing, the page layouts and the rule, with QtRocket's fixes of bugs 192-198 and 209 as tool fixes
  (copies of OpenRocket's printables edited by `print-templates/fixes.py` behind switches); the family `print-report`,
  its design report and parts detail of the examples and of synthetic designs, every text, line and picture read back
  from the PDF iText wrote (`shared/PdfReadBack.java`), and the family `monte-carlo-report`, its Monte Carlo report
  over analyses flown and results made by hand, with what its JFreeChart charts hold, each with its own `fixes.py`;
  `generate.sh [--check] [family]`; its own `probes/`, `run.sh <probe>`: `print-foundation`, `affine-transform`,
  `part-templates`, `fin-marking-guide`, whose `gen_pins.py --check` compares `FinMarkingGuidePins.h`,
  `report-layout`, iText's layout of paragraphs, tables and pictures, case by case, and `number-axis-ticks`,
  JFreeChart's ticks of the Monte Carlo report's charts), `openrocket-fin-import/` (`tests/data/fin-images/`),
  `openrocket-motor-chooser/` (the core's pins of `motor/chooser/` and MotorCorrelation),
  `openrocket-collation/` (`src/util/JavaCollationTables.h`, JDK 17's en_US collator, and its pins),
  `openrocket-plots/` (`tests/data/goldens/plots/`, the core's plot goldens and the M7 chart pins
  `m7-chart-pins.json`, JFreeChart's, and the component analysis plots `ca-plots.json`, of CAPlotsProbe on
  openrocket-analysis' AnalysisEnvironment; `generate.sh --check` compares),
  `openrocket-probes/` (probes whose output tests pin by hand, with what they printed; `run.sh <probe>` compares;
  `extension-flights` also generates `SimpleRocketExtensionFlightPins.h`, its `gen_flight_pins.py --check` compares),
  `qt-notices/` (Python, no OpenRocket: Qt's third-party notices, `packaging/licenses/QT-THIRD-PARTY-NOTICES.txt`)
- `cmake/ProjectOptions.cmake`: `QtRocket_configure_target()` (warnings, sanitizers, coverage, tidy),
  `QtRocket_configure_qt_target()` and `QtRocket_automoc_follows_sources()`;
  `cmake/Dependencies.cmake`: third-party libraries via FetchContent (pugixml, minizip-ng with zlib, SQLite,
  fast_float; GoogleTest and nlohmann_json for the tests only; with the GUI, Qt's lookup and rocketplot)

## Layers
The subsystems of `QtRocket_core`, in the order of `src/CMakeLists.txt`; each includes only those before it: `util` →
`unit` → `logging` → `preferences` → `material` → `motor` → `rocket` → `models` → `mass` → `aero` → `simulation` (its
subdirectories, `customexpression/` and `montecarlo/` among them, are part of it) → `componentanalysis` (OpenRocket's
component analysis: its parameters, sweep and tables, on `aero/` and `mass/`, its values in `DataBranch`es keyed by
component ids) → `document` → `optimization` (OpenRocket's optimizer, which works on a copy of a document) → `file` →
`figure` (the Qt-free 2D figure geometry) → `figure3d` (the Qt-free part of the 3D view: its math, meshes, scene,
camera, picking, materials and settings; the GUI area `figure3d` draws them with OpenGL) → `plot` (the Qt-free models
of the plots and charts: axes, presets, series, events; the component analysis', Monte Carlo's and the optimizer's
charts too) → `print` (Print design info, Qt-free: paper, print units and settings, the templates and the reports as
lists of drawing items in PDF points, and their page layout; the GUI area `print` paints them into a PDF). `cli/` sits
on top of the core, and so does the GUI (its own order: section GUI). So `rocket/` never includes `aero/`, `mass/` or
`simulation/`, `simulation/` never includes `componentanalysis/` or `document/`, `componentanalysis/` never includes
`document/`, `document/` never includes `optimization/` or `file/`, `figure/` never includes `figure3d/`, and nothing
before `print/` includes it (`preferences/` keeps the print settings' keys by their names). The comment in
`src/CMakeLists.txt` explains where this order differs from OpenRocket's packages. The test `lint.layers`
(`cmake/CheckLayers.cmake`) checks both orders, that an include names its subsystem (never `../`) and the
boundaries of OpenGL and QPdfWriter (section GUI); a new subsystem or area is added there too.

## Conventions
- Headers are `.h` (never `.hpp`) and use `#pragma once`
- One class per file, named exactly after the class, including capitalization: `class BodyTube` lives in
  `include/QtRocket/rocket/BodyTube.h` and `src/rocket/BodyTube.cpp`, and its tests in
  `tests/core/rocket/BodyTubeTests.cpp`. Tests that are not about one class: `lower_snake_case_tests.cpp`
- Code lives in `namespace QtRocket` (test helpers in `QtRocket::Test`); project includes use quotes and the
  subsystem: `#include "QtRocket/rocket/BodyTube.h"`
- Every new target must call `QtRocket_configure_target(<target>)` (a Qt target
  `QtRocket_configure_qt_target(<target>)`)
- New source files go into their `src/<subsystem>/CMakeLists.txt`, new tests into `tests/core/CMakeLists.txt`
  (grouped by subsystem in the order of `src/`); keep each list alphabetical, ignoring case
- The core is Qt-free: no Qt header or `Q*` type in `include/` or `src/`. Qt code lives only in `gui/`
- Errors: a recoverable failure (parsing, loading, I/O, the motor database, the command line) is a `Result<T>`
  (`std::expected<T, Error>`, `util/Error.h`). Loaders and savers return a `Result` and collect warnings; they never
  throw. A broken invariant is a programming error: a `BugError` (`util/BugError.h`, a `std::logic_error`) through
  `QTROCKET_ASSERT`, `bug()` or `QTROCKET_UNREACHABLE()`, never caught by the core (but by `SimulationRun::run()`
  and the `SimulationRunner`'s workers, which hand it to the owning thread as an `exception_ptr`); never throw a plain
  `std::logic_error`. A simulation abort is a `FlightEvent` (`SIM_ABORT`), and the `SimulationException` family
  (`simulation/exception/`) is the only exception that crosses the simulation loop
- No owning raw pointers and no raw `new`/`delete`: the component tree owns its children with `std::unique_ptr`;
  observers hold raw pointers (the GUI's Qt objects: `makeChild()`, section GUI)
- Threads: a `Rocket`, `OpenRocketDocument` or `Simulation` belongs to one thread. A simulation runs on another
  thread only as a `Simulation::duplicateForIndependentSimulation()` (made on the owning thread; it owns its copy
  of the rocket) and hands its `FlightData` back by value: a `SimulationRun` (made on the owning thread, run on a
  `SimulationRunner`'s worker) and `Simulation::adoptRun()` on the owning thread; a loaded motor database is
  immutable and shared. A custom expression is compiled on the owning thread from value copies
  (`CompiledCustomExpression`; NaN for every failure) and evaluated const on workers, through a fresh
  `CustomExpressionSimulationListener` per run (the run dialog's `util/SimulationBatch`, one per run,
  `expressionListener()`; the design view's estimate `figure/BackgroundSimulation`, one per job; `QtRocket_cli
  simulate`); an edit of the expressions starts no estimate, as in OpenRocket. A landing-dispersion analysis is a
  `simulation/montecarlo/MonteCarloAnalysis`, made on the owning thread (one template duplicate, every sample drawn or
  given up front, unsafe extensions refused) and without a thread of its own: its driver (the GUI's
  `dialogs/simulation/MonteCarloAnalysisDriver`, on the services' executor) keeps at most
  `MonteCarloAnalysis::maxJobsInFlight(threads)` jobs out (8 per thread), runs each `nextJob()`'s `SimulationRun` (the
  duplicate's options set by `MonteCarloTrajectory::applySampledOptions()`) with the job's `extraListeners()` (a fresh
  `MonteCarloVariationListener` holding the run's immutable `MonteCarloSample`), never adopts it, and hands every
  ended job back with `complete()` on the owning thread, which keeps the trajectory's result
  (`MonteCarloTrajectory::extractRunResult()`) and drops its `FlightData`; the driver handles the end once (in the
  callback whose `complete()` ended it) and takes the result with `takeResult()`. `runOn(SimulationRunner&)` is that
  driver for the core's tests and goldens (a runner without other jobs). The simulation extensions that report
  (PrintSimulation, StopSimulation, CSVSave) write through `simulation/extension/SimulationExtensionOutput` (a
  thread-safe line sink and a CSV directory): the program's `SimulationExtensionRegistry::bundled()` gives
  `standard()` (the standard output and the current directory, as OpenRocket), the registries of `TestGuiServices` and
  of the core's test environments `bundled(SimulationExtensionOutput::quiet())` (no lines, no CSV directory) and the
  extensions' own tests a `CapturingExtensionOutput`; no test writes to the standard output or the current directory
  (`app/ApplicationContext` takes the extensions' `SimulationExtensionOutput` as a defaulted constructor argument, the
  program's `standard()`: a test whose windows fly a reporting extension gives it `quiet()` or a
  `CapturingExtensionOutput`).
  CSVSave creates its `simulation-NNN.csv` exclusively in the output's CSV directory; a file it cannot create is a
  flight warning (OpenRocket bug 141). The optimizer's searches (`optimization/FunctionOptimizer`:
  `MultidirectionalSearchOptimizer`, `GoldenSectionSearchOptimizer`) are resumable state machines without a thread
  of their own: `start()`, then `advance(controller)` until it is no longer WAITING, evaluating `neededPoints()` and
  calling `supplyValue()` between calls (the GUI's driver on the GUI thread, its flights through the executor;
  `SynchronousOptimizationDriver` in the core's tests and goldens); the controller may `stop()` or `fail()` the run
  from `stepTaken()`, which takes effect when it returns. Evaluation is lazy, only the points the search waits for,
  so a run is deterministic. A rocket optimization's flights are `SimulationRun`s of
  `RocketOptimizationFunction::prepare()`'s copies, run with fresh `flightListeners()` and read back by `finish()`
  on the owning thread; its base is a frozen `duplicateForIndependentSimulation()` that nothing changes during a
  run, and its working copy is `OpenRocketDocument::copy()` (OpenRocket bug 162: only the copy hears its
  simulations, never the copied document, and their `getDocument()` stays the copied document, which nothing
  follows). After a change to `simulation/` or to the rocket's copies, also run `cmake --workflow --preset tsan`
- Expressions: `util/Exp4jExpressionBuilder` (with `Exp4jCalculable`, `Exp4jVariable`, `Exp4jCustomFunction`) is
  OpenRocket's exp4j, shared by `util/ExpressionParser` and the custom expressions (the fixes of OpenRocket bugs
  142, 143 and 156 are its options, which ExpressionParser leaves off); `util/ArrayUtils` is OpenRocket's, bit
  for bit. The user's edits of a design's custom expressions go through `OpenRocketDocument::
  setCustomExpressions()` (or `importCustomExpressions()`, `removeCustomExpression()`): a change event of the
  document, not undoable (OpenRocket bug 151); `getCustomExpressions()` is read-only and `addCustomExpression()`
  is the loader's (no event)
- Extensions: a change of a simulation's extension list or of an extension's configuration is followed by
  `Simulation::notifyExtensionsChanged()` (OpenRocket bug 136: the record of a run keeps a
  `simulation/extension/SimulationExtensionSnapshot` of the extensions, id and Config, and `getStatus()` finds the
  data OUTDATED when they differ; the Monte Carlo cache's snapshot too); `Simulation::loadFrom()` clones the
  extensions (bug 137); OpenRocketLoader takes the snapshot again after `documentLoaded()`
  (`syncSimulatedExtensions()`), so a design opens with its saved statuses
- Random numbers: the wind turbulence and the Monte Carlo sampler draw from `util/GaussianRandom` (decisions D12
  and U-M7-2), never from `util/JavaRandom` (only the stepper's jitter, as OpenRocket's) or libm; where bits must
  match on every platform, `GaussianRandom::strictLog()` and `strictExpm1()` (fdlibm transcriptions), never
  `std::log` or `std::expm1`. QtRocket's Monte Carlo draws are defined by the rules in
  `simulation/montecarlo/MonteCarloSampler.h` and pinned by SHA-256 digests (`MonteCarloSamplerTests`, the probe
  `monte-carlo-sampler`); a seed gives other samples than OpenRocket's. A simulation's landing-dispersion settings
  are `simulation/montecarlo/MonteCarloSettings` (`Simulation::getLandingDispersionSettings()`; made by its
  Builder from the caller's seed, `build()` returns a `Result`; `UncertaintySpec::create()`,
  `isDistributionAvailable()`, `MonteCarloSampler::drawSamples()`, `MonteCarloSample::nominal()`), read and
  written as OpenRocket does (U-M7-3)
- Optimizer: its modifiers name components by id and kind (`SimulationModifier::getRelatedComponent()`) and look
  them up in each evaluation copy (`Rocket::findComponent()`); a modifier kind is a `ComponentModifierDefinition`
  (function pointers, no reflection). A design's modifiers come from `optimization/DefaultSimulationModifierService`
  (OpenRocket's table by exact `ComponentKind`, `SimulationModifierDefinitions`, plus the conditional kinds through
  `dynamic_cast`) and its parameters from `DefaultOptimizableParameterService`; both are static, with no
  ServiceLoader
- Interchange (Milestone 8): a RockSim design (`.rkt`) loads through `GeneralRocketLoader` into
  `file/rocksim/RockSimLoader` (OpenRocket's handler tree on the non-template `BaseHandler`, a handler owning its
  component until it is attached; the `.ork` loader's bounds, its rule for numbers (NaN and infinities refused) and
  its decal rule, `AppearanceHandler::readableImage()`, with `RockSimAttachmentFactory` for a design in an archive,
  bug 178; `RockSimLoader.h` lists the bugs of OpenRocket's import it fixes: 173-179, 204-207, 221, 261, 262 and 264).
  `GeneralRocketSaver` writes one for storage options of the type `StorageOptions::FileType::ROCKSIM`, a
  plain text without an archive (give it options of the export's own: the document's say what the next Save writes),
  through `file/rocksim/export/RockSimSaver` (static: `marshalToRockSim()`, `estimateFileSize()`): a copy of the
  rocket becomes data transfer objects (`<Class>Dto` for Java's `<Class>DTO`), which share a `RockSimExportContext`
  (serial numbers by component id, the warnings) and which `RockSimXmlWriter` writes as JAXB does (Double.toString()
  with INF, -INF and NaN, LF; whoever writes numbers as one text names them, `noteNumbers()`). What the export cannot
  hold (components, motors, mass and CG overrides; a Cd override goes without a word, as in OpenRocket), and what the
  loaders would refuse (OpenRocketSaver's bounds and texts), is a warning of the save, `getWarnings()`; but for what
  `rocksim-export/fixes.py` fixes, a value OpenRocket writes wrongly into a file that still opens is kept, stated
  where it is written and pinned. `MotorMount::setMotorConfig()` fires no event: a test
  that sets a motor updates the flight configuration before it exports. The SVG parts export is the core's
  `file/svg/SvgRocketPartsExporter` (OpenRocket's Swing
  `SVGRocketPartsExporter`: `collectExportableComponents()`, `collectParts()`, ids in and out, `buildSheet()`,
  `exportText()`, `exportTo()`, `exportsAnyPart()`, bug 191's rule) over `SvgBuilder` (the JDK 17 serializer's text by
  hand: attributes alphabetical, `Strings::formatFixed(v, 3)`, LF on every platform) and `SvgExportOptions` (the 8 SVG
  preferences as a value)
- Printing (Milestone 8): the subsystem `print` makes each template and each report a list of `PrintItem`s in PDF
  points (Java's Graphics2D calls; `PrintStroke` its BasicStroke), and `TemplatePrintPlan` the PDF's pages in
  PrintController's order: the templates on `PageFitLayout` and `PageTiling` (vector tiles) and, made from
  `ReportInputs` (`simulationsUpdated`: the caller asked every simulation for its `getStatus()` and ran what was out
  of date; one that cannot run is then left out with its old data), the reports as pages of the kind `REPORT`. The
  reports are values, laid out by a `create()` that returns a `Result`: `DesignReport`, `PartsDetail` and
  `MonteCarloReportModel` with its `MonteCarloReportCharts` (over the results dialog's plot models), on
  `ReportParagraph`, `ReportTable` and `ReportFlow` (iText 5.5.13.3's rules, held to the probe `report-layout`) with
  the widths of `ReportTextMeasurer::forFont()` over `ReportFontMetrics` (`kBundledFontPath`, DejaVu Serif). Their
  labels are `*Texts` structs with OpenRocket's English as defaults, for the GUI's `tr()`. Making a plan changes
  nothing of the design (statuses, active stages, ModIds, the saved flag; no event). The GUI's area `print` paints the
  items into a PDF, and its `dialogs/print/` ask what to print (section GUI)
- Port OpenRocket faithfully: read the Java source line by line, never work from memory. A ported JUnit test keeps
  its expectations and tolerances and names its Java original in a comment (`Port of ...`); never loosen or drop an
  assertion to make a test pass. A deliberate difference from OpenRocket is documented where it is made; one of the
  GUI that a user can notice also goes into `docs/gui-differences.md`. An OpenRocket bug the user decided to fix
  keeps its number there ("bug 6": the source's comments give the number); one found while porting that crashes,
  hangs or loses a change may be fixed too, documented where it is made and listed there under "More OpenRocket
  bugs, found while porting"
- Golden tests: a GoogleTest suite whose name contains `Golden` gets the ctest label `golden`, whatever its file
  and in both test executables (the comparisons are mostly in `*_golden_tests.cpp`; the CLI's milestone run
  `cli.milestone` carries it too). Re-run `ctest --preset clang-debug -L golden` after any change to `aero/`,
  `mass/`, `simulation/`, `componentanalysis/`, `optimization/`, the geometry of `rocket/`, `file/`, `figure/` or
  `print/` (the port `GoldenSectionSearchOptimizer` carries the label by its name too). Golden data and generated
  test tables change only through their generators
- Tests are deterministic and leave no process-wide state behind (default units, the flight data type registry,
  shared preferences, the current directory). An optional measurement or a tool run by hand is a `DISABLED_` test
- Plots come from rocketplot by FetchContent at tag `v0.8.0` (only with the GUI), with `SYSTEM` and without
  `EXCLUDE_FROM_ALL` (which would drop its licence files' install rules); `ROCKETPLOT_SANITIZERS` is set from
  `QTROCKET_SANITIZERS` before `FetchContent_MakeAvailable`, and the `asan`, `tsan` and `coverage` presets set
  `FETCHCONTENT_TRY_FIND_PACKAGE_MODE=NEVER` (an installed rocketplot has no sanitizer instrumentation)

## GUI
Qt 6 Widgets, Qt 6.12.1 or newer on every platform (Core, Gui, Widgets, Svg, OpenGL, OpenGLWidgets; Test for the
tests; `cmake/Dependencies.cmake` names an older Qt it finds and says what to install). The option
`QTROCKET_BUILD_GUI` (ON, with Qt required) builds it; `-DQTROCKET_BUILD_GUI=OFF` builds the core and the CLI alone.
- Areas of `gui/`, in include order (each includes only those before it, and any subsystem of the core):
  `util` → `settings` → `binding` → `widgets` → `plot` → `tree` → `figure3d` (the 3D view: OpenGL, its renderer
  and the widget, Milestone 6) → `figure` (whose `RocketPanel` hosts the 3D view) → `print` (the printed pages' PDF) →
  `configdialog` → `dialogs` → `flightconfig` → `simulation` (the Simulations tab) → `main` → `app`, with
  `gui/main.cpp` on top. `binding/` is Qt-free (no Qt header, no other area); a lower area reaches a higher one only
  through signals or injected interfaces; the GUI never includes `QtRocket/cli/`. A subdirectory belongs to its area:
  `dialogs/motor/`, `dialogs/preset/`, `dialogs/simulation/` (the simulation settings, wind, lookup, run and export
  dialogs), `dialogs/plot/` and `dialogs/print/` are `dialogs`, so they never include the area `simulation` (the
  core's `QtRocket/simulation/` any area may). Namespace `QtRocket::Gui` (test helpers `QtRocket::Gui::Test`),
  `#include "QtRocket/gui/util/MakeChild.h"`
- Threads (simulations, from Milestone 4): no `QThreadPool`, `QtConcurrent` or `QFuture`, and no data in a queued
  functor sent from a worker (TSan cannot see the locking inside an uninstrumented Qt). Runs go through the core's
  `SimulationRunner` (`std::jthread`s, a mutex mailbox per job); the GUI thread polls the mailboxes (a `QTimer`:
  `util/PollingSimulationExecutor`, the application's executor) and adopts a result there, only while its simulation
  is still in the document and the job is current. A worker never touches a Qt object, `Guard`, or a `Simulation`,
  `Rocket` or document it does not own; destructors cancel and join. The GUI submits through
  `util/SimulationExecutor` (`GuiServices`): no callback comes from inside `submit()`, and a window (`abandonAll()`)
  or an object of shorter life (`abandon()`) abandons its jobs before the objects their callbacks capture go; a
  caller of many jobs keeps a few times `threadCount()` (the jobs run at once) submitted, never all (Monte Carlo at
  most `threadCount()*8`). A listener belongs to one live job (fresh listener objects per job, never a shared
  instance). Simulations are run for the user through `UserPrompts::runSimulations()` (`util/SimulationBatch`,
  `dialogs/simulation/SimulationRunDialog`), never from inside an executor callback or a document listener such a
  callback fires (`SimulationRunDialog::run()` throws while the executor hands over: queue it with a zero-time
  `QTimer` that has a context object). A window's design view estimate pauses while its settings or run dialog is
  open (`MainWindow::pauseBackgroundRuns()`, counted), and a run dialog takes its simulations out of the estimate
  (`RunSimulationsRequest::cancelBackgroundRuns`). The rocket optimizer's flights
  (`dialogs/optimization/OptimizationWorker`: `SimulationRun`s of `RocketOptimizationFunction::prepare()`'s copies,
  read back by `finish()`) and Monte Carlo's trajectories are submitted to the executor directly, outside
  `UserPrompts::runSimulations()`, and never adopted. The optimizer's worker drives the core's state machine on the
  GUI thread, one preparation per turn of the event loop, keeps at most `OptimizationWorker::kFlightsPerThread` times
  `threadCount()` flights submitted and supplies the values in `neededPoints()` order; its hand-overs and `done()`
  never come from inside an executor callback, `start()` or `stop()`. Monte Carlo's driver, the setup dialog's and
  the printed report's, is `dialogs/simulation/MonteCarloAnalysisDriver` (`create()`, `start()`, `cancel()`): it
  tells its owner the end once, with no job out (`ended()`: SUCCEEDED, CANCELLED, FAILED or EXCEPTION), from a
  callback of the executor or from inside `cancel()`, so nothing there opens a run dialog; what `start()` throws is
  the owner's, which may destroy the driver at any time
- Shared widgets and helpers (reuse, never duplicate): `binding/ObjectSelection` (a binding over any object with a
  change `Signal`, `PropertySource::ofObject`), `widgets/FieldValidator` (a field's warnings and errors; its popup
  is a child of the window, never a `QToolTip`), `widgets/CollapsiblePanel`, `widgets/GroupedSearchPopup` (the
  grouped, searchable popup of `MaterialComboBox` and `DataTypeComboBox`), `widgets/UnitSelector` over a bare
  `UnitGroup`, `util/FileNames` (`forceExtension()`, `canOpenForReading()`: File > Open's "File not found" rule, the
  design, RockSim, CSV, image, decal image, PNG, SVG, PDF and All Files filters), `util/WaitCursor`, `util/EnumText`'s
  `flightDataTypeText()` (a flight data type's shown name), the CSV widgets
  (`widgets/CsvOptionPanel`, `CsvExportPanel`, `FieldSeparatorComboBox`; their stored values through
  `settings/CsvOptionPreferences`; `dialogs/simulation/CsvOptionsDialog` for a save that asks for them,
  `UserPrompts::SaveFileRequest::csvOptions`), the plot rows' `widgets/DataTypeComboBox`, `ColorChooserButton` and
  `LineStyleComboBox`, `plot/DataPlot` (the base of `SimulationPlot`, for Milestone 7's plots),
  `dialogs/simulation/SimulationConfigDialog` (the settings dialog behind `util/SimulationDialogs`), the
  simulations' undoable editing `simulation/SimulationEditing` and its `SimulationClipboard` (the area
  `simulation` reaches `main/OpenRocketClipboard` only through it), `simulation/SimulationTableCsvExport` (the
  table's text, for its CSV file and Copy), `util/SimulationStatusText` (a status's shown description),
  `dialogs/simulation/TurbulenceIntensityText`, and from Milestone 5 `widgets/ThemedToggleButton` (a toggle whose
  icon greys when off), `widgets/KebabMenu` (the configuration dialog's menu button), `binding/ColorBinding`,
  `EnumBinding`'s null item ("Default style"), `ColorChooserButton::colorChosen()` (the user's choice: a refresh
  never writes), `util/ColorConversion::compositeColor()`, the colour by `ThemeColors` key of `StyledLabel`,
  `MessageList` and `DescriptionArea` (a colour fixed at construction would miss a palette change),
  `util/ThemePalettes` (QtRocket's light and dark palettes), `util/PreferencesTab` (the preferences dialog's tabs),
  `util/LicenseTexts` (the licence texts, embedded), the Appearance tab's `binding/AppearanceEditing` (its fields'
  model over a selection), `widgets/DecalListModel` and `TextureComboBox` (a design's decal images),
  `configdialog/DecalFileActions` (Select file, Delete, Create texture), `HexColorField`, `util/DecalEditor` with
  `EditorCommandLine`, `util/TextureCreationService`, `util/DesignImageReader` (the only reader of a picture inside a
  design; refuses SVG by its content), `util/TemporaryFiles` (QtRocket's own temporary folder),
  `configdialog/ConfigDialogHeaderActions` (the configuration dialog's menu, filled by
  `main/ConfigDialogRequests`), `configdialog/MaterialComboActions`, `util/DesignScaling` (a scale applied after
  `UserPrompts::askScale()`, to the selection kept as ids), `figure/DesignViewColors` (the design view's colours:
  the design's, the saved default, the theme's), `util/CaliperColors`, `figure/CaliperManager` (the calipers),
  `ScaleFigure::figureDotsPerInch()` (the figure's DPI), `figure/DesignViewImage` (the view rendered for an
  image; `pngBytes()`), `figure/DesignViewCapture` (Capture), `main/DocumentFileOperations::previewImage()` (the
  preview of a save), `settings/DecalEditorPreferences` (the graphics editor's preference) and
  `GroupedSearchPopup::addButton()` (a button below the groups); from Milestone 6 the OpenGL foundation of the area
  `figure3d` (section GUI's OpenGL bullet): `GlFunctions` (a context's `QOpenGLFunctions_3_2_Core`, `current()`,
  `defaultFramebuffer()`), `GlErrors` and `GlError` (`check()`, `beginResourceCreation()`: a `Result` with the
  error names), `ShaderProgram` (a shipped program from its resource paths, `kMainVertexShader` and the others,
  the locations bound before the link, `requireUniform()` over an injected lookup), `MainShaderUniforms`,
  `TransparencyOutputMode`, `GlMesh` (raw vertices of the 36-byte layout, 32-bit indices), `RenderTarget` (the
  scene's sRGB framebuffer, multisampled and resolved, clamped to `GL_MAX_SAMPLES`), `PostProcessTarget`,
  `FullscreenQuad` (the passes' quad and the gamma `present()`), `TextureBinder` and `TextureStateManager` (the
  shadow map always on unit 2; a target's manager outlives it), `GpuMemoryProfile` (the constrained rule,
  injected in tests), `GlSupport` (the silent probe and its verdict, `GlProbeReport`), `QtMessageHold` (Qt's
  warnings held back while something may fail noisily) and `DesktopView3DBackend` (the application's
  `View3DBackend`); the 3D view: `figure3d/View3D` (a window's GL-free 3D host behind `util/View3DSurface`, whose
  `captureFrame()` draws a frame for an image; its `startRendering()` may throw after it showed the failure
  panel: call it inside `Guard`), `SceneSynchronizer`, `SceneInteraction` with `View3DClick`,
  `View3DFailurePanel`, `RealisticRenderer` (the passes, drawn by `GlSceneWidget`), `figure/DesignViewType` (the
  view combo's entries; `RocketPanel::kViewTypes` the 2D ones, `kViewTypes3D`), `DesignViewZoomModel`,
  `View3DOverlay` (the 3D views' overlay: DesignPhysics' `RocketInfo`), `ScopedRocketInfoView` (that shared
  `RocketInfo` painted as over the other view), `View3DImage` (`capture()`: the frame with the overlay),
  `RocketPanel`'s `viewSelector()`, `figureHolder()`, `panViewButton()` and `designViewType()`,
  `CaliperManager::onSwitchTo3D()`/`onSwitchTo2D()`, `DesignViewImage::previewViewTypeOf()`/
  `filePreviewViewType()`; and `widgets/NumberSpinBox` (a spinner of doubles, which its dialog commits before OK
  and Apply: `GraphicsPreferencesPanel::commitEdits()`); from Milestone 7 `util/Icons`' Monte Carlo icon
  (`Icons::Id::SIM_DISPERSION`, its ellipses and mean in `ThemeColors`' `ICONS_DISPERSION_*`) and the expression
  builder's LEDs (`Icons::ledPixmap()`, `Icons::Led`), and `util/ThemeColors`' Monte Carlo chart colours
  (`MONTE_CARLO_*`, OpenRocket's `OR.colors.monteCarlo.*`); the charts' foundation in `plot/`:
  `plot/PlotReadout` (a chart's tool tips: the text a provider gives for where the snapping crosshair is, a point
  or another place such as a box's body; `DataPlot`'s readout is one, and a chart that is no `DataPlot` makes its
  own and stops it in its destructor; a test gives it a hook, `setHook()`, as `DataPlot::setReadoutHook()`),
  `PlotInputBindings::setReadoutOnly()` (a chart with its tool tips alone: the Monte Carlo metric charts) and
  `landingChart()`/`setLandingChart()` (the landing chart's pan and zoom, no menu), `PlotExport::exportPlot()` with
  an `ImageExport` (a sharper PNG, `scaledOptions()`, and the caller's error message; `pngRequest()`, the Monte
  Carlo "Export plot..." question); the shared widgets of Milestone 7: `widgets/UnitSelector`'s value mode
  (`UnitSelector::Display::VALUE`, Java's showValue: the binding's value with its unit, the component analysis'
  reference length and area), `widgets/IntSlider` (a count's slider over an `IntBinding`'s bounds, the counterpart
  of `ValueSlider`; both are `widgets/BasicSlider`s, Java's BasicSlider as FlatLaf moves it: a press beside the
  thumb jumps there and drags it), `widgets/DoubleCellDelegate` (a table's numbers in a unit, Java's DoubleCellEditor: a
  `UnitSpinBox` over the binding a provider gives for each cell, or Qt's line edit on the model's text; the wind
  levels', the fin points' and the optimizer's tables; a table that draws its own way derives from it),
  `widgets/HeaderToolTipTable` (a table whose header's tool tips a provider gives by model column;
  `headerToolTipAt()`) and `tree/SelectableComponentTreeView` (a component tree to pick components from by id, those
  not offered disabled, a click toggling a row, `setSelectedComponentIds()`; no drag and drop, bug 134; the component
  analysis' chooser and the SVG options dialog; `ComponentTreeDelegate` draws it through its proxy model); the plot
  configuration's editing, generic over the kind of data type (O-M7-6): `widgets/DataTypeAdapter` (what a kind's types
  show, how they group, compare and hash; `FlightDataTypeAdapter` the flight data types'), `DataTypeComboBox`,
  `dialogs/plot/PlotTypeSelector` (`addFirstLineWidget()`) and `GenericPlotPanel` (the non-template base with the
  signal and the edits, over a `TypedPlotPanel<C>` that holds the configuration `C`; `PlotPanel` the flight data
  types', `XAxisLine::NONE` the component analysis'); and the core's chart computations, which the charts take
  rather than rocketplot's own (exact against JFreeChart 1.5.6, the M7 chart pins): `plot/HistogramBins` (the
  metric histogram's bins, drawn with `addBars()`), `plot/BoxAndWhiskerStatistics` (the box plot's Tukey hinges and
  whiskers, filled into rocketplot's `BoxStatistics` by hand), `plot/NumberAxisAutoRange` (JFreeChart's automatic
  ranges, the charts' home ranges with no margins of their own), `plot/PlotToolTip` (Plot.formatTooltip(), every
  plot's point tool tips) and `PlotConfiguration`'s virtual `addPlotDataType()`/`removePlotDataType()` (per-row state
  of a subclass); the Monte Carlo charts' data, Qt-free: `plot/MonteCarloMetricPlotModel` (a metric's histogram and
  box plot: `inputOf()`, `tableMetrics()`, the bins, box, markers, home ranges with the nominal value held (OpenRocket
  bug 159), texts and tool tips, `hasChart()` false for the placeholder), `plot/LandingDispersionPlotModel` (the
  landing chart's seven series and legend flags, texts, tool tips, `homeRanges()`/`fittedRanges()`, `exportScale()`,
  `safeFileName()`) and `plot/MonteCarloChartText` (the metrics' label keys; `fill()`: Qt's %1 placeholders filled in
  the core, so that the GUI gives the models its `tr()` texts as their `Texts`); the optimization plot's
  `plot/OptimizationPlotModel` (`findEvaluation()`: Java's HashMap.get of the evaluation history); the core's
  `Strings::javaIsBlank()`/`javaIsWhitespace()` (Java's String.isBlank() and Character.isWhitespace());
  `util/DecimalFormat` groups ("#,##0.###", NumberFormat.getNumberInstance(), the exact
  path of Java's format(double); a port of a Swing NumberFormatter or MessageFormat formats "0.###" and groups
  itself, as `NumberSpinBox::valueText()`); the component analysis': the core's `plot/CAPlotConfiguration` (the
  rows' components by id, `retainValidComponentsOrRocket()`) and `plot/CAPlotModel` (its plot without Qt),
  `plot/CAPlot` (a `DataPlot` over `CAPlotModel`: a legend entry per series grouped by its legend key, the zero
  lines on both axes; `CAPlot::translator()`), `widgets/RichTextHeaderView` (a header text beginning with
  "<html>" drawn as rich text, the tables' subscripts, O-M7-18; `isRichText()`, `shownText()`),
  `widgets/CADataTypeAdapter` (the component analysis' data types for the generic plot widgets: names without
  HTML, sorted with it), `binding/DoubleBinding::setMinBinding()`/`setMaxBinding()` (bounds held weakly: two
  bindings bound to each other), `util/EnumText`'s `caDataTypeText()`, `settings/CsvOptionPreferences`' component
  analysis export (`kCAExportPanel`, the node "exportsComponentAnalysis"), and in `dialogs/componentanalysis/`
  `CAPlotDialog` (`plotTitle()`, `plotModel()` of a sweep, `showPlot()`: window-modal to the component analysis
  dialog, deleted when closed), `ComponentAnalysisDialog` (made for a window's document and RocketPanel, a child
  of the window; its `Settings`, `settings()`; closing ends it), `ComponentAnalysisGeneralPanel` (the General tab:
  `CAParameters` bound through `ObjectSelection`, Worst, one computation per pass of the event loop, the window's
  DesignPhysics CP conditions set and left set; a computation clears the tables' selection, and the window's when
  a table had one, as Java's fireTableDataChanged()), `ComponentAnalysisTableModel` with
  `ComponentAnalysisTableDelegate` (its tables, components by id), `ComponentAnalysisPlotExportPanel` (the Plot /
  Export tab: the X axis box over `Ranges` of `CADomainRange`s, kept across designs by the request file;
  `runParameterSweep()`, `doPlot()`, `doExport()`; its `Settings`), `CAPlotPanel` and `CAPlotTypeSelector` (the
  plot tab, a `TypedPlotPanel<CAPlotConfiguration>`), `CAExportPanel` (the export, on `CsvExportPanel`'s extra
  column), `CAComponentChooser` (a type's components offered now, `retainValid()`, `setChooser()`),
  `CAComponentChoice` (the names and "Select components") and `ComponentSelectionDialog` (the "Select Components"
  chooser over `tree/SelectableComponentTreeView`); the custom expressions':
  `dialogs/customexpression/ExpressionBuilderDialog` (`createExpression()`, `editExpression()`: a copy edited and
  given back, the document never changed; `pasteIntoExpression()`), its selectors `OperatorSelector` and
  `VariableSelector` (`choose()`) on `ExpressionSelectorDialog` (bug 155: nothing without a selected row),
  `SelectorRowSorter` (a JTable's TableRowSorter as a proxy: `TableSortKeys` and `JavaCollator` on the display texts;
  `toggleSortOrder()`, `connectHeader()`) and `CustomExpressionDialog` (modeless, deletes itself when closed) over
  `CustomExpressionPanel` (the rows; every edit through the document's entry points: New `importCustomExpressions()`
  of one, Edit `setCustomExpressions()` with the row replaced, Delete `removeCustomExpression()`; Import through
  `askOpenFiles()` and GeneralRocketLoader, a load failure shown as File > Open shows it, bug 154); the simulation
  extensions': the configurators of `dialogs/extension/`, `SimulationExtensionConfigurators::find()` (Air-start, Roll
  Control, Stop Simulation; none for the Java code and scripting extensions, O-M7-9) and
  `SimulationExtensionConfigurator::configure()` (a modal dialog whose edits are live; true when the configuration
  changed, and the caller then calls `Simulation::notifyExtensionsChanged()`), on
  `AbstractSimulationExtensionConfigurator` (`makeDialog()`, `extensionAs<E>()`) and
  `SimulationExtensionConfiguratorDialog` (`addNumberRow()`, `addCountRow()`, `bindings()`, `textCommitter()`; closing
  commits the pending edits and releases the bindings), and the simulation options tab's
  `dialogs/simulation/SimulationExtensionMenu` (the "Add extension" menu over `GuiServices::loadingContext()`'s
  registry: the providers' items through a `tr()` table keyed by extension id, `menuPathText()`, without the Java code
  and scripting ids, `isOffered()`; "Copy extension" made again by `updateCopyExtension()`; `extensionChosen()` hands
  out a new extension) with `SimulationExtensionList`'s `addExtension()` and `configureExtension()` (each real change
  followed by `Simulation::notifyExtensionsChanged()`, OpenRocket bug 136; a row an undo replaced configures nothing);
  the optimizer's: `util/OptimizationText` (the modifiers' and parameters' texts, `tr()` of the keys the core keeps:
  `modifierName()`, `modifierDescription()`, `parameterName()`), `dialogs/optimization/SimulationModifierTreeModel`
  and `SimulationModifierTree` (the modifiers offered; the tree follows the table's chosen ones; `findModifier()`),
  `ParameterSelectionTableModel` and `ParameterSelectionTable` (Min and Max through `DoubleCellDelegate`;
  `rangeChanged()`), `CsvOptionsDialog`'s comment options (`UserPrompts::SaveFileRequest::csvBaseClassName` and
  `csvCommentOptions`, `CsvOptionPreferences::kGeneralOptimizationDialog`), `plot/OptimizationPlot` (the 1D and 2D
  chart over the core's `plot/OptimizationPlotModel`, no `DataPlot`; `translator()`, `foregroundColor()`) with
  `DataPlot::showableRange()` (a range rocketplot can show, for a chart that is no `DataPlot`),
  `dialogs/optimization/OptimizationPlotDialog` (`plotModel()`, `showPlot()`: application-modal, deleted when closed),
  `OptimizationWorker` (the optimizer's driver on the GUI thread: `start(Simulation&)` freezes the base, OpenRocket
  bug 163; `functionEvaluated()`, `optimizationStepTaken()` and `done()` batched as Java's publish() every purge
  interval; `stop()`; `setPurgeInterval()`, 0 in the tests) and `GeneralOptimizationDialog` (Tools > Rocket
  optimization over a working copy, `OpenRocketDocument::copy()`; `showDialog()` with the "No simulations" message;
  Start and Stop on `OptimizationWorker`, `setPurgeInterval()` and `setStartLockInterval()`, 0 in the tests; every
  close stops its run, bug 160; the history cleared by a stability box and a range, bug 164; the goal's own tool tip,
  bug 168; Plot path through `OptimizationPlotDialog::showPlot()`; Save path a CSV file through
  `UserPrompts::askSaveFile()` with the comment option "Include header line"; Apply optimization replaces the design's
  rocket from the working copy in one undo step and one TREE event, the rocket frozen; Reset makes a new working copy,
  the chosen modifiers mapped by `findModifier()`, and shows it, bug 165); the Monte Carlo analysis':
  `util/SimulationDialogs::showLandingDispersion()` (a `LandingDispersionRequest`: the document, the simulation, the
  window's cache, the estimate's pause; opened by `SimulationPanel`'s Monte Carlo button and popup item), the window's
  cache `util/LandingDispersionAnalysisCache` (`MainWindow::landingDispersionCache()`, keyed by `weak_ptr<Simulation>`;
  `settingsMatch()`), the setup dialog `dialogs/simulation/LandingDispersionDialog` (`showDialog()`: a child of the
  window, modal to the application, deleted when closed; the analysis on a `MonteCarloAnalysisDriver`, the results
  opened by a zero-time `QTimer` over the window; the window's estimate paused until it, or the results dialog it
  opened, closes) with `LandingDispersionParameterModel`,
  `MonteCarloDistributionComboBox`, `MonteCarloDistributionDelegate` and `MonteCarloLabels` (the parameters' and
  distributions' `tr()` names), the results dialog `LandingDispersionResultsDialog` (`showResults()`, as the setup
  dialog; the result shared as `std::shared_ptr<const MonteCarloResult>`; its run table
  `LandingDispersionRunTableModel` sorted by `LandingDispersionRunTableSorter`, the numbers by value, bug 157) with its
  second tab `MonteCarloMetricsPanel` (`MonteCarloMetricTableModel`, one `MonteCarloMetricPlotModel` per row), the
  Monte Carlo dialogs' tables `MonteCarloTableView` (a `HeaderToolTipTable` with a JTable's Enter and Shift+Enter,
  `selectNextRowCell()`, never the default button, no type-ahead, the lead column, `setRowSelection()`), and the
  charts `plot/LandingDispersionPlot` (over `LandingDispersionPlotModel`, no `DataPlot`: aspect ratio 1 with the
  model's `homeRanges()`, `PlotInputBindings::setLandingChart()`, `zoomIn()`/`zoomOut()`/`fitAllLandings()`,
  `exportImage()`; rocketplot's N8 worked around: a resize keeps the metres per pixel and the middle once the fit has
  settled, a turn of the event loop after it is shown) and `plot/MonteCarloMetricPlot` (over
  `MonteCarloMetricPlotModel`, no `DataPlot`: the bins through `addBars()` or a horizontal box on a category axis
  filled by hand, the 5 % to 95 % span and the nominal and mean lines in an inset legend; `showPlaceholder()`; its
  readout only, the box body's off a point, rocketplot's N24); from Milestone 8 `util/Icons`' `FILE_EXPORT` (Export as
  and its items; Import's take `FILE_IMPORT`) and `FILE_PRINT`, and the SVG parts export: `main/SvgExport`
  (`exportParts()`, the export of every entry: the options asked, the eight SVG preferences stored once they are
  accepted, a choice that draws nothing told before any file question, the file, the core's sheet;
  `proposedFileName()`, `storedOptions()`), `dialogs/SvgOptionsDialog` over `dialogs/SvgOptionPanel` (behind
  `UserPrompts::askSvgExportOptions()`, whose `SvgExportChoice` the caller applies: the dialog stores and exports
  nothing) and `RocketActions::exportSvgAction()` ("Export as SVG" of the tree's popup and of the configuration
  dialog's menu, enabled by the core's `exportsAnyPart()`, bug 191; never `MainMenus::exportSvgAction()`, the File
  menu's); the RockSim export `main/RockSimExport` (`exportDesign()`: the file's questions, then the format's warning,
  `UserPrompts::askRockSimExport()`, where only OK exports and only OK stores "Do not show this dialog again", bugs
  222 and 223, then the save with options of its own and the warnings, bug 224; the design keeps its file, options,
  unsaved state, undo history and title); `main/DesignSaveFlow`, the steps it shares with Save as (`proposeFile()`,
  `confirmWrite()`, `showFailure()`, `showWarnings()`); `util/EnumText`'s `printableKindText()`, `paperSizeText()` and
  `paperOrientationText()`; and `settings/PrintSettingsPreferences` (the stored print settings, `load()`, `store()`;
  `defaultPaperSize()` of a `PaperEnvironment`, which a test makes itself: `processEnvironment()` reads the machine);
  from Milestone 9 the bug report's: `util/SystemInformation` (the facts about the program and the computer, a value:
  `gather()`, `gather(services)`, `lines()`; its comment lists what is never asked for, as a report may be made public),
  `util/BugReportText` (`compose()`: the whole text from the facts, the failure and `Guard::recentFailures()`;
  `failureLines()`), `util/PersonalPaths` (`ofThisComputer()`, `replaceIn()`: "~" and "<temporary directory>" for the
  directories that name the user; its comment lists what stays; it raises no error, as the internal error dialog needs
  it), `util/StartupTimes` (given to `ApplicationContext::setStartupTimes()`), `UserPrompts::systemInformation()` (the
  facts for a dialog without the services; its source is `app/ApplicationContext`'s, else `gather()`),
  `View3DBackend::graphicsDescription()` (what is known of the graphics, never a probe), `util/BuildInfo`'s
  `buildText()` (the compiler, the build type and the package) and `issuesPageAddress()` (text to copy, never a link),
  `dialogs/BugReportDialog` (`showDialog()` over a window with the services, Help > Bug report, or over the internal
  error dialog with its `Guard::Failure` and the prompts' `systemInformation()`, which also works before the services
  exist; what is copied and saved is `reportText()`; closing asks through `UserPrompts::askYesNo()` when
  `hasUnkeptChanges()`, so a test that writes into it and neither saves nor copies queues an answer, else it hangs) with
  its field `dialogs/BugReportEdit` (a dropped or pasted file leaves its name alone) and `Icons::Id::HELP_BUG_REPORT`;
  `InternalErrorDialog` takes the `UserPrompts` its report asks
- rocketplot: only `plot/` includes it, as `<rocketplot/X.h>` (`lint.layers`, which also refuses a quoted
  include); the other areas use it through `plot/`'s classes (tests may include it to read a plot back). Never
  forward-declare `namespace rocketplot` (clang-tidy's naming check reports it): include the header. Every text
  given to rocketplot goes through `rocketplot::literalText()`: a `$` starts math, of which rocketplot, built
  without its math font, warns once per process (a test would fail or pass by test order). A plot stays in
  rocketplot's `ThemeMode::SYSTEM`: `Application` installs `plot/PlotTheme`'s light/dark rule (ThemeColors', which
  also picks the curve colours) for every plot. rocketplot's own dialogs (Export..., Color...) are replaced plot by
  plot through `plot/PlotExport` (by their object names, `rocketplot.export`, ...); the GUI tests' `main` makes
  rocketplot's process-wide dialogs (`rocketplot::setDialogs()`) fail a test that reaches one
- OpenGL (the 3D view, Milestone 6; plan section 13): `QOpenGLWidget` (no QRhi), OpenGL 3.2 core profile at least
  on every platform. The boundary (`lint.layers`, `cmake/CheckLayers.cmake` rule 6): OpenGL is called only through
  `QOpenGLFunctions_3_2_Core` from `QOpenGLVersionFunctionsFactory` (`figure3d/GlFunctions`: `gl->glClear(...)`),
  never a free `glXxx(...)` or `::glXxx(...)` (a QtRocket name that starts with `gl` and a capital looks like one:
  `openGlVersion()`, not `glVersion()`; the few kept, as `Transformation::glMatrix()`, go into its
  `gl_allowed_names`), nor the address of one (`&glGetError`); no `<GL/...>` or `<OpenGL/...>` include;
  `QOpenGLWidget`, `QOpenGLWindow`, `QOpenGLContext` and `QOffscreenSurface` only in the area `figure3d` and in the
  gl suites (`tests/gui/` files named `*OpenGl*`, whose every suite is named with `OpenGl`). The
  default `QSurfaceFormat` (3.2, `CoreProfile`, depth 24, stencil 8, samples 0; `util/DefaultSurfaceFormat`) is
  process-wide state, set before the `QApplication` in `gui/main.cpp` and `tests/gui/GuiTestMain.cpp` and never
  changed after; MSAA lives in the renderer's own framebuffers; no `Qt::AA_ShareOpenGLContexts`. The area's OpenGL
  objects (`ShaderProgram`, `GlMesh`, `RenderTarget`, ...) come from factories that return a `Result` (a driver's
  refusal with its log, an incomplete framebuffer or an error flag, `GlErrors::check()`: never an exception), made
  with their context current and released with it current (`release()`; a destructor deletes only while its
  context is current and else leaves the names to the context); every "unbind" binds
  `GlFunctions::defaultFramebuffer()` (a `QOpenGLWidget`'s own framebuffer while it paints) where OpenRocket binds
  0, and OpenRocket's `glDrawBuffer(GL_BACK)` on a framebuffer object is `GL_COLOR_ATTACHMENT0`; the 3D host's
  `initializeGL()` enables the depth test, culling and `GL_FRAMEBUFFER_SRGB` before anything is drawn
  (`GLScenePanel.configureGlState()`: the sRGB targets encode from the first frame). `GuiServices`'
  `util/View3DBackend` answers two questions: `viewsOffered()`, asked once by a window when it is made (its view
  selector's 3D entries: "Enable 3D Graphics", read at every question, no OpenGL), and `availability()`, asked at a
  window's first switch to 3D (unavailable: the failure panel with the reason). The program's
  (`figure3d/DesktopView3DBackend`, made by `app/ApplicationContext`) never probes at start or when a window is made;
  `availability()` says unavailable on the offscreen or minimal platform and otherwise probes once
  (`figure3d/GlSupport`, silent: a context of the default format, OpenGL 3.2 with the core profile by
  `GL_CONTEXT_PROFILE_MASK`, the main program built; Qt's warnings held back into the reason by
  `figure3d/QtMessageHold`); the tests' needs no OpenGL. No `GuiTest` constructs a `QOpenGLWidget`, `QOpenGLContext`
  or `QOffscreenSurface` (offscreen, a `QOpenGLWidget` warns at construction; on macOS and Windows that platform has
  no OpenGL): only the gl suites in `gui.opengl` make a context. The 3D scene holds component ids and captured
  values, never a `RocketComponent*`, and is built on the GUI thread. Resources (`gui/resources/`): `shaders/`,
  OpenRocket's GLSL verbatim (`#version 140`) with one attribution comment before `#version` (never edit one: a
  change of a shader is documented as a deviation), the attribute and `FragColor` locations bound before linking;
  `textures/`, OpenRocket's built-in textures byte for byte, each at `:/textures` followed by its
  `ResourceDecalImage` name (`/datafiles/textures/balsa.jpg` is `:/textures/datafiles/textures/balsa.jpg`; a design's
  image of the same name wins); each directory's `README.md` lists the files and `NOTICE` credits them
- Printing (Milestone 8), on the GUI thread: File > Print design info is `main/PrintDesignInfo::show()`, which commits
  the pending edits and opens `PrintDialog` with the `Handler` of its two buttons. One click asks which simulations
  the Monte Carlo report holds, names those an analysis refuses, asks whether to run the missing ones
  (`UserPrompts::askMonteCarloRuns()`; `dialogs/print/MonteCarloReportRunDialog`, its results into the window's
  cache), asks for the file, runs the outdated simulations (`UserPrompts::runSimulations()`), makes the plan
  (`planOf()`, with `monteCarloDataOf()`) and the PDF, and writes it or opens it in the system's viewer. A cancelled
  question or run and a failure end the click with the dialog open and nothing written, but a flight that fails is
  printed as it is; after every question the window or the dialog may be gone (`gone()`). `main/WindowEstimate` pauses
  the window's estimate under both run dialogs, as under the Simulations tab's. `dialogs/print/PrintedReportTexts`
  gives the reports' `*Texts` in `tr()`, a text the GUI shows elsewhere taken from there. A test reads the plan each
  PDF is made of through `PrintRequests`' `PlanObserver`. In the area `print`, `PdfDocument` alone uses `QPdfWriter`
  (`lint.layers` rule 2: only this area may include it): `create()`, `beginPage()`, `painter()` in points with the
  origin at the top left, `finish()`, `writeFile()`. `PrintPagePainter::toPdf()` makes the PDF of a
  `TemplatePrintPlan` (`picturesOf()` points into the plan, the rocket and the preferences; a plan without a page
  gives one blank page) over `PrintItemPainter` (strokes, fills, texts), `PdfText`, `DesignReportFigurePainter` (over
  `figure/RocketFigurePainter`, its `componentTheme` and `pixelSize`) and `MonteCarloReportChartPainter` (the charts
  as vectors in JFreeChart's layout, the ticks by the Qt-free `NumberAxisTicks`), in the light theme's colours and
  icons whatever the theme. Every text is drawn and measured through `PdfFonts::instance()` (`Face::SERIF` the
  reports', whose `measurer()` goes into `ReportInputs`, `Face::SANS` the templates' and charts'): `font()` is an em
  font of `kEmPixels` pixels under a painter scaled by size / `kEmPixels`. Never a font in points (`QPdfWriter`
  resolves them at 1200 dpi on top of the scale), a DejaVu `QFont` made by hand (an installed one of another version
  could be drawn) or `setBold()` (bold is a stroke, `PrintItem::reportBoldStrokeWidth()`). `PrintDialog::showDialog()`
  prints nothing: it hands its `Request` to the `Handler` (its contract is in `PrintDialog.h`); its trees are
  `PrintTreeView`s over `PrintTreeModel`, whose ticks are the only state (`selection()`).
  `PrintSettingsDialog::edit()` gives the settings back and stores nothing, and `MonteCarloReportOptionsDialog::ask()`
  gives the simulations chosen (over `MonteCarloReportTableModel`; a dialog of its own, no `UserPrompts` question)
- Every Qt target calls `QtRocket_configure_qt_target()`: per-target AUTOMOC and `QT_NO_KEYWORDS` (also PUBLIC on
  `QtRocket_gui`: the core's `Signal::emit()`), `QT_ENABLE_STRICT_MODE_UP_TO=0x060C00`,
  `QT_WARN_DEPRECATED_UP_TO=0x060C00`, `QT_NO_CAST_FROM_ASCII`. So `Q_SIGNALS`/`Q_EMIT`, no `Q_SLOTS` (connect
  member function pointers or lambdas, always with a context object, also for a queued call), a
  `QMetaObject::Connection` given to `disconnect()` is not `const`, `<QDebug>` and `<QVariant>` bring no container
  headers (`QT_LEAN_HEADERS`), and nothing newer than Qt 6.12.1 or deprecated by 6.12 (CI builds Qt 6.12.1 on macOS
  and Windows, the newest on Linux)
- Every header is listed with its source in its area's `CMakeLists.txt` (AUTOMOC reads only listed headers: an
  unlisted `Q_OBJECT` header fails to link, "undefined reference to vtable"; `QtRocket_automoc_follows_sources()`
  makes AUTOMOC run again when a list changes). Resources only through the `qt_add_resources()` call in
  `gui/resources/CMakeLists.txt` (a `.qrc` with AUTORCC in a static library loses its files at run time; a file
  outside `gui/resources/`, such as `LICENSE`, stays where it is and goes in under a `QT_RESOURCE_ALIAS`). Layouts
  are built in code (no `.ui` files). No `<windows.h>`: its macros `ABSOLUTE`, `RELATIVE` and `ERROR` clash with
  enum constants of the core
- Ownership: `util/MakeChild.h` holds the GUI's only `new`: `makeChild<T>(parent, args...)` for a parented
  `QObject`, `makeQtOwned<T>(args...)` for a non-`QObject` that a Qt API takes over at once (a `QIconEngine`). A
  parentless window or dialog lives on the stack or in a `std::unique_ptr`; a parented object goes with
  `deleteLater()`, never `delete`; a modal question's dialog through `dialogs/ModalDialog` (on the heap: its parent
  may be destroyed during its event loop; `dialogs/OptionDialog` for JOptionPane's)
- Services: `util/GuiServices` (preferences, materials, motors, presets, loading context, `UserPrompts`, the
  start's data, by reference, and the one `SimulationExecutor`, `PlotDefaults`, `SimulationDialogs`,
  `ExternalLauncher`, `DecalFileWatcher`, `ThemeController`, `PreferencesOpener`, `TemporaryFiles` and
  `View3DBackend` as pointers; keep it trivially copyable; `TestGuiServices` holds a real `TemporaryFiles`, a
  `View3DBackend` that needs no OpenGL and the bundled `SimulationExtensionRegistry` in its loading context), built
  for the program only by `app/ApplicationContext`, whose
  `PreferencesOpener` forwards to the `app/WindowPreferencesOpener` that `app/ApplicationSession` installs (the
  Preferences of the design's window). Every modal question goes through `UserPrompts` (widgets:
  `main/WidgetUserPrompts`). The only process-wide state: `main/OpenRocketClipboard::instance()`, the configuration
  dialog (`ComponentConfigDialog`'s statics), `Guard`'s error hook and its last ten failures
  (`Guard::recentFailures()`, from any thread, what a hook threw too; the fixture `GuiTest` forgets them),
  `UndoRedoActions`' undo-error flag (`resetUndoErrorReported()`), the application's theme (style, palette, font,
  colour-scheme request: set only by `app/ApplicationTheme`) and the default `QSurfaceFormat` (the OpenGL bullet);
  `ComponentIcons`' icon cache and `PdfFonts::instance()` (the printed pages' fonts, registered with Qt at its first
  call) are caches, and rocketplot's light/dark rule (set by `Application`) reads only the palette it is given. A
  window's parts ask for the configuration dialog by signal (`MainWindow::configDialogRequested`), which
  `main/ConfigDialogRequests` answers; `app/ApplicationSession` makes it, with the error hook, the windows, the file
  operations and the recent files (a `WindowManager` alone answers no request). So with the Tools menu's items: each
  comes out of its window as a signal (`MainWindow::componentAnalysisRequested`, `optimizationRequested`,
  `customExpressionsRequested`; `MainWindow::closed()` for a dialog that closes with its window), answered by its own
  request file, which `app/ApplicationSession` makes and owns (`main/ComponentAnalysisRequests`, holding the
  application's one component analysis dialog, `dialog()`, the settings kept for the next dialog of the same design,
  `retainedSettings()`, and the sweep ranges of every design, `ranges()`; a request, `showDialog()`, closes the open
  dialog first, and a window's close closes only its own dialog, bug 133; `main/OptimizationRequests`, a new Rocket
  optimization dialog at every request, a child of the window, closed with it, `MainWindow::closed()`;
  `main/CustomExpressionRequests`, holding each window's one custom expressions dialog, `showDialog()`, `dialog()`,
  closed with its window and made anew after it closed). `MainMenus` makes the items disabled, and each request file
  enables its item in the windows it answers (its dialog in files of its own), touching neither `MainMenus`,
  `MainWindow` nor `ApplicationSession`. The File menu's exports and its Print design info go the same way:
  `main/SvgExportRequests` answers `MainWindow::svgExportRequested()` and `RocketActions::svgExportRequested()` (the
  selected components' ids) a turn of the event loop later, when the menu has closed (`exportLater()`), and so do
  `main/RockSimExportRequests` `MainWindow::rockSimExportRequested()` and `main/PrintRequests`
  `MainWindow::printRequested()`, the default paper decided at each request. File > Import > RockSim is
  `main/DocumentFileOperations`' Open with filters of its own (`importRockSimAction()`); Save as writes with a copy of
  the document's `StorageOptions` of the type OPENROCKET, a type the document's own options get only once the save
  succeeded. `gui/main.cpp`'s test hooks: `QTROCKET_TEST_SETTINGS_DIRECTORY`, `QTROCKET_TEST_USER_DATA_DIRECTORY`,
  `QTROCKET_TEST_QUIT_AFTER_START`, `QTROCKET_TEST_SPLASH` (the splash also where there is none, offscreen, minimal and
  with quit-after-start: a number of milliseconds, or anything else for the user's three seconds) (the ctests
  `gui.version`, `gui.help`, `gui.start`, `gui.start-scaled` over a preferences file it writes first
  (`tests/gui/RunGuiStart.cmake`), on Linux `gui.start-data-home`, labels `gui` and `lint`: nothing may reach the
  standard error; on Linux `gui.menu-entry`, label `gui`, runs the test of the program's menu entry,
  `Application::installedDesktopEntry()`, with an entry installed; `gui.start-splash`, at least three seconds, and
  `gui.start-splash-click` and `-key`, which need Xvfb and xdotool, on an X server of their own,
  `tests/gui/run_on_xvfb.sh`, never `xvfb-run -a`, of which two at once can share a server, and without the desktop
  session's variables)
- The start (Milestone 9): `gui/main.cpp` shows `app/StartupSplash` (its picture `app/SplashWindow`; `kLeastTime`, three
  seconds from its first painting; never a `QSplashScreen`, whose `show()` blocks), makes the `ApplicationContext`
  behind it, `wait()`s and then makes the `ApplicationSession`. The splash goes once another window is painted, at the
  latest when an event loop has run for `kLongestOverlap` since that window was opened, never before one is there (the
  focus would go to another program): a question or message of the start needs nothing for it, but never takes the
  `SplashWindow` as its parent. `wait()` first handles all the system has kept (`processEvents()`: a loop that is due to
  end fetches no message on Windows) and gives an exit code when the system or the user quits; afterwards a quit on the
  splash is a `QEvent::Quit`, the session's. Nobody hears `ApplicationSession::exitRequested()` while its constructor
  runs: `requestExit()` keeps an exit asked for in a message of the start until the event loop runs.
  `app/StartupWorkTimer` measures the parts of `util/StartupTimes` without the time of modal windows, the first window's
  until it is shown (`Options::firstWindowShown`), without the other files'; `StartupGuard` hands failures of other
  threads to the GUI thread. Time comes from `app/StartupClock`; a test takes `app/ManualStartupClock.h`, and no
  discovered test waits for the three seconds
- External programs and the theme (Milestone 5): programs and links start only through `util/ExternalLauncher`
  (`openUrl()`, `startDetached()`), whose desktop implementation `app/DesktopExternalLauncher` alone uses
  `QDesktopServices` or `QProcess`; no test starts a program or a browser (`TestGuiServices` gives a
  `RecordingExternalLauncher`, and `GuiTestMain.cpp`'s `UrlHandlerBackstop` fails a test whose link of http,
  https, file, mailto, ftp, help or no scheme reaches `QDesktopServices::openUrl()`). A started program inherits
  QtRocket's environment: `gui/main.cpp` sets `QT_SCALE_FACTOR` only while it makes the QApplication
  (`app/ScaleFactorEnvironment`). The UI theme goes only through `util/ThemeController` (`app/ApplicationTheme`:
  the platform's scheme, asked through `util/ColorSchemeRequest`, never `QStyleHints` directly, as `GuiTest`'s
  guard reads `ColorSchemeRequest::requested()`; else Fusion with a `util/ThemePalettes` palette; Auto gives back
  the start's style object and palette); tests use a `RecordingThemeController`, and only `ApplicationThemeTests`
  apply the real theme, under a scoped restore. The decal watch (`util/DecalFileWatcher`; the application's
  `util/PollingDecalFileWatcher`) polls with a `QTimer` on the GUI thread (no `QFileSystemWatcher`). The program's
  identifier goes to Qt (`QGuiApplication::setDesktopFileName()`) only where `<identifier>.desktop` is installed, and
  before the QApplication is made (`Application::installedDesktopEntry()`): otherwise Qt warns at every start in a
  session with a portal
- Text: every user-visible string is `tr("<the English text of OpenRocket's messages.properties>")` with a
  `//: <key>` translator comment above it (OpenRocket's typos verbatim; "OpenRocket" becomes "QtRocket" in
  QtRocket's own texts); core enums through `util/EnumText`, menu texts through `util/MenuText` (mnemonics, `&`);
  other literals are `QStringLiteral`; the licence and copyright texts (`util/LicenseTexts`, `util/BuildInfo`) are
  shown verbatim, never through `tr()`; non-ASCII as escapes (no digit right after an octal escape: MSVC's C4125;
  the editing tools can turn a typed `\u` escape into its character: check with `grep -P '[^\x00-\x7F]'`).
  Paths go through `pathFromUtf8`/`pathToUtf8`, never `toStdString()`
- Texts of a design are never rich text: a name, a comment, a warning, the name of a decal or a file, a custom
  expression's name and unit come from a stranger's file, and Qt loads what an `<img>` in a rich text names (an SVG in a
  data: URL, a file, a network share). A label that shows one is `Qt::PlainText`, a tool tip goes through
  `QtStrings::plainToolTip()`, a text drawn by rocketplot through `rocketplot::literalText()`, and inside QtRocket's own
  HTML the design's part is escaped: `toHtmlEscaped()`, or the core's `Strings::escapeMarkup()` and `Message::asHtml()`
  (only `&` and `<`, as the pins hold `>` and quotes; between tags only, never in an attribute).
  `Strings::withoutMarkup()` gives the plain text back for Copy, CSV and sorting, which are never escaped;
  `Strings::removeHtmlTags()` is for QtRocket's own HTML names, never for a design's text. A line of `OptionDialog` or
  `DetailDialog` is HTML only with the attribute-less tags of `OptionDialog::isHtml()`; a type name that is QtRocket's
  own HTML says so (`nameIsHtml`). Tests: `tests/gui/DesignTextChecks.h` (`pictureName()`, `showsPlainly()`,
  `textsThatLoad()`), `tests/core/simulation/SimulationStatusSupport.h`'s `flightAbortedBy()` and
  `DesignTextIntegrationTest` (`app/design_text_integration_tests.cpp`), which opens the windows on a design of such
  names: a new window or dialog that shows a design's texts goes in there
- The core's objects: no component pointer survives a `TREE` or `UNDO` event (`Rocket::loadFrom` replaces every
  component: keep ids); never undo, redo or `addUndoPosition` inside a rocket slot (queue it); never `freeze()` a
  frozen rocket; Cancel closes a dialog before it undoes; a pending edit committed before an undo or redo can end
  the redo history (check again). A `BugError` is caught only by `Guard` (`guarded()` around every connection into
  the core) and the `QApplication::notify` backstop
- clang-tidy: include Qt's forwarding headers (`<QWidget>`, `<Qt>` for the `Qt::` enums); `qtmetamacros.h` and
  `QtTest/qtest*.h` (`Q_OBJECT`, `QTest::keyClicks`, ...) are ignored by misc-include-cleaner. `qsizetype` against
  `std::size_t` trips GCC's `-Wuseless-cast`/`-Wsign-conversion` and MSVC's C4267/C4244: convert explicitly, only
  where needed. A `makeChild()` result goes into `auto*` (modernize-use-auto); kept only in a local or a `QPointer`,
  it is a leak to clang-analyzer, which cannot see Qt's parent: hand it to Qt (a layout, `connect()`) or a member.
  misc-const-correctness wants test locals `const` when only const accessors are used (`const MainWindow&`), and
  a `connect()` or `QTimer::singleShot()` context `const QObject* const`. Clang's
  `-Wmissing-designated-field-initializers`: a designated initializer names every field without a default
  member initializer
- Tests: GoogleTest with QtTest's helpers only (`QTest::mouseClick`, `QTest::keyClicks`, `QSignalSpy`,
  `QTest::qWaitFor`, `QAbstractItemModelTester` in its Warning mode). QtTest's assertion macros (`QVERIFY`,
  `QCOMPARE`, `QTRY_*`, `QFAIL`, `QSKIP`, `QEXPECT_FAIL`, `QFETCH`, `QTEST`) pass silently outside QtTest:
  `lint.no-qttest-macros` rejects them. `GuiTestMain.cpp` runs every test under `QtRocket::Gui::Application`,
  offscreen (unless `QT_QPA_PLATFORM` says otherwise; Qt's default keys, the Windows scheme), in en_US, painting on
  the GUI thread only (`QT_NO_GUI_THREADPOOL`, for TSan), QSettings in a temporary directory, with the default
  surface format and, outside the gl suites, without `DISPLAY` and `WAYLAND_DISPLAY` (no test reaches the
  desktop's GPU; the gl suites' process, `QTROCKET_TEST_OPENGL`, keeps Xvfb's `DISPLAY` and drops the desktop
  session's variables), and fails a test on a Qt warning no `ExpectedQtMessage` expects or an error report
  (`Guard`) no `RecordingGuardHook` records. A test is a `TEST_F` of the fixture `GuiTest`, through an alias named
  after the class (`using MainWindow = GuiTest;`), which fails it for a top-level widget, clipboard content
  (`OpenRocketClipboard::instance()` too: give a `WindowManager` its own), a default unit, a current directory, a
  palette, a widget style, an application font or a colour-scheme request left behind; one that opens the
  configuration dialog calls `ComponentConfigDialog::forgetPreviousDialogs()` (or derives from `ConfigDialogTest`).
  The whole application: an `ApplicationSession` over `SettingsPreferences` of a temporary INI file and the test's
  prompts (`app/design_window_integration_tests.cpp`); there `DataPaths::forApplication()` has no bundled presets
  and no user data directory (QStandardPaths' test mode): a test opts in with `withComponentDirectory()` or
  `withUserDataDirectory()`. `TestGuiServices` turns "Automatically open the Parts Library dialog" off (a new
  component would ask for a preset; `GuiTestSupport.h`) and the design view's flight estimate off
  (`backgroundFlight`), runs through a `ManualSimulationExecutor` (a test that wants a run or the estimate opts
  in) and answers 3D through a `HeadlessView3DBackend` (the views offered by the store's "Enable 3D Graphics", on;
  available, no OpenGL; `setUnavailable()`); its loading context knows the program's simulation extensions
  (`SimulationExtensionRegistry::bundled()`, `extensions()`: a test whose subject is an extension the program does
  not know loads through its own context); a fresh run flies only "A simple model rocket" #1, "Clustered motors" #1
  or "3D printable nose cone and fins" #1 (except the flight-block exit's estimates of four test rockets' re-saves,
  plan 11.6 E5, which pin none of their values). Never show a window on the desktop; every modal question is answered
  by a scripted double; no pixel or font assertions (compare geometry and texts), except on the images QtRocket
  generates itself without text (the textures of `util/TextureCreationService`: exact sizes and Java's relational
  checks; a preview or a capture holds text: its size, validity, zip entry and `RecordingPaintDevice` records only),
  and on a frame the gl suites render (`gui.opengl` only): the frame is not uniformly the background colour, and the
  drawn bounding box within +-2 px of the CPU projection of the meshes; never colours, pixel counts or image
  comparisons (llvmpipe, Apple's software renderer and opengl32sw draw differently); `objectName` = the Java
  property. A test that shows Qt's own `QFileDialog` is a `WidgetFileDialogTest` (`main/WidgetUserPromptsTests.cpp`):
  only that suite runs under the `RESOURCE_LOCK` `qt_file_dialog_settings` of `tests/gui/CMakeLists.txt`, as
  QFileDialog's history lives in the registry or CFPreferences on Windows and macOS, where parallel dialogs watch
  each other's temporary directories
- Labels: `tests/gui/` gives its tests the label `gui` as a directory property and its `*Golden*` suites `golden`
  through a second `gtest_discover_tests()` (a list in its `PROPERTIES` loses its `;`, and a `TEST_FILTER` made
  by `set()` of several strings is such a list: `string(CONCAT ...)`). The suites that run simulations on threads
  (`QTROCKET_GUI_THREADED_SUITES`, the core's `QTROCKET_THREADED_SUITES`) get a `TIMEOUT`; a suite too costly to
  start a process per test runs as one ctest test (`QTROCKET_GUI_ONE_PROCESS_SUITE`), and so do the gl suites
  (`*OpenGl*`, left out of the discovered tests: `gui.opengl`, labels `gui` and `gl`, section Commands). A
  `TEST_P`'s printed parameter becomes part of the ctest name: print a short name, never a path. Give the
  parameter's type a `PrintTo()` beside it (under `// NOLINTNEXTLINE(readability-identifier-naming): the name
  GoogleTest looks for`) that prints a short, unique, stable text (a design's file stem, a case's name) without `;`,
  `[`, `]`, `#`, a quote or a backslash. GoogleTest prints a type without one as its bytes (`<N>-byte object <...>`)
  and a pointer as its address, both changing with every build: `lint.ctest-names` and `lint.ctest-names-gui` refuse
  them, two tests of one suite that print one text (two ctest tests of one name) and a `;`, `#` or backslash (they
  leave quotes and brackets alone: a `std::string` parameter prints in quotes). An enum of the core gets no
  `PrintTo()` in the tests: a test takes it in a case type of its own (`simulation/StepperMethodCase.h`, a local
  `PresetTypeCase` or `StatusCase`)
- Exit suites (`tests/gui/exit/`): `FromScratchExitGolden` builds the rocket of
  `tests/data/goldens/gui/from-scratch/scenario.json` through the GUI alone (no core setter), saves it and compares
  every step and the save with OpenRocket's (`FlightConfigurationsExitGolden` the same in the "Motors &
  Configuration" tab, `SimulationsExitGolden` in the "Flight simulations" tab and its dialogs, where the
  application's `ManualSimulationExecutor` never runs and each run dialog is cancelled; its expected differences:
  `guiExpectedRecord()` and the test's `kUndoDifferences`); `OpenDesignsExitGolden` opens the examples, the re-saves
  and that reference through File > Open and compares the tree, the dialogs, the figure, the overlay, the two tabs
  and the settings dialog of every simulation with the goldens and the pins (`OpenDesignsExitGoldenPartsLibrary` the
  parts library of every component of the examples); `OpenDesignsFlightBlockExitGolden` and
  `OpenDesignsFlightBlockRunExitGolden` open them with the flight estimate on (the only exits that turn
  `backgroundFlight` on) and compare the flight block and what the estimate runs; `SimulationPlotPresetsGolden`
  (`tests/gui/dialogs/plot/`) plots every stored simulation of the examples in the nine presets through the plot
  dialog. Milestone 5's: `OpenDesignsExitGolden` also compares every Appearance tab and the same-colour
  selections, `OpenDesignsExitGoldenDecals` the examples' decal images and their export; `PreferencesDialogGolden`
  (`tests/gui/main/`) the real dialog's pages; `DesignTabChecklistGolden` finds every entry of the `design-tab`
  inventory in QtRocket's windows, unless a row of `exit/DesignTabChecklistTables.cpp` labels it absent for good
  ("out", the only label of `kChecklistAbsenceLabels` in `exit/DesignTabChecklist.h`: every milestone is done; a menu's
  separators are paired in their order, so a row for one left out names the last) or changed (a decision, a fixed bug),
  and fails a stale row (its rules: the unit suite `DesignTabChecklist`); `DesignTabExitGolden` does the scenario
  `design-tab-edits` (schema version 4, on the simulations scenario's save) in the Design tab and its dialogs
  (`DesignTabScenario`, `DesignTabPrompts`; the driver's tests `DesignTabScenarioTest`) and compares every step, the
  Design tab's state (materials, default styles, display colours, exported decal images) and the save (its expected
  differences: the file choosers' titles, `kTitleDifferences`, and the order of `<docprefs>`, sorted on both sides).
  Milestone 6's: `OpenDesigns3DExitGolden` shows the 66 designs in the three 3D views on the headless backend (the
  figure holder sized as a user sizes the window, `sizeFigureHolder()`) against the `figure3d-materials` and
  `figure3d-scene` pins, the overlay in the 3D text colour (an application 2D text colour of its own fails one in the
  2D colour, bug 118); the gl exit (`exit/OpenDesigns3DExitOpenGlTests.cpp`): `OpenDesigns3DExitOpenGlEach` and
  `OpenDesigns3DExitOpenGl` draw design windows on `DesktopView3DBackend` (a figure holder of 640 x 240 or the style's
  narrowest; the two pixel checks, Capture, a 3D preview, a window closed with a live view releasing every object of
  its renderer, its context's vertex arrays and their buffers included), `RocketPanel3DStressOpenGl` the ports of
  OpenRocket's stress test, which `RocketPanel3DStressTest` runs on the headless backend; `DesignTabChecklistGolden`'s
  `TheViewCombosItemsAreOpenRockets` compares the view combo's items (7 with 3D, 3 without); `DesignView3DExitGolden`
  does the scenario `design-view-3d` (schema version 5, on the Design tab scenario's save) in the design view's 3D
  views, View settings and the Graphics page (`DesignView3DScenario`, on `DesignTabScenario` and its
  `DesignTabPrompts`; the driver's tests `DesignView3DScenarioTest`), in a window of `OpenDesignWindows` over a copy of
  the session's services with a `HeadlessView3DBackend` (File > Open; the start window closed), its figure holder sized
  to OpenRocket's 3D view (1022 x 600, `sizeFigureHolder()`), its clicks at `scenePointOf()` and `emptyScenePointOf()`,
  and compares every step (no expected difference; the camera within the `figure3d-scene` tolerance) and the save
  (`<docprefs>` sorted on both sides, `guiWithSortedDocumentPreferences()`). Milestone 7's, each over its designs
  through File > Open, its Tools item answered by its request file made over the windows, against its gui-pins family:
  `ComponentAnalysisExitGolden` (the 16 examples at the core goldens' three sets of conditions; the default plot
  against `ca-plots.json`, an export against the core golden's CSV, the design view's conditions after Close),
  `CustomExpressionsExitGolden` (the dialog and each row's builder; New, Edit, Up, Down, Delete and Import; a run of "A
  simple model rocket" #1 with five expressions, each column against QtRocket's own replay, saved and reopened),
  `SimulationExtensionsExitGolden` (the Simulation options tab of every simulation of "Simulation extensions" and
  "Simulation scripting"; the extensions configured, copied and deleted, undone, redone, saved and reopened; a flight
  with an Air-start, a Stop Simulation and a CSV Save added through the menu, structure only), `MonteCarloExitGolden`
  (the Monte Carlo button and item and the setup dialog of the 16 examples, its settings saved and reopened; the
  results dialog over OpenRocket's own results of the four monte-carlo cases through the window's cache; a 5-run
  analysis on the `ManualSimulationExecutor`, structure and CSV only; the Roll Control refusal) and
  `OptimizerExitGolden` (the 16 examples' modifiers, parameters and, for three, the dialog's walk against the
  `optimizer` pins; `OptimizerExitGoldenRun`, the seven stability cases of the optimizer goldens set up through the
  widgets, against `goldenOptimizerDifferences()`; `OptimizerExitGoldenResults`, Save path and Apply with Edit > Undo);
  beside them `OptimizerFlightGoalGolden` and `OptimizerFlightGoalThreadsTest` (the goldens' flight case through the
  dialog, on the `ManualSimulationExecutor` and on the application's executor) and `OptimizerSavePathGolden` (Save
  path's files against the probe `optimization-save-path`); `AnalysisToolsExitGolden` does the scenario
  `analysis-tools` (schema version 6, on the design view scenario's save) with the analysis tools
  (`AnalysisToolsScenario`, on `DesignTabScenario`; the driver's tests `AnalysisToolsScenarioTest`) in the
  application's own window (its request files serve the Tools items, its simulation dialogs open the real Monte Carlo
  setup dialog, its executor runs nothing), and compares every step (no expected difference; the optimization is
  QtRocket's own run, 9 steps and 27 lazy evaluations, and no record holds OpenRocket's count of evaluations) and the
  save (`<docprefs>` sorted on both sides). Milestone 8's: `RockSimImportExitGolden` (every file of `tests/data/rkt/`
  through File > Import > RockSim: the warnings shown, the design, the title and the tree, then File > Save against the
  `rocksim-<file>` goldens' re-save line for line, no expected difference), `RockSimExportExitGolden` (the designs of
  the rocksim-export goldens through File > Open, as they open, not settled, each exported twice through File > Export
  as > RockSim: the file, the warnings against `expectedRockSimExportWarnings()`, the design unchanged;
  `RockSimExportExitGoldenCancelled`, the format's warning cancelled) and `SvgExportExitGolden` (every input of the
  svg-export goldens through File > Open, not settled either: its sheets through File > Export as > SVG, and one part
  through the configuration dialog's menu; `SvgExportExitGoldenSingles`, every part of the examples through the tree's
  popup; `SvgExportExitGoldenDialog`, once through the real options dialog; an example's files byte for byte); beside
  them `SvgOptionsDialogGolden` (`tests/gui/dialogs/`), the options dialog against the `svg-options-dialog` pins.
  Printing's: `PrintExitGoldenDesigns` (every design of the print-report and print-templates goldens, not settled,
  through File > Open and File > Print design info, by Save as PDF and by Preview & Print: the plan of each PDF,
  painted, against the goldens, the PDF's pages and title, the design unchanged; `PrintExitGoldenList` fails for a
  design the suite would leave out), `PrintExitGolden` (the figure turned, another paper, every way out of the flow),
  `PrintExitGoldenMonteCarlo` (OpenRocket's own results of the monte-carlo cases through the window's cache, against
  `monte-carlo-report`) and `PrintExitGoldenMonteCarloFlow` (a missing analysis run on the way, structure only, the
  simulations an analysis refuses, the ways out of its questions); beside them `tests/gui/print/` compares what is
  painted (`RecordingPaintDevice`) with the print goldens, `PrintItemPaintGolden`, `PrintTemplatesPagesGolden`,
  `PrintReportPagesGolden` and `MonteCarloReportPagesGolden`, and `tests/gui/dialogs/print/` the dialogs with their
  pins, `PrintTreeModelGolden`, `PrintDialogGolden`, `PrintSettingsDialogGolden` and `MonteCarloReportOptionsGolden`. A
  GUI save holds `preview.png` second: compare it with a reference's entries through `SavedPreviewChecks.h` (the
  references hold no preview). A scenario change is followed by `tools/openrocket-gui-reference/generate.sh`, and a
  step must be one a user can do in OpenRocket's own GUI (the tool refuses a disabled button or Automatic box, but no
  other disabled field, in the simulations tab the steps that meet OpenRocket bugs 29-31, 35, 37 and 38, and in the
  Design tab those that meet 56, 57, 59, 60, 66, 67, 69, 70, 72-75, 78-82, 84, 85, 91, 92 and 99, and in the 3D views a
  click whose selection QtRocket's rules would not give (119, 120), a Shift or Ctrl click on nothing, the Graphics
  page's Cancel (123), a drag sensitivity outside 0.05 to 5 (124) and 91 and 92 on the 3D colours, and in the analysis
  tools the steps that meet 137, 144-148, 153, 162-164 and 167, a configurator's value typed outside its row's bounds
  (139, 140, 170), an edit of the extensions in a settings dialog of several simulations and the settings dialog's
  Cancel after an edit of the extensions; it fixes bugs 6 (also at Apply optimization), 32, 33, 34, 64, 68, 71, 122,
  126, 136 and 151 in OpenRocket's run and records the fix: `toolFixes`, `kGuiSimulationToolFixes`,
  `kGuiDesignTabToolFixes`, `kGuiDesignView3DToolFixes`, `kGuiAnalysisToolsToolFixes`). The DISABLED_ writers
  `FromScratchInteropSave`, `FlightConfigurationsInteropSave`, `SimulationsInteropSave`, `DesignTabInteropSave`,
  `DesignView3DInteropSave`, `FlightDataInteropSave` (the first simulation of two examples run with the Run button on
  the application's own executor, saved with its flight data) and `View3DSettingsInteropSave` (an example with the
  eleven 3D document preferences of View settings), and Milestone 7's `AnalysisToolsInteropSave` (the scenario
  `analysis-tools`' save, `exit/analysis_tools_exit_tests.cpp`), `ExtensionsInteropSave`,
  `CustomExpressionsInteropSave`, `OptimizedInteropSave` and `LandingDispersionInteropSave`
  (`exit/analysis_interop_tests.cpp`: an example changed with the analysis tools, each in an application of its own,
  `InteropApplication`), and Milestone 8's `RockSimImportInteropSave` and `RockSimExportInteropSave`
  (`exit/rocksim_interop_tests.cpp`, in an `InteropApplication` too, each with an enabled twin) write their saves into
  `build/<preset>/interop-saves/` (`exit/InteropSaves.h`; after the core's `OrkInteropSaves`, which removes them as
  earlier saves) for `tools/openrocket-goldens/interop.sh`, which checks them as the inputs `gui-from-scratch`,
  `gui-<scenario>` (`gui-design-view-3d` and `gui-analysis-tools` among them) and `gui-run-<example>` against
  OpenRocket's save of the scenario, or for a run against OpenRocket's own reading of the flight, and `gui-3d-docprefs`
  (of the kind `GUI_DOCPREFS`) against OpenRocket's save of the example with those preferences (the ones OpenRocket's
  loader drops, the level of detail of bug 126, named by input in `InteropCheck`'s `BUG_126_DROPPED_DOCPREFS`), and
  Milestone 7's `gui-extensions`, `gui-run-custom-expressions`, `gui-optimized` and `gui-landing-dispersion` (of the
  kind `GUI_EDIT`) against OpenRocket's load of the example changed by its own API (`InteropCheck`'s `GUI_EDITS`), and
  `gui-rocksim-import` (`GUI_IMPORT`: `apocdecals.rkt` imported and saved) against OpenRocket's own import and
  `gui-rocksim-export` (`GUI_EXPORT`: an example's `.rkt`, the one file that is no `.ork`), imported by OpenRocket,
  against its import of its own export; a new GUI input goes into `GuiInteropInputs.h` (`guiInteropInputs()`) and
  `InteropCheck` alike (the core's `GuiInteropInputs` test holds the first to the second's order)
- Traps: `QCoreApplication::processEvents()` does not run `deleteLater()` (`sendPostedEvents(nullptr,
  QEvent::DeferredDelete)`), nor does a new palette reach the widgets before `sendPostedEvents()`; inside a
  `TEST_F` body `Test::` is `testing::Test` (write `Gui::Test::`); `QTest::mouseDClick()` sends the double click
  alone (a real one is press, release, double click, release); a combo box's item is chosen offscreen with
  `setCurrentIndex()` and `activated()`, not through its popup, and a popup shown offscreen needs
  `OffscreenPopupWarnings` (`widgets/WidgetTestSupport.h`); a `QDialogButtonBox` makes its first accepting button
  the default when it is shown, whatever its `autoDefault` (plain buttons where Return must not accept), and a
  `QDialog` its first auto-default button, which every `QPushButton` below it is, a `ColorChooserButton` too
  (`setAutoDefault(false)`; test such a panel inside a `QDialog`: elsewhere `autoDefault()` is false anyway); a member
  declared after `Q_SIGNALS:` without an access specifier is a signal; `QTreeView::visualRect()` is no
  visibility test; a window shown offscreen warns "This plugin does not support propagateSizeHints()" unless its
  layout was activated before `show()` (the tests' `ExpectedQtMessage` drops it, the program's `gui.start` does
  not), and one raised (`raise()`: a dialog brought to the front) warns "This plugin does not support raise()",
  which a test that raises one expects; a hidden widget's child layouts lay out only when shown (`activate()` of
  the top layout does not reach them: activate each one before comparing an unshown dialog's geometry), and
  `QWidget::adjustSize()` caps a window at two thirds of the screen (`resize()` for Java's `pack()`); a `QTabWidget`'s
  minimum size is its largest page's; a `QObject` that makes children in its member initializers gets
  `QEvent::ChildAdded` in its own `event()` before its later members are initialized (UBSan: declare the state first);
  `QAbstractItemModel::checkIndex()` warns about an invalid index, which fails a test (check it yourself); a
  tooltip or popup the code shows (a plot's readout through `QToolTip`) is a top-level widget a test must not
  leave (`DataPlot::setReadoutHook()`); a menu item's dialog opens one turn of the event loop later (arm
  `NextModalDialog`, `trigger()`, then process events); a dialog opened over a closed window (`MainWindow::
  isClosed()`, its `deleteLater()` pending) is destroyed at once by its own `exec()`, and a test that no dialog
  opened watches `QEvent::Show` (`activeModalWidget()` misses it); a configuration dialog opened by
  `showDialog()` right after the core added a component can be replaced by the design panel's one turn later
  (select the component, then Edit, as a user does); `TestGuiServices`' materials and motors are empty
  (`addBuiltinMaterials()`, the example's motors); a design window's figure holder is at least about 605 px wide
  with Fusion (685 to 715 px with QMacStyle); `QStackedLayout::setCurrentIndex()` raises the new page above its
  siblings (the 3D overlay raises itself again at `View3D::surfaceChanged()`); a gl test that opens
  `WindowManager` windows, which `show()` themselves, sets `Qt::WA_DontShowOnScreen` at `QEvent::WinIdChange`
  (`OffTheScreen` in `exit/OpenDesigns3DExitOpenGlTests.cpp`); a dialog shown offscreen lays its children out more
  than once while it shows: what must act on its final size (the landing chart's fit) does so a turn of the event
  loop after its Show event; `QTreeView::scrollTo()` expands the collapsed parents of its row (a test that expands
  rows as a user does clicks the expand indicators, top down); `setCurrentIndex()` at a mouse press or hover scrolls a
  row shown in part into view, and the view then finds another row under the mouse (`widgets/PressedIndex.h`'s
  `makePressedIndexCurrent()`; a list that scrolls by its keys blocks its own `entered()` meanwhile); a view of single
  selection deselects its row at a Ctrl+click (override `selectionCommand()`); Qt's traps on other platforms are in
  section Portability. On Windows, Qt's `bin` must be on PATH to run the GUI and its tests (also ctest's listing)
- After a change to `gui/`, the `tidy` and `asan` presets as for the core

## clang-tidy
The `tidy` preset and CI run clang-tidy (`.clang-tidy`) with warnings as errors:
- Naming: types, namespaces and template parameters `CamelCase`; functions, methods and variables `camelBack`;
  private and protected members `m_`; mutable globals `g_`, mutable statics and static members `s_`; constexpr,
  static and global constants `kCamelCase` (a local non-`constexpr` `const`: `camelBack`); enum constants and
  macros `UPPER_CASE`
- Every getter and pure function is `[[nodiscard]]`; single-argument constructors are `explicit`
- No pointer arithmetic, `reinterpret_cast` or `const_cast` (`std::bit_cast` for the bits of a double); include
  exactly the headers whose symbols you use (misc-include-cleaner, which does not see a member used through a
  `std::shared_ptr<const T>`: bind a `const T&`); `std::format`/`std::print`, never printf or iostream formatting;
  no `std::getenv` in a test (concurrency-mt-unsafe). GCC's `-Wdangling-reference` (ci-gcc) flags a reference to
  the result of a function given a temporary `const std::string&` or `const QString&`: take `std::string_view`
- OpenGL: the types and constants (`GLuint`, `GL_TRIANGLES`, ...) come with `<QOpenGLFunctions_3_2_Core>`, and
  `.clang-tidy`'s misc-include-cleaner ignores the system headers that hold them. A vertex attribute's offset is
  `std::bit_cast<const void*>(std::uintptr_t{offsetof(Vertex, normal)})` (or
  `QOpenGLShaderProgram::setAttributeBuffer()`); `glGetString()`'s result goes into a `const void* const` and is
  `static_cast` to `const char*` (`reinterpret_cast` and a pointer-to-pointer `std::bit_cast` are both flagged)
- A suppression is `// NOLINTNEXTLINE(check-name): reason` on a line of its own, short enough not to be wrapped,
  or for a whole table a `// NOLINTBEGIN(check-name): reason` ... `// NOLINTEND(check-name)` block; never a
  trailing `NOLINT`
- Split long functions into helpers (readability-function-cognitive-complexity). A `TEST` body made only of gtest
  macros is not counted, but a loop, branch or lambda in it brings the full count, about 4 per macro (a helper
  with `EXPECT`s: a named functor or function, not a lambda). bugprone-unchecked-optional-access does not see
  `ASSERT_TRUE(o.has_value())`: return a plain value after `ADD_FAILURE()`. clang-analyzer takes a loop's pointer
  whose `dynamic_cast` gave null for a null pointer: ask a predicate over a reference
- Versions: CI's Linux jobs take Arch's newest clang-tidy and clang-format (23.1.x), a developer's system may have 22
  or 23 (`clang-tidy --version`): the code is clean for both. Each flags what the other does not (23.1:
  misc-const-correctness on variables, references and pointees, readability-redundant-*, modernize-use-string-view,
  performance-faster-string-find, performance-string-view-conversions, bugprone-std-exception-baseclass; 22:
  bugprone-inc-dec-in-conditions for a counter changed in a lambda, misc-const-correctness on some pointees) and
  formats a few constructs differently, and misc-include-cleaner goes by the Qt it reads (`<QLatin1Char>` or `<QChar>`
  for `QLatin1Char`, `<QtContainerFwd>` for `QStringList`, ...). Before a push, check with the version the system
  lacks, from PyPI: `python3 -m venv <dir> && <dir>/bin/pip install clang-tidy==23.1.3 clang-format==23.1.3` (a 22
  where the system has a 23), then after a `tidy` preset build `<dir>/bin/clang-tidy -p build/tidy --quiet <file>` on
  every `.cpp` you created or changed and `<dir>/bin/clang-format --dry-run --Werror <files>`; both versions of both
  tools must be clean (reshape code that the two clang-formats format differently). As Qt 6.12's
  `QVariant` takes a `QString&&`, performance-no-automatic-move refuses a `const` local returned into another type
  (`return {tip};` into a `QVariant`): construct explicitly, `tip.isEmpty() ? QVariant() : QVariant(tip)`
- A sweep by hand (clang-tidy over `compile_commands.json`, the duplicate-symbol scan of the object files for the
  macOS trap of section Portability) skips `build/<preset>/_deps/`: rocketplot's sources and objects are there

## Portability
Code must build warning-free and pass its tests on Linux, macOS and Windows (the `ci-*`, `tidy` and `dist-*` presets
build with `-Werror` under GCC and Clang, `/W4 /WX /utf-8` under MSVC). CI builds all three; locally only Linux is
built. Use the standard library (`<filesystem>`, `<thread>`, `<chrono>`) over POSIX or Win32 APIs; when an OS API
is unavoidable, keep it in one source file behind an `#ifdef _WIN32` / `__APPLE__` / `__linux__` split, with a
branch for each platform (as `src/cli/DataDirectory.cpp` does). Traps CI has caught:
- MSVC: the iterators of `std::array`, `std::vector` and `std::string_view` are classes, so never `auto*` for
  `begin()`/`end()` or an algorithm's result; no implicit narrowing (C4244/C4267), also none through a standard
  template's forwarding, which GCC and Clang do not report inside a system header (`std::pair<float, float>{0, 1}`,
  `emplace_back(1)` into floats: `1.0F`); a constant condition is C4127; no local named `near`, `far` or `free`; a
  non-ASCII character in a string literal is written as an escape; node containers (`std::map`, ...) are not
  nothrow-movable, so a `std::vector` copies an element holding one when it grows (hold such an element by
  `std::unique_ptr` when it also holds a move-only member); an `std::optional` of a type that cannot move is
  `emplace()`d, never initialized from a conditional (C2280); a pointer to a member of a class that is incomplete in
  a header can get another representation in each translation unit (`/vmb`): use a `std::function`; in Release
  `a >= b ? a : b` on doubles or floats can become `maxsd` or `maxss`, so decide signed zeros and NaN explicitly
  (`MathUtil::javaMax`/`javaMin`; JOML's float ternaries: `Vector3f::min()`); `connect()` in a lambda nested in a
  member function's lambda that does not capture `this` (a `[&]` inside a `QTimer::singleShot()` functor) is C3493
  and C2065 '__this', even as `QObject::connect()` (QObject has a non-static `connect()` too): make the connection
  in a free function
- `std::stop_source::request_stop()` is `const` in libstdc++ only (clang-tidy here then asks for a `const`
  pointee, which breaks macOS and Windows): call it through a non-const reference
- Apple libc++ lacks `std::ranges::contains`/`shift_*`/`fold_*`, `std::views::zip`/`enumerate`/`chunk`/`slide`/
  `stride`/`cartesian_product`/`join_with`/`concat`/`adjacent`, `std::generator`, `<stacktrace>`, `flat_map`,
  `move_only_function`, chrono time zones and floating-point `std::from_chars` (parse with
  `Strings::javaParseDouble` or fast_float)
- Apple Clang's `-Wdouble-promotion` refuses a float in braces, `double{size.width}`, which Clang and GCC on Linux
  accept: `static_cast<double>(size.width)`
- macOS: two functions of one namespace that differ only in their return type are one symbol there (Linux links
  them); give every test helper a distinct name
- GCC's `-O3 -Wnull-dereference` (ci-gcc) gives false positives without a line: on `QPointer::operator->` into an
  inline accessor (take `data()` into a raw pointer and `QTROCKET_ASSERT` it), on `EXPECT_EQ` of a
  `std::vector<std::string_view>` (use `std::string`) or of two `std::vector<double>` (compare their texts), on
  indexing a copied `std::vector` in a `TEST` and on a `std::vector::insert()` of `std::move_iterator`s of
  `shared_ptr`s (reserve and `push_back()`); its `-Wmaybe-uninitialized` takes the copy of a struct whose
  `std::optional` member was reset just before for a read of what the reset destroyed (copy first, then reset); its
  `-Wshadow` refuses a local `data` in a `QWidget` member (`QWidget::data`) and a parameter `info` of a `TEST_P`
  suite's naming lambda (GoogleTest's own)
- Qt: a `QMessageBox` has no window title on macOS; `QWidget::windowFilePath()` keeps native separators on Windows,
  `QSettings::fileName()` forward slashes; on macOS an exception thrown in an event handler terminates before
  `notify()`; Apple arm64 fuses `a * b + c` (in Qt's `QTransform` and `QPainterPath` too), so a hit test exactly
  on an edge may flip, and text positions pass through `QFixed` (1/64 px); CI's Qt has no TIFF image plugin
- OpenGL: the offscreen platform has OpenGL only through X11 (GLX): without a display `QOpenGLContext::create()`
  fails silently, and on macOS and Windows it has none (`create()` warns "This plugin does not support
  createPlatformOpenGLContext!", as it does under `QT_QPA_OFFSCREEN_NO_GLX`). Offscreen under Xvfb gives a
  compatibility profile (`format()` says so from Qt 6.12 on; `GL_CONTEXT_PROFILE_MASK` tells with every Qt): a
  core-profile mistake shows on Linux only under `xcb`, which gives a real core context. A free `glXxx()` is
  deprecated on Apple (an error under `-Werror`) and on Windows binds `opengl32.dll`'s OpenGL 1.1, never Qt's
  `opengl32sw` (Mesa 11.2.2: OpenGL 3.0 without the core profile, too old for the 3D view). A driver may lack MSAA or
  anisotropy: clamp to `GL_MAX_SAMPLES` and `GL_MAX_TEXTURE_SIZE`, check the extensions. `GLsizeiptr` is `long long`
  on 64-bit Windows and `long` elsewhere, `GLsizei` an `int`: convert from `std::size_t` and `qsizetype` explicitly.
  Qt's `<qopengl.h>` does not include `<windows.h>`. llvmpipe runs one thread per CPU for each context (keep OpenGL in
  one process). The first `QOpenGLWidget` in a shown window recreates the window's native handle, and a
  `QOpenGLWidget`'s context goes when it changes top-level window (release its objects on
  `QOpenGLContext::aboutToBeDestroyed`, with the context current). Apple's GLSL compiler meets `fragment.glsl`'s
  `mediump` and `flat int` under `#version 140`: only the gl suite on macOS compiles it there; its software renderer
  (OpenGL 4.1 core) reports a texture by the precision it stores, not the one asked for: a `GL_DEPTH_COMPONENT24` as
  `GL_DEPTH_COMPONENT32`, a `GL_RGBA16F` as `GL_RGBA32F` (a test accepts both)
- Java's `Math.round(double)` is `MathUtil::javaRound()` (`floor(x + 0.5)` computed exactly: ties toward positive
  infinity): neither `std::round` (halves away from zero) nor `std::floor(x + 0.5)` in double (0.49999999999999994
  gives 1 there); `Math.round(float)` is the same on the float widened to double, narrowed to `int`
- Files are opened in binary mode and lines end with `'\n'` on every platform; paths go through
  `pathFromUtf8`/`pathToUtf8` (`util/FileIo.h`); `/x` is not `is_absolute()` on Windows
- GoogleTest removes its flags from `main`'s `argv` in place (on Windows the C runtime's `__argv` too): read
  `::testing::internal::GetArgvs()`
- Java, glibc, Apple's libm and MSVC's UCRT differ in the last bits of transcendental functions. Pin a double
  exactly (`EXPECT_EQ`) only for the results of `+ - * /`, `sqrt` and integer operations, or for text read and
  written without arithmetic; otherwise use a tolerance, with an absolute floor for a value that is zero but for
  rounding. A flight at the default 0.05 s time step is chaotic: never pin a row count, a late event time or a
  summary value of a fresh flight (stored flight data round-trips exactly)

## OpenRocket and the plan
- OpenRocket's source, the reference for every port, is a read-only checkout beside the main QtRocket checkout
  (`/home/travis/Development/openrocket`; `tests/data/goldens/manifest.json` names the goldens' commit); never
  modify it. Java values no JUnit test pins come from a small Java program run against its compiled core
  (`core/build/classes/java/main`, JDK 17; Swing's in `swing/build/classes/java/main`, and a probe that makes Swing
  panels runs under `xvfb-run` with `-Djava.awt.headless=false`; `SwingPreferences.clearPreferences()` removes the
  node other instances still hold: reset a key with `putString(key, null)`; a Swing class's static translated texts
  read before the injector is set are `[key]` placeholders). A probe whose output a test pins goes into
  `tools/` (`openrocket-gui-pins/` for a generated GUI table, `openrocket-probes/` for values pinned by hand)
- The roadmap (Milestones 1 to 9) was a file outside the repository and is gone: its decisions live here, in
  `docs/gui-differences.md` and in the comments that name them (`U-M5-7`, `O-M7-6`, `D12`, "plan section 13", ...),
  and such a name leads to no other document
