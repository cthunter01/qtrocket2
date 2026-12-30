# OpenRocket's GUI on the scenarios of the GUI's exit tests

`tools/openrocket-gui-reference` runs OpenRocket's own Swing GUI code (Java) on scenarios of user
actions and writes the references QtRocket's GUI is compared with: `tests/data/goldens/gui/<scenario>/`.
The data is committed; neither CMake nor CI ever needs Java.

Six schemas of scenarios:

- **Version 1** (Milestone 2, plan section 9.5, the exit test `FromScratchExitGolden`):
  `tests/data/goldens/gui/from-scratch/`, a rocket designed from scratch. OpenRocket's GUI code runs
  headless, with the dialogs replaced by the models they build, and without component presets and
  motors (see [Version 1: the design, headless](#version-1-the-design-headless)).
- **Version 2** (Milestone 3, plan section 10.5, the exit test `FlightConfigurationsExitGolden`): a
  design file opened, the Motors & Configuration tab and the design steps of version 1 but for the add
  buttons, Copy and Paste. OpenRocket's real `FlightConfigurationPanel`, its sub-panels and their dialogs
  run on a virtual display (`xvfb-run`), with the bundled motors and component presets (see
  [Version 2: the Motors & Configuration tab](#version-2-the-motors--configuration-tab)).
- **Version 3** (Milestone 4, plan section 11.6 E6, the exit test `SimulationsExitGolden`): the steps of
  version 2 and the Flight simulations tab: OpenRocket's real `SimulationPanel` and the dialogs of its
  actions (the settings dialog `SimulationConfigDialog` with the wind editor, the CSV import of wind
  levels and the aerodynamic lookup dialog, the run dialog, the confirmations), on the virtual display of
  version 2, every dialog answered from inside its modal loop; no simulation is run (see
  [Version 3: the Flight simulations tab](#version-3-the-flight-simulations-tab)).
- **Version 4** (Milestone 5, plan section 12.6 E3, the exit test `DesignTabExitGolden`): the steps of
  version 3 with OpenRocket's real configuration dialog (`ComponentConfigDialog`) and its Appearance tab
  (`AppearancePanel`: the 2D figure style, the 3D appearance of the outside and the inside, textures chosen
  through Select file's chooser), a material combo's "Add custom material" (`CustomMaterialDialog`) and the
  freeform fin editor's Scale Fin, and the Design tab's Edit > Select > Components of same color, Edit > Scale
  (`ScaleDialog`), the Materials preference page (`MaterialEditPanel`), View settings
  (`DisplaySettingsDialog`) and File > Save decal images... (`ExportDecalSelectionDialog`, its file chooser
  and `OverwritePrompter`), with a real design view (`RocketPanel`), on the virtual display of version 2,
  every dialog answered from inside its modal loop (see
  [Version 4: the Design tab](#version-4-the-design-tab)).
- **Version 5** (Milestone 6, plan section 13.6 E7 and the user's U-M6-9, the exit test `DesignView3DExitGolden`):
  the steps of version 4 with OpenRocket's own live 3D view in the design view (`RocketFigure3d` and its
  `GLScenePanel`: LWJGL on the virtual display's GLX, Mesa's llvmpipe): the view combo's 3D views, clicks on the 3D
  view (with Shift or Ctrl, and a double click), the zoom selector and the key F, the pan toggle and Escape, View
  settings' 3D rows, "3D Rendering" box and Advanced tab with Save as Default, the Graphics preference page's 3D group
  (`GraphicsPreferencesPanel`) and the view combo of a window File > New makes; the records hold the design view's
  ribbon, the 3D view's size, its camera after a discrete action, and the design's and the application's 3D settings
  (see [Version 5: the design view's 3D view](#version-5-the-design-views-3d-view)).
- **Version 6** (Milestone 7, plan section 14.6 "Interop" and the user's U-M7-7, the exit test
  `AnalysisToolsExitGolden`): the steps of version 4, on version 4's design view (no live 3D view: none of its steps
  needs one), and the analysis tools: Tools > Custom expressions (`CustomExpressionDialog` over `CustomExpressionPanel`,
  modeless, open across the steps done in it) with New expression and a row's Edit through the Expression Builder
  (`ExpressionBuilderDialog`) and its Operator Selector and Variable Selector, a row's Delete, Up and Down, and Close;
  and in the answers of the simulation settings dialog (version 3's) the simulation extensions of its Simulation options
  tab: an item of the "Add extension" menu (an extension's own or one of "Copy extension") with its configurator
  (Air-start, Roll Control, Stop Simulation), a row's Configure and Delete; the Flight simulations tab's Monte Carlo
  button (`LandingDispersionDialog`, its settings closed without a run); Tools > Component analysis
  (`ComponentAnalysisDialog`: its conditions typed, which the design view keeps); and Tools > Rocket optimization
  (`GeneralOptimizationDialog`: a stability optimization run to its end with OpenRocket's own threads, Apply
  optimization); the records hold the document's custom expressions, every simulation's extensions and Monte Carlo
  settings as the saver writes them, the design view's conditions of the CP, the custom expressions and optimization
  dialogs while they are open, and every dialog as it opened and as the answer left it (see
  [Version 6: the analysis tools](#version-6-the-analysis-tools)).

Each scenario directory holds:

| File | What it is |
|---|---|
| `scenario.json` | The scenario, written by hand: what a user does in the GUI, step by step (see [The scenarios](#the-scenarios)). The tool reads it; QtRocket's GUI exit test drives the same steps. |
| `rocket.ork` | The design as OpenRocket's Save as saved it at the end of the scenario: the document of the archive `GeneralRocketSaver` wrote (see [Determinism](#determinism)). Generated. |
| `state.json` | What OpenRocket's GUI had after every step, and the saved file as OpenRocket loads it (see [state.json](#statejson)). Generated. |
| `decals/<name>` | Versions 4 to 6: the decal images the scenario's textures use (version 4) or the design it opens holds (versions 5 and 6), copies of the files the scenario's Select file chooses (`tests/data/decals/`): the save names an image chosen from a file `decals/<file name>`, and the reference keeps only the archive's `rocket.ork`, whose loaders read the images next to it. Placed by hand; the tool checks that each is byte for byte the archive's entry (see [Version 4](#version-4-the-design-tab)). |

Files of the tool:

- `generate.sh`: compiles OpenRocket's core and Swing modules and the tool, runs the tool twice per
  scenario and checks that both runs wrote the same files (see [Regenerating](#regenerating)).
- `build.gradle`, `settings.gradle`: a stand-alone Gradle project that compiles OpenRocket's `core`
  and `swing` modules from a local checkout (read only) into `build/`, with the third-party
  dependencies their `build.gradle` files name, as `tools/openrocket-goldens` does for the core, and
  copies the `orc/` files of OpenRocket's preset submodule (`core/resources-src/datafiles/openrocket-database`)
  to `datafiles/components/database/` of its resources, as OpenRocket's own build does
  (`externalComponentsCopy`), for the start-up of version 2.
- `src/main/java/info/qtrocket/guireference/`: `GuiReference` (entry point, the start-ups, the runs,
  the checks, the files), `Scenario` (reads scenario.json), `Session` (one design window and the
  steps), `DialogFields` (the fields of the configuration dialogs), `EditActions` (Edit, Copy and
  Paste), `ComponentPaths`, `RocketState` (the state lines), `SimulationLines` (the lines of a loaded
  file's simulations), `DeterministicUuids` (a copy of the class of `tools/openrocket-goldens`), for
  version 2 `FlightConfigurationTab` (the tab and its steps), `Questions` (its modal questions,
  answered inside their modal loops), `DefaultIgnitions` (QtRocket's fix of bug 6 in the undo history)
  and `Reflection`, for version 3 `SimulationsTab` (the Flight simulations tab, its steps and its
  record) and `SimulationQuestions` (the dialogs of the tab, answered inside their modal loops), for
  version 4 `DesignTab` (the design view, the Design tab's steps and their record), `AppearanceSteps` (the
  edits of the configuration dialog's Appearance tab) and `DesignQuestions` (the Design tab's dialogs,
  answered inside their modal loops), for version 5 `DesignView3D` (the design view's live 3D view, its steps
  and their record; `DesignTab` has version 5's View settings controls and the Graphics page) and `Edt` (the Swing
  work of a step that runs on the tool's own thread), and for version 6 `AnalysisTools` (the analysis tools: the Tools
  menu's dialogs, their steps and their record, and the simulation settings dialog's edits of the extensions, which
  `SimulationQuestions` hands it), `MonteCarloSetup` (the Monte Carlo setup dialog and the simulations' Monte Carlo
  settings), `ComponentAnalysisConditions` (Tools > Component analysis and the design view's conditions of the CP)
  and `RocketOptimization` (Tools > Rocket optimization, its settings, run and Apply).
- `src/main/resources/logback.xml`: keeps OpenRocket's log to its warnings and errors.
- `near-ties/`: the near-tie check of the scenarios' optimizations (see [Determinism](#determinism)): `check.sh`
  [`--check`] runs `ScenarioCase` (OpenRocket's optimizer run lazily on a case and its decisions replayed, with the
  sources of `tools/openrocket-analysis`' optimizer family) on each case file `<scenario>.json` (the scenario's
  optimizationSetup step, which the script checks against `scenario.json`, and the same settings in the probe's
  form) and writes or compares its output `<scenario>.txt` (the steps, the optimum, the count of lazy evaluations,
  the smallest margins); a case with a near tie fails. Not part of the Gradle project.

QtRocket reads the files through `tests/core/goldens/GoldenGuiReference.h` (versions 1 to 6).
`tests/core/goldens/from_scratch_reference_golden_tests.cpp` (suite `FromScratchReferenceGolden`,
label `golden`) checks that the from-scratch state.json is the record of the committed scenario, that
the reference comes from the OpenRocket of the other goldens, and that QtRocket loads `rocket.ork`
without warnings into exactly OpenRocket's state.
`tests/core/goldens/flight_configurations_reference_golden_tests.cpp` (suite
`FlightConfigurationsReferenceGolden`, label `golden`) checks the same for the scenarios of version 2,
and moreover that each state.json is the record of its input file, that the start-up loaded QtRocket's
bundled databases, that the questions belong to their steps, that QtRocket loads the input into the
tree of the open step, that the archive held the thrust curves of the design's motors, and that the
expected differences (`kGuiExpectedDifferences`) name recorded questions, that OpenRocket's
Recovery and Stages tables shade no cell (bug 1) and their cells' overrides are those of the tree,
and that the records where the tool's fixes of bugs 5 and 6 show are those `kGuiToolFixes` lists.
`tests/core/goldens/simulations_reference_golden_tests.cpp` (suite `SimulationsReferenceGolden`, label
`golden`) checks the same for the scenario of version 3 (but the motor choosers, which it has none of), and
moreover that its input is the flight-configurations reference's save, that the scenario covers the tab and
its dialogs (plan section 11.6 E6), that no step of the simulations tab changes the component tree, that every
step of the tab changes what it is for (a cancelled one nothing), that the questions of each step are those
its answer answers in the order they open (`guiSimulationStepQuestions()`) and the file choosers chose the
answers' files, that QtRocket loads the input and the save into the simulations the open step and the last
record show (`guiSimulationStates()`), that the records' lookup files are files of the repository, that the
records of the tool's fixes are those `kGuiSimulationToolFixes` lists, and that OpenRocket's Paste follows its
rule in every record, so that `guiExpectedRecord()` makes QtRocket's (bug 27) where it differs (steps 29 to
33). The suites `GuiScenarioReaderV3` and `GuiRecordComparisonV3` there check the reader of version 3 and the
comparison of its records.
The scenario of version 4, `design-tab-edits` (`tests/data/goldens/gui/design-tab-edits/`; `design-tab/` is the
design-tab gui-pins family's inventory), is read through the same header and checked by
`tests/core/goldens/design_tab_reference_golden_tests.cpp` (suite `DesignTabReferenceGolden`, label `golden`),
which checks what `SimulationsReferenceGolden` checks for version 3 (its input is the simulations reference's
save), and moreover that the scenario covers the Design tab (plan section 12.6 E3), that every step of the Design
tab changes what it is for (the tool's checks, below) and none changes the simulations, that the Materials page
leaves the design's undo, redo and saved state as they were (bug 85), that the questions of each step are those its
answer asks in the order they open (`guiDesignStepQuestions()`), that the decal images of the save are the copies
in the scenario's directory and the fixtures the textures chose, that the exports wrote the images' bytes, that
QtRocket loads the save with the appearances, decals, materials and display preferences OpenRocket's load gives,
that the records' materials, default styles and display colours are values QtRocket stores in the same text, and
that the records of the tool's fixes of version 4 (bugs 64 and 68, and bug 6's after Undo and Redo; bug 71 shows in
none: the design's symmetric components have one diameter) are those `kGuiDesignTabToolFixes` lists (see
[Version 4](#qtrockets-fixes-of-openrockets-bugs-version-4)). The suites `GuiScenarioReaderV4` and
`GuiRecordComparisonV4` there check the reader of version 4 (and the steps and answers it refuses, as the tool
does) and the comparison of its records.
The scenario of version 5, `design-view-3d` (`tests/data/goldens/gui/design-view-3d/`, on the design-tab-edits
reference's save, with copies of its decal images), is read through the same header and checked by
`tests/core/goldens/design_view_3d_reference_golden_tests.cpp` (suite `DesignView3DReferenceGolden`, label `golden`),
as `DesignTabReferenceGolden` checks version 4, and moreover that the scenario covers the user's list U-M6-9, that every
click leaves the selection QtRocket's rules give, that the camera is recorded after the discrete actions only and
follows the zoom, that the design's eleven 3D document preferences are set, kept by Cancel and reloaded, and that the
records of the tool's fixes of version 5 (bugs 122 and 126, `kGuiDesignView3DToolFixes`) are those its list holds, each
naming the preferences its rule gives (see [Version 5](#qtrockets-fixes-of-openrockets-bugs-version-5)). The suites
`GuiScenarioReaderV5` and `GuiRecordComparisonV5` there check the reader of version 5 (and the steps it refuses, as the
tool does) and the comparison of its records (the camera's floats with the figure3d-scene family's tolerance).
The scenario of version 6, `analysis-tools` (`tests/data/goldens/gui/analysis-tools/`, on the design-view-3d
reference's save, with copies of its decal images), is read through the same header (`kGuiAnalysisToolsScenario`, the
steps of the analysis tools, the settings dialog's edits of the extensions, the record's members of version 6 and the
questions `guiAnalysisStepQuestions()` gives, the configurators among `guiSimulationStepQuestions()`'s) and checked by
`tests/core/goldens/analysis_tools_reference_golden_tests.cpp` (suite `AnalysisToolsReferenceGolden`, label `golden`),
as `DesignView3DReferenceGolden` checks version 5, and moreover that the scenario covers plan 14.6's list (each item
named, and each item it leaves out refused by the reader as by the tool), that every step of the analysis tools changes
what it is for (the custom expressions as the builder's answer left them, a cancelled builder nothing, the selected
simulation's extensions or Monte Carlo settings alone, the design view's conditions of the CP as the General tab left
them, the Rocket optimization dialog, the design by Apply optimization) and none changes what it is not for, that the
questions show what their answers typed (a number typed in a unit in SI units as QtRocket's units convert it), that the
Monte Carlo settings are those of the dialog as it closed, that the optimization seeks a stability, that QtRocket loads
the input and the save with OpenRocket's custom expressions, extensions (their configurations' texts as QtRocket's
saver writes them), Monte Carlo settings, optimized lengths and eleven 3D document preferences, and that the records of
the tool's fixes of version 6 (bugs 6, 126, 136 and 151, `kGuiAnalysisToolsToolFixes`) are those its list holds (see
[Version 6](#qtrockets-fixes-of-openrockets-bugs-version-6)). The suites `GuiScenarioReaderV6` and
`GuiRecordComparisonV6` there check the reader of version 6 (and the steps it refuses, as the tool does) and the
comparison of its records. The reader also gives the records' members of QtRocket's design: `guiCustomExpressions()`,
`guiSimulationExtensions()` and `guiLandingDispersionSettings()`.

The exit tests drive QtRocket's GUI through the same steps: `tests/gui/exit/from_scratch_exit_tests.cpp`
(`FromScratchExitGolden`, the driver `FromScratchScenario`) and
`tests/gui/exit/flight_configurations_exit_tests.cpp` (`FlightConfigurationsExitGolden`, the driver
`FlightConfigurationScenario`, which answers each question of the tab in QtRocket's own dialog, inside
its modal loop, as `Questions` answers OpenRocket's), `tests/gui/exit/simulations_exit_tests.cpp`
(`SimulationsExitGolden`, the driver `SimulationsScenario` with the questions of `SimulationsPrompts`,
which answers the settings dialog, the wind editor, the CSV import settings, the lookup dialog, the run
dialog and the confirmations as `SimulationQuestions` answers OpenRocket's, and refuses the steps and answers
the tool refuses, which `SimulationsScenarioTests.cpp` checks; its application's executor runs no
simulation, and the file choosers are the test script's) and, for version 4, `DesignTabExitGolden` in
`tests/gui/exit/`, which drives QtRocket's configuration dialog, Appearance tab and the Design tab's dialogs as
`AppearanceSteps`, `DesignTab` and `DesignQuestions` drive OpenRocket's, and, for version 5, `DesignView3DExitGolden`
in `tests/gui/exit/`, which drives QtRocket's design view with its 3D view (on the tests' headless 3D surface, sized as
the record's 3D view) as `DesignView3D` drives OpenRocket's, each click at a point its own camera picks the step's
component at, and, for version 6, `AnalysisToolsExitGolden` in `tests/gui/exit/analysis_tools_exit_tests.cpp`, whose
driver `AnalysisToolsScenario` (on the driver of version 4, in the application's own window, whose request files serve
the Tools menu's items) drives QtRocket's custom expressions dialog with its Expression Builder and selectors, the
settings dialog's "Add extension" menu and configurators, the Monte Carlo setup dialog, the component analysis dialog
and the Rocket optimization dialog (its run to its end, on the GUI thread: a stability goal flies nothing) as
`AnalysisTools`, `MonteCarloSetup`, `ComponentAnalysisConditions` and `RocketOptimization` drive OpenRocket's, and
refuses the steps the tool refuses (`AnalysisToolsScenarioTest` checks it). After every step they compare what
QtRocket's GUI shows with the step's record (`guiRecordDifferences()` of `GoldenGuiReference.h`; a record
of versions 2 and 3 after `guiExpectedRecord()`, which makes the expected differences, and in version 3
the Undo item after the cancelled New simulation, which the exit test lists), and then compare the save
with `rocket.ork` and the `loaded` state.

## Regenerating

Requirements as for `tools/openrocket-goldens`: JDK 17 (`java` on the path, or `JAVA=...`; the
script refuses another version, because `Double.toString`, which writes every number of the saved
file, changed in JDK 19), a checkout of OpenRocket (`OPENROCKET_DIR`, default `../openrocket` next
to the QtRocket repository; the reference records its commit, which should be the one of
`tests/data/goldens/manifest.json`), and either network access (Maven Central and JitPack, as
OpenRocket's own build) or a Gradle cache that already holds the dependencies of OpenRocket's core
and Swing modules (building OpenRocket once fills it). OpenRocket's Gradle wrapper is used. The
scenarios of versions 2 to 6 also need `xvfb-run` and the checkout's preset submodule initialized at the
commit the checkout records (`git -C <OpenRocket checkout> submodule update --init`); those of version 5 also
an Xvfb whose GLX gives OpenGL 3.3 (Mesa's llvmpipe does: OpenRocket's 3D view asks for 3.1 or later and its
shaders for GLSL 1.40) and LWJGL's natives for the machine (Linux), which the build takes from Maven Central (or
the Gradle cache) beside LWJGL itself.

```sh
tools/openrocket-gui-reference/generate.sh [--check] [<scenario>...]
```

The scenarios are the directories of `tests/data/goldens/gui` that hold a `scenario.json`, all of them
when none is named. The script checks the checkout as `tools/openrocket-goldens/generate.sh` does (no
modified tracked file, no untracked or ignored file among `core/src/main/java`, `core/src/main/resources`,
`core/build.gradle`, `core/libs`, `swing/src/main/java`, `swing/src/main/resources` and
`swing/build.gradle`, and for a scenario of version 2 to 6 the preset submodule at its recorded commit and
without local changes; `ALLOW_DIRTY=1` overrides and state.json then records `"dirty": true`), builds
with Gradle, and runs the tool twice per scenario with a fixed locale, time zone and encoding and a
fresh `java.util.prefs` store each time (OpenRocket's preferences at their defaults; see
[Determinism](#determinism)): into the scenario's directory and into a temporary one. A scenario of
version 1 runs headless, without a display; one of version 2 to 6 on a virtual display of its own
(`xvfb-run -a`, a screen of 1280 x 1024 at 24 bits and 96 dpi, which the script asks for, as Xvfb's own default
differs from one system to another; the session's `DISPLAY` and `WAYLAND_DISPLAY` are unset, so nothing is shown on the
desktop), with a fresh home and temporary directory (OpenRocket's motor library, thrust curve and preset directories
are there, and in version 5 the LWJGL libraries LWJGL extracts). FlatLaf sizes OpenRocket's UI font by the display's
resolution; the scenarios' files are the same at 96 dpi and at the 100 of Fedora's Xvfb. The script fails unless the
two runs wrote the same `rocket.ork` and `state.json`. A run of the from-scratch scenario takes about ten seconds once
Gradle has compiled OpenRocket (the first build takes a minute or two), one of a scenario of version 2, 3 or 4 about
ten to twenty (`generate.sh --check` of the five scenarios of versions 1 to 4: about a minute and a half), one of
the scenario of version 5 about fifty (its three runs make OpenRocket's live 3D view on llvmpipe, and its clicks wait
for RocketPanel's click counter, below), one of a scenario of version 6 about ten (`analysis-tools`, 30 steps with an
optimization run on OpenRocket's own threads: about ten seconds a run of its three runs, `generate.sh` of it about
twenty-five; the default `GUI_REFERENCE_TIMEOUT` holds it many times over).

`--check` writes nothing into the scenario directories: it runs each scenario as usual into the work
directory and compares the files with the committed ones (`<scenario>/<file>: same` or `DIFFERS`); the
exit status is 1 when one differs or is missing.

The order of the runs: a scenario of version 2 to 6 whose `open` step names a file of another scenario's
directory runs after that scenario when both run in one call, and opens the file that run has just
written (the tool's `--input`: the output directory of the other scenario, which is its own
directory, the one of `GUI_REFERENCE_OUT`, or with `--check` the work directory's). So
`flight-configurations`, which opens the from-scratch reference's `rocket.ork`, runs after
`from-scratch`, `simulations`, which opens the flight-configurations reference's, after that one, and
`design-tab-edits`, which opens the simulations reference's, after that one, `design-view-3d`, which opens the
design-tab-edits reference's, after that one, and a scenario of version 6 that opens the design-view-3d reference's
(Milestone 7's `analysis-tools`) after that one; one call regenerates them consistently (state.json records the
SHA-256 of the file it opened, see below). A scenario named alone opens the committed file.

Every run of the tool has a time limit (`GUI_REFERENCE_TIMEOUT`, in seconds, default 600; coreutils'
`timeout`): a run that takes longer is stopped and the script fails, so that a modal dialog nobody
answers cannot keep it waiting (the tool also closes such a dialog itself and fails the step: see
[The checks](#the-checks); a step of version 5 waits at most two minutes for a frame of the 3D view). The default
holds the scenario of version 5 too (a run of its three runs took about fifty seconds here).

Environment: `GUI_REFERENCE_SCENARIOS=<directory>` reads the scenario directories from there instead
of `tests/data/goldens/gui` (to try a scenario before it is committed; its `open` step still names a
file of the repository, or of a scenario directory of the same call, see the order above);
`GUI_REFERENCE_OUT=<directory>` writes `<directory>/<scenario>/` instead of the scenario's
directory; `GUI_REFERENCE_WORK=<directory>` keeps the work files there (per scenario: the archives
every run saved, the second run's output, and for versions 2 to 6 the runs' preferences, home
directories and logs, and for versions 4 to 6 the exports of Save decal images in `saves/<run>/exports/`; a recorded
run of version 2 to 6 that fails one of [the checks](#the-checks) leaves
the records up to the failed step's in `<scenario>/first-run/saves/recorded/records-of-the-failed-run.json`,
to see what the step left); `GUI_REFERENCE_TIMEOUT=<seconds>` is the time limit of a run.

Edit a `scenario.json` by hand and regenerate: `FromScratchReferenceGolden` fails while the
from-scratch state.json records another scenario (the SHA-256 of its bytes); a state.json of version 2
to 6 records its scenario and its input file the same way, which `FlightConfigurationsReferenceGolden`
(and `SimulationsReferenceGolden`, `DesignTabReferenceGolden`, `DesignView3DReferenceGolden`,
`AnalysisToolsReferenceGolden`) checks (`flight-configurations` opens the from-scratch reference's `rocket.ork`,
`multi-stage` a re-save of `tools/openrocket-goldens`, `simulations` the flight-configurations reference's
`rocket.ork`, `design-tab-edits` the simulations reference's, `design-view-3d` the design-tab-edits reference's,
`analysis-tools` the design-view-3d reference's: regenerate them after a change of those; a call without scenario
names regenerates `from-scratch` before `flight-configurations`, that before `simulations`, that before
`design-tab-edits`, that before `design-view-3d` and that before `analysis-tools`).

## How OpenRocket is run

### Version 1: the design, headless

- **Start-up** as `SwingStartup.runInEDT` does it, without its windows: the `GuiModule` and
  `PluginModule` injector, `startLoader()` with the component presets and the motors bypassed
  (`openrocket.bypass.presets`, `openrocket.bypass.motors`: both databases empty, as QtRocket's
  start-up of Milestone 2 has them), `loadDefaultUnits()`, `loadDefaultComponentMaterials()` (Balsa
  for fin sets, Polystyrene for nose cones) and the material databases. The exception handler
  fails the run; no look and feel is set (nothing is drawn).
- **The window** (`Session`): the parts of `BasicFrame` and `DesignPanel` that run headless, wired as
  they wire them: the component tree's `DefaultTreeSelectionModel`, the `DocumentSelectionModel`, a
  `BasicTree` with a `ComponentTreeModel` (what `ComponentTree` is, without its renderer and drag and
  drop), `ComponentAddButtons` with its `ComponentButton`s, the `UndoRedoAction`s, and the sustainer
  selected when the window opens (`BasicFrame.java:363-372`).
- **Three runs** in one JVM, each after `DeterministicUuids.reseed("gui/<scenario>")`
  (`gui/from-scratch`): a warm-up run (static initializers draw UUIDs the first time a class is used),
  a recorded run, whose records go into state.json and whose save is the reference, and a plain run
  that asks nothing between the steps. The recorded run calls every getter of every component after
  each step (the records), as a GUI's figure and tree do, and getters store what automatic dimensions
  compute; the tool fails unless both runs saved the same document, so the reference does not depend
  on when a GUI asks.
- **The load** of the saved file, for state.json: `GeneralRocketLoader` in the same JVM, so in the
  environment of the GUI (its default component materials: a new component of the loader starts with
  them, which shows in the number of change events). The tool loads both the reference and the
  archive and fails unless they give the same state.

#### What runs and what is replaced

What runs is OpenRocket's own code wherever it runs without a display. What cannot is replaced by
the calls it makes, copied line for line (each place names its source lines), but for the calls that
change only the window or the application, which the table lists:

| GUI action | What the tool runs |
|---|---|
| File > New | `OpenRocketDocumentFactory.createNewRocket()` (`BasicFrame.newAction`) and the window above |
| A click on rows of the component tree | `JTree.setSelectionPaths` on the tree, with the paths of `ComponentTreeModel.makeTreePath` |
| An add button | `ComponentButton.doClick()`: Swing's own add logic (`ComponentButton.fireActionPerformed`, `ComponentAddButtons`' body component and stage rules, the undo position "Add ...", the new component selected). It stops with a `HeadlessException` where `ComponentConfigDialog.showDialog` makes the dialog. |
| The configuration dialog opens | What `ComponentConfigDialog.showDialog` does after it made the dialog (`ComponentConfigDialog.java:275-291`): the undo position "Modify <component name>" for an existing component (none for a new one). The parts library it opens for a new component with a preset type (`AutoOpenPartsLibrary`, on by default) is taken as closed without a choice: QtRocket has no parts library before Milestone 3. |
| A field of a dialog | The model the dialog builds for that field, with the same class and arguments (`DialogFields`, each field with its source line): a spinner's `DoubleModel` gets the unit chosen in its `UnitSelector` (`setCurrentUnit`) and the typed text through its `ValueSpinnerModel.setValue(String)` (OpenRocket's `ExpressionParser`, the unit conversion, the bounds), an integer spinner its `IntegerModel` spinner model, a combo box `setSelectedItem` of its `EnumModel`, `TransitionShapeModel` or `MaterialModel` (only the model's own items), a check box its `BooleanModel` (clicked only when its state differs), an Automatic check box its `DoubleModel.getAutomaticAction()` (`putValue(SELECTED_KEY)`; refused where the panel disabled the box: `DialogFields.AutomaticBoxes` copies the rules of `NoseConeConfig`, `BodyTubeConfig` and the packed diameter of `ParachuteConfig`, `ShockCordConfig` and `MassComponentConfig`, with what they do to the component when the dialog opens), the cluster buttons of an inner tube the configuration they set, a text field what its `TextFieldListener` does on focus lost. The dialogs themselves are JDialogs, which a headless JVM cannot make, and their panels need the dialog as their parent. |
| OK | The dialog's `windowClosed` handler: the models invalidated, the component's config listeners cleared (`ComponentConfigDialog.java:73-81`) |
| Edit > Edit (or a double click) | `RocketActions.EditAction.editComponents()`, copied (`EditActions`), then the dialog as above |
| Edit > Copy, Edit > Paste | `RocketActions.CopyAction.copyComponents()` and `PasteAction.pasteComponents()` with their helpers and enabling rules, copied (`EditActions`), on OpenRocket's `OpenRocketClipboard` and `RocketActions.copyComponentsMaintainParent`: the action classes cannot be made headless (their constructors read the menu shortcut key of the toolkit, `RocketActions.KeyStrokes`, which the headless toolkit refuses). Left out: the branches for simulations and the last call, `parentFrame.selectTab(DESIGN_TAB)`. |
| Edit > Undo, Edit > Redo | OpenRocket's `UndoRedoAction`s (`actionPerformed`) |
| Convert to freeform | The button's action (`FinSetConfig.java:66-94`): the undo position "Convert fin set", `FreeformFinSet.convertFinSet`, the old dialog closed and the dialog of the freeform fin set opened as of an existing component |
| The fin point table | `FinPointTableModel.setValueAt` (`FreeformFinSetConfig.java:1000-1036`: the text in the default length unit through `UnitGroup.fromString`, `FreeformFinSet.setPoint`, the first and last rows editable in X only) and `InsertPointAction` / `insertPoint()` (`:592-607`, the midpoint after the selected row). Left out: `beginFinPointEdit()` and `commitFinPointEdit()` around `setPoint` and `addPoint` (`:1024-1029`, `:601-606`), which keep the fin editor's own edit history (its `FinPointFigure`'s, apart from the document's undo), and `updateFields()` after `setPoint` (`:1031`), which refreshes the dialog's fields and figure |
| File > Save as | `BasicFrame.saveAsAction` and `saveAsOpenRocket` (`BasicFrame.java:2167-2250`): the design information dialog when `ShowSaveRocketInfo` asks for it (on by default; the rocket selected first, its Designer, Kit name and Revision fields through `RocketConfig`'s `TextFieldListener`), the file name with `FileHelper.forceExtension(..., "ork")`, `StorageOptionChooser.verifyStorageOptions` (it asks nothing for a design without simulation data), the file type, `GeneralRocketSaver.save(file, document, progress)` as `SaveFileWorker` calls it, `setFile` and `setSaved(true)`. No preview image: `generatePreviewImage()` draws the rocket panel's figure, which the tool does not lay out as a window's, so the reference saves none (versions 1 to 3 were made so and are not regenerated); QtRocket's GUI saves hold one right after `rocket.ork` since Milestone 5 (plan section 12.6 E6), which the exit suites check on their own (`tests/gui/SavedPreviewChecks.h`: `withSavedPreviewEntry()` of the recorded `archiveEntries`) and `InteropCheck` allows. Left out: `MRUDesignFile.addFile` (`:2180-2181`, the list of recent files), `setTitle()` (`:2250`, the window's title) and `restoreFocus()` (`:2185`). The tool fails rather than overwrite a file (Save as would ask). |

The tool fails on anything a GUI would show a message box or a question for: a disabled button or
action, an Automatic check box its panel disabled (a nose cone's base diameter while no body
component follows it, say), an item a combo box does not have, an unknown field, a step of a dialog while none is open
(or the other way round), a step in a dialog that changes the tree (which closes the dialog). It
also fails on a step that sets a value (`type`, `choose`, `check`, `editPoint`, `insertPoint`) but
leaves the component tree as it was (its digest the same as after the step before): a value the
field already has would check nothing, since a GUI whose field does nothing passes it too
(`FromScratchReferenceGolden` checks the committed record for the same). The
insert-position question of the body component and stage buttons is never asked by the scenario:
it adds a body component only when the selected one is the last of its stage.

### Version 2: the Motors & Configuration tab

Everything runs on the event dispatch thread of a JVM with a (virtual) display.

- **Start-up** as `SwingStartup.runInEDT` (`:195-239`) does it, on the event dispatch thread, without
  its windows: the `GuiModule` and `PluginModule` injector; the look and feel of the preferences
  (`GUIUtil.applyLAF()`: FlatLaf Light, OpenRocket's default); the one-time question whether OpenRocket
  may look for updates on the internet answered "Decline" (`requestUpdateCheckPermission`:
  `setUpdateCheckPermission(false)`, which turns off the motor database's update check at start too;
  QtRocket has no network features); `guiModule.startLoader()` with the bundled databases:
  `MotorDatabaseInitializer` copies the bundled motor database (`initial_motors.db` and
  `metadata.json`) into the motor library directory of the run's fresh home directory, which the motor
  loader reads, and the preset loader reads `datafiles/components` (`internal/` and the submodule's
  `database/`, the 31 files of QtRocket's `data/components`); the user's thrust curve and preset
  directories (in that home directory) are empty. The tool waits for both loaders, so that no
  "Loading motors" dialog shows, then `loadDefaultUnits()`, `loadDefaultComponentMaterials()` and the
  material databases. state.json records what was loaded (`startup`: 1458 motor sets of 1588 motors,
  5228 presets). The exception handler fails the run. One JVM runs one scenario, so every scenario
  has a start-up of its own.
- **File > Open** (`Session.open`): `BasicFrame.open(file, parent)` (`:1586-1673`) with
  `OpenFileWorker.doInBackground` (the load from the file the `open` step names, then `setFile` and
  `setSaved(true)`); a load with warnings fails the tool (OpenRocket shows them in a dialog). Left out:
  `MRUDesignFile.addFile` and `closeIfReplaceable()`.
- **The window** (`Session`): as in version 1, with the Motors & Configuration tab after the design
  panel (`BasicFrame.java:251`). The window's tab is a field of the session (`tab` steps): a click on
  the Motors & Configuration tab runs `FlightConfigurationPanel.takeTheSpotlight()`, as
  `BasicFrame.stateChanged` does (the focus to the current sub-tab's table, and the design selection
  becomes its selected columns' components); one on the design tab gives the tree the focus.
- **The tab** (`FlightConfigurationTab`): OpenRocket's real `FlightConfigurationPanel` (with
  `MotorConfigurationPanel`, `RecoveryConfigurationPanel`, `SeparationConfigurationPanel` and the motor
  mount table) in a frame on the virtual display (1100 x 600), the technique of the config-tab scout's
  TabProbe and of the flight-config pins (`tools/openrocket-gui-pins`, FlightConfigurationOperationsProbe).
  The panel needs its BasicFrame (New and Duplicate look the document up in BasicFrame's list of
  frames, `findDocument`; a column of a table selects its components in the design through
  `BasicFrame.setSelectedComponents`): the tool allocates one without running its constructor (which
  builds OpenRocket's whole window), sets the three fields the panel uses (the document, the rocket and
  the window's `DocumentSelectionModel`) and registers it in `BasicFrame.frames`. Every step of the
  tab clicks OpenRocket's own buttons (`JButton.doClick`), tables (`JTable.changeSelection`, as
  BasicTableUI's mouse handler: Ctrl toggles, Shift extends) and sub-tabs (`JTabbedPane.setSelectedIndex`);
  the motor mount check box is `MotorMountTableModel.setValueAt`, which a click on it runs
  (`GUIUtil.BooleanTableClickListener`).
- **The questions** (`Questions`): the operation's modal dialog (the motor chooser, the ignition,
  deployment, separation and rename dialogs, the message of "Save as default") is answered by the
  step's `answer` from inside its own modal loop: before the operation runs, the answer is queued on
  the event dispatch thread, which the dialog's `setVisible(true)` pumps while it is open; the answer
  sets the dialog's widgets as a user does (radio buttons and buttons `doClick`, combo boxes
  `setSelectedItem` of their own items, a spinner's text committed through its model's
  `setValue(String)` after the unit chosen in its unit selector, a text field `setText`, the motor
  chooser's search field typed over one character after the other with `replaceSelection`, a
  document event each, as a user types and as QtRocket's exit test types it) and closes it with its
  button, and the operation goes on with what the dialog left. A value equal to what a field shows
  is left alone, as a user who leaves the field as it is. A step whose operation asks no question
  must have no answer, one that asks must have one; a modal dialog that opens while an operation
  runs and that no queued answer takes (a second question, a message OpenRocket shows) fails the
  step and is closed as it shows (an AWT listener of `COMPONENT_SHOWN`), so that the tool fails
  with the step's name instead of waiting in that dialog's modal loop.
- **Three runs** in one JVM as in version 1, each after `DeterministicUuids.reseed("gui/<scenario>")`
  and with OpenRocket's preferences as the start-up left them (a run stores some: the motor chooser's
  preferred thrust curves and filters, the default configuration name of "Save as default", window
  sizes); the window is closed after each run.
- **The load** of the saved file as in version 1, with the simulations described (`SimulationLines`).

#### QtRocket's fixes of OpenRocket's bugs

QtRocket fixes OpenRocket's bugs of plan section 10.3 (the user's U-M3-5 and the answers of 2026-10-26
and 2026-10-27). Where a fix shows in a scenario, the tool either makes the fix in OpenRocket's run, so
that the reference is OpenRocket with QtRocket's fix, or fails on the step, so that the scenario avoids
the bug:

| Bug | What the tool does |
|---|---|
| 1: the deployment and separation dialogs always start on "this configuration"; the Recovery and Stages tables never shade a cell | Recorded as OpenRocket shows them: the questions' `scope` (where QtRocket's start on the cell's state: `kGuiExpectedDifferences` names each) and the recovery and stage cells' shading (none), with whether each cell's configuration has an override of its own (`containsId`, the state QtRocket's shading shows: `guiExpectedRecord()` expects QtRocket's table to shade every cell without one). An answer always names its scope. |
| 2: the ignition dialog starting on "all configurations" shows the cell's own values | Recorded as OpenRocket shows them (the question's `event` and `delay`); an OK answer gives every value, so that both end alike. |
| 3: Cancel changes the design (the ignition's start values set back through the setters, the separation's live edits, the panels' loops after Cancel) | The tool fails on a cancelled question that changed the component tree ("OpenRocket's Cancel changed the design"). A Cancel answer sets no field. |
| 4: an ignition "for this configuration only", and Reset ignition, on a cell without a motor configuration of its own edit the mount's default | The tool fails on such a cell before it clicks. |
| 5: New, Duplicate and the motor mount check box add no undo position | The fix is made: the tool adds QtRocket's undo positions ("New Configuration", "Duplicate Configuration", "Modify motor mount") right before them, as the flight-config pins do. `kGuiToolFixes` of `GoldenGuiReference.h` lists the records whose Undo or Redo text shows one. |
| 6: a copy of the rocket (every state of the undo history) loses the mounts' default ignitions | The fix is made (`DefaultIgnitions`): the tool keeps beside each state of the undo history the default ignitions the rocket had when the state was stored, and gives them back to the mounts after an undo or a redo. Copy and Paste, whose copies lose them too, are not steps of version 2. `kGuiToolFixes` lists the tree lines of the undo and redo records where a default ignition other than OpenRocket's new one (`AUTOMATIC:0.0:false`) shows; the later records and the save keep it too. |
| 7: the chooser's close button keeps an earlier OK | The window's close button is never a step. |
| 8: the chooser reopened for a cell with a delay that is no standard delay of the motor shows the closest standard one | The tool fails when the chooser opens for a cell with a motor and shows another delay (a NaN delay excepted, which QtRocket opens alike). |
| 11: "NaN" (or an infinity) is taken as a delay | The tool refuses such a delay text. |
| 20: a click on a row or a curve ends on another curve of the set ("Hide very similar thrust curves") | The tool fails when the chooser shows another curve than the one the click chose (`selectMotor(set)`, the preferred or first curve, or the curve of `curve`). |
| 21: the chooser keeps a row of an earlier opening selected, and shows its motor, when the search, the filters or the mount's limits hide the configured motor | The tool fails when the chooser opens for a cell with a motor and shows another one. |
| an answer that changes the design without a change event (QtRocket's operations always fire one) | The tool fails on an operation that changed the component tree while the rocket fired no change event. |

Bugs 9, 10 and 12 to 19 concern the chooser's filters and name column, the thrust-curve plot, the parts
library and the preset loader, which no step reaches.

#### The checks

Besides the failures above and those of version 1 (a disabled button or sub-tab, a click on the tab or
sub-tab already shown, a cell or column the table does not have, a component the motor mount table
does not list or a check box already in the state asked for, an item a combo box does not have, a field
a dialog disables), the recorded run checks every step:

- a field step changes the component tree, as in version 1;
- an operation of the tab (every step of the tab but `configTab` and `selectCells`) changes the
  component tree, but for a question cancelled (`"button": "cancel"`, New excepted, whose new
  configuration is a change), which must leave it as it was; an operation that changes it fires a
  change event of the rocket;
- an operation asks no question that its answer does not take (`Questions`: a second modal dialog
  is closed and fails the step);
- the steps of the tab need the window's tab `flightConfiguration`, a `select` the design tab; the
  steps of a sub-panel (`selectMotor`, `deleteMotor`, `selectIgnition`, `resetIgnition`, `mountCheck`;
  `selectDeployment`, `resetDeployment`; `selectSeparation`, `resetSeparation`) its sub-tab;
- Save as fails where `StorageOptionChooser` would ask how to store simulated data (a simulation with
  data and storage options not set explicitly) or the saver cannot read a decal's image.

### Version 3: the Flight simulations tab

Everything runs as in version 2 (the start-up, File > Open, the window with the design tree and the Motors &
Configuration tab, the three runs, the load), and the window has OpenRocket's real Flight simulations tab:

- **The tab** (`SimulationsTab`): OpenRocket's `SimulationPanel` (its table, a `ColumnTable` with the panel's
  `SimulationTableModel` and a `ColumnTableRowSorter`, its twelve actions and its header's column chooser) in a
  frame of its own on the virtual display (1100 x 600). It is the first panel of the window, as `BasicFrame`
  makes its `SimulationPanel` before anything else (`BasicFrame.java:231-242`), and the window's
  `DocumentSelectionModel` holds the table's selection model, so that a selection of simulations clears the
  component selection and the other way round. `RocketActions` (the Edit menu) is not made: its actions select
  the window's tab through the BasicFrame, which the tool allocates without its window. The steps run the
  panel's own actions, which RocketActions calls for a selection of simulations (the simulation branches of its
  actions, `RocketActions.java:597-999`), and the tab registers the listeners of RocketActions that update them
  (the clipboard, the document's selection, the table's selection and the rocket, `RocketActions.java:144-172`).
  OpenRocket's clipboard (static, `OpenRocketClipboard`) is emptied when a run's window opens. There is no
  `RocketPanel` (its background simulation would change the document's simulations).
- **The window's tab** `simulations`: `BasicFrame.stateChanged` (`:2518-2535`), `takeTheSpotlight()` (the focus
  to the table; the previous selection or, with none, the first row selected) and `activating()` (which runs
  the outdated simulations when the preference AutoRunSimulations asks for it: off by default, and the tool
  fails when it is on); leaving the tab, `updatePreviousSelection()`.
- **The steps of the tab** use OpenRocket's own table, actions and menu: a click on a row is
  `JTable.changeSelection` (BasicTableUI's mouse handler: Ctrl toggles, Shift extends) in the name column,
  whose single click does nothing more (a click on the status column runs an outdated simulation,
  `SimulationPanel.java:327-338`); New, Edit, Duplicate, Delete, Copy, Cut and Paste are `actionPerformed`
  of the panel's enabled action; a column is shown or hidden by a click on its check box item of the header's
  popup menu (`ColumnVisibilityController.createMenu()`, a right click on the header), which the document
  preference `simulation.table.hiddenColumns` keeps.
- **The dialogs** (`SimulationQuestions`) are answered from inside their modal loops by the step's answer, as
  in version 2. An operation can open a dialog inside another (the wind editor of the settings dialog) or one
  after another (the CSV import's settings, its file chooser and the overwrite question), so the answers of the
  dialogs a click is to open are queued in their order before the click: a modal dialog that shows takes the
  next queued answer (an AWT listener of `COMPONENT_SHOWN`), which runs inside the dialog's modal loop after the
  work the dialog queued itself, and closes it with its button. Between two edits of an answer the event queue
  is flushed, as a user's next action comes after what the last one queued (OpenRocket's wind table queues the
  highlight of the rows an altitude edit moved, which fails when a row is deleted before it runs). A dialog that
  shows with no answer queued (a message OpenRocket shows, a question the step does not answer) fails the step
  and is closed as it shows; an answer no dialog took fails the step after its click; an answer that fails
  closes its dialog, so that the operation goes on, and the step fails when it is over.
- **No run.** The settings dialog's OK runs the simulations of the dialog that are not up to date
  (`SimulationConfigDialog.java:414-418`), and a simulation without data never is: the run dialog
  (`SimulationRunDialog`) is answered with Cancel before any of its simulations starts. The tool holds every
  thread of the run dialog's executor (a static pool of `availableProcessors()` threads) from before OK until
  the run dialog's answer is done, so that its simulations stay queued until Cancel cancels them; the
  simulations keep what they had (no flight data, the status of before). A fresh flight's values would be in the
  save (`<flightdata>` without branches), and they cannot be compared (CLAUDE.md: fresh flights are chaotic);
  OpenRocket bug 40 (a cancelled run's partial flight marked up to date) does not show either. Run, Plot,
  the status click and the auto-run are no steps.
- **Files.** The files an answer names (the CSV files of a wind import and of the lookup tables) are paths
  relative to the repository and must be in it (as the `open` step's). A record writes the path of a lookup
  table's file relative to the repository (`path:tests/...`; OpenRocket's lookup dialog stores it absolute).
  Save as fails while a simulation holds a lookup table's file: OpenRocket's saver writes the absolute path
  (`AerodynamicLookupDialog.normalizePath`, `OpenRocketSaver.writeCsvLookup`), which would make the reference
  depend on where the repository is (and QtRocket's loader refuses an absolute path): clear the tables a
  scenario loads before Save as.

#### QtRocket's fixes of OpenRocket's bugs (version 3)

The bugs of plan section 11.4 that the steps of version 3 meet. As in version 2, the tool either makes
QtRocket's fix in OpenRocket's run, and the step's record names it in its member `toolFixes`, or fails on the
step:

| Bug | What the tool does |
|---|---|
| 6 (Milestone 3): an undo loads a copy of the rocket, which loses the mounts' default ignitions | Fixed as in version 2 (`DefaultIgnitions`), also after the undo of the settings dialog's Cancel (`SimulationConfigDialog.discardChanges()`). A record of version 3 where a mount got its kept default back lists `{"bug": 6, ...}` |
| 23, 24, 26, 28: the Warnings column does not sort; Paste, New and Duplicate and the selection mix view rows and model rows in a sorted table; the status click and the warnings double click test view columns | No step sorts the table or clicks its status or warnings column |
| 27: no Paste into an empty list or without a selected row | Paste without a selected row is a disabled action, which the tool refuses. The records hold OpenRocket's state of the action (`pasteSimulation` false); QtRocket's Paste is enabled while simulations are on the clipboard (the record's `clipboardSimulations`) and a row is selected or the table is shown, which `guiExpectedRecord()` of `GoldenGuiReference.h` makes |
| 29: Cancel undoes the user's previous change after an edit `SimulationOptions.equals()` ignores (the geodetic method, launch into wind, the standard atmosphere); 30: Cancel of a new simulation after an edit keeps it | The tool fails on a New or Edit whose Cancel leaves the simulations or the component tree otherwise than they were before the step: QtRocket's Cancel gives them back. It also fails on a Cancel after edits that OpenRocket's settings dialog does not see as a change (no `* ` in its title: the edits of a simulation that an undo or a redo adding or removing simulations replaced with a copy, which tells no one of a change), whose Cancel closes the dialog without the discard question and keeps them |
| 31: two wind levels can get the same altitude (then both are deleted, and the saved design cannot be opened) | Refused: a cell edit that gives a level the altitude of another |
| 32: the levels are not re-sorted after an altitude edit | Fixed: the model sorted after an altitude edit that put its levels out of order (`MultiLevelPinkNoiseWindModel.sortLevels()`), `{"bug": 32, ...}`; a scenario shows the fix only when the edited level stays in the record (`simulations` deletes another level after the edit: its model line reads `MODEL 50.0 100.0`, `MODEL 100.0 50.0` without the fix) |
| 33: "Delete level" never works with the mouse (the button takes the focus, which deselects the row and disables the button) | Fixed: `deleteLevel` selects the row as a click on one of its fields does (`MultiLevelWindTable.selectRow`, the rows' `focusGained`) and clicks "Delete level", which the tool's click does without moving the focus, so that the selected level is deleted, `{"bug": 33, ...}` |
| 34: the CSV import with SPACE or TAB splits at the word and stores the word as the export separator | Fixed: the settings dialog's separator box is given the separator itself before OK, which the import then splits at and the preference stores, `{"bug": 34, ...}` (the record's `answered` shows the box's item, SPACE or TAB, as the user chose it) |
| 35: the missing key `simedtdlg.error.temperatureTooLow` (a temperature at or below -80 °C without the standard atmosphere) | Refused: such a temperature, or the standard atmosphere turned off below it |
| 36: the multi-level summary refreshes only when the wind editor closes, and its highest altitude starts at `Double.MIN_VALUE` | The summary is not recorded |
| 37: "Import levels" appends .csv to the chosen file | Refused: a chosen file without the extension .csv |
| 38: OpenRocket's new simulation takes neither the geodetic method of the Simulation preferences nor the thresholds of the Warnings preferences (QtRocket's does, and its launch conditions' Reset to default too) | Refused: New simulation and the launch conditions' Reset to default while one of those preferences is not the value of a new `SimulationOptions` ("Save as default" of the options or the warnings page changes them) |
| 40: a cancelled run's partial flight | The run is cancelled before it starts (above) |
| The wind table's delete buttons stay as they were after Reset levels or an import, so that a lone level keeps an enabled button (Milestone 4 run 2's documented difference S2) | Fixed: the rows' buttons updated as QtRocket's table shows them (enabled exactly while there is more than one level), `{"fix": "the wind table's delete buttons ..."}` without a bug number |

Bugs 22 (a pasted simulation stays a listener of its source design: the scenarios have one document), 25
(Copy's status column pairs the statuses by position: no row has data), 39 and 41 to 55 (runs, plots, exports
and the background estimate) concern no step of version 3.

#### The checks (version 3)

Besides those of version 2, the recorded run checks every step of version 3:

- a step of the simulations tab needs the window's tab `simulations`;
- `selectSimulations` changes the table's selection; New and Edit with OK change the simulations, with Cancel
  they leave the simulations and the component tree as they were before the step (bugs 29 and 30); Duplicate,
  Cut and Paste change the simulations, and so does Delete unless its confirmation was cancelled (which changes
  nothing); `columnVisibility` changes the table; no step of the tab changes the component tree but by a
  Cancel's undo, which gives it back;
- every edit of a dialog changes what it edits: a field given the value it has, a box given the state or the
  item it shows and a tab that is the current one are refused (but "Save as default", the wind editor, the
  lookup dialog, Reset levels and Import levels, whose own edits are checked: an edit of the wind editor, and a
  separator, text or load (its file chooser answered with Open) action of the lookup dialog, must change what
  the dialog shows; a CSV import setting must differ from the one shown);
- a column name or index of the CSV import settings is set only while it is shown (the name with the header
  box on, the index with it off: the row shows one of them) and enabled, as its unit;
- a field is set only when a user can set it: brought into view as a user does it (its tab, the warnings page's
  Configuration sub-tab, a collapsed section expanded), it must be shown (not on another card of its panel: the
  constant gravity with the WGS model, the average wind with the multi-level one) and enabled (the temperature
  with the standard atmosphere, the rod direction with launch into wind);
- an answer has exactly the members its dialog takes; a dialog that opens without an answer, and an answer whose
  dialog does not open, fail the step.

### Version 4: the Design tab

Everything runs as in version 3 (the start-up, File > Open, the window with the design tree, the Motors &
Configuration and Flight simulations tabs, the three runs, the load), and the window has OpenRocket's real design
view and configuration dialog:

- **The design view** (`DesignTab`): a real `RocketPanel(document, frame)` made after the tabs, as `BasicFrame`
  makes it (`BasicFrame.java:258-260`), its selection model the component tree's, in a frame of its own on the
  virtual display (1100 x 700): the parent of the configuration dialog and of the dialogs of the steps. Nothing
  builds a 3D figure (the tool sets the property `openrocket.3d.disable`) or runs a simulation (the preference
  `ComputeFlightInBackground` off from the start-up on: QtRocket's exit has its background estimate off). The
  allocated `BasicFrame` of version 2 gets this panel (its field `rocketpanel`), which `BasicFrame.getAllFrames()`'s
  users read (`MaterialEditPanel` finds the designs that use a material through it).
- **The configuration dialog**: Edit > Edit (`edit`) opens OpenRocket's real, modeless `ComponentConfigDialog`
  (`ComponentConfigDialog.showDialog(frame, document, component)`, which adds the undo position "Modify ..."),
  over the design view's frame. Its steps are `appearance`, `addCustomMaterial`, `scaleFin` and `ok` (its OK
  button); the headless field steps of versions 1 to 3 (`type`, `choose`, `check`, `editPoint`, `insertPoint`,
  `button`) are no steps of version 4's configuration dialog (they drive `DialogFields`' models), but `type`,
  `choose` and `check` still set the fields of Save as's design information dialog. As OpenRocket's own dialog
  is made over a frame that is no `BasicFrame`, it has no header (kebab) menu (`RocketComponentConfig`'s
  `createHeaderActionMenu()`); its Scale is Edit > Scale's.
- **What runs and what is replaced**: OpenRocket's own code runs every step but these, copied or rebuilt as listed:

| GUI action | What the tool runs |
|---|---|
| Edit > Select > Components of same color | `RocketActions.SelectSameColorAction` (`:1009-1084`), copied (`RocketActions` cannot be made, see version 3): enabled for one massive selected component; the components whose appearance's paint has its RGB selected, the default appearance standing in for a missing one |
| Edit > Scale... | `RocketActions.ScaleAction` (`:1116-1139`), copied: `new ScaleDialog(document, selected components, null)`, shown and disposed |
| Edit > Preferences, Materials tab | OpenRocket's real `MaterialEditPanel(document)` in an application-modal dialog of the Preferences dialog's title over the design view's frame, with an OK button; after it closes, what `PreferencesDialog`'s OK does (`storeAndApplyPreferences`: the default units stored, the design view's extras, figures and rulers refreshed). `PreferencesDialog` itself needs a `BasicFrame` made by its constructor as its owner, which the tool does not make; its other tabs are not made. Cancel is no answer (bug 82) |
| View settings | The design view's own footer button (`RocketPanel.showDisplaySettingsDialog()`) |
| File > Save decal images... | `ExportDecalAction.export(frame, document)`, the menu item's action (`BasicFrame.exportDecalAction()`), when QtRocket enables the item (bug 64) |
| Point Actions > Scale Fin | The fin editor's own menu item (`FreeformFinSetConfig.java:316-328`), clicked |
| A material combo's Add custom material | The combo's own popup button (`MaterialComboBox.createComboBox`: `MaterialModel.addCustomMaterial()` later), clicked without opening the popup |

- **The dialogs** (`DesignQuestions`, `AppearanceSteps`, `DesignTab`) are answered from inside their modal loops, as in
  version 3 (the answers queued before the click, a dialog that shows takes the next one, a dialog without an
  answer fails the step and is closed): JColorChooser's colour chooser of a colour button (live updates, as the
  button gives them), the texture's file chooser, `ScaleDialog`, `CustomMaterialDialog`, the Materials page's
  questions and messages, `DisplaySettingsDialog` with its colour choosers and Save as Default's question and
  message, `ExportDecalSelectionDialog`, the export's save chooser (`SaveFileChooser`) and its overwrite
  questions (`FileHelper.confirmWrite` for one image, `OverwritePrompter` for several).
- **Files**: a texture's file chooser chooses a file of the repository (a relative path, as version 3's file
  choosers). OpenRocket names the decal image of a chosen file `decals/<file name>` (`DecalRegistry`), saves it as
  an archive entry of that name, and the plain `rocket.ork` of the reference reads it next to itself: the
  scenario's directory holds a copy of each image its textures use as `decals/<file name>` (placed by hand), which
  the tool checks byte for byte against the archive's entry before the reference is written (and writes next to
  the reference where that is another directory: `GUI_REFERENCE_OUT`, `--check`). The export's save chooser saves
  below an empty export directory of the run (`saves/<run>/exports/`), which the records list.

#### QtRocket's fixes of OpenRocket's bugs (version 4)

The bugs of plan section 12.4 that the steps of version 4 can meet. As in version 3, the tool either makes
QtRocket's fix in OpenRocket's run, and the step's record names it in `toolFixes`, or fails on the step:

| Bug | What the tool does |
|---|---|
| 56: "Use default style" leaves an explicit copy of the default colour (the colour button writes it back) | Refused: the box ticked while the colour button shows another colour than the class's default (the tool fails when the component keeps a colour or line style after the click); tick it while the explicit colour is the default one, right after unticking the box for instance |
| 57: the line style's "Default style" row is blank and inert | No item names it: an item is a `LineStyle` constant |
| 58: a hex field drops the alpha on Enter or focus loss | No step types into the hex fields |
| 59: multi-component "Use default appearance" gives the others the main component's default | Refused, with every other edit of the Appearance tab in a dialog of several components (see below the table) |
| 60: "Use default appearance" of the Inside (Right Side) clears the outside appearance | Refused: `materialDefault` of the inside ticked |
| 61: the "Use default" boxes keep a stale state (after Save as default style the style box stays unticked while the colour is null) | Not recorded (the records hold the components, not the boxes); a step on such a box checks nothing and fails |
| 62, 63, 101, 102: Edit decal, Create texture, the Delete texture question | No steps (the decal editor is an external program) |
| 64: File > Save decal images... keeps the enabled state of the window's creation (`BasicFrame.java:626-635`) | Fixed: the item is enabled while the document lists a decal image, as QtRocket's; every record whose state (`exportDecals.enabled`) differs from OpenRocket's lists `{"bug": 64, ...}` |
| 65: a missing decal source found during the export exports nothing | The scenario's images exist |
| 66: a multi-decal export writes two images of one base name to one file | Refused: several images of one base name |
| 67: a trapezoidal fin set's tab moves off the fin | Refused: a Scale whose components include a trapezoidal fin set |
| 68: the scale's undo item names no action or the one before (OpenRocket's scale button turns the events off before `startUndo()`) | Fixed: after a Scale the current undo state is described as the scale ("Scale rocket", "Scale components", "Scale component") and an undo position of the description before it is added (`OpenRocketDocument.addUndoPosition`), the state QtRocket's `DesignScaling` (`startUndo()` first, `stopUndo()` after both events) leaves; `{"bug": 68, ...}` in the record of the Scale or Scale Fin that the fix makes (the later records keep the fixed undo history, as QtRocket's does, without listing the fix again: an Undo or Redo item that names a scale further on comes from it) |
| 69: a scale by 100 % marks the design modified | Refused: Scale with a multiplier of 100 % |
| 70: override masses and CG overrides scaled only with "Scale component offsets" | Refused: Scale with "Update explicit mass values" on, the offsets off and an override among the scaled components |
| 71: the initial "Scale from" of none or several components is the last symmetric component's diameter | Fixed: "Scale from" and "to" set to the largest diameter (QtRocket's `DesignScaling::initialSize()`) when the dialog opens, before it is recorded; `{"bug": 71, ...}` where it differs |
| 72: a tube fin set is never scaled | Refused: a Scale whose components include a tube fin set |
| 73: Edit of a document material of a design opened from a file changes one of its components | Refused: Edit of a document material (the design was opened from a file) |
| 74: Edit of a built-in removes it for the session | Refused: Edit of a material that is not user-defined |
| 75: a new custom material equal to an application material flags the shared instance | Refused: OK of a custom material equal (name, density, shear modulus) to one of the application's |
| 76, 77, 83: the Delete of an application material in several designs, the rows greyed by view index, Reset all preferences | One design, the table never sorted, no Reset |
| 78: an empty name is accepted | Refused: OK with an empty name |
| 79: the shear modulus field's minimum is 1 Pa | Refused: a shear modulus below the field's minimum |
| 80: the fin fillet's material is not "in use" | Refused: Edit or Delete of a material a fin set uses only as its fillet's |
| 81: Revert all removes the user materials in use | Refused: Revert all (Yes) while a component uses a user material |
| 82: Preferences Cancel re-imports the snapshot and loses a user material | The Materials page is closed with OK only |
| 84: names unescaped in the HTML messages | Refused: an in-use message over names with `<`, `>` or `&` |
| 85: every Materials page action marks the design modified (a mass change of the rocket) | Refused: an action that leaves the components as they were but changes what the Undo and Redo items or the saved state show (act on the page while the design is modified and nothing can be redone, as OpenRocket's mass change then shows nothing) |
| 91: with an application default colour, "Reset to factory default" shows the theme colour until OK | Refused: a reset while the application has a default of that colour |
| 92: the theme's own colour chosen while an application default exists stores nothing | Refused |
| 93: Cancel leaves the title's "*" | The window's title is not recorded |
| 99: kg/cm³ is 1,000,999 kg/m³ | Refused: a value typed in kg/cm³ |

Save as Default of View settings with every setting at its default shows OpenRocket's "already" message, which weighs
the 3D settings (Milestone 6's): refused (in version 5 too: the message is no question a scenario answers). A Scale Fin in the dialog of several fin sets is refused too (QtRocket
scales each by its own values, O-M5-7; OpenRocket's config listeners copy the main fin set's), and so is every edit of
the Appearance tab in a dialog of several components (Edit of a selection of several): QtRocket's multi-component
edit keeps each component's own values (the user's decision U3, the deviations listed in QtRocket's
`gui/include/QtRocket/gui/binding/AppearanceEditing.h`), where OpenRocket's panel gives the other components the main
component's (bug 59's "Use default appearance", the previous appearance an untick restores, the paint the opacity
sets, the inside appearance), so that OpenRocket's record could not be QtRocket's reference. `GuiScenarioReaderV4`
refuses such an edit after a `select` of several paths too.

#### The checks (version 4)

Besides those of version 3, the recorded run checks every step of the Design tab:

- every edit of the Appearance tab changes the component tree or the stored default styles ("Save as default
  style"); every edit of a dialog changes what it edits (a field given the value it shows, a box given its state, an
  item shown already are refused);
- a custom material's OK changes the component's material and the materials, its Cancel neither;
- Edit > Scale and Scale Fin with Scale change the component tree, with Cancel nothing;
- every action of the Materials page but a row's selection changes the materials (a cancelled dialog or question
  nothing), and none changes what the Undo and Redo items and the saved state show while it leaves the components
  as they were (bug 85);
- View settings' OK changes the display settings, its Cancel leaves the document's as they were;
- no step of the Design tab changes the simulations;
- a step of the configuration dialog leaves it open (a tree or undo change closes it), `ok` closes it;
- Select same colour and Scale need the window's tab `design` (they act on the component selection).

### Version 5: the design view's 3D view

Everything runs as in version 4 (the start-up, File > Open, the window with the design tree, the three tabs and the
design view with the configuration dialog, the three runs, the load; `ComputeFlightInBackground` off), but the tool
does not set `openrocket.3d.disable` (it sets it for version 4 only, so that version 4's references stay what they
were; versions 1 to 3 make no design view): the design view's `RocketPanel` offers the three 3D views (its view
combo's seven entries with the separator), and choosing one makes OpenRocket's own live 3D view (`DesignView3D`):

- **The 3D view** is `RocketFigure3d` with its `GLScenePanel` (lwjgl3-awt's `AWTGLCanvas`), made at the first switch
  to 3D: LWJGL loads its natives from the class path (`build.gradle`), and the canvas gets an OpenGL context of the
  virtual display's GLX (Mesa's llvmpipe). The view renders on demand on its own render thread (`figure3d-render`,
  `SharedCanvasRenderScheduler`), where it runs its scene, its input (a click's pick, the keys held) and its camera
  once per frame (`Scene3DOrchestrator.update()`). The design view's frame keeps version 4's size (1100 x 700); the 3D
  view fills the design view's figure holder (1022 x 600 here), which every record holds: QtRocket's exit gives its
  headless 3D surface that size. The tool's three runs each make the view and dispose it with the window (the
  canvas's `removeNotify()` cleans it up): three live contexts in one JVM, one after the other.
- **The steps of the 3D view** wait for it: a step that does (`selectView`, `click3D`, `zoomLevel`, `zoomToFit`,
  `key`) runs on the tool's own thread and hands its Swing work to the event dispatch thread (`Edt`); the tool reads
  the view's state on its render thread through `Scene3DOrchestrator.enqueueGlTask` (a task runs at the start of the
  next frame), and waits for two frames (the GL work queued before, then a frame's input and camera work, done) where
  a step must see what the view did. After File > Open and after every step of version 5 (before its record), the
  design view's layout is settled (`JRootPane.validate()`, the layout Swing would do at a later turn, and the 3D view's
  size the same over five turns of the event queue: RocketPanel's ribbon and footer show or hide a scroll bar through
  posted events, which took the 3D view's 20 pixels in one of the runs before the tool waited for it), and, while a 3D
  view shows, two frames, its viewport the size of its canvas, and the event dispatch thread's queue.
- **A view** is chosen as a user chooses it in the view combo's popup (`JComboBox.setSelectedItem`: RocketPanel's
  `ViewTypeComboBoxModel` switches the view, `go3D`/`go2D`); for a 3D view the tool waits until the view is live (its
  canvas made, a frame completed, its viewport the size of the canvas: the layout settled).
- **A click** on the 3D view is made at a point the tool finds through OpenRocket's own camera and raycaster, on the
  render thread (`DefaultRaycaster`, set as `DefaultSceneInputProcessor.processClickInput` sets it): for a component,
  its scene objects' world bounds projected into the view, then the first of the bounds' centre and the centres of a
  16 x 16 grid over them (row by row) whose pick is that component there and 2 pixels left of, right of, above and
  below it; for nothing, the first centre of a 16 x 9 grid over the view (row by row) where nothing is picked there and
  at the four points around it. The pick is `getIntersectedObject()` over the objects whose widened world bounds the
  ray meets (what it picks over every object: a ray outside an object's bounds meets none of its triangles). The
  press, the release and the click of the left button, with the key held (Shift, or the menu shortcut key: Ctrl), are
  then dispatched to the canvas on the event dispatch thread, as AWT delivers a user's click (not through
  `java.awt.Robot`: the tool's other frames share the virtual screen and could take the pointer's click). The canvas's
  mouse handler hands the click to the render thread's pick (`pendingSelectionClickEvent`, `Scene.updateSelection`),
  whose selection bridge calls RocketPanel's click counter and `handleComponentMouseClick` on the event dispatch
  thread: the tool waits until RocketPanel has counted the click (`CustomClickCountListener`), which proves that the
  click reached RocketPanel's click handling.
- **Click timing**: RocketPanel counts the 3D view's clicks by the wall clock (`CustomClickCountListener`: a click
  within 600 ms of a first one is its second, RocketPanel.java:580-588, `CustomClickCountListener.java:17-50`), so a
  single click's step lasts at least a second from its click and until the counter has reset, and a double click is
  two clicks, the second dispatched as soon as RocketPanel counted the first (here 90 to 250 ms after the first
  click's dispatch; the step fails when the second is counted later than 600 ms after it).
- **The zoom**: a level of the zoom selector chosen in its popup (`setSelectedItem` of its combo box, whose action sets
  the 3D view's zoom), its Zoom to fit button (`RocketFigure3d.zoomToFit`: the default side view, fitted), and the key
  F, pressed on the canvas for two of its frames (GLScenePanel's `KeyboardHandler` polls the keys held once per frame:
  `Scene3DOrchestrator.focusOnRocket()`, which keeps the angles), then released.
- **The pan mode**: the pan toggle clicked (`doClick`; enabled in a 3D view only), and Escape, a key event of the
  design view's window, which RocketPanel's key binding `exitTransientRocketPanelMode` handles (`WHEN_IN_FOCUSED_WINDOW`
  on the root pane, RocketPanel.java:498-526; the tool dispatches the key to the design view's 3D view, a Swing
  component of the window).
- **View settings** opens from the design view's footer as in version 4, now with its 3D rows, its "3D Rendering" box
  and its Advanced tab live (the design view's 3D view exists), each control brought into view (its tab selected) as
  a user does it.
- **What runs and what is replaced**: OpenRocket's own code runs every step but these:

| GUI action | What the tool runs |
|---|---|
| Edit > Preferences, Graphics tab | OpenRocket's real `GraphicsPreferencesPanel` in an application-modal dialog of the Preferences dialog's title over the design view's frame, with an OK button; after it closes, what `PreferencesDialog`'s OK does (`storeAndApplyPreferences`), as version 4 runs the Materials tab. The page stores each edit as it is made (the drag sensitivity also into the open 3D views). Cancel is no answer (bug 123) |
| File > New (for the view combo of the new window) | `BasicFrame.newAction()`'s new document (`OpenRocketDocumentFactory.createNewRocket()`) and of its window the design view only (`new RocketPanel(document, null)`, which reads "Enable 3D Graphics" when it is made: `RocketFigure3d.is3dEnabled()`, RocketPanel.java:335-336), whose view combo's items are recorded; the window is then closed (the design view's 3D view cleaned up). BasicFrame's constructor builds OpenRocket's whole window, which the tool does not make |
| A double click's configuration dialog | OpenRocket's real `ComponentConfigDialog` (RocketPanel's `handleDoubleComponentClick` opens it over the design view's frame), closed in the same step with its OK button |

#### QtRocket's fixes of OpenRocket's bugs (version 5)

The bugs of plan section 13.4 (and the user's 125 and 126) that the steps of version 5 can meet. As in version 4, the
tool either makes QtRocket's fix in OpenRocket's run, and the record names it in `toolFixes`, or fails on the step,
or records nothing the bug changes:

| Bug | What the tool does |
|---|---|
| 104 to 117: the meshes and materials | No record holds a mesh, a material or a pixel |
| 118: the 3D view's overlay reads stored simulations only ("Calculating..." forever) | No text of the overlay is recorded |
| 119: a Shift+click on a selected component of a multi-selection takes another one out of the tree (OpenRocket hands RocketPanel's rules the scene's whole selection after the click) | Checked: after every click the tree's selection must be QtRocket's (the clicked component alone given to RocketPanel's rules: a plain click selects it unless it is selected, on nothing clears the selection, Shift or Ctrl toggles it, a double click selects it alone), else the step fails ("plan the clicks around them") |
| 120: a plain click on a component of a multi-selection reduces the 3D outline to it while the tree keeps them all | The tree's selection is recorded (both keep it); the outline is not (and the next Shift+click, which meets the reduced scene selection, is checked as for bug 119) |
| 121: a theme change drops the design's 3D background | No theme changes; no colour shown on the canvas is recorded |
| 122: View settings' Cancel writes the design's 3D settings back without those equal to this computer's defaults (`Figure3DPreferences.saveToDocument`) | Fixed: after a Cancel the design's 3D document preferences are put back as the design held them when the dialog opened (the saved state as OpenRocket's Cancel left it); `{"bug": 122, ...}` in the record of a Cancel where OpenRocket's had changed them |
| 123: Preferences' Cancel or Reset all leaves the open 3D views with the discarded live settings | The Graphics page is closed with OK only |
| 124: a stored drag sensitivity above 5 stops Preferences from opening | The drag sensitivity is typed into its spinner, which takes 0.05 to 5 (a typed value outside is refused) |
| 125: (the transparency pass's generation check) MSAA toggled on the Graphics page | Pixels only: nothing recorded |
| 126: OpenRocket's loader drops every document preference of the type `integer` or `double` (the 3D level of detail of View settings, `RocketPanel.3DRenderQuality`, is lost on the reload, and a later save drops it) | Fixed in the load of the save (`loaded`): each such `<pref>` of the file's `<docprefs>` is put into the loaded document's preferences as QtRocket's loader reads it (`putInt`, `putDouble`); `loaded.toolFixes` holds `{"bug": 126, ...}` with the keys |

Not numbered, refused by the scenario's reader (`Scenario.click3D`): a Shift+click on nothing, which OpenRocket's scene
reports as no change, so that its click stays pending and the next change of the 3D selection (a click in the tree)
delivers it to RocketPanel as a click (an OpenRocket bug found while porting, which QtRocket does not have; no number:
it neither crashes, hangs nor loses a change). Refused too, although OpenRocket's result could be recorded: a
Ctrl+click on nothing, which OpenRocket's scene takes (on Linux and Windows: Ctrl is no multi-select key of its scene,
which takes Shift and Meta) as a plain click that clears the selection, where QtRocket's multi-select click on nothing
keeps it. That is a documented deviation of QtRocket, no bug: `docs/gui-differences.md`, section "The design view's 3D
views", its entry on a click on a 3D view; QtRocket's exit could not give OpenRocket's record there. The 3D view's E
and Shift+E (OpenRocket's silent PNG export, not ported) are no steps.

#### The checks (version 5)

Besides those of version 4, the recorded run checks every step of version 5:

- a view, a zoom level, the pan toggle and Escape change what they are for (the entry, the level or the state shown
  already is refused; Escape while the pan mode is off too), and Zoom to fit and F change the camera or the zoom
  selector;
- a click reaches RocketPanel's click handling (its click counter counts it) and leaves the tree's selection
  QtRocket's rules give (bugs 119 and 120); a double click opens the configuration dialog of its component;
- a click, a zoom, a key and the pan toggle need a 3D view shown (`selectView`; the pan toggle is enabled in a 3D view
  only);
- the Graphics page changes the application's 3D preferences; View settings' OK changes the display settings or the
  design's or the application's 3D settings, its Cancel leaves the design's 2D and 3D settings as they were (after the
  fix of bug 122);
- no step of the 3D view changes the component tree or the simulations.

### Version 6: the analysis tools

Everything runs as in version 4 (the start-up, File > Open, the window with the design tree, the three tabs and the
design view with the configuration dialog, the three runs, the load; `ComputeFlightInBackground` off): the tool sets
`openrocket.3d.disable` for version 6 as for version 4, so that the design view builds no 3D figure (none of the steps
of version 6 needs OpenRocket's live 3D view, whose LWJGL context version 5 makes on llvmpipe: the cheaper and
steadier choice), and the steps of version 5 are no steps of version 6. The opened design is version 5's save, which
holds the design's eleven 3D document preferences: File > Open keeps them as version 5's load does, with QtRocket's
fix of OpenRocket bug 126 (below). The window has the analysis tools (`AnalysisTools`):

- **Tools > Custom expressions** (`customExpressions`): OpenRocket's real `CustomExpressionDialog` over its
  `CustomExpressionPanel` (`BasicFrame.java:850-856`: `new CustomExpressionDialog(document, frame)`, shown), owned by
  the design view's frame (the window's: the tool allocates the BasicFrame without its window). It is modeless and
  stays open across the steps done in it (`newExpression`, `editExpression`, `deleteExpression`, `moveExpression`,
  `close`), which are the only steps while it is open; each step clicks the dialog's own buttons (New expression, a
  row's Edit, Delete, Up or Down by their icons, Close). New expression and Edit open OpenRocket's real Expression
  Builder (`ExpressionBuilderDialog`, document-modal), answered from inside its modal loop as versions 3 to 5 answer
  theirs (`DesignQuestions`' machinery): its name, symbol and unit fields typed over and committed as the dialog
  commits them, by the field's focus loss (the dialog's own `FocusListener`; the virtual display's focus is not relied
  on: a dialog of a display without a window manager may not get it), its expression field typed one character after
  the other, each committed as the dialog commits it, by its key release (the dialog's own `KeyListener`), and its
  Insert Operator and Insert Variable buttons clicked, whose Operator Selector and Variable Selector (document-modal)
  are answered by a click on the row of the operator or the variable and Insert (`pasteIntoExpression()` puts the
  row's text, padded with spaces, at the expression's caret); then OK or Cancel.
- **The simulation extensions** (edits of the settings dialog's answer, version 3's `SimulationConfigDialog`, answered
  by `SimulationQuestions`, which hands these edits to `AnalysisTools`): on the Simulation options tab (brought into
  view: its tab selected), an item of the "Add extension" menu chosen (`SimulationOptionsPanel.java:575-597`: a
  provider's new extension; `:619-641`: "Copy extension", a clone of a simulation's extension), whose configurator
  (`AbstractSwingSimulationExtensionConfigurator`: an application-modal dialog titled with the extension's name, edits
  live) opens for an extension that has one; a row's Configure (`:772-783`) and Delete (`:812-826`). A configurator is
  answered from inside its modal loop: its number rows typed as their spinners' editors commit them (a `DoubleModel`'s
  spinner model's `setValue(String)` after the unit chosen in its unit selector, an `IntegerModel`'s the integer), the
  Roll Control's fin set name typed and committed by its focus loss (its `FocusListener`), then Close.
- **The Monte Carlo settings** (`landingDispersion`, on the Flight simulations tab, of its one selected simulation): the
  panel's own Monte Carlo action (`landingDispersionAction`, `SimulationPanel.java:610-619`) opens OpenRocket's real
  `LandingDispersionDialog` (application-modal) on its setup card, answered from inside its modal loop (`DesignQuestions`'
  machinery): the run count typed into its spinner's editor and committed (its formatter's bounds, 2 to 100000), the
  seed typed over the seed field (which shows a random seed, `ThreadLocalRandom`, while the simulation holds no
  settings: the answer then types one), a row's Distribution chosen in its cell's editor (`DistributionComboBox`, which
  refuses the log-normal distribution on an additive parameter) and its Spread typed into its cell's editor (JTable's
  editor of a `Double`) and committed, then Close (`closeDialog()`: the settings read, and stored into the simulation
  when they differ from those it stored last, `persistSettings()`). No analysis runs: Run is no answer.
- **The component analysis' conditions** (`componentAnalysis`, on every tab): Tools > Component analysis as
  `BasicFrame`'s menu item does it (`BasicFrame.java:826`: `ComponentAnalysisDialog.showDialog(document, rocketpanel)`,
  the application's one modeless dialog, over the design view), its General tab answered and the dialog closed with
  its Close button, all in the one step: the Worst toggle clicked, a condition's spinner typed after the unit chosen in
  its unit selector (the spinner model's `setValue(String)`, as a configurator's number). The General tab hands its
  conditions to the design view (`CAParameters`' listener: `RocketPanel.setCPTheta()`, which also turns the figure to
  the wind direction, `setCPAOA()`, `setCPMach()`, `setCPRoll()`), which keeps them after the dialog closes
  (`ComponentAnalysisGeneralPanel.java:546-560`). The dialog's static singleton and retained settings are forgotten
  when a run's window opens and when it closes (`hideDialog()`).
- **Tools > Rocket optimization** (`rocketOptimization`, on every tab): as `BasicFrame`'s menu item does it
  (`BasicFrame.java:832-845`: `new GeneralOptimizationDialog(document, frame)` over a working copy of the design,
  `OpenRocketDocument.copy()`, shown), owned by the design view's frame, modeless and open across the steps done in it
  (`optimizationSetup`, `startOptimization`, `applyOptimization`, `close`), the only steps while it is open. Its
  settings are set as a user sets them: a modifier's node of the "Available parameters" tree clicked and Add clicked,
  a Minimum or Maximum cell of the "Parameters to optimize" table edited (its `DoubleCellEditor`'s spinner, the text
  committed through its model, the edit stopped as Enter stops it), the boxes' items chosen, the sought value and the
  stability limits typed after their units, the stability boxes clicked. Start optimization runs OpenRocket's own
  optimization (its `OptimizationWorker` thread and the evaluation thread of its `ParallelExecutorCache`), which the
  step waits for through the dialog's own state, never a sleep: it pumps the event queue (a secondary loop) until the
  worker's `done()` has run on the event dispatch thread and the Start button, which `done()` disables for 750 ms
  (`GeneralOptimizationDialog.java:748-756`), is enabled again by its timer. Apply optimization and Close are the
  dialog's own buttons.

What runs and what is replaced: OpenRocket's own code runs every step of version 6 but these:

| GUI action | What the tool runs |
|---|---|
| Tools > Custom expressions | `new CustomExpressionDialog(document, frame)` and `setVisible(true)`, as `BasicFrame`'s Tools menu item does (`BasicFrame.java:850-856`), over the design view's frame: the BasicFrame's constructor (its menus) is not run |
| A field's commit in the Expression Builder and the Roll Control's configurator | The `focusLost` of the field's `FocusListener`s of OpenRocket's code (a Tab or Enter moves the focus on; Swing's own listeners of the caret and the look and feel are left alone) and, for the expression field, the `keyReleased` of its `KeyListener`s of OpenRocket's code after each typed character (`replaceSelection`) |
| An item of the "Add extension" menu | The item's `doClick` (its action), the menu not shown: "Add extension" (`SimulationOptionsPanel.java:454-460`) shows the popup, whose item a click chooses (`BasicMenuItemUI` hides the menu and runs the action); the tool checks that "Add extension" is shown and enabled and every submenu and the item enabled |
| Tools > Component analysis | `ComponentAnalysisDialog.showDialog(document, rocketPanel)`, as `BasicFrame`'s Tools menu item calls it (`BasicFrame.java:826`), over the design view |
| Tools > Rocket optimization | `new GeneralOptimizationDialog(document, frame)` and `setVisible(true)`, as `BasicFrame`'s Tools menu item does (`BasicFrame.java:838-842`), over the design view's frame |
| A click on a node of the optimization dialog's tree | `JTree.setSelectionPath` with the node's path (the selection a click makes; it shows a node of a collapsed group, as the user's expanding it first) |
| An edit of a cell of the Monte Carlo dialog's table or the optimization dialog's table | `JTable.editCellAt` (a double click, or a key typed into the cell, starts the edit), the editor's component given the text or the item, then the editor's `stopCellEditing()` (Enter, or the combo box's own action) |

#### QtRocket's fixes of OpenRocket's bugs (version 6)

The bugs of plan section 14.4 (and the user's 170 to 172) that the steps of version 6 can meet. As in version 5, the
tool either makes QtRocket's fix in OpenRocket's run, and the record names it in `toolFixes`, or fails on the step,
or records nothing the bug changes:

| Bug | What the tool does |
|---|---|
| 126 (Milestone 6): OpenRocket's loader drops every document preference of the type `integer` or `double` | Fixed in File > Open too (the opened design, version 5's save, holds the level of detail of View settings, `RocketPanel.3DRenderQuality`): each such `<pref>` of the file's `<docprefs>` is put into the opened document's preferences as QtRocket's loader reads it, before the load marks the document saved, so that Save as writes it as QtRocket's does; the open step's record holds `{"bug": 126, ...}` with the keys; and in the load of the save (`loaded`) as in version 5 |
| 136: adding, copying, configuring or deleting an extension is no change of the simulation (Java's panel tells nobody: no `* ` in the settings dialog's title, the document stays saved, a simulation with data stays up to date) | Fixed: after each edit of the extensions that changed the simulation's list (an extension added or removed, or its configuration changed), the tool calls the simulation's `fireChangeEvent()`, which tells its listeners (the settings dialog, the document, the simulations table) as QtRocket's `Simulation::notifyExtensionsChanged()` does after a real change; `{"bug": 136, ...}` in the record of the step, one per edit |
| 137: undo after an extension edit shares the extension objects with the history (`Simulation.loadFrom()`; QtRocket's clones them) | Refused: an `undo` or a `redo` after an edit of the extensions |
| 6 (Milestone 3): a copy of a rocket gives every motor mount a new default ignition (AUTOMATIC without delay, not overridden; `MotorConfigurationSet.java:30-40`), and Apply optimization (`GeneralOptimizationDialog.applyDesign()`) moves the components of a copy of the working copy's rocket into the design | Fixed, as for an undo of versions 2 to 5 (`DefaultIgnitions`): after Apply optimization the design's mounts get back the default ignitions they had at the start of the step (their ids are kept), as QtRocket's copies keep them; `{"bug": 6, ...}` in the record of the step where a default changed (the inner tube's "Launch + 1 s" of the scenario `analysis-tools`, which OpenRocket's Apply turns into "Automatic") |
| 138: a Report Rate of 0 crashes the run | No run |
| 139: Roll Control's sliders all span 0 to 1000; 140: its Max Fin Angle's default lies above the row's maximum | No step moves a slider; a typed value outside its row's bounds is refused (Java's model would clamp it), and the Max Fin Angle is left alone (its default shows the same in both) |
| 141: CSVSave's error dialog from the simulation thread | No run |
| 142, 143, 152, 156: an expression's values and failures | No run |
| 144: a symbol in use is taken; 145: a name in use is taken (ignoring case); 146: a symbol named like a function; 147: a symbol the engine does not read as a name; 153: a name or a unit with `&`, `<` or `>` (the saver writes them unescaped) | Refused at the builder's OK: the symbol must not be another flight data type's of the document (but, for an edited expression, its own symbol's), the name not another type's ignoring case, the symbol no function's name ignoring case (`Functions.AVAILABLE_OPERATORS`) and made of ASCII letters and `_` only, and the name, the unit and the expression without `&`, `<` and `>` |
| 148: an operator or a variable inserted and then OK is lost (Java's insertion changes only the field) | Refused: OK while the expression the dialog keeps is not the field's text (an insertion not followed by a typed character), and likewise for a name, symbol or unit field |
| 149: the builder's close button keeps the edits | No step closes a dialog by its window's close button |
| 150: Cancel after editing an expression with an index or a range leaves it evaluating NaN | Checked: a cancelled builder leaves the custom expressions as they were (the step fails otherwise) |
| 151: a change of the custom expressions is no change of the document (Java's dialog changes the list it is handed and tells nobody: the design stays saved) | Fixed: after a step of the custom expressions dialog whose list differs from the one the step began with, a saved document is marked unsaved (`setSaved(false)`), as QtRocket's `OpenRocketDocument::setCustomExpressions()` makes it; `{"bug": 151, ...}` in the record of that step (the later records keep the document unsaved, as QtRocket's, without listing the fix again) |
| 154: Import of a design that cannot be loaded shows nothing | Import is no step |
| 155: Insert or Enter without a selected row | The selectors are answered with a row selected |
| 170: a stored count outside the Stop Simulation's slider ranges stops its configurator from opening | The opened design stores no extension; a typed count outside its row's bounds is refused |
| 127 to 135, 171: the component analysis' exports, sweeps, plots, component chooser, stage selection and dialogs of other windows | No plot, no export, no sweep, no chooser, no stage selection; the dialog is closed with its own Close in a scenario of one window |
| 157 to 159: the Monte Carlo results (the run table's sort, an air start's ignition timing, a metric chart's nominal value) | No analysis runs |
| 160: closing the optimization dialog during a run; 161: Stop before the first value | The run is waited for to its end (Start's step); Stop is no step |
| 162: OpenRocket's `OpenRocketDocument.copy()` can mark the design modified (QtRocket's never does) | Refused: an opening of the Rocket optimization dialog that changes the design's saved state (open it while the design is modified, as after an edit) |
| 163: OpenRocket's evaluations copy the simulation into which the dialog writes each step's point, so that one can start from a design a step changed (QtRocket's start from the design as it was at Start) | Refused at Start: chosen modifiers that are clamped or change another value, so that the two can differ. The tool writes, on copies of the working copy's rocket, the unit cube's two corners first and each corner, its middle and the current values over them, and the tree lines must be those of the second point written alone |
| 164: the results stay after a change of a stability limit or a range (QtRocket clears them) | Refused: a range or a stability limit changed after a run in the dialog |
| 165: the figure after Reset; 166, 169, 172: Plot path | Reset and Plot path are no steps (nor Save path, which run 4's exits cover) |
| 167: the range of a negative value | Refused: a modifier whose current value is negative |
| 168: the goal's tool tip | No tool tip is recorded |

Refused too, although OpenRocket's result could be recorded: the settings dialog's Cancel after an edit of the
extensions (QtRocket's Cancel undoes the change, `SimulationExtensionList`; OpenRocket's keeps it: end the dialog with
OK), and a multi-simulation edit's OK that replaces another simulation's extensions (OpenRocket gives them clones of
the first one's and tells nobody, bug 136; QtRocket tells them).

#### The checks (version 6)

Besides those of version 4, the recorded run checks every step of version 6:

- Tools > Custom expressions opens the dialog (none open before), and while it is open no other step runs; its steps
  need it open, and Close closes it;
- New expression and Edit with OK change the custom expressions, with Cancel they leave them as they were (bug 150);
  Delete, Up and Down change them (a hidden Up or Down, on the first or the last row, is refused, as a row the dialog
  does not have); Tools > Custom expressions and Close change none;
- every edit of the builder changes what it edits (a field given the text it shows is refused), a selector's row is
  exactly one row of the operator's text or the variable's symbol, and OK is enabled (the LEDs green) before the
  refusals above;
- every edit of the extensions changes the simulation's extensions (a configurator closed without a change by
  Configure is refused; a configurator's field given the value it shows too), an item of "Add extension" is exactly one
  enabled item of its path (an item's text holds the extension's name: "Air-start (250 m, 30 m/s)"), and a
  configurator's answer is given exactly when the item or Configure opens one (the machinery of version 3);
- no step of the custom expressions dialog changes the component tree or the simulations; an extension's edit is a
  change of the simulations (the record's `simulationExtensions` too: a configuration may change no extension's name),
  which the settings dialog's OK then needs (version 3's check);
- the Monte Carlo step needs the window's tab `simulations`, one selected simulation and the action enabled; its
  answer types a seed while the dialog shows a random one, every member and edit of it changes what the dialog shows (a
  run count, seed, distribution or spread the dialog shows already is refused, and so is a log-normal distribution on
  an additive parameter, which the dialog's box refuses), its button is Close, and the step changes the simulation's
  Monte Carlo settings (`landingDispersionSettings`);
- the component analysis step opens the one dialog (none open before) and closes it; every edit of its answer changes
  the General tab (a Worst state shown already, a value shown already or one outside the condition's bounds is
  refused); at Close, Worst must be off and the wind direction typed (else the design view would keep the worst one),
  and the design view's four conditions must be the General tab's, the figure turned to the wind direction; the step
  changes the design view's conditions (`cpConditions`, `figureRotation`);
- Tools > Rocket optimization opens the dialog without changing the design's saved state, and while it is open only
  its steps run; every edit of its settings changes what it edits (a modifier chosen already, a value or an item or a
  box state shown already is refused) and the step changes what the dialog shows (`optimizationDialog`); Start needs a
  chosen modifier, runs to the end and changes what the dialog shows (its results); Apply optimization changes the
  component tree;
- no step of the analysis tools changes the simulations, and of the design's component tree, custom expressions,
  Monte Carlo settings and conditions of the CP each step changes its own only (Apply optimization the tree, the
  custom expressions dialog's steps the expressions, the Monte Carlo step the settings, the component analysis the
  conditions).

Left out of version 6 (plan section 14.6 "Interop": a step that cannot be driven reliably in OpenRocket's GUI or
replayed in QtRocket's is no step), and why:

- A Monte Carlo analysis (Run, its progress card and Cancel, its results dialog, "Plot cached analysis"): QtRocket
  draws other samples than OpenRocket's for a seed (the user's U-M7-2), and the trajectories at the default time step
  are not reproducible across the programs; the core's `MonteCarloGolden` replays OpenRocket's samples instead. "New
  seed" draws a random seed; "Reset to default" and "All fixed" would be steps of their own (not needed: the edits
  cover the table).
- An optimization with a flight goal (a parameter of a flight, as the apogee): its flights are not reproducible across
  the programs (run 4's `OptimizerFlightGoalGolden` compares one at the stable step); Stop, Reset, Plot path and Save
  path (bugs 161, 165, 166, 169 and 172; run 4's `OptimizerExitGolden` and `OptimizerSavePathGolden` cover Plot path
  and Save path).
- The component analysis' tables (aerodynamic values, which the core's component analysis goldens and
  `ComponentAnalysisExitGolden` compare within their tolerances, at a wind direction that is last-bit noise while Worst
  is on), its Plot / Export tab, its component chooser and its stage and configuration boxes (bugs 127 to 135 and
  171).

### Determinism

- The component and flight configuration ids come from `DeterministicUuids`, reseeded before each
  run; the warm-up run makes the recorded and the plain run start with every class initialized.
- `GeneralRocketSaver` always writes a zip archive, whose entries carry the time of the save. The
  reference keeps the document of its entry `rocket.ork` as a plain `.ork` file (the
  OpenRocketSaver XML, which QtRocket and OpenRocket both load); state.json lists the archive's
  entries (from-scratch: `["rocket.ork"]`, no decal, no motor file, no preview; version 2 also the
  thrust curves of the configured motors, `thrustcurves/<digest>.rse`, with every entry's SHA-256).
  QtRocket's GUI save of the same scenario holds its preview `preview.png` right after `rocket.ork`
  besides (Milestone 5), which the exit suites insert into these entries before they compare them.
- OpenRocket's preferences start at their defaults and are never the user's: `java.util.prefs.userRoot`
  and `systemRoot` point the store at an empty directory of each run, which only Linux's
  `FileSystemPreferences` honours (macOS keeps preferences in property lists, Windows in the
  registry), so `generate.sh` also sets `openrocket.debug.prefs`: `SwingPreferences` then uses the
  node `OpenRocket-debug`, which it clears when it starts, and `TranslatorProvider` reads no locale
  from the user's node, on every system. A run with and one without the property wrote the same files.
- Version 2: OpenRocket's `Rocket` keeps its listeners in a `HashSet`, most of them hashed by identity,
  so that the order in which the tab's panels and table models see an event changes from one JVM to
  the next, and with it what the tables keep selected (a table model's `fireTableStructureChanged()`
  clears its table's selection, `FlightConfigurationPanel.stateChanged()` selects the rocket's
  configuration again: a table ends with a selection only when the panel comes second). The tool
  replaces the set with a `LinkedHashSet` before the window registers a listener (one of the orders
  OpenRocket may take) and registers the `FlightConfigurationPanel` again after its table models, the
  order QtRocket's panel connects in. The order of the preset files is the file system's
  (`DirectoryIterator`, `File.listFiles`), which nothing recorded depends on.
- Version 3: no simulation runs (see [Version 3](#version-3-the-flight-simulations-tab)). The random seeds
  OpenRocket draws (`new Random()`: a new simulation's, the run dialog's for a seed that is not fixed, the one
  "Fixed random seed" puts into its field when it is ticked) are never recorded or saved: a seed is in a record
  and in the save only while it is fixed, and the answer that ticks the box types its seed in the same edit. A
  stability lookup table lists its columns in the order of a `Set.copyOf()` (`MachAoALookup.getValueColumns()`),
  which changes from one JVM to the next: the record sorts the column list of the lookup dialog's summary.
- Version 4: the application's material databases (`Databases`' bulk, surface and line materials, static) are
  set back to the start-up's contents before every run and before the load, as the preferences are (a run adds
  user materials, the Materials page removes some), and the statics of OpenRocket's Swing classes a run leaves set
  are cleared before a run (the configuration dialog's singleton and the tab it remembers,
  `ComponentConfigDialog.previousSelectedTab`, the texture chooser's directory). The injector makes
  `SwingPreferences` itself one instance, the application's: `GuiModule` binds only `ApplicationPreferences` as a
  singleton, so that `EditDecalHelper` (which every Appearance tab injects) would get a new `SwingPreferences`,
  whose constructor clears the preferences node under `openrocket.debug.prefs` (`CLEARPREFS`); without the debug
  property a second instance reads the same node, so one instance changes nothing else. The export directory of
  Save decal images is the run's own (`saves/<run>/exports/`); the records name its files relative to it.
- Version 5: the camera is recorded only after a discrete action (a 3D view chosen, a zoom level, Zoom to fit, F),
  never after a drag (no step drags), once the view has settled (two frames after the action and the zoom state it
  published): OpenRocket's camera moves without animation, so that it depends only on the design, the action and the
  3D view's size. That size comes from the layout of the design view's frame (1100 x 700) under FlatLaf with the
  machine's fonts, the same in every run on one machine (another machine may lay it out otherwise: the reference then
  records its own size and camera, and QtRocket's exit follows the record). A click's point depends on the camera
  alone; the click counter's wall clock decides only whether two clicks are one double click, which the steps leave
  no doubt about (a second after every single click; a double click's second click within 600 ms, or the step fails).
  The application's 3D preferences are recorded as OpenRocket reads them, not as stored: its getters store a missing
  key's default when they read it, which the recorded run's records do more often than the plain run.
- Version 6: no field is committed by the virtual display's focus (a dialog on a display without a window manager may
  not get it): the tool calls the field's own listeners of OpenRocket's code, the builder's focus listener after a
  name, symbol or unit is typed and its key listener after each character of the expression, the Roll Control's focus
  listener after its fin set name. A focus loss Swing delivers on its own later (a field that had the focus when its
  dialog closes) commits the text that was committed already, so the scenario types the Roll Control's fin set name
  whenever it adds one: its configuration then holds the name, at the place of that edit, in every run and in
  QtRocket's, whose dialog also commits it at Close. A configuration's keys are in the order they were first put (Java's
  `Config` is a `LinkedHashMap`, QtRocket's keeps that order too), the order of the configurator's edits, which the
  saver keeps. OpenRocket registers a custom expression's flight data type in a static registry
  (`FlightDataType.getType`), which the warm-up run fills before the recorded and the plain run, the same in every
  JVM; the key releases carry no time (nothing of the dialog reads it). The Monte Carlo dialog draws a random seed
  (`ThreadLocalRandom`) for a simulation without settings, and its "Plot cached" button depends on the analysis cache
  (static, empty: no analysis runs): no record holds the seed it opened with (the answer types one), nor the button.
  The component analysis' Worst gives the worst CP's wind direction, last-bit noise for a design whose CP is the same
  in every direction: no record holds the wind direction while Worst is on (the question's dialog as it opened leaves
  the field `Theta` out), and the step leaves none on the design view (Worst off at Close, the wind direction typed).
  The optimizer evaluates on one thread (`ParallelExecutorCache(1)`) and decides on the values, so that its path is
  the same in every run, but the count of evaluations and the evaluations after the end depend on the threads' timing
  (they change the "Evaluations:" label and the evaluation history behind Plot path and Save path only): no record
  holds them. A decision between two values within the last bits of each other could go another way in QtRocket,
  whose stability differs from OpenRocket's in the last bits, and change the path, which two identical runs of the
  tool do not show: the scenario's case is checked as `tools/openrocket-analysis`' optimizer family checks its cases
  (its README, "Near ties": the lazy evaluation list replayed with the optimizer's own decisions, each decision's
  margin relative to the larger value or the sought one, and each evaluation's margin to a stability limit), over
  the scenario's design (the design-view-3d reference's save), modifiers, ranges, goal and limits, by
  `near-ties/check.sh` (`ScenarioCase` on the case file `near-ties/analysis-tools.json`; its output
  `near-ties/analysis-tools.txt`, which `check.sh --check` compares, holds the 9 steps, the optimum, the 27 lazy
  evaluations QtRocket's exit test pins and the margins): the smallest margin of a decision is 1.8e-4 (step 8 of 9),
  of a limit 0.25, against the family's limit of 1e-7. A scenario that changes the case changes its case file too
  (`check.sh` fails while the scenario's optimizationSetup step or design is not the case file's) and checks the new
  case the same way (`check.sh` fails on a near tie).
- Nothing else depends on the time, the machine or the user: `generate.sh` compares two runs of the
  tool byte for byte.

## The scenarios

A step is an object with `"step"` (its kind), an optional `"note"` for the reader, and exactly the
members its kind takes (both readers reject others). A component path is the list of names a user
reads in the tree from the stage down (`["Sustainer", "Body Tube", "Parachute"]`), an element being a
name (the first child of that name) or `{"name": ..., "occurrence": n}` (the n-th child of that
name); `[]` is the rocket.

### Version 1

`scenario.json` is `{"schema": "gui-from-scratch-scenario", "schemaVersion": 1, "title": ...,
"steps": [...]}`:

| step | members | the GUI action |
|---|---|---|
| `new` | | File > New (the first step, and only there): a design window with a rocket and its sustainer, which is selected |
| `select` | `paths` | a click on the rows of the components (more than one: with Ctrl) |
| `add` | `component` | the add button of the component class (`NoseCone`, `BodyTube`, `TrapezoidFinSet`, `InnerTube`, `CenteringRing`, `Parachute`, `ShockCord`, `LaunchLug`, `RailButton`, `MassComponent`, ...); the new component's dialog opens |
| `edit` | | Edit > Edit (or a double click on the selected row): the dialog of the selected component |
| `type` | `field`, `text`, `unit` | the unit chosen in the field's unit selector (none for a field without one), then the text typed into the field and committed (Enter or focus lost) |
| `choose` | `field`, `item` | the item chosen in a combo box: the Java enum constant (`ELLIPSOID`, `BOTTOM`, `ALTIMETER`) or the material name (`Polycarbonate (Lexan)`) |
| `check` | `field`, `checked` | the check box set to that state (clicked when it is not in it) |
| `editPoint` | `row`, `column`, `text`, `unit` | the cell of the fin point table (`column` `X` or `Y`, `unit` the column's, the default length unit) edited |
| `insertPoint` | `row` | the row of the fin point table selected, "Insert point" of the table's context menu |
| `button` | `button` | a dialog button: `convertToFreeform` (Convert to freeform, in the dialog of a fin set) |
| `ok` | | the OK button of the open dialog |
| `undo`, `redo` | | Edit > Undo, Edit > Redo |
| `copy`, `paste` | | Edit > Copy, Edit > Paste |
| `saveAs` | | File > Save as: the design information dialog opens |
| `chooseFile` | `file` | the file chooser of Save as: the name typed (Save as adds `.ork`), Save clicked |

A field is named by the Java property its model binds (`Length`, `OuterRadius`, `MotorMount`, `AxialMethod`,
`DeployEvent`, `Name`; the dialog's object name in QtRocket); the Automatic check box beside a
spinner is `<property>Automatic` (`BaseRadiusAutomatic`). A field shows what its model shows: the
`OuterRadius` field of a body tube is its outer diameter (the model's multiplier is 2), as the
dialog labels it.

The fields the tool knows, by dialog (the panel class `ComponentConfigDialog` picks):

| dialog | fields |
|---|---|
| every component's | `Name`, `Comment` |
| `NoseConeConfig` | `ShapeType`, `ShapeParameter`, `Length`, `BaseRadius`, `Thickness`, `Filled`, `Flipped`, `Material`, `Finish` |
| `BodyTubeConfig` | `Length`, `OuterRadius`, `InnerRadius`, `Thickness`, `Filled`, `Material`, `Finish`, `MotorMount`, `MotorOverhang` |
| `TrapezoidFinSetConfig` | `FinCount`, `CantAngle`, `RootChord`, `TipChord`, `Height`, `Sweep`, `SweepAngle`, `CrossSection`, `Thickness`, `AxialMethod`, `AxialOffset`, `Material`, `Finish` |
| `FreeformFinSetConfig` | `FinCount`, `CrossSection`, `AxialMethod`, `AxialOffset`, `Material`, `Finish`, the fin point table |
| `InnerTubeConfig` | `Length`, `OuterRadius`, `InnerRadius`, `Thickness`, `AxialMethod`, `AxialOffset`, `Material`, `MotorMount`, `MotorOverhang`, `ClusterConfiguration` (`choose` its XML name: `single`, `double`, `3-row`, `3-ring`, `4-row`, `4-ring`, ...), `ClusterScale` (the relative tube separation), `ClusterRotation` |
| `CenteringRingConfig` | `Length` (labelled Thickness), `OuterRadius`, `InnerRadius`, `AxialMethod`, `AxialOffset`, `Material` |
| `ParachuteConfig` | `Diameter`, `SpillDia`, `Material`, `CD`, `LineCount`, `LineLength`, `LineMaterial`, `Length`, `Radius`, `AxialMethod`, `AxialOffset`, `DeployEvent`, `DeployDelay`, `DeployAltitude` (the last three on the default deployment configuration) |
| `ShockCordConfig` | `CordLength`, `Material`, `Length`, `Radius`, `AxialMethod`, `AxialOffset` |
| `LaunchLugConfig` | `Length`, `OuterRadius`, `InnerRadius`, `Thickness`, `InstanceCount`, `InstanceSeparation`, `AngleOffset`, `AxialMethod`, `AxialOffset`, `Material`, `Finish` |
| `RailButtonConfig` | `OuterDiameter`, `InnerDiameter`, `BaseHeight`, `FlangeHeight`, `TotalHeight`, `ScrewHeight`, `InstanceCount`, `InstanceSeparation`, `AngleOffset`, `AxialMethod`, `AxialOffset`, `Material`, `Finish` |
| `MassComponentConfig` | `MassComponentType`, `ComponentMass`, `Density`, `Length`, `Radius`, `AxialMethod`, `AxialOffset` |
| `SaveDesignInfoPanel` (Save as) | `Designer`, `KitName`, `Revision` |

To use another field, add it to `DialogFields` from the dialog's source.

The committed from-scratch scenario, 101 steps: New; the sustainer selected; a nose cone (ellipsoid,
10 cm, 0.15 cm wall, polycarbonate, smooth paint); a body tube after it (30 cm, outer diameter 4.1 cm,
0.05 cm wall); four trapezoidal fins in the tube (chords 7 and 3.5 cm, height 5.5 cm, sweep 4 cm,
2.5 mm thick, rounded); the nose cone edited again (Edit > Edit) for its automatic base diameter,
whose Automatic check box is enabled only now that the body tube follows it; an inner tube as the
motor mount (7.5 cm, diameters 2.6 and 2.4 cm, overhang 0.5 cm); two named centering rings, the fore
one placed from the top (23.7 cm), the aft one from the middle (14.35 cm; a new ring is placed from
the bottom); a parachute (35 cm, 8 lines, deployed at 150 m); a shock cord (60 cm); a launch lug
(5 cm, at 135 degrees) and two rail buttons (15 cm apart, at 90 degrees); an altimeter (a mass
component of 15 g); the fin set converted to freeform, two points edited and one inserted; Undo and
Redo of those edits; the parachute copied and pasted into the tube, the copy renamed "Drogue" and made
15 cm; Save as with a designer, file `rocket`. Every step that sets a value changes the design (see
above).

### Version 2

`scenario.json` is `{"schema": "gui-scenario", "schemaVersion": 2, "title": ..., "steps": [...]}`. The
first step is `open`, and only that one; the steps of version 1 follow but `new`, `add`, `copy` and
`paste`, and the steps of the Motors & Configuration tab:

| step | members | the GUI action |
|---|---|---|
| `open` | `file` | File > Open of the design file, a path relative to the QtRocket repository (`tests/data/goldens/gui/from-scratch/rocket.ork`); the window opens on the design tab with the sustainer selected |
| `tab` | `tab` | a click on the window's tab: `design` or `flightConfiguration` (the Motors & Configuration tab) |
| `configTab` | `tab` | a click on a sub-tab: `motors`, `recovery` or `stages` |
| `selectCells` | `cells` | clicks on cells of the current sub-tab's table, in order: each `{"row": n, "column": <path>, "with": "ctrl" \| "shift"}`, `row` the configuration's place among the rocket's (0 the first), `column` the component of the column (left out: column 0, the configuration names), `with` the key held (left out: a plain click) |
| `mountCheck` | `mount`, `checked` | the check box of the motor mount `mount` (a path) in the motor mount table set to `checked` (it must change) |
| `newConfiguration` | `answer` | New Configuration; the question it asks next (the current sub-tab's: the motor chooser, the deployment or the separation dialog, for the new row and the column then selected) answered with `answer`, left out when it asks none |
| `renameConfiguration` | `answer` | Rename Configuration (the current sub-tab's selected rows); the rename dialog answered |
| `deleteConfiguration` | | Remove Configuration |
| `duplicateConfiguration` | | Duplicate Configuration |
| `selectMotor` | `answer` | Select motor (the selected cells); the motor chooser answered |
| `deleteMotor` | | Delete motor |
| `selectIgnition` | `answer` | Select ignition; the ignition dialog answered |
| `resetIgnition` | | Reset ignition |
| `selectDeployment` | `answer` | Select deployment; the deployment dialog answered |
| `resetDeployment` | | Reset deployment |
| `selectSeparation` | `answer` | Select separation; the separation dialog answered |
| `resetSeparation` | | Reset separation |

An answer is an object with `"button"` and the members of its question; a typed number is
`{"text": "200", "unit": "m"}`, with the unit chosen in the field's unit selector, or for a field
without one the unit it shows (`"s"` for the delays):

| question | answer |
|---|---|
| the ignition dialog | `{"scope": "all" \| "this", "event": <IgnitionEvent name>, "delay": <typed>, "button": "ok"}` or `{"button": "cancel"}` |
| the deployment dialog | `{"scope", "event": <DeployEvent name>, "altitude": <typed> (only for `ALTITUDE`, the one event whose altitude field is enabled), "delay": <typed>, "button": "ok"}` or `{"button": "cancel"}` |
| the separation dialog | `{"scope", "event": <SeparationEvent name>, "altitude": <typed> (only for `ALTITUDE_ASCENDING` and `ALTITUDE_DESCENDING`), "delay": <typed>, "button": "ok"}` or `{"button": "cancel"}` |
| the rename dialog | `{"name": <the text typed into the field>, "saveAsDefault": true, "button": "ok" \| "reset" \| "cancel"}`, `name` and `saveAsDefault` optional; `saveAsDefault` clicks "Save as default" after the name, and its message "This change will only affect new flight configurations." is answered OK |
| the motor chooser | `{"search": <the search field's text>, "motor": {"manufacturer": <as the table's Manufacturer column shows it: "Estes">, "designation": <the motor set's designation: "D12">}, "curve": <the digest of a thrust curve of the curve box>, "delay": <a delay box item or a typed number of seconds: "5", "Plugged">, "nozzleExitDiameter": <typed>, "button": "ok" \| "cancel"}`, every member but `button` optional and applied in this order (`motor` is a click on that row of the table, which the search and the filters must show) |

`scope` is the radio button: `all` "Change all configurations using the default ... event", `this`
"Override for the ... flight configuration only".

Traps of OpenRocket's tab that the tool reports, and how to write around them:

- One motor chooser per window keeps its search text, filters and selected row between openings.
  Reopened for a cell with a motor that the search text of the last opening hides, it shows that
  opening's motor (bug 21): search, in the opening before, for what the next one needs.
- A cell's configured delay must be a standard delay of its motor for the chooser to reopen with it
  (bug 8): "Plugged" for a motor without a plugged delay, or a typed delay, is fine for the last
  opening of that cell.
- After an operation that fires an event, a table keeps its selected cell unless that cell is in row 0
  or column 0, where it selects the rocket's configuration in the last column instead
  (`FlightConfigurablePanel.restoreSelection`: `row <= 0 || col <= 0`); select the cell again before
  the next operation on it.
- The ignition dialog's Cancel changes a cell whose ignition is not overridden yet (bug 3), and the
  deployment dialog's Cancel the other selected cells: cancel on one cell whose ignition is overridden.
- The open design must load without warnings in OpenRocket with the bundled databases (no motor that
  is not in the database), its decals must be readable for Save as (a re-save of `tests/data/goldens`
  has no decal files beside it), and its simulations must hold no flight data (a re-save of an example,
  `tests/data/goldens/example-*/resave/rocket.ork`, has none).

The committed scenarios of version 2 (each directory's README.md tells them step by step):

- `flight-configurations`, 39 steps, on the from-scratch design: the body tube made a second motor
  mount and back, New with the chooser twice (Estes D12-5, C11-7), the nozzle exit diameter, a
  cancelled chooser, the ignition for all configurations and an override, a cancelled ignition
  question, Reset ignition on two rows, a deployment override, a cancelled deployment question,
  Reset deployment, Save as default of the rename dialog (cancelled), Undo and Redo of Reset
  deployment (a state stored before Save as default: the old default name), New on the Recovery
  sub-tab with its deployment question, the renames `{motors} flight` and
  `{manufacturers | motors}`, a Plugged delay, Reset to default, Duplicate, Delete, Undo, Redo and
  Save as.
- `multi-stage`, 35 steps, on OpenRocket's re-save of the example "Two stage high power rocket": the
  booster's separation per configuration (one at an altitude in feet) and for all configurations
  over two rows, Never, Reset separation, New on the Stages sub-tab with its separation question,
  Undo (down to New's undo position) and Redo, the deployment of an upper stage's recovery device
  for all configurations (lower stage separation, which keeps the overrides), the upper stage's
  ignition, the booster's motor of a configuration deleted, the sustainer's mount made a cluster of
  four in its configuration dialog, Undo, Redo and Save as.

Where QtRocket's fixes of OpenRocket's bugs show in them, the record is OpenRocket's with the tool's
fix (bugs 5 and 6, the records `kGuiToolFixes` of `GoldenGuiReference.h` lists), the scenario avoids
the step (bugs 2, 3, 4, 8, 20 and 21), or `guiExpectedRecord()` makes the difference that QtRocket's
GUI shows (bug 1: the scope a deployment or separation question starts on, five questions that
`kGuiExpectedDifferences` names, and the shading of every Recovery and Stages cell without an
override of its own).

### Version 3

`scenario.json` is `{"schema": "gui-scenario", "schemaVersion": 3, "title": ..., "steps": [...]}`. The first
step is `open`, and only that one; the steps of version 2 follow, the window's tab `tab` also takes
`simulations` (the Flight simulations tab), and the steps of that tab:

| step | members | the GUI action |
|---|---|---|
| `selectSimulations` | `rows` | clicks on rows of the simulations table, in order: each `{"row": n, "with": "ctrl" \| "shift"}`, `row` the simulation's place in the document (the table is never sorted), `with` the key held (left out: a plain click); `"rows": []` is a click below the last row, which clears the selection |
| `newSimulation` | `answer` | New simulation (`simpanel.but.newsimulation`): a new simulation after the last, selected, its settings dialog answered with `answer` |
| `editSimulation` | `answer` | Edit simulation of the selected rows (more than one: the multi-simulation edit, whose OK copies the first one's options to the others) |
| `duplicateSimulations` | | Duplicate: copies of the selected simulations after the last, selected |
| `deleteSimulations` | `answer` | Delete of the selected simulations; `answer` answers its confirmation (left out once its "Do not ask me again" was ticked) |
| `copySimulations` | | Copy: the selected simulations on OpenRocket's clipboard, the table's text on the system clipboard |
| `cutSimulations` | `answer` | Cut: Copy, then Delete with its confirmation (`answer`, left out as for Delete) |
| `pasteSimulations` | | Paste: copies of the clipboard's simulations after the first selected row, selected (a row must be selected: bug 27) |
| `columnVisibility` | `column`, `visible` | the check box item of the column `column` (its id: `status`, `warnings`, `name`, `configuration`, `simulationStepper`, `launchRodVelocity`, `apogee`, `deploymentVelocity`, `optimumCoastTime`, `maxVelocity`, `maxAcceleration`, `timeToApogee`, `flightTime`, `groundHitVelocity`) of the header's popup menu, which must change it to `visible` |

The steps of the tab need the window's tab `simulations`; `undo`, `redo` and `saveAs` work on every tab.

An answer has `"button"` and the members of its dialog; a typed number is `{"text": ..., "unit": ...}` as in
version 2. The dialogs, their answers and the order in which an answer's members are applied:

| dialog | answer |
|---|---|
| the settings dialog (`SimulationConfigDialog`, on its Launch conditions tab) | `{"edits": [<edit>, ...], "button": "ok" \| "cancel", "run": <the run dialog's answer>, "discard": <the discard question's answer>}`: the edits in order, then the button; `run` exactly when OK runs simulations (one that is not up to date: always one without data), `discard` exactly when Cancel asks its question (an edited existing simulation, any new one, while the preference asks it) |
| the run dialog (`SimulationRunDialog`) | `{"button": "cancel"}`, the only answer (no simulation runs) |
| the discard question (`SimulationConfigDialog.CancelOperation.*`) | `{"button": "yes", "doNotAskAgain": true}`, `doNotAskAgain` optional; No (which leaves the dialog open) is refused |
| the delete confirmation (`simpanel.dlg.lbl.DeleteSim*`) | `{"button": "ok" \| "cancel", "doNotAskAgain": true}`, `doNotAskAgain` optional (its box ticked before the button) |
| the wind editor (`MultiLevelWindEditDialog`, "Edit levels" of the multi-level wind) | `{"edits": [<wind edit>, ...], "button": "close"}` |
| the CSV import settings (`CSVImportSettingsDialog`, "Import levels") | `{"hasHeader": <the header box>, "columns": {"altitude" \| "speed" \| "direction" \| "standardDeviation": {"name": <the column name field's text>, "index": <the column index spinner's value>, "unit": <the unit selector's unit>}}, "separator": <the separator itself: ",", ";", " " (the item SPACE), a tab (the item TAB), or another text typed into the box>, "button": "ok" \| "cancel"}`, every member but `button` optional, applied in this order |
| a file chooser (the wind import's, the lookup's "Load from file...") | `{"file": <a path relative to the repository>, "button": "open"}` (the file selected and approved) or `{"button": "cancel"}` |
| the overwrite question of the wind editor (Reset levels, and Import levels while there are levels) | `{"button": "yes" \| "no"}` |
| the aerodynamic lookup dialog ("Configure..." of the options page) | `{"drag": [<lookup action>, ...], "stability": [<lookup action>, ...], "button": "ok" \| "cancel"}`: the drag section's actions, then the stability section's (each section's tab selected first), then the button |

An edit of the settings dialog has exactly one of these members (`field` with the members of its kind):

| edit | the GUI action |
|---|---|
| `{"field": <Java property>, "text": ..., "unit": ...}` | a spinner of the launch conditions, options or warnings page by the property its `DoubleModel` binds: the unit chosen in its unit selector (`unit` left out for a field without one), the text typed and committed. `Average`, `StandardDeviation`, `TurbulenceIntensity`, `Direction` (the average wind), `LaunchTemperature`, `LaunchPressure`, `LaunchRelativeHumidity`, `LaunchLatitude`, `LaunchLongitude`, `LaunchAltitude`, `LaunchRodLength`, `LaunchRodAngle`, `LaunchRodDirection`; `ConstantGravity`, `TimeStep`, `MaxSimulationTime`; `RecoverySpeedWarning`, `RecoveryDrogueMainLowSpeedWarning`, `RecoveryDrogueMainHighSpeedWarning` |
| `{"field": <Java property>, "checked": true \| false}` | a check box by its `BooleanModel`'s property: `ISAAtmosphere`, `LaunchIntoWind` |
| `{"field": <Java property>, "item": <Java enum constant>}` | a combo box by its `EnumModel`'s property: `SimulationStepperMethodChoice` (`RK4`, `RK6`), `GeodeticComputation` (`FLAT`, `SPHERICAL`, `WGS84`), `GravityModelType` (`WGS`, `CONSTANT`) |
| `{"name": <text>}` | the name field set to the text (not empty: an empty field leaves the name as it is) |
| `{"configuration": <row>}` | the configuration box: the rocket's configuration of that place among its configurations |
| `{"tab": "launchConditions" \| "simulationOptions" \| "warnings"}` | a click on the dialog's tab (the plot and export tabs need flight data, so they are disabled) |
| `{"windModel": "AVERAGE" \| "MULTI_LEVEL"}` | the wind model's radio button |
| `{"randomSeed": {"fixed": true, "text": <seed>}}` or `{"randomSeed": {"fixed": false}}` | "Fixed random seed" ticked (when it is not; it draws a random seed) and the seed typed into its field, or the box cleared |
| `{"defaults": "reset" \| "save", "panel": "launchConditions" \| "simulationOptions" \| "warnings"}` | "Reset to default" or "Save as default" of that page |
| `{"windLevels": <the wind editor's answer>}` | "Edit levels" (the multi-level wind's card must be shown) |
| `{"lookup": <the lookup dialog's answer>}` | "Configure..." of the aerodynamic data |

A field, a button or a radio button is brought into view as a user brings it there before the click: its
page's tab selected, on the warnings page its Configuration sub-tab, a collapsed section around it expanded
(the dual deployment thresholds). A field must then be shown (not on another card of its panel) and enabled.

An edit of the wind editor has exactly one of `{"altitudeReference": "MSL" \| "AGL"}` (the radio button),
`{"addLevel": true}` ("Add new level"), `{"deleteLevel": <row>}` (the row selected, as a click on one of its
fields selects it, then "Delete level": bug 33), `{"deleteRow": <row>}` (the row's delete button),
`{"cell": {"row": <row>, "column": "altitude" \| "speed" \| "direction" \| "standardDeviation" \|
"turbulence", "text": ...}}` (the text typed into the row's field, in the unit of the column's header),
`{"columnUnit": {"column": ..., "unit": ...}}` (the unit chosen in the column header's unit selector),
`{"resetLevels": <the overwrite question's answer>}` ("Reset levels") and `{"importLevels": {"settings": <the
CSV import settings' answer>, "file": <the file chooser's answer>, "overwrite": <the overwrite question's
answer>}}` ("Import levels"; `file` after the settings' OK, `overwrite` while the editor has levels). The rows
are the table's, sorted by altitude.

A lookup action has exactly one of `{"separator": <the separator itself>}` (the section's separator box, as
in the CSV import settings), `{"load": <the file chooser's answer>}` ("Load from file..."), `{"text": <text>}`
(the loaded data's text area set to the text: editable only with a table loaded), `{"refresh": true}` and
`{"clear": true}`.

Traps of OpenRocket's tab and dialogs that the tool reports, and how to write around them:

- A click on the simulations tab selects the first row when no row is selected; the operations select their
  rows (New and Paste the new ones, Delete and Cut the first row afterwards): a `selectSimulations` of what is
  selected already checks nothing and is refused.
- The settings dialog's OK always asks for the run dialog of a simulation without data: answer `"run":
  {"button": "cancel"}`. Its Cancel asks nothing when an existing simulation was not edited, and always asks for
  a new one; the edits of the wind editor and a cleared lookup table are no edit to OpenRocket's dialog (no `* `
  in its title, and the undo text stays the one before), so that its Cancel would keep them: OK such edits.
- OpenRocket's settings dialog keeps the random seed controls as they were made: a "Reset to default" of the
  launch conditions after a seed was typed is undone by OK's `prepareForSimulation()` (QtRocket's controls
  follow the options; run 2's S4 deviation): do not combine them.
- A spinner commits the text it shows when it loses the focus: type values the field shows as typed (no more
  decimals than its unit shows), or a later focus change can change the value.
- The lookup tables a scenario loads must be cleared (`{"clear": true}` and OK) before Save as.
- "Save as default" of the options page stores the geodetic method, and of the warnings page the thresholds:
  New simulation and the launch conditions' Reset to default are refused after them (bug 38) while they differ
  from OpenRocket's defaults.
- The open design's simulations must hold no flight data (as in version 2), and the scenario runs none.

The committed scenario of version 3 (its directory's README.md tells it step by step):

- `simulations`, 34 steps, on the flight-configurations reference (three configurations, three simulations
  without data, the third without motors): the tab; an edit of Simulation 1 cancelled without a change;
  Simulation 1 renamed and given a multi-level wind in the wind editor (two levels added, a speed and an
  altitude edited, the altitude unit in feet, the 0 m level deleted with Delete level, AGL), a rod length and launch
  into wind off, OK with its run cancelled; Simulation 2's options (RK6, WGS84, a constant gravity, the time
  step and the maximum time, a fixed seed), two warning thresholds (one in the collapsed dual deployment
  section), a drag lookup table loaded from a file and edited, the standard atmosphere off and a temperature,
  OK; an edit of it cancelled with its discard question; New simulation with its launch conditions by property
  (renamed, a configuration, the average wind, its turbulence and direction, the launch site, the rod
  direction and angle without launch into wind, the atmosphere: temperature, pressure and humidity), OK;
  Duplicate; the two edited together (the multi-simulation edit); Copy, Paste after the first row, a Delete
  cancelled at its confirmation, Delete of the pasted one with "Do not ask me again", Cut of two rows without
  the confirmation, Undo and Redo; the stepper column shown and the apogee hidden; Paste of the Cut's two
  simulations; two wind imports in the wind editor (a comma-separated file with a header, then a
  space-separated one in feet after a cancelled Reset levels: bug 34); the lookup table cleared; a cancelled
  New simulation (its discard question with "Do not ask me again"); Save as.

Where QtRocket's fixes of OpenRocket's bugs show in it, the record is OpenRocket's with the tool's fix (its
`toolFixes`: bugs 6, 32, 33 and 34, the records `kGuiSimulationToolFixes` of `GoldenGuiReference.h` lists), the
scenario avoids the step, or the golden test's expected record makes the difference QtRocket's GUI shows
(`guiExpectedRecord()`: bug 27's Paste; the Monte Carlo action, which QtRocket's tab has since Milestone 7, stays as
OpenRocket recorded it).

### Version 4

`scenario.json` is `{"schema": "gui-scenario", "schemaVersion": 4, "title": ..., "steps": [...]}`. The first
step is `open`, and only that one; the steps of version 3 follow but the fin point table's and the dialog
buttons' (`editPoint`, `insertPoint`, `button`), `type`, `choose` and `check` set only the fields of Save as's
design information dialog, `edit` opens OpenRocket's real configuration dialog (see
[Version 4: the Design tab](#version-4-the-design-tab)), and the steps of the Design tab:

| step | members | the GUI action |
|---|---|---|
| `appearance` | `edit` | one edit of the open configuration dialog's Appearance tab (the tab selected first) |
| `addCustomMaterial` | `field`, `answer` | in the open configuration dialog, the material combo of the property `field` (`Material`, `LineMaterial`, `FilletMaterial`; its tab selected first): "Add custom material" of its popup, the custom material dialog answered |
| `scaleFin` | `answer` | in the open dialog of a freeform fin set: Point Actions > Scale Fin, the scale dialog answered |
| `selectSameColor` | | Edit > Select > Components of same color (one massive component selected) |
| `scale` | `answer` | Edit > Scale..., the scale dialog answered |
| `materials` | `answer` | Edit > Preferences on its Materials tab: `{"actions": [<materials action>, ...], "button": "ok"}`, the page's actions in order, then OK |
| `viewSettings` | `answer` | the design view's View settings: `{"edits": [<display edit>, ...], "button": "ok" \| "cancel"}` |
| `exportDecals` | `answer` | File > Save decal images... (enabled while the document lists a decal image: bug 64) |

`selectSameColor` and `scale` need the window's tab `design`; the other steps of the Design tab work on every tab,
the configuration dialog's in an open configuration dialog only.

An edit of the Appearance tab names its widget by `field` (the name of OpenRocket's field or local variable, which
QtRocket's widget has as its object name), for the 3D section's widgets its `side` (`outside` or `inside`: the
Left Side and Right Side of a fin set; the inside shows only while `customInside` is ticked), and has exactly one
value member:

| field | side | value | the GUI action |
|---|---|---|---|
| `colorDefault` | | `checked` | "Use default style" set (bug 56: see above) |
| `figureColorButton` | | `color` | the 2D component colour's button clicked, its colour chooser answered |
| `LineStyle` | | `item` | a `LineStyle` constant chosen (`SOLID`, `DASHED`, `DOTTED`, `DASHDOT`) |
| `saveAsDefault` | | `click` (`true`) | "Save as default style" |
| `customInside` | | `checked` | "Use separate appearance for outside and inside" (fin sets: left and right side) |
| `edgesComboBox` | | `item` | "Appearance for edges": `outside` or `inside` |
| `materialDefault` | yes | `checked` | "Use default appearance" (bugs 59, 60: see above) |
| `textureDropDown` | yes | `item` | the texture box: a decal image's name (`decals/small.png`) or `null` ("&lt;none&gt;") |
| `chooseTextureBtn` | yes | `file` | Select file, its file chooser answered |
| `colorButton` | yes | `color` | the 3D colour's button clicked, its colour chooser answered |
| `Shine`, `Opacity`, `Rotation` | yes | `text`, `unit` | the spinner typed after the unit chosen in its unit selector (`%`, `°`) |
| `ScaleX`, `ScaleY`, `OffsetU`, `OffsetV` | yes | `text` | the spinner typed (no unit selector; `unit` left out or `""`) |
| `OpacityAffectsTexture` | yes | `checked` | "Opacity affects texture" |
| `EdgeMode` | yes | `item` | "Repeat": an `EdgeMode` constant (`REPEAT`, `MIRROR`, `CLAMP`, `STICKER`) |

A widget must be shown and enabled (a 3D section's widgets but "Use default appearance" are disabled while it is
ticked, the 2D colour and line style while "Use default style" is). A colour chosen in the chooser is opaque
(JColorChooser has no alpha): a paint's opacity is set after its colour.

The answers (each member but `button` optional, applied in the order listed; a member that gives what the dialog
shows already is refused):

| dialog | answer |
|---|---|
| the colour chooser (`JColorChooser`, "Select color") | `{"rgb": [r, g, b], "button": "ok" \| "cancel"}` |
| a texture's file chooser | `{"file": <a path relative to the repository>, "button": "open"}` or `{"button": "cancel"}` |
| the scale dialog (`ScaleDialog`) | `{"scope": "rocket" \| "subselection" \| "selection", "multiplier": <typed>, "from": <typed>, "to": <typed>, "scaleMass": <the box "Update explicit mass values">, "scaleOffsets": <the box "Scale component offsets">, "button": "scale" \| "cancel"}` |
| the custom material dialog (`CustomMaterialDialog`) | `{"name": <the name field's text>, "type": "BULK" \| "SURFACE" \| "LINE" (only where the dialog has the type box: New), "density": <typed>, "shearModulus": <typed>, "group": <the group's database name: "Custom", "Plastics", "PaperProducts", ...>, "addToDatabase": <the box "Add material to database">, "button": "ok" \| "cancel"}` |
| a question or message (`JOptionPane`) | `{"button": <its button>}`: `ok`; `yes`, `no`; OverwritePrompter's `overwrite`, `overwriteAll`, `cancel` |

A typed number is `{"text": ..., "unit": ...}` as in version 2. The Materials page's actions, each with exactly one
member:

| action | the GUI action |
|---|---|
| `{"select": {"material": <name>, "type": <type>}}` | a click on the row of that material (the table is never sorted) |
| `{"new": <the custom material dialog's answer>}` | New |
| `{"edit": <the custom material dialog's answer>}` | Edit of the selected row |
| `{"delete": {}}` or `{"delete": {"message": <its answer>}}` | Delete of the selected row; `message` answers the in-use message when it shows |
| `{"revertAll": <the question's answer: yes or no>}` | Revert all |

An edit of View settings has `field` and exactly one value member: `{"field": "color2DButton" \|
"textColor2DButton", "color": <the colour chooser's answer>}` (the 2D background and text colours),
`{"field": "reset2DBgButton" \| "reset2DTextButton", "click": true}` (their resets to the factory default) or
`{"field": "saveAsDefault", "confirm": <its question's answer: yes or no>, "message": <its confirmation's answer:
ok, after yes only>}`. The 3D rows, "3D Rendering" and the Advanced tab are version 5's (Milestone 6).

Save decal images' answer: `{"decals": [<the names of the images ticked in the selection dialog>] (left out: as it
opens, every image ticked), "button": "ok" \| "cancel", "chooser": <the save chooser's answer, after ok>,
"overwrite": [<the overwrite questions' answers, in order>]}`. The save chooser opens the run's empty export
directory: one image is saved as a file, `{"file": <a file name>, "button": "save"}`; several go into a directory,
`{"directory": "." (the export directory) \| <the name of a directory in it>, "button": "open"}`; or
`{"button": "cancel"}`. A file that exists asks first: for one image FileHelper's question (`yes`, `no`), for several
OverwritePrompter's (`overwrite`, `overwriteAll`, `cancel`).

Traps of OpenRocket's Design tab that the tool reports, and how to write around them:

- The texture of a component without an appearance needs "Use default appearance" unticked first; unticking it
  gives the component OpenRocket's empty appearance (paint 187,187,187, shine 0.3), not the default's.
- Revert all removes every user material: do it before a component uses one (bug 81).
- The Materials page's actions fire a mass change of the rocket in OpenRocket: act on it while the design is
  modified and nothing can be redone (bug 85).
- "Use default style" ticked after "Save as default style" checks nothing (the box is stale: bug 61), and ticked
  after a colour other than the default fails (bug 56).
- The images the textures choose need their copies in the scenario's directory as `decals/<file name>`; choose
  images of different file names (a second file of a name already used gets OpenRocket's unique name,
  `decals/small (1).png`, whose copy would have to be that file).
- The open design must hold no decal images of its own (the simulations reference has none), so that OpenRocket's
  Save decal images... starts disabled (bug 64's record) and its images are the scenario's.

The committed scenario of version 4 (its directory's README.md tells it step by step): `design-tab-edits`, on the
simulations reference (written by Milestone 5's run 4): the body tube's and the nose cone's appearances (the 2D
style saved as the default style, the outside and the inside, the textures `tests/data/decals/small.png` and
`pattern.gif`), the Materials page's New, Edit and Delete (its records show the edited and the deleted material) and,
in a second visit, Revert all, two custom materials (of the document, and added to the database), Select same colour,
Scale (a selection by 150 %, a Cancel, the rocket from 4.1 cm to 5 cm), Scale Fin, View settings with Save as Default
and a Cancel, Save decal images of each image under the other's file name and then of both with Overwrite all (asked
for the first file, the second overwritten without a question: each file holds its own image again), Undo and Redo,
Save as.

### Version 5

`scenario.json` is `{"schema": "gui-scenario", "schemaVersion": 5, "title": ..., "steps": [...]}`. The first step is
`open`, and only that one; the steps of version 4 follow, and the steps of the design view's 3D view:

| step | members | the GUI action |
|---|---|---|
| `selectView` | `item` | the design view's view combo: the entry of that text chosen (`Top view`, `Side view`, `Back view`, `3D Figure`, `3D Unfinished`, `3D Finished`: `RocketPanel.VIEW_TYPE.toString()`, messages.properties `RocketPanel.FigTypeAct.*`); a 3D view is waited for until it is live |
| `click3D` | `path`, `with`, `double`, `answer` | a click of the left button on the 3D view at a point whose pick is the component `path` (a component path), or with `"path": null` at a point where nothing is picked; `with` the key held, `"shift"` or `"ctrl"` (left out: none); `"double": true` a double click (left out: a single click), on a component without a key held, whose configuration dialog `answer` closes: `{"button": "ok"}` |
| `zoomLevel` | `item` | the zoom selector's level of that text chosen (`15%`, `25%`, `50%`, `75%`, `100%(fit)`, `150%`, `200%`: `ScaleSelector`'s items) |
| `zoomToFit` | | the zoom selector's Zoom to fit button |
| `panView` | `checked` | the pan toggle clicked into that state (it must change; enabled in a 3D view only) |
| `key` | `key` | `"F"` on the 3D view (fit the rocket, the angles kept) or `"Escape"` in the design view (the pan mode off) |
| `graphics` | `answer` | Edit > Preferences on its Graphics tab: `{"edits": [<graphics edit>, ...], "button": "ok"}`, the page's edits in order, then OK |
| `newWindow` | | File > New: a new window, whose design view's view combo the record holds, closed again |

`selectView` works on every tab (OpenRocket's design view shows below the window's tabs, as QtRocket's); a click, a
zoom, a key and the pan toggle need a 3D view shown; `graphics` and `newWindow` work everywhere. No step drags (a
drag's pixels are the platform's): the camera moves by the zoom and F only.

A Shift or Ctrl click toggles its component in the selection; a plain click selects its component, unless it is
selected already (then the selection stays, as in OpenRocket's tree; OpenRocket's 3D outline collapses to the clicked
component meanwhile: bug 120), and a click on nothing clears the selection; a double click selects its component alone
and opens its configuration dialog. A click on nothing holds no key (see
[the fixes](#qtrockets-fixes-of-openrockets-bugs-version-5)); a Shift+click on a selected component of a
multi-selection is refused (bug 119), and so is any click after which OpenRocket's selection differs from these rules.

An edit of the Graphics page names its control by the page's local variable (`GraphicsPreferencesPanel.java:161-311`,
QtRocket's object names) and has exactly one value member:

| field | value | the GUI action |
|---|---|---|
| `enableGL`, `enableMSAA`, `enableFXAA`, `enableShadows`, `enableAmbientOcclusion`, `reduceEffectsDuringInteraction`, `enableRoughness` | `checked` | the check box ("Enable 3D Graphics", "Enable multisample anti-aliasing (MSAA)", "Enable Anti-aliasing (FXAA)", "Enable shadows", "Enable ambient occlusion", "Disable shadows and post-processing during 3D interaction", "Enable surface roughness") clicked into that state |
| `renderQualityCombo` | `item` | the default level of detail: a `RenderQuality` constant (`LOW`, `MEDIUM`, `HIGH`) chosen |
| `dragSensitivitySpinner` | `text` | the 3D drag sensitivity typed and committed (0.05 to 5; a value a float holds exactly, as `2.5`, keeps the stored double plain: OpenRocket stores the float widened) |

"Enable 3D Graphics" takes effect in the windows made afterwards (RocketPanel reads it when it is made): `newWindow`
shows it. The other controls are enabled while it is ticked.

View settings (`viewSettings`, version 4's answer) takes the edits of version 4 and, for the 3D rows, the "3D
Rendering" box and the Advanced tab, by the dialog's field names: `{"field": "color3DButton" | "textColor3DButton",
"color": <the colour chooser's answer>}` (the 3D background and text colours), `{"field": "reset3DBgButton" |
"reset3DTextButton", "click": true}` (their resets), `{"field": "renderQualityCombo", "item": "LOW" | "MEDIUM" |
"HIGH"}` (the level of detail) and `{"field": <a check box>, "checked": ...}` with the check boxes
`renderShadowsCheckBox`, `ambientOcclusionCheckBox`, `roughnessCheckBox` (the "3D Rendering" box) and
`originAxesCheckBox`, `lightVisualizersCheckBox`, `cameraPointOfInterestCheckBox`, `rotateRocketOnDragCheckBox`,
`scaleCaretsCheckBox` (the Advanced tab). Each control is brought into view (its tab selected) first, and must be
shown, enabled (the design view's 3D view exists) and changed by the edit. Refused as for the 2D rows: a 3D colour's
reset while the application has a default of that colour (bug 91), the theme's own colour chosen while it has one (bug
92), Save as Default with every setting at its default.

Traps of OpenRocket's 3D view that the tool reports, and how to write around them:

- A click must find its component: a component hidden inside another one (an inner tube in its body tube: the pick
  is the nearest object, whatever the mode's transparency) cannot be clicked ("no point of the 3D view picks ...").
- After a plain click inside a multi-selection OpenRocket's scene selects the clicked component alone (bug 120), so a
  Shift+click right after meets bug 119 more easily: Ctrl+click works on the scene's own selection of one component
  (OpenRocket's scene takes Ctrl as a plain click, RocketPanel's rules as a toggle).
- View settings' changes store every 3D setting of the design that differs from this computer's defaults and remove
  the others (`Figure3DPreferences.saveToDocument`): after Save as Default made the design's values the defaults,
  the next change in View settings removes them all from the design. To save a design that holds all eleven 3D
  settings, change them away from the defaults and leave View settings without a change after a Save as Default
  (Cancel keeps them: bug 122's fix).
- The double click's two clicks must be counted within 600 ms: the 3D view's frames on llvmpipe take tens of
  milliseconds at the default settings; shadows and ambient occlusion make them slower.

The committed scenario of version 5 (its directory's README.md tells it step by step and lists what it leaves out):
`design-view-3d`, on the design-tab-edits reference (written by Milestone 6's run 5): the three 3D views and back to
"Side view", clicks on the nose cone, Shift and Ctrl+clicks building a selection of three, a plain click inside it
(which keeps it; OpenRocket's 3D outline meets bug 120 there, in no record), a Ctrl+click taking one out, a click on
nothing and a double click on the body tube (its dialog closed with OK), the zoom levels 150 % and 50 % with Zoom to
fit and F, the pan toggle with Escape, View settings setting all eleven 3D document preferences away from their
defaults (OK), Save as Default and a Cancel (bug 122's fix), the Graphics page's "Enable 3D Graphics" off and on again
with a new window's view combo after each, MSAA, the reduce-effects box and a drag sensitivity of 2.5, and Save as,
whose reload keeps the level of detail (bug 126's fix).

### Version 6

`scenario.json` is `{"schema": "gui-scenario", "schemaVersion": 6, "title": ..., "steps": [...]}`. The first step is
`open`, and only that one; the steps of version 4 follow (version 6 runs on version 4's design view: the steps of
version 5 are none of its), and the steps of the analysis tools:

| step | members | the GUI action |
|---|---|---|
| `customExpressions` | | Tools > Custom expressions: the custom expressions dialog opens (modeless); until `close`, only its steps run |
| `newExpression` | `answer` | the dialog's New expression, the Expression Builder of a new expression answered |
| `editExpression` | `row`, `answer` | the Edit button of the dialog's row `row` (0 the first, the document's order), the Expression Builder of its expression answered |
| `deleteExpression` | `row` | the row's Delete button |
| `moveExpression` | `row`, `direction` | the row's Up (`"up"`) or Down (`"down"`) button (hidden on the first or the last row) |
| `close` | | the Close button of the open dialog of the Tools menu (the custom expressions or the Rocket optimization dialog) |
| `landingDispersion` | `answer` | the Flight simulations tab's Monte Carlo button (one row selected): the Monte Carlo setup dialog answered and closed without a run |
| `componentAnalysis` | `answer` | Tools > Component analysis: the dialog opens (modeless, Worst on), its General tab's conditions are set by `answer` and the dialog is closed, all in the step |
| `rocketOptimization` | | Tools > Rocket optimization: the Rocket optimization dialog opens (modeless) over a working copy of the design; until `close`, only its steps run |
| `optimizationSetup` | `edits` | the open Rocket optimization dialog's settings, `[<optimization edit>, ...]` in order (at least one) |
| `startOptimization` | | its Start optimization: the run, waited for to its end |
| `applyOptimization` | | its Apply optimization: the design takes the working copy's rocket of the selected simulation (undo item "Apply optimization") |

The custom expressions dialog's steps work on every tab (the Tools menu does); its rows are the document's custom
expressions in their order. So do the component analysis' and the Rocket optimization dialog's steps; `landingDispersion`
needs the window's tab `simulations`.

The Expression Builder's answer: `{"name": <the text typed over the name field>, "symbol": ..., "unit": ...,
"expression": [<expression edit>, ...], "button": "ok" | "cancel"}`, every member but `button` optional, applied in
this order (a name, symbol or unit field given the text it shows is refused). An expression edit has exactly one
member: `{"text": ...}` (the field's whole text selected and the text typed over it), `{"type": ...}` (typed at the
field's caret), `{"operator": <the operator's text as the Operator Selector's first column shows it: "*", "abs()",
"mean([:])">}` (Insert Operator, the selector's row of that text clicked, Insert: the text goes into the expression at
the caret, padded with a space on each side, and the caret after its first `(` or after it) or `{"variable": <the
symbol as the Variable Selector's Symbol column shows it: "h", "Vz">}` (Insert Variable, likewise). OK needs the
builder's LEDs green (OK enabled), and the last expression edit before it typed (bug 148: an insertion is lost by
OpenRocket's OK unless a key is released after it); OK is refused for an expression QtRocket's checks would refuse
(bugs 144 to 147 and 153, see [the fixes](#qtrockets-fixes-of-openrockets-bugs-version-6)): the scenario's symbols are
plain names of ASCII letters (and `_`) that no flight data type of the design has, and its names are no type's.

The settings dialog's answer (version 3's `editSimulation` and `newSimulation`) takes, besides the edits of version 3,
the edits of the simulation extensions, each with exactly one member (each on the Simulation options tab, which is
brought into view, and each must change the simulation's extensions):

| edit | the GUI action |
|---|---|
| `{"extensionMenu": {"path": [...], "configurator": <a configurator's answer>}}` | "Add extension" clicked and the item of `path` chosen: the texts of its submenus from the menu's top, then the item's (`["Launch conditions", "Air-start"]`, `["Simulation Conditions", "Stop Simulation"]`, `["Control Enhancements", "Roll Control"]`, the hard-coded English of OpenRocket's providers; `["Copy extension", <a simulation's name>, <its extension's name>]` copies that extension); `configurator` answers the configurator that opens for an extension that has one (all three: given exactly when one opens) |
| `{"configureExtension": {"row": n, "configurator": ...}}` | the Configure button of the extensions' row `n` (0 the first, the simulation's order), its configurator answered |
| `{"deleteExtension": {"row": n}}` | the Delete button of the row `n` |

A configurator's answer: `{"edits": [<configurator edit>, ...], "button": "close"}` (`edits` optional), an edit
`{"field": <the row's property, its model's valueName: "LaunchAltitude", "LaunchVelocity" (Air-start),
"StartTime", "SetPoint", "FinRate", "MaxFinAngle", "KP", "KI" (Roll Control), "ReportRate", "StopStep", "StopTime"
(Stop Simulation)>, "text": ..., "unit": <the unit chosen in the row's unit selector first, for a row that has one>}`
or `{"field": "finSetName", "text": ...}` (the Roll Control's "Control FinSet Name"). A value the row shows, or one
outside the row's bounds, is refused (OpenRocket's models would clamp it; QtRocket's rows' bounds differ where it fixes
bugs 139 and 140).

The Monte Carlo setup dialog's answer: `{"runs": <the text typed into "Dispersed runs" and committed>, "seed": <the
text typed over "Master seed">, "edits": [<Monte Carlo edit>, ...], "button": "close"}`, every member but `button`
optional (`seed` required while the simulation holds no Monte Carlo settings: the field shows a random seed), applied
in this order, each changing what the dialog shows. A Monte Carlo edit names a row of the "Input spreads" table by its
parameter as the saver names it (`windspeed`, `winddirection`, `airdensity`, `launchguideangle`,
`launchguidedirection`, `totalmass`, `cgaxial`, `axialdrag`, `normalforce`, `thrust`, `ignitiondelay`,
`recoverydrag`, `deploymentdelay`) and has exactly one more member: `{"parameter": ..., "distribution": "normal" |
"uniform" | "lognormal"}` (the row's Distribution cell edited, its box's item chosen; `lognormal` only on a relative
parameter: the air density, the mass, the axial drag, the normal force, the thrust, the recovery drag) or
`{"parameter": ..., "spread": <the text typed into the row's Spread cell, in the row's unit>}` (a spread of 0 leaves
the parameter out of the settings, `MonteCarloSettings.Builder`). Run, "Plot cached analysis", "New seed" (a random
seed), "Reset to default" and "All fixed" are no answers.

The component analysis' answer: `{"edits": [<condition edit>, ...], "button": "close"}`, each edit `{"worst": <the
Worst toggle clicked into that state>}` or `{"field": "Theta" (Wind direction) | "AOA" (Angle of attack) | "Mach" (Mach
number) | "RollRate" (Roll rate), "text": ..., "unit": <the unit chosen in the field's unit selector first: "°", "°",
"\u200b" (the Mach number's zero-width space), "°/s" in the default units>}` (a value outside the condition's bounds
is refused: the wind direction 0 to 360°, the angle of attack 0 to 180°, the Mach number 0 to 6). Before Close, Worst
must be off and the wind direction typed (a typed wind direction turns Worst off by itself), so that the design view
keeps no worst wind direction (see [Determinism](#determinism)).

An optimization edit has exactly one member:

| edit | the GUI action |
|---|---|
| `{"addModifier": {"component": <a component path>, "modifier": <the modifier's name as the tree shows it: "Length">}}` | the modifier's node below the component's node (in its group "Optimization parameters" for a component with children) of the "Available parameters" tree clicked, then Add: a row of the "Parameters to optimize" table, after the others |
| `{"range": {"row": n, "column": "min" \| "max", "text": ...}}` | the Minimum or Maximum cell of the table's row `n` (0 the first) edited: the text typed in the row's unit (its Unit, the default unit of the modifier's unit group), committed |
| `{"simulation": <item>}`, `{"parameter": <item>}` | the "Optimize simulation:" or "Optimized value:" box's item of that text chosen (`"Simulation 1 - wind levels (D12-5 flight)"`, `"Stability (cal)"`, `"Apogee altitude"`; the parameter box starts on "Apogee altitude") |
| `{"goal": "maximize" \| "minimize" \| "seek"}` | the "Optimization goal:" box's item ("Maximize value", "Minimize value", "Seek value of") |
| `{"seek": {"text", "unit"}}` | the sought value typed after its unit chosen (shown for the goal `seek`; its units are the parameter's, chosen after the parameter) |
| `{"minimumStability": {"checked": ...}}`, `{"maximumStability": {"checked": ...}}` | the box "Minimum stability:" or "Maximum stability:" clicked into that state (the minimum is ticked when the dialog opens, at 1 cal; the maximum not, at 5 cal) |
| `{"minimumStability": {"text", "unit"}}`, `{"maximumStability": {"text", "unit"}}` | its spinner typed after its unit chosen (enabled while the box is ticked) |

Traps of OpenRocket's dialogs that the tool reports, and how to write around them:

- An insertion of a selector is lost by OK unless a character is typed after it (bug 148): end an expression's edits
  with `type`, or replace the whole text with `text`.
- An extension's name holds its configuration ("Air-start (250 m, 30 m/s)", formatted in the default units): a
  "Copy extension" path names the extension as its item shows it after the edits before, and a simulation by its name
  (two simulations of one name make two submenus of that name, which the tool refuses as ambiguous).
- The Roll Control's fin set name is committed by its focus loss in OpenRocket, also by the dialog's Close in QtRocket:
  type it whenever a Roll Control is added, so that both configurations hold it.
- End a settings dialog that edited the extensions with OK (with `run` cancelled, as every OK of a simulation without
  data asks), and edit them in one simulation's dialog, not in a multi-simulation edit (see
  [the fixes](#qtrockets-fixes-of-openrockets-bugs-version-6)); no `undo` or `redo` after an edit of the extensions
  (bug 137).
- The open design must hold no custom expression and no extension that meets one of the bugs above; version 5's save
  holds neither.
- The Monte Carlo dialog of a simulation without settings shows a random seed: type one. A second visit opens with the
  simulation's settings (its seed too); Close stores what changed only, and a visit that changes nothing is refused.
- The component analysis' Worst: turn it off and type the wind direction in the same step.
- Open Tools > Rocket optimization while the design is modified (bug 162). Choose modifiers that are never clamped and
  change no other value (bug 163: the lengths of a nose cone and a body tube are; a launch lug's outer diameter, which
  clamps its thickness, is not), and the parameter before the sought value (the parameter sets the value's units).
  Set the ranges and the stability limits before Start (bug 164), and choose a case without near ties (a case file in
  `near-ties/` and `near-ties/check.sh`, see [Determinism](#determinism)). The optimizer writes the steps' points into
  the working copy only: the design changes with Apply optimization.

The committed scenario of version 6 (its directory's README.md tells it step by step and lists what it leaves out):
`analysis-tools`, on the design-view-3d reference (written by Milestone 7's run 5, parts V1 to V3): Tools > Custom
expressions with three New expressions (one typed, one through the Variable and the Operator Selectors, one through
the Operator Selector's `abs()` with its argument typed), an Edit, a cancelled Edit and a cancelled New expression,
Up, Down, Delete and Close (bug 151's fix); the extensions of two simulations, through "Add extension" (Air-start,
Roll Control with its fin set name, Stop Simulation, a Copy extension of the Air-start) and a row's Configure and
Delete, each settings dialog ended with OK (bug 136's fix at each edit); the Monte Carlo settings of a simulation
without, the seed typed, a log-normal axial drag, a wind speed spread and a deployment delay's spread of zero, and a
second visit over them, both closed without a run; Tools > Component analysis with Worst off and the four conditions
typed; Tools > Rocket optimization over the nose cone's and the body tube's lengths, the stability sought at 2.5 cal
between 1 and 4 cal, run to its end (9 steps), Apply optimization (bug 6's fix) and Close; and Save as, whose reload
keeps the level of detail (bug 126's fix, also in File > Open of the input).

## state.json

### Version 1

```
{
  "schema": "gui-from-scratch-reference", "schemaVersion": 1,
  "generator": "tools/openrocket-gui-reference/generate.sh (GuiReference)",
  "openrocket": {"commit": ..., "version": "26.xx-SNAPSHOT-5f164fd0e", "dirty": false, "javaVersion": "17.0.20.1"},
  "scenario": {"file": "scenario.json", "sha256": ..., "title": ..., "steps": <n>},
  "reference": {"file": "rocket.ork", "savedAs": "rocket.ork", "archiveEntries": ["rocket.ork"]},
  "steps": [<record>, ...],
  "loaded": {"lines": [...], "numbers": [...]}
}
```

A record per step of the scenario, in its order, of what the step left:

- `index`, `step`: the step's place and kind;
- `undo`, `redo`: the text (`Undo (Add Nose Cone)`, `Redo`) and the enabled state of the actions;
- `saved`: `OpenRocketDocument.isSaved()`;
- `selection`: the selected components as paths (the components of the tree with the selected ids:
  after an undo or a redo `ComponentTreeModel` keeps a selection by id, so the selection model can
  hold the components the undo replaced);
- `open`: the open window, `{"window": "<dialog panel>", "component": <path>}` or
  `{"window": "file chooser"}`; absent when none is open;
- `treeSha256`: the SHA-256 of the component tree's lines, each followed by a line feed; the lines
  are `describeRocket()` of `tests/core/file/openrocket/ComponentHandlerTestSupport.h` with no known
  id (HandlerProbe of tier 9b, copied into `RocketState`): every component with its class, name and
  what it holds, the decal images, the selected and every flight configuration;
- `tree`: the lines themselves after the steps that end an action (`new`, `ok`, `button`, `undo`,
  `redo`, `paste`, `chooseFile`).

`loaded` is the saved file as OpenRocket loads it in the tool's environment (see
[How OpenRocket is run](#how-openrocket-is-run)): `lines` are `designFileState()` of
`tests/core/file/openrocket/DesignFileState.h` with `StateDetail::WITH_DOCUMENT_PREFERENCES`
(RecordedProbe and ExampleProbe of tier 9c, copied into `RocketState`: the file version, the
warnings, the document with its simulations, the change events of the load, the tree with the ids of
the file, the configuration names and every simulation's configuration, the motors, the decal images,
the simulations (`SimulationLines`, SimProbe of tier 9b with the columns' digests), the document
preferences and materials), `numbers` the masses, centres of mass and the length of a second load
(`massAndLength()`).

Two things a comparison has to know:

- The reload is the saved rocket but for one value: the inner tube's default ignition is an
  override after the reload (`ign=AUTOMATIC:0.0:true`), because the loader sets the saved
  `<ignitionevent>` with `MotorConfiguration.setIgnitionEvent`, which marks it so
  (`MotorMountHandler.java:101-115`, `MotorConfiguration.java:198-205`). In OpenRocket as in
  QtRocket; `GoldenGuiReference.h` lists it (`kGuiSaveAndReloadChanges`).
- The number of change events of the load (`events rocket=`) depends on the default component
  materials of the application's preferences, which OpenRocket's GUI start-up stores; QtRocket's
  test stores them too (`loadDefaultComponentMaterials()`).

### Version 2

```
{
  "schema": "gui-reference", "schemaVersion": 2,
  "generator": "tools/openrocket-gui-reference/generate.sh (GuiReference)",
  "openrocket": {"commit": ..., "presetDatabaseCommit": ..., "version": ..., "dirty": false, "javaVersion": ...},
  "startup": {"motorSets": 1458, "motors": 1588, "presets": 5228},
  "scenario": {"file": "scenario.json", "sha256": ..., "title": ..., "steps": <n>},
  "input": {"file": <the open step's file>, "sha256": <of its bytes>},
  "reference": {"file": "rocket.ork", "savedAs": "rocket.ork", "archiveEntries": [...],
                "archiveSha256": {<entry>: <SHA-256 of its bytes>, ...}},
  "steps": [<record>, ...],
  "loaded": {"lines": [...], "numbers": [...]}
}
```

A record has the members of version 1 (`open` for a configuration dialog or the file chooser; the tab's
questions never stay open across steps), and:

- `tab`: the window's tab, `design` or `flightConfiguration`;
- `questions`: the questions the step asked, in order (absent when none), each as it opened, with
  `question` (`motor`, `ignition`, `deployment`, `separation`, `rename`, `message`) and `title` (the
  dialog's), and
  - ignition: `scope` (the radio button selected: `all` or `this`), `default` and `override` (the two
    radio buttons' texts, the second with the configuration's name), `event`, `delay` (in s);
  - deployment and separation: the same, `altitude` (in m), `altitudeEnabled`, and `events` (the event
    combo box's items: the deployment's without `LOWER_STAGE_SEPARATION` in the bottom stage);
  - rename: `name` (the text field's text, the configuration's raw name);
  - message: `text`;
  - motor: `search`, `rows` (the table's rows), `motor` (`{"manufacturer", "designation", "digest"}` of
    the selected curve, or null), `delayText` (the delay box's text), `delay` and
    `nozzleExitDiameter` (in s and m), and `answered`: the same members after the answer, before its
    button;
  every number a text, as Java 17's `Double.toString` writes it (`"Infinity"` for Plugged);
- `flightConfiguration`, what the tab shows:
  - `configTab` (the current sub-tab), `configTabs` (`[{"tab", "title", "enabled"}]`), `buttons` (the
    enabled state of New, Rename, Remove and Duplicate by their Java field names: `newConfButton`,
    `renameConfButton`, `removeConfButton`, `duplicateConfButton`), `selectedConfiguration` (the
    rocket's selected configuration, its row, -1 for the default), `simulations` (`[{"name",
    "configuration"}]`, each simulation's configuration as a row, -1 for one the rocket does not have);
  - `motors`, `recovery`, `stages`, the three sub-panels: `buttons` (the panel's buttons by their Java
    field names: `selectMotorButton`, `deleteMotorButton`, `selectIgnitionButton`,
    `resetIgnitionButton`; `selectDeploymentButton`, `resetDeploymentButton`; `selectSeparationButton`
    and, as Java names it, `resetDeploymentButton`), `header` (the column headers), `rows` (per row
    `{"configuration": <column 0's text>, "cells": [...]}`, a cell as the table's renderer draws it:
    a motor cell `{"motor": <the motor's text, "4× H148R-0">, "ignition": <its text, "Default (Automatic)">,
    "ignitionDefault": <the ignition label shaded (italic)>}`, a recovery or stage cell `{"text":
    <its text, "Apogee + 1 s">, "shaded": <shaded (italic): never, bug 1>, "override": <the
    configuration has an override of its own, FlightConfigurableParameterSet.containsId>}`),
    `selectedRows`, `selectedColumns`; the Motors sub-panel also `showsHelp` (its card shows the help
    text instead of the table) and `mounts` (the motor mount table: `[{"component", "text",
    "motorMount"}]`);
- `tree` after the steps of version 1 that end an action, after `open` and after every operation of the
  tab (every step of the tab but `configTab` and `selectCells`).

`loaded` as in version 1. The ids of the tree lines are `random`: `flightConfiguration.selectedConfiguration`
and the `simulations` name the configurations by their rows.
The saved file is loaded with the bundled databases of the start-up (`GuiReferenceEnvironment.h`'s
`Databases::BUNDLED`). What a save and a reload change in a scenario's design is listed per scenario
by `guiReloadChanges()` of `GoldenGuiReference.h`: in `flight-configurations` the two configurations
named `Flight {motors}`, the default name at the save, which `RocketSaver` saves without their
`<name>` (`FlightConfiguration.isNameOverridden()`), so that the reload gives them the default name
`[{motors}]`; nothing in `multi-stage`.

### Version 3

The file of version 2 with `"schemaVersion": 3`. A record has the members of version 2 (`selection` the selected
components: none while simulations are selected; `tab` also `simulations`; `questions` also the questions of
the simulations tab; `flightConfiguration` as in version 2; `tree` after the same steps: the steps of the
simulations tab hold the tree's digest only), and:

- `simulationsTab`, what the Flight simulations tab shows, in the terms of the simulation-table pins
  (`tools/openrocket-gui-pins/simulation-table`, SimulationTableProbe):
  - `showsHelp`: the panel's card shows the help text (no configuration with motors) instead of the table;
  - `columns`: the table's columns in the view's order, `[{"id", "header"}]` (the ids of `columnVisibility`,
    the header texts);
  - `rows`: per row (the document's order) `{"status": <Simulation.Status name>, "statusSortText": <the status
    label's toString(), which its sorter compares>, "description": <getStatusDescription()>, "warnings": <the
    warnings box as text: each count and its icon as [HIGH], [NORMAL] or [LOW]>, "warningCounts": [<critical>,
    <normal>, <informational>] (-1 without data), "warningsToolTip": <the box's tooltip>, "cells": [<the text
    of every model column from the name on, null for no value>]}`;
  - `selectedRows`: the table's selected rows;
  - `actions`: the enabled state of the panel's twelve actions by their names without "Action"
    (`newSimulation`, `editSimulation`, `cutSimulation`, `copySimulation`, `pasteSimulation`, `runSimulation`,
    `landingDispersion`, `plotSimulation`, `duplicateSimulation`, `deleteSimulation`, `simTableExport`,
    `selectedSimsExport`; `landingDispersion` is the Monte Carlo action, which QtRocket's tab has since Milestone 7);
  - `clipboardSimulations`: the names of the simulations on OpenRocket's clipboard;
  - `hiddenColumnsPreference`: the document preference `simulation.table.hiddenColumns` (null when the
    document has none: the table hides the stepper column by default);
- `simulations`: per simulation of the document, in its order, `{"name", "configuration": <the configuration's
  row among the rocket's, -1 for one the rocket does not have>, "status": <getStatus()>, "options": [<the ten
  lines of describeConditions() of tests/core/file/openrocket/ConditionsTestSupport.h (SimulationLines'
  CondProbe lines, all of them): rod, wind, site, stepper, seed, atmosphere, gravity, thresholds, drag and
  stability; the path of a lookup table's file inside the repository written relative to it>], "extensions":
  [<the extensions' names>]}`;
- `toolFixes` (when the step shows one): `[{"bug": <its number, left out for a fix without one>, "fix": <what
  the tool did>}]`, the places where the record is OpenRocket's with one of QtRocket's fixes (see
  [QtRocket's fixes of OpenRocket's bugs (version 3)](#qtrockets-fixes-of-openrockets-bugs-version-3));
- `clipboardText` (after `copySimulations` and `cutSimulations`): the text Copy put on the system clipboard
  (`SimulationPanel.copySimulationValues("\t")`: the status column and the table's header, a line per selected
  simulation with summary data).

The questions of the simulations tab, each as it opened, with `answered`: the same members as the answer left
them, before its button, for the dialogs with fields:

- `simulation` (the settings dialog): `title` (with `* ` once the simulation changed), `name` (the name field),
  `configuration` (the configuration box's item), `status` (the status label's HTML), `tab` (the current tab's
  id), `tabs` (`[{"tab", "title", "enabled"}]` of the five tabs: `launchConditions`, `simulationOptions`,
  `warnings`, `plot`, `export`), `multiSimEdit` (the multi-simulation label's text, null in a single edit);
- `run`: `title`, `simulations` (the names of the simulations it was to run);
- `confirm` (a JOptionPane: the delete confirmation, the discard question, the wind editor's overwrite
  question): `title`, `message` (the texts of its message, in order), `checkBoxes` (the texts of its check
  boxes), `buttons` (its buttons' texts);
- `windLevels` (the wind editor): `title`, `altitudeReference` (`MSL` or `AGL`), `lines` (the lines of the probe
  tools/openrocket-probes/wind-editor: a `HEADER` line per column, a `ROW` line per level and the `MODEL` line;
  QtRocket's `windTableHeaderLines()` and `windTableRowLines()` of
  tests/gui/dialogs/simulation/WindEditorTranscript.h);
- `csvImportSettings`: `title`, `hasHeader`, `columns` (`{"altitude" | "speed" | "direction" |
  "standardDeviation": {"name", "index", "unit"}}`), `separator` (the separator box's item: `SPACE` and `TAB`
  as the box shows them);
- `openFile` (a file chooser): `title`, and `file` (the chosen file, relative to the repository) when it was
  approved;
- `lookup` (the aerodynamic lookup dialog): `title`, `tab` (`drag` or `stability`), and per section `drag` and
  `stability`: `summary` and `summaryToolTip` (the summary label's text and tool tip, with the column list
  sorted, see [Determinism](#determinism)), `border` (the title of the text's border: "Example format:" or
  "Loaded data:"), `text` (the text area), `editable`, `separator` (the separator box's item), `clearEnabled`
  and `refreshEnabled`.

What the save and the reload of the scenario's design change is listed by `guiReloadChanges()` of
`GoldenGuiReference.h`, as for version 2: nothing in `simulations` (its input is the flight-configurations
reference's save, whose reload named its configurations already).

### Version 4

The file of version 3 with `"schemaVersion": 4`; `reference.archiveEntries` and `archiveSha256` also list the decal
images of the save (`decals/<file name>`, each byte for byte the file of that name next to `rocket.ork`; the
reference holds no preview image: the tool's Save as writes none, as in versions 1 to 3, and QtRocket's GUI save
holds one right after `rocket.ork`, which the exit suite inserts with `withSavedPreviewEntry()`). A record has the
members of version 3 (`open` also for OpenRocket's real configuration dialog, as `{"window": <its panel class>,
"component": <path>}`; `questions` also the questions of the Design tab; `toolFixes` also the fixes of bugs 64, 68
and 71; `tree` in every record, the steps changing appearances and materials), and:

- `materials`: `{"document": [<the document's materials, Material.toStorableString(): "BULK|Nose cone
  resin|1150.0|2.0E9|Plastics">], "user": [<the application's user-defined materials, the bulk, surface and line
  databases in that order>]}`;
- `defaultStyles`: `{"componentColors": {<class name>: "r,g,b", ...}, "componentStyle": {<class name>: <LineStyle
  name>, ...}}`, the stored default styles ("Save as default style"), by class name;
- `display`: `{"document": {"background", "text"}, "application": {"background", "text"}}`, the document's 2D display
  preferences (`DocumentPreferences.PREF_2D_BACKGROUND_COLOR` and `PREF_2D_TEXT_COLOR`) and the application's 2D
  defaults that View settings' Save as Default stores (`SwingPreferences.DEFAULT_2D_BACKGROUND_COLOR` and
  `DEFAULT_2D_TEXT_COLOR`), each "r,g,b" as stored, left out when not set (the 3D ones, which Save as Default stores
  too, are version 5's `designView`);
- `exportDecals`: `{"enabled": <File > Save decal images... as QtRocket enables it, bug 64>, "files": [{"file": <its
  path below the export directory>, "size", "sha256"}, ...]}`, the files of the run's export directory, sorted.

The questions of the Design tab, each as it opened, with `answered`: the same members as the answer left them,
before its button, for the dialogs with fields (every number a text as Java 17's `Double.toString` writes it, SI;
a colour `[r, g, b, a]`):

- `color` (a colour chooser): `title`, `color`;
- `scale` (the scale dialog): `title`, `scopes` (the "Scale:" items by their ids), `scope`, `multiplier` (a
  fraction: 1.5 for 150 %), `from` and `to` (in m), `massEnabled`, `scaleMass`, `scaleOffsets`;
- `customMaterial`: `title`, `headings` (the dialog's bold title: "Define custom material:", "Add a custom
  material:", "Edit material:"), `name`, `type` (the type box's item, or the material's type where it has none),
  `types` (the type box's items, where it has one), `density` (SI) and `densityUnit` (the field's unit),
  `shearModulus` and `shearModulusUnit`, `group` (the group's database name), `addToDatabase` (left out without the
  box);
- `materials` (the Materials page): `title`, `page`: `{"userRows": [<the table's texts of every user-defined
  material's row>], "selected": <the selected row's material, left out for none>, "buttons": {"new", "edit",
  "delete", "revertAll"}}`, and `answered` (the page after its actions);
- `displaySettings`: `title`, `background` and `text` (the 2D rows' colour buttons), `resetBackground` and
  `resetText` (their reset buttons enabled);
- `exportDecals` (the selection dialog): `title`, `decals` (its rows' image names), `selected` (the ticked ones);
- `openFile` (a texture's file chooser): `title`, `file` (relative to the repository) when approved;
- `saveFile` (the export's save chooser): `title`, `mode` (`file` or `directory`), `proposed` (the file name it
  proposes, for a file), and the answer's `file` or `directory`;
- `confirm` (a question or message of JOptionPane): as in version 3.

What the save and the reload of the scenario's design change is listed by `guiReloadChanges()` as for versions 2
and 3.

### Version 5

The file of version 4 with `"schemaVersion": 5` (its `reference` as in version 4: the decal images the design holds
are entries of the save, each byte for byte the file of that name next to `rocket.ork`), and `loaded` also holds:

- `documentPreferences`: the design's 3D document preferences as the load gives them (with the fix of bug 126), by
  key, as `designView.documentPreferences` below;
- `toolFixes` (when the load shows one): `[{"bug": 126, "fix": <the keys the fix gave the load>}]` (see
  [Version 5](#qtrockets-fixes-of-openrockets-bugs-version-5)); the lines' `docprefs=<n>` count them.

A record has the members of version 4 (`questions` also the questions of version 5, `toolFixes` also bug 122's fix,
`display` still the 2D settings alone), and:

- `designView`, the design view and its 3D view:
  - `view`: the view combo's entry (its text: `Side view`, `3D Figure`, ...), and `views`: its items' texts in order
    (`__SEPARATOR__` for the separator, `RocketPanel.VIEW_TYPE.SEPARATOR`'s text);
  - `ribbon`: `{"panView": {"enabled", "selected"}, "rotation": {"enabled"}, "calipers": {"visible", "enabled",
    "selected"}, "zoom": <the zoom selector's text: "100%(fit)", "150%">}`, the pan toggle, the 2D view's rotation
    control, the calipers' toggle and the zoom selector;
  - `canvas`: `[width, height]`, the 3D view's size (the design view's figure holder's 3D card, in pixels), in every
    record: QtRocket's exit sizes its headless 3D surface to it;
  - `camera` (after a step whose discrete action moves the camera only: `selectView` of a 3D view, `zoomLevel`,
    `zoomToFit`, `key` F): `{"viewport": [window width, window height, framebuffer width, framebuffer height],
    "angleX", "angleY", "distance", "fov", "lookAt": [x, y, z], "zoomScale", "fitting"}`, the camera as the
    figure3d-scene family records it (`Camera.getAngleX()` ..., `getEffectiveLookAt()`, the controller's
    `getZoomScale()` and `isZoomFitting()`), every float in its shortest decimal that reads back as the same float
    (the digits of the family's `CanonicalJson.f32`, in Gson's notation of a `BigDecimal`: plain unless the exponent
    is below -6, as `1.2E-7`, where the family writes plain notation for the exponents -4 to 6 only; the numbers read
    back alike); QtRocket's exit compares them with the family's tolerances;
  - `doubleClick` (after a double click): `{"window": <the configuration dialog's panel class>, "component": <path>}`,
    the dialog it opened (the step's answer closed it);
  - `newWindow` (after `newWindow`): `{"views": [...]}`, the new window's view combo's items;
  - `documentPreferences`: the design's 3D document preferences (`DocumentPreferences.PREF_3D_*`, the eleven View
    settings stores: `RocketPanel.3DBackgroundColor`, `RocketPanel.3DTextColor`, `RocketPanel.3DRenderQuality`,
    `RocketPanel.3DShadowsEnabled`, `RocketPanel.3DAmbientOcclusionEnabled`, `RocketPanel.3DRoughnessBumpEnabled`,
    `RocketPanel.3DOriginAxesVisible`, `RocketPanel.3DLightVisualizersVisible`,
    `RocketPanel.3DCameraPointOfInterestVisible`, `RocketPanel.3DRotateRocketOnDrag`,
    `RocketPanel.3DCaretScaleWithView`) as stored, by key: a colour `"r,g,b"`, the level of detail the
    `RenderQuality`'s ordinal (a number), a flag a boolean; a key the design does not hold is left out;
  - `applicationPreferences`: the application's 3D preferences as OpenRocket reads them, by key: `OpenGLIsEnabled`
    ("Enable 3D Graphics"), `OpenGLRenderQuality` (the default level of detail, a `RenderQuality` name),
    `OpenGLAntialiasingIsEnabled`, `OpenGLMultisampleAntialiasingIsEnabled`, `OpenGLShadowsEnabled`,
    `OpenGLAmbientOcclusionEnabled`, `OpenGLReduceEffectsDuringInteraction`, `OpenGLRoughnessBumpEnabled`,
    `OpenGLShowOriginAxes`, `OpenGLShowLightVisualizers`, `OpenGLShowCameraPointOfInterest`,
    `OpenGLRotateRocketOnDrag`, `OpenGLScaleCaretsWithView` (booleans), `OpenGLDragRotationSensitivityFactor` (a
    float, f32) and the default 3D colours Save as Default stores, `DesignView.default3DBackgroundColor` and
    `DesignView.default3DTextColor` (`"r,g,b"`, left out while none is stored).

No pixel, no text of the 3D view's overlay and no colour the 3D view shows is recorded.

The questions of version 5, each as it opened, with `answered` as in version 4:

- `displaySettings` (View settings) also has the 3D rows, `background3D` and `text3D` (the colour buttons) and
  `resetBackground3D` and `resetText3D` (their resets enabled), `rendering` (the "3D Rendering" box: `enabled`, live
  once the design view's 3D view exists, `quality`, a `RenderQuality` name, `shadows`, `ambientOcclusion`,
  `roughness`) and `advanced` (the Advanced tab: `enabled`, `originAxes`, `lightVisualizers`,
  `cameraPointOfInterest`, `rotateRocketOnDrag`, `scaleCarets`); each `enabled` is its group's, as OpenRocket enables
  each group's controls together (`DisplaySettingsDialog.setRenderingControlsEnabled()`,
  `setAdvancedControlsEnabled()`): the level of detail's combo box stands for the box, the origin axes' check box for
  the tab, and the run fails when a control of the group has another state (QtRocket's exit driver checks its own
  dialog alike);
- `graphics` (the Graphics page): `title`, `page`: by the page's local variables, `{"checked", "enabled"}` of each
  check box, `renderQualityCombo`: `{"item": <a RenderQuality name>, "enabled"}`, `dragSensitivitySpinner`:
  `{"value": <Java's Double.toString of the spinner's value>, "enabled"}`; and `answered` (the page after its edits).

What the save and the reload of the scenario's design change is listed by `guiReloadChanges()` as for versions 2 to
4; the reload's 3D document preferences are the save's, with the fix of bug 126 (`loaded.toolFixes`).

### Version 6

The file of version 4 with `"schemaVersion": 6` (its `reference` as in versions 4 and 5: the decal images the design
holds are entries of the save, each byte for byte the file of that name next to `rocket.ork`), and `loaded` as in
version 5 (`documentPreferences`, the design's 3D document preferences as the load gives them with the fix of bug 126,
and its `toolFixes`). A record has the members of version 4 (no `designView`: version 6 runs on version 4's design
view; `open` also for the custom expressions dialog and the Rocket optimization dialog, as `{"window":
"CustomExpressionDialog"}` and `{"window": "GeneralOptimizationDialog"}`; `questions` also the questions of version 6;
`toolFixes` also the fixes of bugs 126 (the open step's), 136, 151 and 6 (Apply optimization's)), and:

- `customExpressions`: the document's custom expressions in their order, as OpenRocket's saver writes them
  (`OpenRocketSaver.saveCustomDatatypes`, the texts as they are): `[{"name", "symbol", "unit", "expression"}]`;
- `simulationExtensions`: per simulation of the document, in its order, its extensions as the saver writes them
  (`<extension extensionid>` with an `<entry>` per key of its configuration, in the configuration's order):
  `[[{"id": <the extension's id>, "config": [{"key", "type": "boolean" | "number" | "string" | "list", "value": <the
  text the saver writes, unescaped: Java's toString of the value, "250.0" for a double, "20" for an integer; for a
  list its entries [{"type", "value"}]>}]}]]` (the extensions' names are version 3's `simulations[].extensions`);
- `landingDispersionSettings`: per simulation of the document, in its order, its Monte Carlo settings as the saver
  writes them (`OpenRocketSaver.saveLandingDispersionSettings`: `<landingdispersion runs seed>` with an `<uncertainty
  parameter distribution spread>` per parameter that has one, in the parameters' order; the thread count is not
  saved), `null` for a simulation without settings: `[{"runs": <a number>, "seed": <a number>, "uncertainties":
  [{"parameter": <the saver's name: "windspeed">, "distribution": <"normal", "uniform" or "lognormal">, "spread": <SI,
  Java 17's Double.toString: "0.17453292519943295">}]} | null]`;
- `cpConditions`: the design view's conditions of its CP, which the component analysis sets and the design view keeps
  (`RocketPanel.getCPAOA()`, `getCPTheta()`, `getCPMach()`, `getCPRoll()`): `{"aoa", "theta", "mach", "rollRate"}`, each
  in SI units (radians, radians per second) as Java 17's `Double.toString` writes it, `"NaN"` for a condition no
  component analysis has set (the design view then computes at an angle of attack of 0, the worst wind direction, the
  preferences' Mach number and a roll rate of 0); QtRocket's are its window's `DesignPhysics`' `cpAOA()`, `cpTheta()`,
  `cpMach()` and `cpRoll()`;
- `figureRotation`: the design view's figure's rotation (`RocketFigure.getRotation()`, radians, Java 17's
  `Double.toString`), which the component analysis' wind direction sets (`RocketPanel.setCPTheta()`);
- `customExpressionsDialog` (while that dialog is open): `{"title", "rows": [{"name", "symbol": the row's labels'
  texts as shown, with the space OpenRocket puts on each side, "unit": the row's unit selector's text, "up", "down":
  the Up and Down buttons shown}]}`;
- `optimizationDialog` (while the Rocket optimization dialog is open): what it shows, `{"title", "modifiers":
  [{"parameter": the row's Parameter cell ("Nose Cone: Length"), "current", "min", "max": the table model's values
  in the row's unit as Java 17's `Double.toString` writes them (Current: the modifier's value in the working copy's
  selected simulation, into which the dialog writes each step's point: after a run, the optimum's), "unit": the row's
  unit}], "simulation", "parameter": the boxes' items, "goal": "maximize", "minimize" or "seek", "seek": {"value": SI,
  "unit"} (while the sought value shows), "minimumStability", "maximumStability": {"checked": the box, "value": the
  spinner's value in SI units (metres, also for a value in calibers), "unit": its unit}, "bestValue", "stepCount",
  "stepSize": the texts of "Best value:", "Step count:" and "Step size:", "start": {"text", "selected"} (the Start
  optimization toggle), "plotPath", "savePath": the buttons enabled}`. Not the text of "Evaluations:", whose count
  depends on OpenRocket's threads (see [Determinism](#determinism); QtRocket's count is its lazy one).

The questions of version 6, each as it opened, with `answered` (the same members as the answer left them, before its
button):

- `expressionBuilder` (the Expression Builder): `title`, `fields` (`{"name", "symbol", "unit", "expression"}`, the
  texts of its fields), `leds` (`{"name", "unit", "expression"}`: its three LEDs, `"OK"` green or `"Bad"` red, the
  descriptions of OpenRocket's icons; the second stands for the symbol and the unit), `ok` (OK enabled);
- `operatorSelector` and `variableSelector` (the selectors, in the order they open within the builder's answer):
  `title`, `rows` (the table's row count: OpenRocket's 37 operators; the document's flight data types, its custom
  expressions' and its extensions' among them), `selected` (the inserted text of the selected row, the operator's or
  the symbol; left out while none is), `insertEnabled` (Insert enabled);
- `configurator` (an extension's configurator): `title` (the extension's name as the dialog opened), `fields`: in the
  dialog's order, each number row `{"field": its property, "value": the model's value, SI, as Java 17's
  `Double.toString` writes a double ("0.17453292519943295") or the integer, "unit": the unit a row with a unit
  selector shows}` and the text field `{"field": "finSetName", "text"}`;
- `simulation` (version 3's settings dialog) also has `extensions`: what the Simulation options tab shows of them,
  `{"rows": [{"name": the row's label (the extension's name), "buttons": its buttons by their icons, of
  "configure", "help" and "delete"}], "empty": the line shown without extensions ("No simulation extensions defined";
  left out with some), "copyMenu": the "Copy extension" submenu, [{"simulation": a simulation's submenu's text,
  "extensions": its items' texts}] (left out while no simulation has an extension)}`;
- `landingDispersion` (the Monte Carlo setup dialog): `title`, `runs` (the run count spinner's value), `seed` (the seed
  field's text; left out of the dialog as it opened while the simulation held no settings: a random seed), `rows` (the
  "Input spreads" table's rows, in the parameters' order: `{"parameter": the saver's name, "distribution": the saver's
  name of the row's distribution, "spread": the row's spread in its unit as Java 17's Double.toString writes it,
  "unit": the Unit cell}`);
- `componentAnalysis` (the component analysis dialog, opened and closed by its step): `title`, `worst` (the Worst
  toggle), `fields` (the General tab's conditions in its order, each `{"field": "Theta", "AOA", "Mach" or "RollRate",
  "value": the model's value in SI units as Java 17's Double.toString writes it, "unit": the unit selector's unit}`;
  `Theta` left out while Worst is on: the worst wind direction is last-bit noise, see [Determinism](#determinism)).

A member whose value is null is left out (Gson writes a null in an array only), as in the earlier versions. What the save and the reload of the
scenario's design change is listed by `guiReloadChanges()` as for versions 2 to 5; the reload's custom expressions and
extensions are the save's.
