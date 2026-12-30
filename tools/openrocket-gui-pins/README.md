# What OpenRocket's GUI shows: the pin tables of the GUI tests

`tools/openrocket-gui-pins` runs small Java probes against OpenRocket's own Swing classes and turns what
they print into the tables QtRocket's GUI tests compare with. The tables are committed; neither CMake nor
CI ever needs Java. They change only through this tool. Each subdirectory is one family: its probe
(`probe/*.java`, package `probe`) and the Python script that writes the table.

| Family | Table | Probe | Generator | Read by |
|---|---|---|---|---|
| `figure-paint` | `tests/gui/figure/RocketFigurePaintPins.h` | `FigurePaintProbe` | `gen_rocket_figure_paint_pins.py` | `rocket_figure_paint_golden_tests.cpp` |
| `rocket-info` | `tests/gui/figure/RocketInfoPins.h`; `tests/data/goldens/gui/rocket-info/flight-blocks.json` | `RocketInfoProbe`; `RocketInfoFlightProbe` | `gen_rocket_info_pins.py`; `gen_rocket_info_flight_pins.py` | `rocket_info_golden_tests.cpp`; `rocket_info_flight_golden_tests.cpp` and `open_designs_flight_block_exit_tests.cpp` (through `RocketInfoFlightPins.h` and `RocketInfoFlightPinChecks.h`) |
| `ribbon` | `tests/gui/widgets/RibbonPins.h` | `RibbonProbe` | `gen_ribbon_pins.py` | `ribbon_golden_tests.cpp` |
| `rocket-panel` | `tests/gui/figure/RocketPanelPins.h` | `RocketPanelProbe` | `gen_rocket_panel_pins.py` | `rocket_panel_golden_tests.cpp` |
| `preferences` | `tests/gui/dialogs/PreferencesPagePins.h` | `PreferencesProbe` | `gen_preferences_pins.py` | `preferences_pages_golden_tests.cpp`, `PreferencesDialogTests.cpp`, `SimulationPreferencesPanelTests.cpp`, `WarningsPreferencesPanelTests.cpp`, `LaunchPreferencesPanelTests.cpp`; the pages of Milestone 5 (through `PreferencesPageWalks.h`): `ui_preferences_panel_golden_tests.cpp`, `material_edit_panel_golden_tests.cpp`, `GraphicsPreferencesPanelTests.cpp`, and the real dialog's pages reached through their tabs, `tests/gui/main/preferences_dialog_golden_tests.cpp` |
| `scale-figure` | `kFigureRows` in `tests/gui/figure/ScaleFigureTests.cpp` | `ScaleProbe` | `figure_rows.py`, `splice_figure_rows.py` | that file |
| `material-binding` | the six row and group tables of `tests/gui/binding/MaterialBindingTests.cpp` | `B2Probe` | `rows.py`, `splice_material_rows.py` | that file |
| `material-combo` | the groups and searches of `tests/gui/widgets/MaterialComboBoxTests.cpp` (checked, not written) | `B4Probe` | `rows.py`, `check_combo_rows.py` | that file |
| `component-editing` | `makeActionsScenarios()` and `clipboardScenarios()` in `tests/gui/main/ComponentEditingTests.cpp` | `ActionsProbe`, `ClipboardProbe` | `gen_component_editing.py` | that file |
| `component-drop` | `dndScenarios()` in `tests/gui/tree/ComponentDropTests.cpp` | `DndProbe` | `gen_component_drop.py` | that file |
| `actions-rules` | `kTranscripts` in `tests/gui/main/RocketActionsTests.cpp` | `ActionsRulesProbe` | `gen_actions_rules.py` | that file |
| `thrust-curves` | `tests/gui/plot/ThrustCurvePins.h` | `ThrustCurvesProbe` | `gen_thrust_curve_pins.py` | `thrust_curve_plot_golden_tests.cpp` |
| `flight-config` | `tests/gui/flightconfig/FlightConfigurationTablePins.h`, `tests/gui/flightconfig/FlightConfigurationOperationPins.h` | `FlightConfigurationTablesProbe`, `FlightConfigurationOperationsProbe` | `gen_flight_configuration_table_pins.py`, `gen_flight_configuration_operation_pins.py` | `flight_configuration_tables_golden_tests.cpp`, `flight_configuration_operations_golden_tests.cpp` |
| `motor-chooser` | `tests/gui/dialogs/motor/MotorChooserPins.h` | `MotorChooserMountsProbe` | `gen_motor_chooser_mount_pins.py` | `motor_chooser_mounts_golden_tests.cpp` |
| `preset-chooser` | `tests/gui/dialogs/preset/PresetChooserPins.h`; values pinned by hand | `PresetChooserProbe`; `PresetGuiProbe` (`TableUiProbe`, `PresetModelProbe`, `PresetComboProbe`, `TableRowTraversalProbe`, `ComponentPresetTableProbe`, `NewComponentCancelProbe`), `ConfigPresetRowProbe`, `PresetShownProbe` (`DialogKeysProbe`, `SpaceRobotProbe`, `PresetTableInputProbe`) | `gen_preset_chooser_pins.py`; none | `preset_chooser_golden_tests.cpp`; `TableUiPreferencesTests.cpp`, `PresetBindingTests.cpp`, `PresetComboBoxTests.cpp`, `TableRowTraversalTests.cpp`, `ComponentPresetTableModelTests.cpp`, `ComponentPresetFilterModelTests.cpp`, `ComponentPresetTableTests.cpp`, `ComponentPresetChooserDialogTests.cpp`, `ComponentConfigDialogTests.cpp`, `RocketComponentConfigTests.cpp` |
| `open-designs` | `tests/gui/exit/OpenDesignsTabPins.h`, `tests/gui/exit/OpenDesignsPartsLibraryPins.h` | `OpenDesignsTabProbe`, `OpenDesignsPartsLibraryProbe` | `designs.py`, `gen_open_designs_tab_pins.py`, `gen_open_designs_parts_library_pins.py` | `open_designs_exit_tests.cpp` |
| `plot-widgets` | values pinned by hand | `PlotWidgetsProbe` | none | `DataTypeComboBoxTests.cpp`, `UnitSelectorTests.cpp`, `LineStyleComboBoxTests.cpp`, `ColorChooserButtonTests.cpp` (`tests/gui/widgets/`) |
| `simulation-table` | `tests/data/goldens/gui/simulation-table/simulation-table.json`; values pinned by hand | `SimulationTableProbe`; `SimulationTableViewProbe` | `gen_simulation_table_pins.py` (and `open-designs/designs.py`); none | `tests/gui/simulation/SimulationTablePins.h`: `SimulationTableModelTests.cpp`, `SimulationColumnsTests.cpp`, `SimulationTableViewTests.cpp`, `SimulationPanelTests.cpp`, `SimulationTableCsvExportTests.cpp`, `SimulationEditingTests.cpp`, `simulations_window_tests.cpp`, `open_designs_exit_tests.cpp`; `SimulationTableViewTests.cpp`, `SimulationColumnVisibilityTests.cpp` |
| `simulation-dialog` | `tests/data/goldens/gui/simulation-dialog/simulation-dialog.json` | `SimulationDialogProbe` | `gen_simulation_dialog_pins.py` (and `open-designs/designs.py`) | `tests/gui/dialogs/simulation/SimulationDialogPins.h`: `open_designs_exit_tests.cpp` (through `SimulationDialogPinChecks.h`) |
| `plot-dialog` | values pinned by hand | `PlotDialogProbe`, `PlotTabProbe` | none | `PlotDialogTests.cpp`, `SimulationPlotDialogTests.cpp`, `PlotTypeSelectorTests.cpp`, `SimulationPlotTypeSelectorTests.cpp`, `SimulationPlotPanelTests.cpp` (`tests/gui/dialogs/plot/`), `tests/gui/plot/DataPlotTests.cpp` |
| `scale-dialog` | `tests/data/goldens/gui/scale-dialog/scale-dialog.json` | `ScaleDialogProbe` | `gen_scale_dialog_pins.py` (the cases: `scale-dialog/cases.txt`) | `tests/core/goldens/GoldenScaleDialog.h` (in `QtRocket_test_support`): `component_scaler_golden_tests.cpp` (`ComponentScalerGolden`) and the GUI's tests of the scale dialog (Milestone 5, run 2) |
| `calipers` | `tests/data/goldens/gui/calipers/snap-targets.json` | `CaliperSnapProbe` | `gen_caliper_snap_pins.py` | `tests/core/figure/CaliperSnapPins.h` (with `CaliperSnapPinChecks.h`): `caliper_snap_golden_tests.cpp` |
| `design-tab` | `tests/data/goldens/gui/design-tab/inventory.json` | `DesignTabInventoryProbe` | `gen_design_tab_pins.py` | `tests/core/goldens/DesignTabPins.h` (with `SwingEntryPin.h`): `design_tab_pins_golden_tests.cpp`; the GUI's `material_combo_actions_golden_tests.cpp`, `RocketActionsTests.cpp`, `MainMenusTests.cpp`, `DecalExportTests.cpp`, `ConfigDialogRequestsTests.cpp`, `preferences_dialog_golden_tests.cpp`, `AboutDialogTests.cpp`, `LicenseDialogTests.cpp` and `ExportDecalSelectionDialogTests.cpp` (the last three through `tests/gui/dialogs/DesignTabSurfaceLines.h`); the exit check `DesignTabChecklistGolden` (`tests/gui/exit/design_tab_checklist_exit_tests.cpp`, through `DesignTabChecklist.h`, Milestone 5, run 4) |
| `appearance-panel` | `tests/data/goldens/gui/appearance-panel/appearance-panel.json` | `AppearancePanelProbe` | `gen_appearance_panel_pins.py` (and `open-designs/designs.py`) | `tests/core/goldens/AppearancePanelPins.h` (with `SwingEntryPin.h`): `appearance_panel_pins_golden_tests.cpp`; the GUI's Appearance tab (`tests/gui/configdialog/appearance_panel_golden_tests.cpp` through `AppearancePanelPinChecks.h`, Milestone 5 run 2) and `OpenDesignsExitGolden.TheAppearanceTabShowsOpenRocketsFields` (all 66 designs, through `tests/gui/exit/OpenDesignAppearanceChecks.h`, run 3) |
| `figure3d-meshes` | `tests/data/goldens/gui/figure3d-meshes/` (`index.json`, a `<design>.json` per design, `cases.json`) | `MeshPinsProbe` | `fixes.py` (QtRocket's fixes, as edits of OpenRocket's sources), `gen_figure3d_mesh_pins.py` (and `open-designs/designs.py`) | `tests/core/figure3d/Figure3DMeshPins.h` (with `Figure3DMeshPinChecks.h`; `QtRocket_test_support`): `figure3d_mesh_pins_golden_tests.cpp` (`Figure3DMeshPinsGolden`, the family's own consistency); Milestone 6's run 2: `Figure3DMeshGolden` (QtRocket's generators, builder and partition against every design and case) and the ports of `TubeGeneratorTest`, `FinSetGeneratorTest`, `MassObjectGeneratorTest` and `RocketMeshBuilderTest` |
| `figure3d-materials` | `tests/data/goldens/gui/figure3d-materials/` (`index.json`, a `<design>.json` per design, `cases.json`) | `MaterialPinsProbe` | `fixes.py` (QtRocket's fixes, as edits of OpenRocket's binder sources), `gen_figure3d_material_pins.py` (and `open-designs/designs.py`) | `tests/core/figure3d/Figure3DMaterialPins.h` (with `Figure3DMaterialPinChecks.h`; `QtRocket_test_support`): `figure3d_material_pins_golden_tests.cpp` (`Figure3DMaterialPinsGolden`, the family's own consistency and the binder's rules); Milestone 6's run 2: `Figure3DMaterialGolden` (QtRocket's material model, its bindings and the frame plan's draws against every design and case) |
| `figure3d-scene` | `tests/data/goldens/gui/figure3d-scene/` (`index.json`, a `<design>.json` per design, `cases.json`) | `ScenePinsProbe` (with `figure3d-meshes`' `MeshFixes`, `MeshCases` and `MeshPinsProbe.settle()`) | `gen_figure3d_scene_pins.py` (and `open-designs/designs.py`, `figure3d-meshes/fixes.py`) | `tests/core/figure3d/Figure3DScenePins.h` (with `Figure3DScenePinChecks.h`; `QtRocket_test_support`): `figure3d_scene_pins_golden_tests.cpp` (`Figure3DScenePinsGolden`, the family's own consistency and the camera's rules); Milestone 6's run 2: `Figure3DSceneGolden` (QtRocket's camera, controller, rocket rotation, input and picker against every design and case) and the ports of `CameraTest`, `CameraControllerTest`, `DefaultRaycasterTest` and `CameraPointOfInterestPassTest` |
| `materials` | `tests/data/goldens/gui/materials/materials.json` | `MaterialsProbe` | `gen_materials_pins.py` | `tests/core/goldens/MaterialsPins.h` (with `SwingEntryPin.h`; `MaterialsPinChecks.h`): `materials_pins_golden_tests.cpp`; `tests/gui/binding/MaterialBindingTests.cpp`, `tests/gui/dialogs/custom_material_dialog_golden_tests.cpp`, `tests/gui/configdialog/material_combo_actions_golden_tests.cpp`, `tests/gui/dialogs/material_edit_panel_golden_tests.cpp` (the Materials page, and the scenarios `preferences-cancel` and `preferences-reset` through the real preferences dialog) |
| `optimizer` | `tests/data/goldens/gui/optimizer/optimizer.json` | `OptimizerModifiersProbe`, `OptimizerDialogProbe` (with `OptimizerEnvironment`) | `gen_optimizer_pins.py` | `tests/core/optimization/OptimizerPins.h` (`QtRocket_test_support`): `optimizer_pins_golden_tests.cpp` (`OptimizerModifiersGolden`: `DefaultSimulationModifierService` over the 16 examples; `OptimizerParametersGolden`: `DefaultOptimizableParameterService`; `OptimizerDialogsGolden`: the dialog's part against QtRocket's services); Milestone 7's run 3 (the optimizer dialog) and run 4 (`OptimizerExitGolden`) |
| `landing-dispersion` | `tests/data/goldens/gui/landing-dispersion/landing-dispersion.json` | `LandingDispersionSetupProbe`, `LandingDispersionResultsProbe` (with `optimizer`'s `OptimizerEnvironment` and `tools/openrocket-analysis`' `MonteCarloGoldens` and `AnalysisEnvironment`) | `gen_landing_dispersion_pins.py` | `tests/core/goldens/LandingDispersionPins.h` (`QtRocket_test_support`): `landing_dispersion_pins_golden_tests.cpp` (`LandingDispersionPins`: the family's consistency, its designs the 16 examples and its cases those of the monte-carlo goldens; `LandingDispersionPinsGolden`: the landing charts' and the metric charts' texts, series, bins, boxes and markers against the core's models of OpenRocket's own results); the GUI's Monte Carlo dialogs through `tests/gui/dialogs/simulation/LandingDispersionPinChecks.h`: Milestone 7's run 4 exit `MonteCarloExitGolden` (`tests/gui/exit/monte_carlo_exit_tests.cpp`) |
| `component-analysis` | `tests/data/goldens/gui/component-analysis/component-analysis.json` | `ComponentAnalysisDialogProbe` | `gen_component_analysis_pins.py` (and `open-designs/designs.py`; the numbers checked against `tests/data/goldens/analysis/component-analysis/`) | `tests/core/componentanalysis/ComponentAnalysisDialogPins.h` (`QtRocket_test_support`): `component_analysis_dialog_pins_golden_tests.cpp` (`ComponentAnalysisDialogPinsGolden`: the rows and warnings of the core goldens); Milestone 7's run 4: `ComponentAnalysisExitGolden` (`tests/gui/exit/component_analysis_exit_tests.cpp`, through `ComponentAnalysisDialogPinChecks.h`) |
| `custom-expressions` | `tests/data/goldens/gui/custom-expressions/` (`custom-expressions.json` and the three designs OpenRocket saved, `builder-probe.ork`, `simple-model-rocket.ork`, `unparsable.ork`, with `decals/`) | `CustomExpressionsDialogProbe` | `gen_custom_expressions_pins.py` | `tests/core/simulation/customexpression/CustomExpressionsDialogPins.h` (`QtRocket_test_support`): `custom_expressions_dialog_pins_golden_tests.cpp` (`CustomExpressionsDialogPinsGolden`: the designs load in QtRocket with OpenRocket's expressions, the LEDs are QtRocket's checks, the units and the run's custom types the expressions' types'); Milestone 7's run 4: `CustomExpressionsExitGolden` (`tests/gui/exit/custom_expressions_exit_tests.cpp`, through `CustomExpressionsDialogPinChecks.h`) |
| `simulation-extensions` | `tests/data/goldens/gui/simulation-extensions/simulation-extensions.json` | `SimulationExtensionsProbe` | `gen_simulation_extensions_pins.py` | `tests/core/simulation/extension/SimulationExtensionsDialogPins.h` (`QtRocket_test_support`): `simulation_extensions_dialog_pins_golden_tests.cpp` (`SimulationExtensionsDialogPinsGolden`: the examples load in QtRocket with OpenRocket's extensions, the edits' names and configurations are QtRocket's extensions'); Milestone 7's run 4: `SimulationExtensionsExitGolden` (`tests/gui/exit/simulation_extensions_exit_tests.cpp`, through `SimulationExtensionsDialogPinChecks.h`) |
| `svg-options-dialog` | `tests/data/goldens/gui/svg-options-dialog/svg-options-dialog.json` | `SvgOptionsDialogProbe` (with `optimizer`'s `OptimizerEnvironment`) | `gen_svg_options_dialog_pins.py` (the stored options and the offered components checked against `tests/data/goldens/interchange/svg-export/`) | `SvgOptionsDialogGolden` (`tests/gui/dialogs/svg_options_dialog_golden_tests.cpp`, through `SvgOptionsDialogPins.h`): QtRocket's `dialogs/SvgOptionsDialog` |
| `print-dialog` | `tests/data/goldens/gui/print-dialog/print-dialog.json` | `PrintDialogProbe` (with `optimizer`'s `OptimizerEnvironment`) | `gen_print_dialog_pins.py` | `tests/gui/dialogs/print/PrintDialogPins.h`: `PrintTreeModelGolden` and `PrintTreeModelGoldenSteps` (`tests/gui/dialogs/print/print_tree_model_golden_tests.cpp`): QtRocket's `dialogs/print/PrintTreeModel`; `PrintDialogGolden` and `PrintSettingsDialogGolden` (`print_dialog_golden_tests.cpp` and `print_settings_dialog_golden_tests.cpp` there): QtRocket's `dialogs/print/PrintDialog` and `PrintSettingsDialog` |
| `monte-carlo-report-options` | `tests/data/goldens/gui/monte-carlo-report-options/monte-carlo-report-options.json` | `MonteCarloReportOptionsProbe` (with `MonteCarloReportOptionsAccess` in OpenRocket's package and `optimizer`'s `OptimizerEnvironment`) | `gen_monte_carlo_report_options_pins.py` | `MonteCarloReportOptionsGolden` (`tests/gui/dialogs/print/monte_carlo_report_options_golden_tests.cpp`, through `MonteCarloReportOptionsPins.h`): QtRocket's `dialogs/print/MonteCarloReportOptionsDialog` and `MonteCarloReportTableModel` |

`shared/probe/DelegatingGraphics2D.java` is a `Graphics2D` that forwards every call to another one (written
once from the JDK's `Graphics2D` with a reflection helper that is not kept; edit it by hand); `figure-paint`
and `rocket-info` record what OpenRocket paints through it. `shared/probe/DeterministicUuids.java` makes
OpenRocket's UUIDs reproducible (see "Reproducibility"). `shared/probe/DesignInjectors.java` (Milestone 5) is the
environment of a probe that loads designs as QtRocket's GUI tests load them (`DesignFileEnvironment` with the six
presets of the example designs): the injectors of the designs (the bundled motors) and of the test rockets'
re-saves (TestRockets' seven motors), one `SwingPreferences` with `MotorNameColumn` false, DeterministicUuids
installed; a copy of `simulation-dialog`'s set-up, which keeps its own (`scale-dialog` uses it). Every probe is
compiled with all three.

`shared/probe/SwingFacts.java` walks a Swing hierarchy into entries (one JSON object per widget: its kind, text, the
keys of the text, tooltip, bound property, value and state), and `shared/probe/RecordingTranslator.java` is
OpenRocket's translator recording the keys it is asked for, so that the walk can tell which of a text's keys a
surface was made from, and gives a text no key OpenRocket was never asked for (Milestone 5, run 1); `design-tab`,
`appearance-panel` and `materials` use both. Every probe is compiled with these two as well.

`shared/probe/CanonicalJson.java` writes JSON in one fixed form (sorted keys, floats in their shortest decimal that
reads back through a double, doubles to eight digits, NaN as "NaN"), and `shared/annotated_json.py` makes QtRocket's
values with Java's beside the ones QtRocket's fixes change and attributes each to its fix ("Java's values beside
QtRocket's" under "figure3d-meshes"); both were written for `figure3d-meshes` and moved here for
`figure3d-materials` (Milestone 6, run 1); `figure3d-scene` uses them too, and `figure3d-meshes`' own probe classes
and copies of OpenRocket's sources (`probe_sources` in `generate.sh`).

## What the probes pin

Every probe starts OpenRocket with core's or swing's `ServicesForTesting`. Those of the Swing views
(`figure-paint`, `rocket-info`, `ribbon`, `rocket-panel`, `preferences`, `thrust-curves`,
`flight-config`, `motor-chooser`, `plot-widgets`, `plot-dialog`) bind `SwingPreferences`, at their defaults (a fresh `java.util.prefs` store),
and apply FlatLaf Light, as the application does (`thrust-curves` switches to FlatLaf Dark for its dark charts
and back); `open-designs` binds `SwingPreferences` with one value changed (its parts-library probe: at their
defaults) and FlatLaf Light (below);
`scale-figure` binds `SwingPreferences` without a theme; the two material probes keep
`ServicesForTesting`'s preferences, the four component probes swing's. All but the material, component,
`preferences`, `open-designs` and `plot-widgets` probes load OpenRocket's motor database and no component presets. `figure-paint`, `rocket-info`,
`ribbon`, `rocket-panel` and `motor-chooser` settle a design they load from `data/examples` or build with
`TestRockets` as the golden harness settles it (a copy of `tools/openrocket-goldens`' `AutomaticDimensions`).
Every double is printed exactly (`Double.toHexString` or Java 17's `Double.toString`).
The families of Milestone 5's run 1, `calipers`, `design-tab`, `appearance-panel` and `materials`, bind
`SwingPreferences` at their defaults too, apply FlatLaf Light and load OpenRocket's motor database; `design-tab`
and `appearance-panel` also the six presets of the example designs (their bullets below say more).

- `figure-paint`: OpenRocket's `RocketFigure` painted headless, as `RocketPanel.create2DPreviewFigure()`
  makes it (96 dpi, fitted to 1000 x 700), into a recording `Graphics2D`: every `draw` and `fill` with its
  colour, stroke and device bounds, the CG and CP carets where `RocketPanel.updateExtras()` puts them, and
  `getComponentsByPoint()` at points of the painted figure. 20 scenarios: "A simple model rocket" in seven
  states (side, selected, back, top at 30 degrees, side at 30 degrees, line styles and colours, a hidden
  body tube), pods (side, back, ShowMarkers), clustered motors, parallel boosters, dual parachutes, two
  stages, tube fins, `TestRockets.makeBeta` and a new design.
- `rocket-info`: `RocketInfoContextHelper.computePhysics()` and `RocketInfo.paint()` (the overlay of the
  design view) on the 16 examples, the 13 test rockets and a few designs of its own: every text with its
  font, colour and row, the carets, CG and CP, the warnings. Its second probe, `RocketInfoFlightProbe`
  (Milestone 4, run 2, part G2), pins the overlay's flight block (`RocketInfo.drawFlightInformation()`) for
  each design of `OpenDesignsExitGolden` (the open-designs family's `designs.py`, loaded as
  `OpenDesignsTabProbe` loads them: the seven synthetic motors for the test rockets' re-saves, the six presets
  of the example designs, `MotorNameColumn` false) and seven states of its own (a simple design calculating,
  after a failed run, without flight data, in imperial units; the aborted stored flight of the coverage
  re-save with its configuration selected, calculating and not): the state `RocketPanel.updateExtras()` gives
  the overlay when the design is opened with the estimate on and `AutoRunSimulations` off, replayed line by
  line without starting the worker (which simulations `updateSims(false)` and `updateSims(true)` would run,
  calculating or not, the shown simulation), every simulation's status and maxima, and the texts of the block
  after those of a paint without flight data, each with its font, colour, row above the bottom one and column
  (the left margin or the values' column), which do not depend on the font. The four designs whose estimate
  runs (the re-saves of the test rockets beta, Falcon 9 Heavy, the multi-stage event rocket and the cluster
  pods) show "Calculating..." and their labels with "N/A", dimmed; then (`runEstimate()`, Milestone 4's run 3,
  part Y3, for the exit suite of the flight block) the probe marks the document saved, as `OpenFileWorker`
  marks a design it opened, runs what `RocketPanel`'s `BackgroundSimulationWorker` runs, on the probe's thread
  and without its 300 ms sleep (`Simulation.simulate()` with the worker's listeners, `simulationDone()` or
  `simulationInterrupted()`, and the change listeners `updateExtras()` gives the simulations up to the first
  of the selected configuration, which show a simulation of that configuration that changed), and prints the
  document's saved state and undo history before and after, each simulation's status after its run, and the
  overlay after the runs. Those are fresh flights: the generator writes the apogee, the maximum velocity and
  the maximum acceleration of the block as `null`, so the table holds no value of them. The generator writes
  JSON (`tests/data/goldens/gui/rocket-info/flight-blocks.json`, schema 2, the design files relative to the
  repository).
- `ribbon`: `StageSelector` and `ConfigurationComboBox`, made as `RocketPanel` makes them, on the 16
  examples, the 13 test rockets and five designs of its own: the stage buttons (text, state, tooltip), each
  enabled button clicked twice on a fresh design, every configuration picked, with the rocket's events and
  the document's undo history.
- `rocket-panel`: `ViewRotationControl.snapRotation()`, the rotation of a left drag
  (`RocketPanel.handleMouseDragged()`), the figure's hit lists at points, and the selection after plain,
  Shift, Ctrl, double, middle and right clicks. It needs a display (`GUIUtil.isMenuShortcutDown()` asks the
  toolkit for the menu shortcut key, which a headless AWT refuses), so it runs under `xvfb-run` with
  `-Djava.awt.headless=false`. The generator's `EDITS` table holds QtRocket's deliberate differences (U4),
  each with its reason; the pin keeps OpenRocket's result beside it.
- `preferences`: the Units, Design and General pages of OpenRocket's preferences dialog for a cleared store,
  the Units page after "Default imperial" and "Default metric", the choice and Mach number steps, stored
  out-of-range values and the units node after `storeAndApplyPreferences()`. The probe's home directory
  (`user.home`, a fresh one in the work directory) is written `<home>`. Milestone 4 (run 2, part S5) added
  the pages of the simulations, each over a store just cleared: the Design page's two boxes of the
  simulations clicked twice (`STEPS DESIGN`); the Simulation, Warnings and Launch pages in the form of the
  dialog walk of `tools/openrocket-probes`' simulation probes (`WALKPAGE`, the GUI tests'
  `SimulationDialogWalk.h`), and what a user does on them (`STEPS`: the check boxes, the geodetic and gravity
  combo boxes, the numbers typed on the spinner models, the seed's check box, field, focus loss and
  `prepareForSave()` by reflection, "Reset to default", the thresholds typed and the dual deployment section
  expanded and the single one collapsed, the Launch page's wind, rod length and latitude) with the keys
  they store; a seed Java draws is never printed. The probe binds one `SwingPreferences` for itself and every
  page, as OpenRocket's `GuiModule` does (`Scopes.SINGLETON`): each instance keeps a cache of the stored keys,
  and a getter of one that missed a key another instance stored writes the default over it. The getters of
  `SwingPreferences` store the default they read; QtRocket's do not, so the tests print an absent key with
  the default the probe saw stored. Milestone 5 (run 1, part N4) added the UI, Materials and Graphics pages,
  each over a store just cleared, in the same walk's form (`WALKPAGE`; a table is a `TABLE` line with its
  columns and row count), each walk with a mark per line (`MARKS`: `""` for a line QtRocket shows as OpenRocket
  does, `out` for one it leaves out: the UI page's font style and character spacing, U-M5-4; `items` for one
  it shows with other items and another default: the theme combo, Auto (detect), the default, Light and Dark,
  U-M5-2, where OpenRocket selects Light, and since Milestone 6's run 3 the Graphics page's level of detail, whose
  walk line has the enum's names where the page shows its renderer's texts; `value` for one whose value depends on
  the environment: the font size, the size of the UI font OpenRocket's theme sets, 12 for this headless probe and, at
  96 dpi, with a display outside KDE, as `design-tab` shows it, 14 in KDE; until Milestone 6's run 3, `M6` for the
  Graphics page's 3D group),
  and their steps (`STEPS`: the UI page's font
  size and scale set with the restart notice and the stored `UIScaling`, `UIFontSize` and `UITheme`, and the
  themes but Auto (detect), whose `applyTheme()` asks the desktop for its theme, with a mark per step,
  `MARKS UI-STEPS`: `value` for a font size relative to the walk's, `none` for Dark, high-contrast, which
  QtRocket does not have; the Materials page's buttons with rows selected; the Graphics page's decal editor
  radio buttons and command line, each typing a step of its own, with the stored `decalEditorPreference`, and
  the page made over a stored command line and over the system editor). The Graphics page has no "Use Default Editor":
  OpenRocket offers it only where `java.awt.Desktop` supports `EDIT`, which a headless AWT never does (QtRocket
  offers it on every platform, plan 12.3). The tables of the earlier pages stayed byte for byte the same.
  Milestone 6 (run 1, part N4) added the steps of the Graphics page's 3D group (`STEPS GRAPHICS-3D`,
  `kGraphicsPage3DSteps`, each over the page made on a store just cleared: the controls as a user sees them, the level
  of detail by the text its renderer shows, "Low quality" where the walk prints the enum's `LOW`, and the key each
  step stores: "Enable 3D Graphics" clicked twice, which disables every control but the labels and the note; the
  level of detail chosen, `OpenGLRenderQuality` 0 to 2; every other box clicked twice; the drag sensitivity's
  `SpinnerNumberModel` (0.05 to 5.0, step 0.1), its arrows, `null` past a bound printed "none", and numbers typed
  into its field, those outside 0.05..5 refused by the field's formatter and reverted, the value stored as
  `(double) (float)`, `1.100000023841858`; then the page made over stored values: 3D disabled, levels of detail out
  of range, `HIGH`, drag sensitivities below the spinner's minimum, shown at 0.05, unreadable, `NaN`, shown 1, and
  above its maximum). The lines are QtRocket's: a stored drag sensitivity above 5 makes OpenRocket's page throw
  (`SpinnerNumberModel`'s `IllegalArgumentException`), so its preferences dialog does not open (OpenRocket bug
  124); QtRocket shows the nearest bound, 5, and stores nothing until the user changes it, the probe making that
  line from a page over 5.0 with 9.0 put back. `kGraphicsPage3DStepMarks` marks that line `bug 124` (`""` for
  OpenRocket's own) and `kGraphicsPage3DJavaSteps` holds Java's line of each marked step. The walk's 13 lines of the
  3D group stayed byte for byte the same; Milestone 6's run 3, part S2, which shows the group, changed their marks
  from `M6` to `""`, but for the level of detail's combo, `items` (its walk line shows the enum's names, `LOW`,
  `MEDIUM` and `HIGH`, where QtRocket shows the renderer's texts: a transcript edit in `PreferencesPageWalks.cpp`,
  as the UI page's theme combo has).
- `scale-figure`: `RocketFigure`'s fit scale, user scale, preferred size, size, subject origin and auto-zoom
  point for "A simple model rocket", "Two stage high power rocket" and a new `Rocket`, in each view, for seven
  visible areas. The probe also prints the scale selector's items and texts and the ruler's ticks, which
  `ScaleSelectorTests.cpp` and `RulerTests.cpp` pin by hand.
- `material-binding`: `MaterialModel` over a new design whose application and document hold extra
  materials: the combo box rows and the groups of the bulk, line and surface materials. The probe also
  prints the values `MaterialBindingTests.cpp` (the built-in rows, the selections), `IntBindingTests.cpp`,
  `BoolBindingTests.cpp`, `EnumBindingTests.cpp` and `TransitionShapeBindingTests.cpp` pin by hand.
- `material-combo`: `MaterialComboBox.createComboBox()`: its groups popup with OpenRocket's check marks and
  its `filter()` searches, with "Doc foam", "Balsa" and a loose material selected. The probe also prints
  the selected displays and the enum texts that `MaterialComboBoxTests.cpp` and `EnumComboBoxTests.cpp` pin
  by hand.
- `component-editing`: `RocketActions`' Cut, Copy, Paste, Duplicate, Delete, Move up and Move down, run
  headless on the probes' design (`tests/gui/tree/ProbeDesign.h`): `RocketActions` and its inner actions
  are allocated without their constructors (they need a `BasicFrame`) and their methods called by
  reflection; the exception each records at its end (`parentFrame.selectTab()` on the frame the probe has
  not) is cut from the transcript. `ActionsProbe` (the M2 component-tree scout's) prints the enabled states,
  the tree, the clipboard, the selection and the undo history of 42 scenarios, `ClipboardProbe` (run 2, part
  T3) those of 40 more. Three blocks of `ActionsProbe` (the only stage, the paste into another document, the
  clipboard's copies) are pinned by tests of their own.
- `component-drop`: `ComponentTreeTransferHandler`'s drag (`createTransferable()`) and the loop of
  `importData()` over its private `checkImportAction()` and `importDataTarget()`, headless: 20 drops on the
  probes' design (`DndProbe`, the M2 component-tree scout's).
- `actions-rules`: the enabled states of `RocketActions`' twelve component actions over OpenRocket's 13 test
  rockets, for nothing selected, each component alone and with the one before it (`ActionsRulesProbe`, run 2,
  the fixer of group T), and since Milestone 5 (run 3, part I2) of `SelectSameColorAction` and `ScaleAction`,
  appended to each row's states after the twelve, which stay as they were.
- `thrust-curves`: the motor chooser's thrust-curve charts, `MotorInformationPanel`'s preview (its private
  constructor, `updateData()` and `clearData()` called by reflection) and `ThrustCurveMotorPlotDialog`, for
  every motor set of the bundled database (1458 sets, 1588 curves), each set's curves sorted with
  `ThrustCurveMotorComparator` as the chooser lists them: the curves' keys (manufacturer, designation and
  digest: 708 curves share their digest with a curve of another manufacturer or designation), both charts'
  axis ranges with the first curve selected, and for the 107 sets of more than one curve, with the first and
  the last curve selected, the series of both charts (key, paint, stroke width, marker, points) and the
  dialog's legend items, again for the set with the most curves in FlatLaf Dark; also the curve colours, the
  texts, the empty preview, the dialog's modality, keys, chart size and button, and the thrust axis with each
  force unit as the default unit (OpenRocket's label names the unit, its range stays in newtons). The dialog
  is a `JDialog`, which a headless AWT refuses, so the probe runs under `xvfb-run` with
  `-Djava.awt.headless=false`; no window is shown. The test builds each list from the keys, so it does not
  depend on QtRocket's port of the comparator.
- `flight-config`: the tables of the "Motors & Configuration" tab over the 16 examples (as loaded, not
  settled) and the 13 test rockets, as OpenRocket's own code makes them (`FlightConfigurationTablesProbe`, a
  generalisation of the M3 config-tab scout's `NamesProbe`, which copied the renderers' code): the
  `FlightConfigurableTableModel` subclasses the three panels make in `initializeTable()` (taken from the
  panels' compiled anonymous classes) and `MotorMountTableModel` (package-private, by reflection), every cell
  rendered by the panel's own cell renderer (`MotorTableCellRenderer`, `RecoveryTableCellRenderer`,
  `SeparationTableCellRenderer`: inner classes, whose outer panel is allocated without its constructor, with
  the rocket, the translator and the `RocketDescriptor` its renderers read) into a `JTable`, not selected and
  without focus. It prints the rows (the configuration ids, raw names and overrides), every header, every
  cell's texts and style (plain or italic, `TEXT` or `TEXT_DIM`) with the flags the shading follows
  (`hasIgnitionOverride()`, `isDefault()`, `containsId()`), the motor-mount rows, and column 0 of the last
  row after `setName()` with 14 raw names. Each test rocket is built twice, from two seeds, to tell the ids
  its maker draws (compared by row) from the ones it sets. Part 1 of the family (run 2, part F2).
  Part 2 (run 2, part F3), `FlightConfigurationOperationsProbe` (a generalisation of the M3 config-tab
  scout's `TabProbe`): the tab's operations run by OpenRocket's real `FlightConfigurationPanel` and its three
  sub-panels in a frame on a virtual display, with a `BasicFrame` allocated without its constructor (its
  document, rocket and selection model set, and registered in `BasicFrame`'s list of frames); it needs a
  display (the dialogs are modal `JDialog`s), so it runs under `xvfb-run` with `-Djava.awt.headless=false`,
  and shows no window on a desktop. Ten scenarios over "A simple model rocket", "Two stage high power rocket"
  and a new design: cells selected (`JTable.changeSelection()`), sub-tabs switched, every operation of the
  tab called (the panels' private methods, by reflection; New, Rename, Delete and Duplicate through their
  actions) with each modal dialog answered from a watcher thread inside its modal loop (the value dialogs
  through their radio buttons, combo boxes, spinners and buttons; the motor chooser through its private
  `select()` and its delay field, as `TabProbe` did; the rename dialog and the message of "Save as default"
  through their buttons), multi-cell edits, undo and redo, the motor mount check box and a few design edits.
  After every step it prints the cells the operation acted on, each dialog's first state and its answer, the
  rocket's change events (with their origin: a sub-panel's operation, one of the three of
  `configurationChanged()`, the core), the configurations and simulations, every mount's, recovery device's
  and stage's values per configuration, the three tables and the undo history. Two EDITS of OpenRocket, for
  QtRocket's fixes of its bugs 5 and 6 (plan 10.3), keep the undo histories comparable: the probe adds the
  undo positions of New, Duplicate and the motor mount check box ("New Configuration", "Duplicate
  Configuration", "Modify motor mount") that QtRocket adds, and gives the mounts back the default ignitions
  QtRocket's undo history keeps (OpenRocket's copies of the rocket lose them) after an undo or a redo. The
  generator turns each run of three `configurationChanged()` events into one, as QtRocket fires one; the test
  applies QtRocket's other fixes (bugs 1 to 4) to the few steps where they show, each the last of its
  scenario.
- `motor-chooser`: the motor chooser a design window keeps (`MotorConfigurationPanel`'s one
  `MotorChooserDialog`), opened for every acting motor mount (`isMotorMount()`, in the order of the component
  tree) in every flight configuration (`Rocket.getIds()`) of each of the 16 examples, with "Limit motor
  diameter to mount diameter" and "Limit motor length to mount length" on (the mount's limits applied) and the
  preferences otherwise at their defaults, one chooser per design: OpenRocket's real
  `ThrustCurveMotorSelectionPanel`, headless (the dialog is a `JDialog`; the probe does what it adds:
  `open()`'s `selectMotorFromTable()` and `close(true)`'s `selectedMotor()`). At every open: the filter panel
  (the limit boxes, the diameter and length thumbs, the filter's limits, the mount's dimensions), "Number of
  motors:", the table's rows (the model rows in the view's order and the MD5 of their texts, as
  `tools/openrocket-motor-chooser`'s chooser family hashes them), the selected row and motor, the curve list
  and the delay list; at a mount's first open the rows of four searches; then OK's answer, and after a design
  the preferred curves its OKs stored. The probe runs the designs twice: the second run makes, from outside,
  the fix QtRocket's `ThrustCurveMotorSelectionPanel` makes (opened for a configuration with a motor, the
  chooser forgets the table row an earlier question selected, which OpenRocket selects instead of the
  configured motor when the mount's limits hide its set: seven opens of "Airstart timing", "Dual parachute
  deployment" and "Two stage high power rocket"), and the header keeps of it what differs
  (`kMotorChooserMountFixedOpens`, `kMotorChooserMountFixedPreferred`). The test applies bug 8 (plan 10.3: a
  configured delay is kept) to the pinned delays itself.
- `preset-chooser`: the parts library's helpers. `TableUiProbe` runs `TableUIPreferences` (store and load) on a
  `JTable` of eight columns in the parts library's `XTableColumnModel` (made by reflection: its constructor is
  package-private) whose renderers' preferred widths are 10 pixels per character, so that no width depends on a
  font: the restored order, visibility and widths for stored values of every kind (permutations, duplicates,
  out-of-range and negative indices, hidden columns shown again, missing and fixed widths) and the stored keys.
  `PresetModelProbe` runs `PresetModel` (the preset combo box's model) over the presets of
  `TestPresetDatabase.h`'s `smallPresetDatabase()` (the three files generate.sh passes, in its order) with
  `SwingPreferences` for the favourites: its items, its selected item, and the events, presets and undo history
  of `setSelectedItem()` for one body tube and for two (the second a config listener). `PresetComboProbe` puts
  a `JComboBox` on a recording model with `PresetModel`'s items (the probe's favourites): the item it shows as
  selected, the text its renderer gives, and which choices reach the model (`JComboBox` drops one that `equals()`
  its selected item, also a copy of the preset). `TableRowTraversalProbe` runs `TableRowTraversalPolicy`'s four
  actions beyond its JUnit test (no selection, several rows, no rows, one row, a table of single rows, a laid-out
  table of 100 rows, an empty filtered table) and prints the key bindings and focus traversal keys of a table
  with the policy. `ComponentPresetTableProbe` makes the parts library's `ComponentPresetTable` (headless: the
  dialog is not made) over the same presets and over the bundled ones (`data/components`, the last argument,
  walked as QtRocket's `DirectoryIterator` walks it): the columns of every type, the text of every cell, each
  column sorted alone and header clicks, the header menu of each column (made by reflection, its items clicked)
  with its units and column items, the favourites, the selection through the filters, and the dialog's text,
  diameter and legacy filters (`ComponentPresetRowFilter` made by reflection); the bundled presets' views as the
  MD5 of their keys in view order (`viewKey()`: each preset's digest, but for the six presets whose digest is not
  the same on every platform; "Reproducibility"). Where QtRocket fixes an OpenRocket bug (the header menu's Sort
  on the view index, bug 13; the text filter on the Boolean columns, bug 17) it prints the fixed result too,
  computed with OpenRocket's classes. `NewComponentCancelProbe` replays what the configuration dialog's Cancel (one
  `document.undo()`) leaves of a body tube just added ("Add Body Tube"), after a preset was chosen for it
  (`PresetModel.setSelectedItem()`, as the parts library's Close applies it) and without one, and what a
  second undo leaves: the tube stays after Cancel once a preset was chosen (bug 15, which QtRocket fixes).
  `PresetGuiProbe` runs the six; the tests pin its whole transcript by hand.
  `ConfigPresetRowProbe` makes the configuration panel `ComponentConfigDialog` makes for each component of a
  design with a component of every kind (and for two multi-component selections) and prints its preset row: the
  preset combo box (its tooltip, 25 rows, not editable) and the "Parts Library" button, the start of the panel's
  focus order and the field focused after a preset (`focusElement`). The panels need a parent `JDialog`, which a
  headless AWT refuses, so it runs under `xvfb-run`; none is shown. `PresetShownProbe` shows the parts library on
  xvfb's screen (`ShownChooser`: FlatLaf Light, a main window of 1000 x 800 pixels and a configuration dialog
  owning the parts library, as in OpenRocket) and runs `DialogKeysProbe` (the focus order, Enter and Shift+Enter
  in the table, none of which presses Close, Escape, Ctrl+Tab, Enter in the filter field), `SpaceRobotProbe`
  (Space in the table: it ticks the favourite only in the favourite column) and `PresetTableInputProbe` (typed
  text in the table changes nothing; a click anywhere in a favourite cell ticks it and selects its row, a double
  click ticks and unticks it; the widths of a first open are measured over every row, the legacy ones too). A
  `java.awt.Robot` presses the keys, each followed by the toolkit's idle wait and 150 ms; the clicks are mouse
  events sent to the table, as AWT delivers them. Every probe starts from the preferences of a fresh store
  (`ShownChooser.resetPreferences()`); they print no pixel width (the widths depend on the fonts), only the
  windows' sizes and places, which the probe sets.
  `PresetChooserProbe` makes the parts library itself, `ComponentPresetChooserDialog`, as
  `RocketComponentConfig.selectPreset()` makes it (owned by a configuration dialog of a main window of 1000 x
  800 pixels), over the bundled presets bound as the application's database, with `SwingPreferences` and FlatLaf
  Light, for every kind of component that takes presets in the scouting's design and for a flipped nose cone
  behind a transition: the table's columns, the boxes (text, tooltip, shown, ticked), the diameter filters'
  values and tolerances, the "Always open this dialog" box, and the table's rows (their number and the MD5 of
  their keys in view order, as `ComponentPresetTableProbe` hashes them) after each step (the diameter boxes
  unticked, the legacy box ticked, five texts, the text cleared, the boxes back); then Close with and without a
  selected row, double clicks, the "Always open" box clicked and the "tables" node after each, and the dialog as a
  window (its size, default button, Escape, the focus order of its `LayoutFocusTraversalPolicy`, for which it is
  shown without its modality on xvfb's screen) with the table's Enter and Shift+Enter (`selectNextRowCell` and
  `selectPreviousRowCell`, run through its input and action maps). The dialog is a `JDialog`, which a headless AWT
  refuses, so the probe runs under `xvfb-run` with `-Djava.awt.headless=false`. Its `PresetModel` records the
  preset the dialog applies instead of loading it. Where QtRocket fixes an OpenRocket bug the probe uses the fixed
  filter, made with OpenRocket's classes, and prints both values (the flipped nose cone's base compared with the
  previous component's aft diameter, bug 16); its texts never match a Boolean column's text (bug 17). Before each
  scenario it puts the dialog's preferences back to their defaults and reseeds OpenRocket's UUIDs from the
  scenario's name.
- `open-designs`: the "Motors & Configuration" tab as OpenRocket shows it, when the user chooses it, for each of
  the 66 designs of the exit suite `OpenDesignsExitGolden` (`tests/gui/exit/open_designs_exit_tests.cpp`):
  `designs.py` lists them from the goldens' manifest in the suite's order (the 16 examples of `data/examples`,
  their 16 re-saves, the 13 test rockets' re-saves, the 18 legacy and the 2 coverage re-saves, and the design
  OpenRocket's GUI built from scratch), and `OpenDesignsTabProbe` loads each as the suite loads it: the bundled
  motor database, but for the test rockets' re-saves the seven synthetic motors of `TestRockets` (made by its
  private generators, as `InteropCheck`'s test-rocket injector makes them), and the six component presets of the
  example designs (taken by their digests from the bundled presets, `data/components`, as the golden harness's
  legacy injector takes them); `SwingPreferences` (the panels cast to it) with `MotorNameColumn` false, the one
  value the tab reads that the suite's windows have otherwise than its default (their `DesignFileEnvironment`
  shows a motor by its common name, as `ServicesForTesting` answers false for every flag); FlatLaf Light. It
  makes OpenRocket's real `FlightConfigurationPanel` of a `BasicFrame` allocated without its constructor (its
  document, rocket and selection model set, as the operations probe of `flight-config` makes it), selects the top
  stage in the design, as `BasicFrame`'s constructor does after its panels, and prints the rows (the
  configuration ids, raw names and overrides, column 0), the three sub-tabs (title, enabled, the current one), the
  twelve buttons' enabled states by the Java fields that hold them, whether the Motors panel shows its help text
  instead of its table, the three tables as `FlightConfigurationTablesProbe` prints them (every header, every
  cell's texts and style with the flags the shading follows, through the tables' own renderers) with the rows and
  columns each table selected, the motor mount table, and the design's selection after the panel's
  `takeTheSpotlight()` (what `BasicFrame` does when the tab is chosen); then whether that changed the design (the
  generator stops if it did: it never does). The panel makes a `MotorChooserDialog`, a `JDialog`, which a
  headless AWT refuses, so the probe runs under `xvfb-run` with `-Djava.awt.headless=false`; no window is shown.
  The header reuses the cell types of `FlightConfigurationTablePins.h` and its generator the `flight-config`
  generator's helpers, its rows of those types too (`configuration_row()`, `motor_cell_row()`,
  `value_cell_row()`, `motor_mount_row()` of `gen_flight_configuration_table_pins.py`, the one place that knows
  the order of their fields, which both headers write positionally): a change of those structs regenerates both
  families (`generate.sh flight-config open-designs`); the test applies QtRocket's fix of bug 1 (plan 10.3: a recovery or stage cell without a
  value of its own is shaded, which OpenRocket never shades in a loaded design) as
  `flight_configuration_tables_golden_tests.cpp` does.
  Its second probe, `OpenDesignsPartsLibraryProbe`, opens OpenRocket's parts library
  (`ComponentPresetChooserDialog`) for each component of the 16 examples that takes presets (222 components), as
  the "Parts Library" button of the component's configuration dialog opens it (`RocketComponentConfig.selectPreset()`:
  its owner a configuration dialog of a main window), never shown, over the bundled presets (`data/components`
  walked as `preset-chooser` walks it, bound as the application's `ComponentPresetDao`, so that the examples' six
  presets are found among them), with `SwingPreferences` at their defaults (the default filters), put back before
  each dialog; it records what the dialog would apply through its `PresetModel`, as `PresetChooserProbe` does (it
  never applies anything). It settles each design as the golden harness settles it (`AutomaticDimensions`, as
  `motor-chooser` does): right after a load a body tube's automatic radius can still be the stored one ("Dual
  parachute deployment": 0.025 m where the settled design has 0.028321 m), and OpenRocket's window paints the
  design and its overlay, which refreshes it, before any dialog can be opened (a scratch probe gave the settled
  value after a `RocketFigure` painted and the overlay's physics). It prints, per component, its place in the
  rocket's iteration order, its name, type and the preset its combo box shows, the "Show Legacy Database" box and
  the text of "Filter by text" (the other default filters), the "Match fore diameter" and
  "Match aft diameter" boxes the dialog shows with their filters' diameters and tolerances (QtRocket's fixed filter
  for a flipped nose cone behind a component of other radii, bug 16, as `PresetChooserProbe` does: none of the
  examples has one), "Always open this dialog", the table's view as it opens (its rows and the MD5 of their keys,
  `ComponentPresetTableProbe.viewKey()`) with its first five rows' shown cells, and the view with the ticked
  diameter boxes unticked. The generator shares the first rows of dialogs whose first rows are equal (140 rows
  for the 222 dialogs). `OpenDesignsExitGoldenPartsLibrary` opens each of them from QtRocket's dialog.
- `plot-widgets`: the widgets of the plot tab's rows (Milestone 4), as OpenRocket's own Swing classes make them,
  headless: the data type combo box (`GroupableAndSearchableComboBox` as `PlotTypeSelector` makes it over
  `FlightDataType.ALL_TYPES`, then over a few types that compare equal, and the domain type selector of the
  `PlotPanel` of `PlotTypeSelectorTest`): its placeholder, its MigLayout constraints, its tooltip, its model's
  order (a `HashSet`'s), its groups popup and `filter()` searches (read by reflection, as `material-combo` reads
  them) and its item events after `setSelectedItem()`; `UnitSelector(UnitGroup)`: its text, selected unit,
  `setSelectedUnit()` and `setUnitGroup()` with their item events and refusals; the line style combo box of
  `SimulationPlotTypeSelector`: its items, what its renderer's `LineStyleIcon` paints into a recording
  `Graphics2D` (`shared/probe/DelegatingGraphics2D`) and its events; and `ColorChooserButton`: its `ColorIcon`,
  painted enabled and disabled, and its property change events. It builds no design (its UUIDs are seeded all
  the same) and loads no motors. The tests pin the whole transcript by hand (`DataTypeComboBoxTests.cpp`,
  `UnitSelectorTests.cpp`, `LineStyleComboBoxTests.cpp`, `ColorChooserButtonTests.cpp` of `tests/gui/widgets/`).
- `simulation-table`: OpenRocket's simulations table (Milestone 4: the "Flight simulations" tab), through its real
  `SimulationPanel` (its `SimulationTableModel`, `ColumnTable` and `ColumnTableRowSorter`, read by reflection),
  never shown; its `RocketActions` ask the toolkit for the menu shortcut key, so the probe runs under `xvfb-run`
  with `-Djava.awt.headless=false`. It takes a list of designs in `open-designs/designs.py`'s format (name, kind,
  file): `generate.sh` passes the whole list, every design of `OpenDesignsExitGolden` (the sixteen examples, the
  49 re-saves and the GUI reference), and the probe loads each kind as that suite loads it, as
  `OpenDesignsTabProbe` does: the bundled motors, `TestRockets`' seven synthetic ones for the test rockets'
  re-saves, the six presets of the examples from `data/components`; `SwingPreferences` with `MotorNameColumn`
  false; FlatLaf Light; every design's UUIDs seeded from its name. For each design and a new
  one it prints the model's columns (id, header, tooltip, unit), the view's widths, every row's status (with its
  icon's description, the status label's sort text, `getStatusDescription()` and the cells' tooltip), its
  warnings (the counts, the box's labels with each icon named by its level, the tooltip, each warning), its cells,
  the orders of one and two `toggleSortOrder()` of each column, the panel's twelve actions with nothing, row 0
  and rows 0 and 1 selected, and the texts of `SimulationTableCSVExport.generateCSVData()` (",", 3 decimals;
  ";", 2 decimals, exponential) and of the Copy of every row (`addStatusColumn()`). Then two status scenarios of
  edits (the M4 sim-tab scout's, on "A simple model rocket" and "Two stage high power rocket": options changes, a
  configuration renamed and selected, a motor change, a body tube change with its undo and redo, a colour, a run
  of "Simulation 1" (the only fresh flight QtRocket's tests may make of the design: plan 11.6), a new simulation
  with its undo and redo, motors removed, motors that never ignite and a run that aborts) with every status, the
  undo and redo descriptions and the saved state after each step, and the rows and the status and warnings
  columns' orders after the last step (a simulation the scenario ran has no cells, warnings or counts in the
  table: no value of a fresh flight is pinned; the first scenario's warnings orders put its new simulation, which
  has no data, among simulations with data); and a Copy of every row of a table whose rows include one without data. Where QtRocket
  fixes one of OpenRocket's bugs the table holds QtRocket's answer, derived with OpenRocket's own data, and
  OpenRocket's beside it: the warnings column's orders (bug 23: by the critical, then the normal, then the
  informational count, from OpenRocket's `WarningSet`, a row without data first ascending and last descending,
  as `DefaultRowSorter` sorts a missing value; OpenRocket's own orders, which
  keep the model's order, under `openRocket:warnings`) and the Copy whose statuses OpenRocket pairs with the
  lines by position (bug 25: QtRocket's pairs each line with its own simulation; OpenRocket's own under
  `openRocketCopy`). The table is JSON (one design, scenario or row per line), read once per test process by
  `tests/gui/simulation/SimulationTablePins.h`. Its second probe, `SimulationTableViewProbe`, has no table: on
  real `SimulationPanel`s (under `xvfb-run`, with `SimulationTableProbe`'s bootstrap, never shown) it prints the
  column chooser's steps (its `ColumnVisibilityController`'s private `toggleColumn()` and
  `saveHiddenColumnsToApplicationPreferences()`, called by reflection as the menu's items call them, on new and
  loaded designs with and without stored choices, moved columns, every column hidden, one column left: the
  document preference `simulation.table.hiddenColumns`, the application preference read from its
  `java.util.prefs` node, since `SwingPreferences.getString()` stores the default it is given, the saved state,
  the hidden ids and the view's columns) and its menus (`createMenu()`), the table's key bindings and what its
  Enter and Shift+Enter do (`selectNextRowCell`, `selectPreviousRowCell` run through the action maps from
  selections made with `changeSelection()`), and the sort keys after mouse events dispatched to the header. The
  tests pin its whole transcript by hand (`SimulationColumnVisibilityTests.cpp`, `SimulationTableViewTests.cpp`).
- `simulation-dialog`: OpenRocket's simulation settings dialog (`SimulationConfigDialog`, Milestone 4, run 3,
  part Y2, the exit check E4), over every simulation of every design of `OpenDesignsExitGolden` (the list
  `open-designs/designs.py` writes), each design loaded as `simulation-table` loads it (the same motors, presets,
  `MotorNameColumn` false, FlatLaf Light, the UUIDs seeded from the design's name) and left as `OpenFileWorker`
  leaves a document File > Open loads (its file set, saved), with one `SwingPreferences` (`Scopes.SINGLETON`, as
  OpenRocket's `GuiModule` binds it). For each simulation in the document's order, on the one document, it makes
  the dialog the tab's Edit opens (`SimulationPanel.openDialog()`: the settings tab; never shown, so the probe runs
  under `xvfb-run`) and prints its title, its walk in the form of `tools/openrocket-probes/simulation-options`'s
  and `simulation-warnings`' walks (the top rows, the line of the tabs, each tab's title with the pages of the
  Launch conditions, Simulation options and Warnings tabs, the buttons), each tab's title, enabled state and
  tooltip, the icons of each extension's buttons, and for a multi-level wind the wind editor's table (the dialog
  "Edit levels" opens, `MultiLevelWindEditDialog`, made over the settings dialog, never shown: the
  `tools/openrocket-probes/wind-editor` probe's HEADER, ROW and MODEL lines); then whether the dialog was modified,
  its Cancel (`doClick()`; a dialog that would ask its discard question fails the probe, as the question would
  block), the change events every simulation fired meanwhile, and the document's undo state (its private undo
  fields, read by reflection), saved state and statuses before the dialog and after its Cancel. The table is JSON:
  the walks share their lines ("lines" lists each distinct line once, a walk is the indices of its lines: 196
  walks of about 23,000 lines, of which a few hundred differ), one simulation per line; read once per test
  process by `tests/gui/dialogs/simulation/SimulationDialogPins.h`.
- `plot-dialog`: OpenRocket's plot dialog (`PlotDialog` and `SimulationPlotDialog`, Milestone 4, run 2, part
  G4), made through `SimulationPlotDialog.getPlot()` as the plot tab's `doPlot()` makes it, over stored flights of
  the examples ("A simple model rocket" #1 under the first preset and the drag coefficients over the Mach number,
  "Three stage low power rocket" #1, and a copy of that flight with an abort added to its first and last stage):
  the window (title, modality, close operation, Escape, the default button), the panel's components in order
  (kind, text, icon, visibility, state, MigLayout constraints, the stage box's items), the chart's size after
  `pack()`, the gap below it, the row's order and gaps (after the layout that hides "Show errors"), then what
  "Show data points", "Show events", "Show errors", each stage and the zoom buttons (with and without Alt) do to
  the chart and the preferences, and what the dialog remembers of its size and place. It prints nothing that
  depends on the fonts (no bounds but the chart's; the ranges after a zoom, which ChartPanel computes in pixels,
  to 6 digits). The dialog is a `JDialog`, which a headless AWT refuses, so the probe runs under `xvfb-run` with
  `-Djava.awt.headless=false`; no window is shown. Its second probe, `PlotTabProbe` (part G5), prints OpenRocket's
  plot tab (`PlotPanel`, `PlotTypeSelector`, `SimulationPlotPanel` and `SimulationPlotTypeSelector`) made by
  `SimulationPlotPanel.create()` of "A simple model rocket" #1, "Three stage low power rocket" #1 and the flight
  of `SimulationChartTest`'s colour test, in a `JFrame` that is packed and never shown: the panel's components with
  their MigLayout constraints, the gaps between them after `pack()` (no bounds that depend on the fonts), the
  preset box's items, the rows (type, unit, axis, colour, line style, the appearance buttons' states), the events
  table, the marker style and the description; then what each preset, the X axis type and unit, a row's type,
  unit, axis, colour and line style, New Y axis plot type, the remove buttons, All, None, a click on an event's
  name, the marker style, Set as default, Reset to factory default and `doPlot()` do, set as Swing sets them
  (`setSelectedItem()`, `setSelectedIndex()`, `doClick()`), with the configuration the next tab starts from.
  Its transcript is appended to `PlotDialogProbe`'s. The tests pin the whole transcript by hand.
- `scale-dialog`: OpenRocket's scale dialog (`ScaleDialog`, Milestone 5, run 1, part C3, the exit check E4), on
  the cases of `scale-dialog/cases.txt` (98: the whole rocket of every example and of every test rocket's re-save
  at several factors, the kitchen-sink coverage document and the GUI reference's design; the scopes and selections
  of "A simple model rocket"; the steps that couple the multiplier, "Scale from" and "to", the slider and the
  spinners' limits; Scale Fin on freeform fin sets; pod sets, booster sets, rail buttons, masses with and without
  "Update explicit mass values", tube fins, a transition, and the shoulders of three legacy files' transitions).
  Each case's design is loaded in the environment of its kind (`shared/probe/DesignInjectors.java`: the bundled
  motors or TestRockets' seven, the six presets of the example designs), left as `OpenFileWorker` leaves a document File > Open loads, its UUIDs seeded from the case's
  id, and settled as the golden harness settles a design (OpenRocket's window paints the design before a user can
  open the dialog, which refreshes its automatic dimensions); FlatLaf Light. The probe saves it
  (`OpenRocketSaver`, no simulation data), makes the dialog over the case's selection (`ScaleDialog(doc,
  selection, null, onlySelection)`, Scale Fin's with `onlySelection`; never shown, so the probe runs under
  `xvfb-run`), prints its title, window options, walk and state (the combo's items, the three values in SI units
  and as their spinners show them, the slider, the two check boxes), takes each step as a user takes it (a combo
  item chosen, a click on a check box, text typed into a spinner and committed through its model as the editor
  commits it, the slider moved; a step a user cannot take, a disabled box or an item the combo does not offer,
  fails the probe) with the state after it, clicks Scale or Cancel (`doClick()`), and prints the events the rocket
  fired, the document's undo state, the lines of the save the click changed (placed as `GoldenResaves.h`'s
  `placedLineChanges()` places them: the same longest common subsequence, without the indentation), the fin sets'
  tabs before and after, and what the document's Undo gives back. For no or several selected components it also
  prints the diameters the dialog's initial size reads and the initial size of QtRocket's fix of OpenRocket bug 71
  (the largest diameter, where OpenRocket takes the last), and checks that the dialog's own initial size is the
  last of them. The table is JSON (the walks share their lines, one change per line), read once per test process
  by `tests/core/goldens/GoldenScaleDialog.h`, whose `kScaleSaveDifferences` lists where QtRocket's scale differs
  (its fixes of OpenRocket bugs 67, 70 and 72).
- `calipers`: the snap targets of the design view's calipers (Milestone 5, run 1, part N2, from the M5 calipers
  scout's `CaliperSnapProbe`), for the sixteen examples and the test rockets `makeBeta` and `makeFalcon9Heavy` (no
  example has a body transition): every design in the side and back views at rotation 0, four examples and
  `makeBeta` in the top view, three examples (the rail button, the pods) and `makeFalcon9Heavy` rotated by 30
  degrees, 48 scenarios. Like `figure-paint` it binds `SwingPreferences` at their defaults, applies FlatLaf Light,
  loads OpenRocket's motor database and no presets, and settles each design afresh for each scenario; it makes the
  `RocketFigure` as `figure-paint` does (headless, 96 dpi, fitted to 1000 x 700, painted once into an image for its
  projection) and a real `CaliperManager` over it with the CG and CP `RocketPanel.updateExtras()` gives it (read
  from the carets of a headless `RocketPanel` over the design, its figure in the view and rotation, without the
  background flight or a 3D figure, and checked to the last bit against the same computation made in the probe),
  its state loaded for the view and enabled. It prints the figure's scale, origin and size,
  the CG and CP, the calipers' initial positions in both modes (with the distance field's text), and for each mode
  the targets `enterSnapMode(1)` collects, which come in the order of `RocketFigure.getComponentTransformations()`'s
  `HashMap` keyed by component: the probe sorts them stably by the component's tree index (the CG and CP last),
  which is QtRocket's tree order, a component's targets being one run of the list in their instances' and the
  provider's order. Each target is printed as QtRocket computes it, with QtRocket's fixes of OpenRocket's bugs 86
  (a transition's or nose cone's end and shoulder targets: the probe runs OpenRocket's own
  `TransitionSnapProvider` with a transformation that takes the instance's transformation of the axis point (x, 0,
  0) and adds r to its y, where OpenRocket transforms (x, +-r, 0) itself, whose r the rotations shorten to r
  cos(angle), down to 0 in the top view) and 87 (an elliptical fin set's "Fin top": the transformed point at the
  greatest untransformed y, the tip, where OpenRocket takes the greatest transformed y, the root for fins that do
  not point up), and where a fix changes a target also with OpenRocket's own coordinates and the bug's number
  (both lists pair up target for target, or the probe fails). Then, at each target's anchor pixel (its position
  projected, rounded down), what `CaliperManager`'s two searches find over QtRocket's list, put into its
  `currentSnapTargets` by reflection so that ties go to the first target in tree order: `findNearestSnapTarget()`
  (the snap mode's 2D search within 8 px) and the private `findNearestSnapTargetForCaliper()` (by reflection: the
  drag's 1D search within 20 px, for a caliper dragged to the model point under the pixel, which the probe checks is
  `(px - originX) / scale, (py - originY) / -scale` to the last bit, as the test computes it). The back view's
  targets are the same in both modes (the probe compares the lists and prints one block for both; the drag's
  answers differ per mode). The table is JSON, one target per line, compact: about 6,000 targets of 93
  features (an orientation and a description each, listed once in "features"), the targets' coordinates rounded to
  15 significant digits (the scenarios' doubles exact), about 460 KB; read once per test process by
  `tests/core/figure/CaliperSnapPins.h` (`QtRocket_test_support`, Qt-free), which the core's `CaliperSnapGolden`
  compares `CaliperSnapRegistry::figureSnapTargets()` and `CaliperSnapSearch` with (`CaliperSnapPinChecks.h`), and
  the GUI's caliper tests their caliper manager.
- `design-tab`: the inventory of OpenRocket's Design tab (Milestone 5, run 1, part N3, from the M5 tests-exit
  scout's `DesignTabInventoryProbe`, extended by the critic's G3), for the exit check `DesignTabChecklistGolden`
  (plan 12.6, E1: every entry present in QtRocket's window unless labelled M8, M9 or out). The probe makes
  a real `BasicFrame` (never shown) over a new design with a component of every kind (the scout's: a nose cone, a
  body tube and a transition in the sustainer, the other 17 kinds in the body tube) and over the example "A simple
  model rocket", whose decals enable File > Save decal images..., in the other families' environment (swing's
  `ServicesForTesting` with one `SwingPreferences` in the fresh store, FlatLaf Light, the bundled motors, the six
  presets of the example designs, `WatchServiceImpl`, seeded UUIDs). It walks 54 surfaces: the menu bar, the
  component tree's popup (as it becomes visible: its listener shows Disable for a stage) and the design panel with
  four selections (BasicFrame's own, the sustainer; the body tube; the nose cone and the body tube; the rocket),
  the design view's ribbon (each widget with its MigLayout cell), rotation control and footer, the ribbon's caliper
  panel with the calipers on and the position popup of caliper 1 (shown below its button, so the window is shown on
  xvfb's display for it, last), the configuration dialog of every kind as the tree's Edit opens it
  (`ComponentConfigDialog.showDialog()`, shown on xvfb's display: the header with the preset row and the kebab menu,
  the tabs, the bottom row, the Appearance tab in full, the other tabs in summary, keeping only the widgets that hold
  a menu or extra entries: the material combos' "Add custom material" and "Edit materials", the freeform fin set's
  "Point Actions" with "Scale Fin", whose pages tools/openrocket-panel-pins and the configuration dialog's tests pin),
  the Rocket's dialog (`RocketConfig`, without tabs: the scout's probe failed on it looking for a tabbed pane), a
  mixed selection's (nose cone and body tube, as Edit opens a multi-selection: tab index 1), the preferences
  dialog's tabs with the UI, Materials and Graphics pages in full, and the dialogs the tab reaches (made and walked
  without being shown: Scale from Edit > Scale and from Scale Fin, the custom material dialog as the material combo
  opens it, View settings, Edit decal for a decal used once and twice, Create texture of a body tube and of a fin
  set, About, License, and the decal export's selection of the decal example; the capture dialog, which RocketPanel
  shows modally, is walked and closed from inside its modal loop). An entry has its kind (`MENU`, `ITEM`, `BUTTON`,
  `COMBO`, `SPINNER`, `TABS`, `TAB`, `BORDER`, ... `SwingFacts.java` lists them), its text, the keys of
  messages.properties whose English it is and that the translator was asked for (none for a text OpenRocket does
  not translate, such as an example design's title in File > Open example; of several, those the translator was
  asked for while the surface was made, else since the probe started, then those beside the tooltip's key),
  its tooltip and its keys, the property its model binds (`DoubleModel`'s `valueName`: the objectName QtRocket gives
  the widget), its value and unit, items, selection, enabled state and visibility (each left out at its default),
  a menu item's accelerator and mnemonic, whether it has an icon, and its parent in the walk. The generator gives
  every entry an id, unique in the inventory: its parent's id (the surface's for a top-level entry) and
  `/<kind>:<label>`, the label being the entry's one key, else its text, else its tooltip's key or tooltip, else its
  property (for a widget that shows a value, a spinner, slider, unit selector, field, text area or combo box, its
  property first, then its tooltip's key or tooltip, so that a changed value or default renames nothing), with `#2`,
  `#3` for a sibling's repeat (`new/stage/menubar/menu:main.menu.file/item:main.menu.file.exportDecal`,
  `.../border:AppearanceCfg.TitledBorder.3DAppearance/spinner:ScaleY`). The table is JSON, one entry per line,
  compact: about 2,300 entries, 570 KB; read once per test process by `tests/core/goldens/DesignTabPins.h`
  (`QtRocket_test_support`, Qt-free). Milestone 6 (run 1, part N4) added, last, the surfaces OpenRocket's 3D views
  change (never with `openrocket.3d.disable`): the design view of a window made while the Graphics page's "Enable 3D
  Graphics" is off (`OpenGLIsEnabled` false, as a user leaves it: `new/rocket-panel-3d-disabled`, whose view combo
  offers the three 2D views alone, for the test of the combo's items, O-M6-24), and, in a window of the design "new"
  shown on xvfb's display whose view combo is switched to "3D Figure" (OpenRocket's own 3D view, LWJGL 3 on xvfb's
  GLX with Mesa's llvmpipe; the probe waits until the view is made and has run its queued tasks), the design view in
  3D (`new/rocket-panel-3d`: the pan mode toggle enabled with its 3D tooltip, the calipers' toggle and the rotation
  control disabled), with the pan mode on (`new/rocket-panel-3d-pan`: the toggle down with its active tooltip, the
  footer's pan mode message) and View settings with the live view (`new/dialog/display-settings-3d`: the "3D
  Rendering" box's and the Advanced tab's controls enabled, without the hint "Open a 3D view to adjust live
  rendering settings."). A surface's "opened" says which (`"view": "3D Figure"`, `"panMode": true`, `"enable3D":
  false`). While the 3D view exists, the keys its overlay asks the translator for (`RocketInfo.*`,
  `RocketFigure3d.*`: the view's own `RocketInfo` and the HUD's hints, painted on the event thread whenever the view's
  render thread posts a repaint) are left out of the surfaces' records, so that a text's keys do not depend on when
  that thread ran (the footer's "Flight configuration:" would
  also get `RocketInfo.FlightConfig`). The 54 earlier surfaces stayed byte for byte the same; the inventory holds 58
  surfaces and 2,427 entries. `design_tab_pins_golden_tests.cpp` pins what each 3D surface changes against its 2D
  counterpart.
- `appearance-panel`: OpenRocket's Appearance tab (`AppearancePanel`) of every massive component of each design of
  `OpenDesignsExitGolden` (Milestone 5, run 1, part N3, from the M5 tests-exit scout's `AppearancePanelProbe`,
  generalised to the 66 designs, seeded), for the GUI's Appearance tab (run 2's A3) and the exit check E2. Each
  design is loaded as `simulation-dialog` loads it; for each massive component in tree order the probe opens the
  configuration dialog as the tree's Edit opens it (shown on xvfb's display, each in a task of its own on the event
  dispatch thread so that the closing's listeners have run before the next) and records the dialog's title, tabs,
  selected tab, the Appearance tab's index, whether opening it changed the rocket (only the two body tubes of
  `makeClusterPods`), and the walk of the Appearance tab (`SwingFacts`' entries: the 2D figure style, the 3D
  appearance with the inside and outside sections, every widget with its text, model value, colour, items, state
  and visibility); then a mixed multi-component edit (the design's first massive component with its first massive
  component of another class, as RocketActions' Edit opens it: tab index 1) when the design has one. The table is
  JSON: the walks share their entries ("entries" lists the 371 distinct ones, "panels" the 179 distinct walks as
  their indices, and a dialog names its walk), one dialog per line, about 250 KB; read once per test process by
  `tests/core/goldens/AppearancePanelPins.h` (`QtRocket_test_support`, Qt-free), which the core's
  `AppearancePanelPinsGolden` compares with the sixteen examples and their re-saves as QtRocket loads them (the
  components in tree order, and the values the tab shows of a component's own colour, line style, inside and
  outside appearances; QtRocket refuses the absolute decal paths of the plain re-save of "Parallel booster
  staging", decision 8 of 2026-10-14, where OpenRocket lists them as "decals/<file>").
- `materials`: OpenRocket's Materials preference page (`MaterialEditPanel`) and its custom material dialog
  (`CustomMaterialDialog`) (Milestone 5, run 1, part N4, from the M5 materials scout's `MaterialsProbe` and
  `MaterialsFramesProbe`), for the GUI's custom material dialog, material combo boxes and Materials page (run 2's
  M1, M2 and M3) and the preferences dialog's Cancel and Reset (run 3's I1). The probe makes real `BasicFrame`s
  (never shown: the page's in-use checks walk `BasicFrame.getAllFrames()`) in the other families' environment
  (swing's `ServicesForTesting` with one `SwingPreferences` in the fresh store, FlatLaf Light, the bundled motors,
  no presets, the design estimate off, `RecordingTranslator`, seeded UUIDs) and shows the dialogs modally, answered
  by a timer from inside their event loops (as `tools/openrocket-probes`' `SimulationOptionsProbe`), under
  `xvfb-run`. Before each table, dialog and scenario it puts the application back to the built-in materials (the
  start's instances and flags), clears the store's `userMaterials` node and closes every frame. It pins: the page's
  table over a new design and over one with three document materials and five application user materials (every
  row in the page's snapshot order with its cells' rendered texts and whether it is grey; New, Edit, Delete and
  Revert all with no selection, with each row selected and with two rows selected; a sequence of header clicks with
  the row sorter's sort keys, the view's model rows and the view rows the renderer draws in the wrong colour,
  OpenRocket bug 77); the custom material dialog as each entry point opens it (the page's New, also after Surface
  and Line in its type combo; Edit of a built-in, an application user and a document material; a material combo
  box's "Add custom material" of a bulk, a surface and a line material, `MaterialModel.addCustomMaterial()` as the
  combo's button calls it): what it shows (the fields' values, units and bounds, OK's state, the default button) and
  its walk (`SwingFacts`' entries with ids as `design-tab` gives them); and 23 scenarios (New of an application, a
  document, an equal-to-built-in and a zero-shear material; Edit of a document material, also of a design opened
  from a file and with Add ticked, of an application material two designs use, of a built-in with and without a
  change; Delete of unused materials, of an unused application material alone, of a document material in use
  (named with HTML characters, in a saved design), of an application material two designs use and of one only a
  fillet uses; Revert all, Yes and No, and Yes with an unused application material alone; a page action that
  changes only the application, New, Edit of a built-in, Delete and Revert all, on a saved design, for bug 85, and
  the refused Delete of the document material in use, which changes nothing; a combo's Add custom material, also
  with a blank name and the design reopened; the page's refresh with the table sorted; the preferences dialog's
  Cancel and Reset) with the state before and after (the application's user and
  flagged materials, the built-ins missing, the store's `userMaterials` node, each design's components with their
  materials, document materials, saved state and undo, the page's user rows and buttons) and the dialogs each step
  shows with the answers given. Where one of OpenRocket's bugs 73-85 changes a result (all but 77, which the tables
  show), the scenario holds QtRocket's result too (`qtRocket`), made in the probe by applying the fix's rule to the
  live objects after OpenRocket's result was printed, and the rule (`rules`); for 80 and 84 the messages QtRocket
  shows (`qtRocketDialogs`), for 78 OK's state (`qtRocketDialog`). The in-use messages list designs in the order of
  a `HashMap` keyed by documents (identity hashes: another order every run), so their design lines are sorted (the
  message's list too, and `lines` holds them). A component's material is printed without the `documentMaterial`
  flag, which in OpenRocket follows the instance it shares with a database. The table is JSON, one table row, entry
  or scenario part per line, about 180 KB; read once per test process by `tests/core/goldens/MaterialsPins.h`
  (`QtRocket_test_support`, Qt-free), which the core's `MaterialsPinsGolden` compares with QtRocket's built-in
  materials and storages (the rows in the page's order, the cells' texts in the default units, the sort orders from
  `JavaCollator` and `Value::compareTo`, the sort keys from the clicks, bug 77's rows, the buttons' rules, the
  store's strings).

- `figure3d-meshes`: OpenRocket's 3D geometry (Milestone 6, run 1, part N1, from the M6 meshes scout's `MeshProbe`):
  `RocketMeshBuilder.buildSnapshot()` and its generators (`swing/.../gui/figure3d/geometry/`), which are pure CPU work (no
  GL, no window: the probe runs headless), for each design of `OpenDesignsExitGolden` (`open-designs/designs.py`'s
  list, each loaded in `shared/probe/DesignInjectors.java`'s environment, its UUIDs seeded from its name, and settled as
  the golden harness settles a design: the meshes read automatic dimensions, which OpenRocket refreshes lazily; run
  2's comparison settles QtRocket's design with `settleAutomaticDimensions()` first), the sixteen examples at the
  qualities LOW, MEDIUM and HIGH and every other design at HIGH (the default), and for the small cases of
  `figure3d-meshes/cases.txt`. It builds every snapshot three ways: with OpenRocket's classes ("java"), and with copies of
  `RocketMeshBuilder` and every generator that `figure3d-meshes/fixes.py` edits with QtRocket's fixes of OpenRocket's
  bugs 104-114 (plan 13.4) and decision O-M6-13, each fix behind a switch (`MeshFixes.on(<id>)`), with every fix on
  ("qtrocket": what QtRocket draws) and with each fix alone (which values it changes); with every switch off the copies
  must build Java's snapshot to the last bit (the probe checks it), so they differ from OpenRocket's code by the fixes
  alone. The tables hold QtRocket's values with Java's beside every value a fix changes; "figure3d-meshes" below says
  what they hold, how, and each fix's rule.

- `figure3d-materials`: OpenRocket's 3D materials (Milestone 6, run 1, part N2, from the M6 rendering scout's
  `Material3DProbe`): for each object of the 3D view of each design of `OpenDesignsExitGolden` (as `figure3d-meshes`
  loads and settles them) and of the cases of `figure3d-materials/cases.txt`, `AppearanceFactory`'s material and, in
  each display mode, what `DefaultMaterialBinder` binds, `TransparencyPolicy` classifies and `GeometryPass` draws.
  Nothing needs GL, and the probe runs headless: the decal images are read but never uploaded (a `Texture` made
  without GL), and the binder is a copy whose GL calls record what they set (`figure3d-materials/fixes.py`'s
  instruments). With every fix off the copies give Java's values (the copy of `TransparencyPolicy` is checked against
  OpenRocket's own on every object); `fixes.py` adds QtRocket's fixes of OpenRocket's bugs 115-117 behind switches
  (`MaterialFixes.on(<id>)`), and the probe binds every design and case with every fix on and with each alone.
  "figure3d-materials" below says what the tables hold and each fix's rule.

- `figure3d-scene`: OpenRocket's 3D camera, input and picks (Milestone 6, run 1, part N3, from the M6 scene scout's
  `ScenePickProbe`): `Camera`, `CameraController`, `Scene`, `DefaultSceneInputProcessor` and `DefaultRaycaster`, which
  are pure CPU work (no GL, no window: the probe runs headless), on the design view's scene of each design of
  `OpenDesignsExitGolden` (as `figure3d-meshes` loads and settles them) and of the cases of `figure3d-scene/cases.txt`
  (read by `figure3d-meshes`' `MeshCases`), driven through a scripted sequence of 19 steps (drags, the wheel, a pan,
  the zoom selector, zoom to fit, F, resizes) with the camera recorded after each and the component picked over a grid
  of 40 x 20 cells after three; and "A simple model rocket" at a display scale of 1.25 and at the drag sensitivities 2.5
  and 0.3, and the two scenes of `CameraPointOfInterestPassTest`. The picks read the meshes: the probe builds every
  snapshot with OpenRocket's `RocketMeshBuilder` ("java"), and with `figure3d-meshes`' copies of OpenRocket's sources
  that its `fixes.py` edits (compiled with this family's probe through `generate.sh`'s `probe_sources`, with
  `figure3d-meshes`' probe classes) with every fix on ("qtrocket") and with each fix alone. "figure3d-scene" below says
  what the tables hold.

The two component generators hold QtRocket's deliberate differences from OpenRocket's transcripts in their
`EDITS` tables (30 rows: the selection after a Cut or a Delete, which the probe's tree-less selection model
cannot show; the user's decision U4 for the Cut of every stage and for drops; the disabled moves, which the
probe calls all the same; the dragged components in tree order), each with the lines it replaces, the comment
the test file has above the row and the reason. An edit whose OpenRocket line is no longer in the transcript
stops the generator: decide the row again.

The headers record the OpenRocket commit (`k...Commit`). `ribbon_golden_tests.cpp`,
`rocket_info_golden_tests.cpp` and `rocket_figure_paint_golden_tests.cpp` compare theirs with the literal
commit 5f164fd0e05d6e188857b0185601293b7a6e9eaf; no test reads `kRocketPanelPinsCommit`
(`RocketPanelPins.h`) or `kOpenRocketCommit` (`PreferencesPagePins.h`), and the tables in test files record
none. The script refuses another commit than the manifest's (below), so a table cannot silently come from
another one.

## figure3d-meshes

The family pins the meshes of OpenRocket's 3D view (Milestone 6, plan 13.1 and 13.3 "Meshes"; decisions O-M6-11 to
O-M6-13 and O-M6-15) as QtRocket draws them: OpenRocket's, but where QtRocket fixes one of OpenRocket's bugs 104-114,
whose values the tables hold beside QtRocket's. Run 2's generators (`QtRocket/figure3d/`) are compared with it.

### The files

`tests/data/goldens/gui/figure3d-meshes/` holds three kinds of JSON document, each with "schema", "schemaVersion" (1),
"generator" and "openrocket" ("commit"):

- `index.json` ("figure3d-meshes-index"): "designs", the 66 designs of `OpenDesignsExitGolden` in `designs.py`'s order,
  each with its "design" name, "kind", "file" (relative to the repository), the "qualities" it is built at and "pins",
  the file that holds it; an example's re-save whose snapshot is the example's, to the last character (all sixteen:
  a re-save stores the example's geometry, and the generator checks it on every run), names the example's file and
  has "sameAs", the example, and its snapshot is that file's HIGH; "cases", `cases.json`; "toolFixes", every fix (below)
  with "bug" (a number) or "decision" ("O-M6-13"), "source" (OpenRocket's file and line), "java" (what OpenRocket
  does), "qtrocket" (what QtRocket does), "rule" (what run 2's generators do) and "files" (those whose values it
  changes); and "margins" (below).
- `<design>.json` ("figure3d-meshes"), one per design but the re-saves: "design", "kind", "file", "qualities" (an object
  of LOW, MEDIUM and HIGH, or HIGH alone, each a snapshot) and "toolFixes" (below).
- `cases.json` ("figure3d-meshes-cases"): "cases", in `cases.txt`'s order, each with its "name", "inputs" (below) and
  "result", and "toolFixes".

### A snapshot

What `RocketMeshBuilder.buildSnapshot()` gives for the design's selected flight configuration:

- "configuration": the configuration's id.
- "totals": "objects" (the scene objects: a component's parts times its instances, plus the motors' instances),
  "drawnVertices" and "drawnTriangles" (the sums of their meshes' counts, the digests' "triangles": a fin set's face
  triangles left out, below).
- "components": each component the snapshot draws, in tree order (the rocket's iteration order: the rocket is 0, a
  component comes before its children; a hidden component and those of an inactive stage are not drawn), with "tree"
  (that index), "class" (Java's class name), "name", "parts", "instances", "face" (a fin set's) and "motor" (a motor
  mount's drawn motor).
- "parts": `partitionComponentMesh()`'s: one PRIMARY part, the whole mesh, or, when the component's inside appearance
  is separate (`InsideColorComponentHandler.isSeparateInsideOutside()`), a PRIMARY part and a SECONDARY one (the
  triangles of the surfaces INSIDE and RIGHT, and with `isEdgesSameAsInside()` also FORE, AFT and EDGE); a part without
  triangles is dropped. Both parts have the component mesh's vertices, but a fin set's SECONDARY part has a copy with
  u replaced by 1.0f - u on the RIGHT vertices. Each part is a digest (below) with its "role".
- "instances": one per instance context, in Java's order: "model", the model matrix's 16 floats in column-major order
  (JOML's `get(float[])`, OpenGL's order: m00 m01 m02 m03 m10 ...), and "worldAabb", the world bounds (min x, y, z,
  max x, y, z) JOML's `transformAab()` gives for the mesh's bounds under it. Every part of an instance has its matrix.
- "motor": "manufacturer", "designation", "digest" (the `ThrustCurveMotor`'s, by which QtRocket's motor database finds
  it), "length" and "diameter" (the floats `MotorGenerator` reads), "mesh" (its digest: one mesh per mount) and
  "instances" (one per instance of the mount).
- "face": a fin set's faces, by their invariants (below).

A digest (`MeshDigest.java`; the C++ reader's `computeMeshDigest()` computes the same):

- "vertices" and "triangles": the counts (every vertex, referenced or not; every triangle but a fin set's face
  triangles, which "face" counts: JTS and QtRocket's ear clipper triangulate the faces differently, and differ in
  number where an outline repeats a point, below).
- "bounds": the mesh's (min x, y, z, max x, y, z over every vertex; 0 for an empty mesh).
- "indexHash": FNV-1a of 64 bits (offset basis 0xcbf29ce484222325, prime 0x100000001b3) over the four bytes of each
  index, least significant first, of every triangle in order but a fin set's face triangles (below), as 16 lowercase
  hexadecimal digits: the index list but the faces, exactly.
- "surfaces": for each surface id with a vertex or a triangle, by name (OUTSIDE 0, INSIDE 1, FORE 2, AFT 3, RIGHT 4,
  EDGE 5): "vertices" (how many vertices have it), "sumPosition", "sumNormal" and "sumUv" (their sums in double, the
  floats added in vertex order), and over the triangles of that surface but a fin set's face triangles (a triangle's
  surface is its vertices', which every triangle's three share: checked) "triangles", "area" (the sum of |c| / 2),
  "orientedArea" (the sum of c / 2), "degenerate" (|c| < 1e-14 m^2) and "flipped" (the others whose c . (na + nb + nc)
  is negative), c = (b - a) x (c - a) of a triangle (a, b, c), every difference and product in double from the floats,
  c = (aby acz - abz acy, abz acx - abx acz, abx acy - aby acx), the normals' sum (na + nb) + nc in double; and, only
  where it is not 0, "fragile": how many of those triangles a move of their coordinates by one ulp could classify
  otherwise ("Margins" below), by which "degenerate" and "flipped" may each differ in QtRocket's mesh.
- "samples": eight vertices, those at the indices floor(i (n - 1) / 7) for i = 0 to 7 (every vertex of a mesh of at most
  eight), each [index, x, y, z, nx, ny, nz, u, v, surface].

A fin set's faces (`FinSetGenerator.createShapeMesh()`: the outline's n points, `generateContinuousFinAndTabShape()`,
are the front face's vertices 0 to n - 1 at z = +t/2 and the back face's n to 2n - 1 at z = -t/2; a face triangle has
three indices below 2n, the front face's below n) are triangulated by JTS in OpenRocket and by QtRocket's own ear
clipper (O-M6-13), whose triangles differ: "face" holds what any triangulation of the outline shares, "points" (n),
"welded" (the points FinSetGenerator welds for JTS: the distinct keys (Math.round(x / 1e-6), Math.round(y / 1e-6)) of
the outline's doubles, Java's Math.round being floor(v + 0.5)), "triangles" (JTS's front triangles, its degenerate ones
too), "area" (the sum of the front triangles' signed areas, the z of c / 2), "clockwise" and "degenerate" (front
triangles of negative z, and of |z| < 1e-14), and "perimeter" (the closed outline through the front face's vertices 0
to n - 1, in x and y, in double); the back face's k-th triangle is (a + n, c + n, b + n) of the front's (a, b, c)
(checked). The front triangles that are not degenerate number "welded" - 2 (any triangulation of the welded outline),
or none for an outline without area (bug 105's), which the probe checks on every face. JTS triangulates the distinct
doubles, not the welded points: where an outline repeats a point within the weld but not exactly ("Two stage high
power rocket"'s trapezoidal fin sets, trees 22 and 49: 9 points, 8 distinct doubles, 6 welded), JTS makes 6
triangles, 2 of them degenerate once their corners are mapped to the welded indices; QtRocket's ear clipper of the
welded outline makes 4, none degenerate.

The numbers: a float is written as the shortest decimal that reads back as the same float both directly and through a
double (what nlohmann::json and a cast to float do: nine significant digits at most, more where the double would cross
the middle between two floats, which no value needs today), 0 for both zeros; a double (the sums, areas and the
perimeter) with eight significant digits; a NaN as the string "NaN" (some normals of the fins on a body tube of radius
0: "Pods--airframes and winglets"' horizontal stabilizer, the end-plate test rocket's end plates and the Alpha III with
pods' fins, on vertices that only degenerate triangles use; QtRocket's normalization of a zero vector gives a NaN
too); plain decimals for exponents -4 to 6, else one digit, a point and "e" (`1.5e-7`). Every object's keys
are sorted.

### Java's values beside QtRocket's

Every value is QtRocket's. The key "java" is reserved: an object holding a key K whose value a fix changes also holds
"java": {K: Java's value}, null where Java has no K (a key QtRocket has and Java has not: a surface a fix creates, the
snapshot of the case whose building fails in Java), Java's value where QtRocket has no K (bug 107's motor, bug 105's
"error"). The lists of lists ("samples", a dump's "vertices") and a dump's "indices" are compared element by element:
"java": {K: {"<i>": Java's element i}}, a row (a sample, a dumped vertex) with null where Java's value is QtRocket's.
Each file's "toolFixes" lists, per fix ("bug" or "decision"), the JSON pointers (RFC 6901) of the values it changes:
"/qualities/HIGH/components/2/parts/0/surfaces/OUTSIDE/sumNormal", ".../samples/3". The generator (`shared/annotated_json.py`) attributes them with
the single-fix snapshots: a fix changes a value where its own snapshot differs from Java's there (where no single fix
does, to every fix whose snapshot changes that component; no value needs it today). The C++ reader checks that every
entry has its "java" and every "java" its entry.

### QtRocket's fixes

`fixes.py` holds each fix as exact edits of OpenRocket's sources at the goldens' commit (the text an edit replaces must
occur exactly once), behind a switch: the edit is the rule, and run 2's generators make its "on" branch. Each fix
documented where QtRocket makes it names "OpenRocket bug <n>".

- 104, tube fins (`RocketMeshBuilder.java:462`). OpenRocket draws a tube fin set's tube with its axis at the body
  radius (`TubeFinSet.getInstanceOffsets()`), half inside the body; the 2D figure puts the axis at the body radius plus
  the tube's outer radius (`TubeFinSetShapes.java:40`). QtRocket draws it where the 2D figure does: the model matrix of
  each instance of a `TubeFinSet` is post-multiplied by a translation of (0, (float) `getOuterRadius()`, 0) in mesh
  space (JOML's `translate(x, y, z)`, after the scale to world units): T(position) Rx(-ax) Ry(-ay) Rz(-az) S(20)
  T(0, r, 0). Its values: the instances' "model" and "worldAabb" ("Tube fin rocket", legacy v1.7's tube fins, the case
  `tube-fins`).
- 105, a fin set of height 0 (`FinSetGenerator.java:1036`). The Height spinner allows 0
  (`TrapezoidFinSetConfig.java:110`); the outline then has no area, JTS throws `IllegalStateException` "Unable to find a
  convex corner", `RocketMeshBuilder.java:263-266` makes it a `BugException`, and the whole 3D view fails with a bug
  report. QtRocket's ear clipper gives such an outline (no strictly convex corner: every point on one line) no face
  triangles instead of failing, and everything else of the fin set is built as for any outline (its edge bands, its
  root and their connections: a thin strip along the body, where the 2D figure draws the degenerate outline as a line),
  every other component as ever. Decided from the Java (only the triangulation fails; the rest of
  `createShapeMesh()` does not depend on it) and the 2D figure (which draws the fin set). Its values: the case
  `trapezoid-fins-height-zero`, whose Java snapshot is {"error": ...}.
- 106, off-axis mass objects (`MassObjectGenerator.java:57`). OpenRocket bakes a mass object's radial offset into its
  mesh as (r cos d, r sin d) in mesh space, which is OpenRocket's frame with z negated: the object is drawn mirrored to
  (r cos d, -r sin d), where `MassObject.java:192-193` and the 2D figure put it at (r cos d, r sin d). QtRocket:
  zOffset = -(float) (getRadialPosition() * Math.sin(getRadialDirection())), yOffset unchanged. No design has one; the
  case `mass-component-off-axis`.
- 107, a motor in a mount that is no motor mount (`RocketMeshBuilder.java:285`). OpenRocket draws the motor of every
  `MotorMount` that has one in the configuration, also when its "This component is a motor mount" box is unticked
  (`setMotorMount(false)` keeps the configurations); the 2D figure draws `getActiveMotors()`, which asks
  `isMotorMount()`, and the simulation flies none. QtRocket makes the motor mesh, and with it the mount's motor
  instances, only when `isMotorMount()`. Its values: the component's "motor" (absent in QtRocket's) and the totals;
  the case `inner-tube-motor-unticked`.
- 108, canted fins (`RocketMeshBuilder.java:462`). OpenRocket draws canted fins uncanted: the model matrix has the
  instance's rotation alone, while `FinSet.getInstanceOffsets()` moves the fin's origin as the cant about the mid-chord
  moves it and the 2D figure composes the instance's transformation with `getCantRotation()`
  (`FinSetShapes.java:38-40`). QtRocket post-multiplies the model matrix of each instance of a `FinSet` by JOML's
  `rotateY(-(float) getCantAngle())` (a rotation about OpenRocket's y by the cant is one about mesh y by minus the cant,
  mesh space negating z). Its values: the instances' "model" and "worldAabb" (the simulation extension and scripting
  examples and their legacy twins, v1.0 and v1.4's roll-stabilized designs, the case `trapezoid-fins-canted`).
- 109, the walls' normals (`TubeGenerator.java:390, 397`). OpenRocket's wall normals carry the profile's slope with the
  wrong sign, normalize(+slope, cos, sin) outside and normalize(-slope, -cos, -sin) inside, where the outward normal of
  r(x) is (-dr/dx, cos, sin): nose cones and transitions are lit as if mirrored front to back. QtRocket: outside
  normalize(-avgOuterSlope, cos, sin), inside normalize(avgInnerSlope, -cos, -sin) (exactly Java's normalized normal
  with its x negated; the straight tubes have no slope). Its values: the OUTSIDE and INSIDE "sumNormal", "flipped" and
  the samples of every nose cone and transition.
- 110, the aft cap of a filled profile (`TubeGenerator.java:448`). OpenRocket makes it as a fore cap (normal -x, the
  fore winding, surface FORE, at x = +L/2): from behind, the aft end of a filled body tube, nose cone or transition
  without an aft shoulder looks open. QtRocket passes isFore = false: normal (+1, 0, 0), surface AFT, the triangles
  (centre, ring i, ring i + 1); positions and UVs as Java's. Its values: the FORE and AFT surfaces, the index hash and
  the samples (legacy v1.6's boosted dart; the cases `body-tube-filled`, `transition-ogive-zero-filled-shoulder` and
  `transition-boattail-filled`).
- 111, a fin's root patch (`FinSetGenerator.java:692`). The patch is the fin's bottom face, following the body's surface;
  OpenRocket gives it the body's outward normal normalize(0, y_drop + r, z), into the fin, against its winding. QtRocket:
  normalize(0, -(y_drop + r), -z); every normal derived from it follows (the root-to-root zipper quads whose cross product
  vanishes take the normalized sum of two of them, `FinSetGenerator.java:903-907`). Its values: the EDGE surface of every
  fin set with a root segment (a fin set with a tab has none: its root runs through the tab's points).
- 112, a shoulder's inner step (`TubeGenerator.java:242`). The plate joining a hollow profile's inside to its shoulder's
  (surface INSIDE) has the normal (+1, 0, 0) at the fore end and (-1, 0, 0) at the aft end whatever its winding, which
  faces the other way whenever the shoulder's inner radius exceeds the profile's (most nose cones). QtRocket:
  ((isFore == (tubeInnerR >= shoulderInnerR)) ? 1 : -1, 0, 0), Java's normal where the shoulder's inner radius is at most
  the profile's.
- 113, the motor's nozzle cone (`MotorGenerator.java:207`). OpenRocket's normal (r x a) x r keeps the axial part of the
  direction a to the apex alone: (-1, 0, 0) on every ring of the recessed cone, against its winding. QtRocket:
  normalize(ringRadius, toApex.x cos, toApex.x sin), toApex = apex - p as Java computes it (its x is negative): the
  cone's own normal, aft and towards the axis.
- 114, the annulus under a rail button's flange (`RailButtonGenerator.java:131`): wound to face down, with the normal
  (0, 1, 0) of the annulus above the base. QtRocket: (0, reversedWinding ? -1 : 1, 0).
- O-M6-13, the order of the fin's root segments (`FinSetGenerator.java:562`), a decision, not a bug: OpenRocket connects
  them in the order of a `HashMap<Integer, CurvedRootInfo>`, ascending for 88 of the 90 fin sets of the designs, while
  the elliptical fins of legacy v1.0 and v1.4's roll-stabilized designs (keys 31 to 54 in a table of 32 buckets) take
  32 to 54, then 31: only the order of the appended vertices and triangles differs. QtRocket connects them in
  ascending order (a `TreeMap` in the copy).

In the tables, 251,890 triangles of OpenRocket's meshes face against their normals (bugs 109-114); with QtRocket's
fixes 22 do, which OpenRocket draws so too and no fix is decided for (below).

### The cases

`cases.txt` (its head says the format) lists designs of one component of interest, built with OpenRocket's classes from
lines of setters (run 2 builds them with QtRocket's setters of the same names, `cases.json`'s "inputs" holding the
lines: "kind", "quality", "stages" (each {"active"}: the case's first stage, then one per line "stage"), and
"components", each with "stage" (its stage's index), "depth", "class", "properties" (the name and value texts in
order), "recorded" and "dumped"; a primitive's "generator" and "arguments"), so that every generator is dumped, the
branches of the generators that no design takes are dumped or recorded as far as Milestone 6's reviews found them (a
rail button without its base, its flange, its inner cylinder or its step; the transitions POWER of parameter 1 and
PARABOLIC of parameter 0, straight cones of two rings as CONICAL, and HAACK; a fore shoulder on a curved hollow
transition, whose inner wall's offset falls on the profile's point 7; a tube partitioned with its edges as the inside;
the carets at every quality), each fix shows on a component of its own, and a hidden component (a mount with its
motor, a fin set) and an inactive stage are left out. Not every branch is pinned: one no case or design takes is no
pin. A component marked `*` is recorded (its snapshot's record, as a design's) and dumped: "result" is {"components",
"dumps", "totals"}, a dump {"tree", "role", "vertices": [[x, y, z, nx, ny, nz, u, v, surface]...], "indices"} for
each part (no dumped case has two) and "MOTOR" for its motor; one marked `+` is recorded alone (a placement, a
partition, a fix that moves a whole mesh, a profile's ring count, of a generator another case dumps). A recorded
component the snapshot does not draw is absent from "components"; "totals" counts every component the case's
snapshot draws, as a design's. A primitive (the CG and CP carets at LOW, MEDIUM and HIGH, the camera's point of
interest, the origin axes' arrow `createArrowMesh(0.8, 0.01, 0.2, 0.04)`, a whole sphere `SphereGenerator.create(0.5,
16, 8)`) has "result" {"mesh", "dump"}. The cases are at LOW but the freeform fin set's, at MEDIUM (`FinSetGenerator`
makes no fillet at LOW). The whole family is 4.2 MB: 2.5 MB of designs (the sixteen examples' files, of three
qualities, are 1.65 MB of them), 1.7 MB of cases (the three curved 31-point profiles, a hollow nose cone, a filled
boattail and the hollow transition with its fore shoulder, are 0.75 MB of them: a curved profile has 31 rings whatever
the quality). With `figure3d-materials` (1.5 MB) and `figure3d-scene` (1.3 MB) Milestone 6's pins are 7.1 MB, above
the plan's 3-4 MB: the examples at three qualities and the dumped curved profiles, which run 2's generators are
compared with vertex by vertex, are the most of it; trimming them would leave a branch to a digest alone.

### Tolerances (O-M6-12) and the fin faces

Counts, indices (the index hash), surface ids and the samples' indices are exact. A position is compared within 1e-6 m
in mesh space (metres; world space is WORLD_SCALE = 20 times it: the world bounds within 2e-5), a normal and texture
coordinates within 1e-5, a model matrix's entries within 1e-5, a sum (and an area) within 1e-5 max(1, |s|); a NaN only
with a NaN. Bit-exact pins are impossible: Java's `Math.sin`, `cos`, `pow` and `acos` and the C libraries differ in the
last bits, which the floats mostly but not always absorb.

The fin faces are compared by their invariants (O-M6-12, O-M6-13), as OpenRocket's own
`FinSetGeneratorTest.concaveFinFaceMatchesPlanformArea` checks them: the number of front triangles that are not
degenerate exactly ("welded" - 2, the pin's "triangles" - "degenerate": JTS's degenerate triangles of a repeated point
are left out, and QtRocket's ear clipper of the welded outline makes none, which the check refuses), each
counter-clockwise (positive z of c) and inside the outline, the back face mirroring the front, and their area within a
tolerance derived from the position tolerance: each coordinate within e moves a vertex by at most e sqrt(2) in x and
y, and moving each vertex of a simple polygon by at most d moves its area by at most P d + n d^2 (the derivative of
the shoelace sum by a vertex is half the vector between its neighbours, whose lengths sum to the perimeter P), so
|A - A_pin| <= sqrt(2) P 1e-6 + 2 n 1e-12, plus the pin's rounding (1e-8 relative, which also covers the sums'). OpenRocket's test's 1e-8, the scout's "1e-8 or relative 1e-9", holds
only where the face's vertices are bit-identical to Java's: they are the outline's doubles cast to float, which
QtRocket's core computes with Java's arithmetic, but the outline of an elliptical fin set (cos, sin) and the root on a
curved parent (the shapes' radii through pow, sqrt, cos) go through libm, whose last bit can move a float by an ulp.
Where they are bit-identical (straight outlines on body tubes), two triangulations' areas agree to about 1e-16
relatively, far inside the tolerance.

### Margins

The digests' classifications (degenerate, flipped) depend on the last bits of a position where a triangle lies near
their thresholds. The generator checks that no triangle's |c| comes within ten times of the threshold 1e-14 (no
degenerate one's reaches 1e-15, no other's falls to 1e-13; today 7.8e-16 and 3.0e-13, the latter a sliver of the
fillet's caps), no nonzero cosine between a triangle's winding normal and its normals' sum falls to 1e-4 (today
1.1e-3), and no triangle's normals sum to zero or NaN. These margins are absolute: they do not bound how far a move of
a vertex by one ulp changes |c|, which grows with the triangle's edges and coordinates (an elliptical fin's degenerate
triangle of legacy v1.0 and v1.4's roll-stabilized designs, |c| 7.8e-16 with an edge of 4.3e-4 m, can reach 1e-12 when
a coordinate moves by an ulp, and the elliptical outline goes through libm). So each digest counts per surface the
triangles whose classification such a move could change ("fragile", written where it is not 0): every coordinate that
is not 0 moving by one ulp of itself (Java's `Math.ulp` of the float) and a coordinate of 0 staying 0, the edges e1 = b
- a and e2 = c - a move by at most d1 = |da| + |db| and d2 = |da| + |dc| per axis, and each component of c, e.g. its x,
by at most d1y |e2z| + d1z |e2y| + |e1y| d2z + |e1z| d2y + d1y d2z + d1z d2y; the bound u is the length of the three
(0 for a triangle with two vertices at the same place, which stay together: computed alike, they move alike). A
degenerate triangle is fragile when |c| + u reaches 1e-14, another when |c| - u falls below it or when |c . n| <= u
|n| (n its normals' sum; a dot product of exactly 0, below, is not fragile). `MeshDigest.ulpBound()` and the checks'
`computeMeshDigest()` compute it alike, every operation in double in that order. The checks let a surface's
"degenerate" and "flipped" each differ from the pin's by its "fragile" (452 triangles over the committed tables: 376
on the insides of nose cones and transitions, the others on fin sets' faces and edges). "margins" in `index.json` records the values, how many triangles were fragile ("fragileTriangles")
and how often the digests of every snapshot the probe built (Java's, QtRocket's and each fix's) met a triangle lying
exactly in its normals' plane (7,980: the root patches of fins on a body tube of radius 0, the "phantom" tube of a pod
set by which OpenRocket places end plates and stabilizers, whose normals are (0, 0, +-1) on a flat patch: c . n is
exactly 0 in both languages, and they are not flipped) and a vertex with a NaN normal (4,320).

### What QtRocket draws as OpenRocket does

Left as OpenRocket draws them (no bug number; candidates for the user's decision): the NaN normals above (a fin on a
parent of radius 0 at its root); a rail button without a screw has no top (its flange is a filled cylinder without
caps, `RailButtonGenerator.java:117`; the screw's underside disk closes it, wound to face +y with the normal -y,
`RailButtonGenerator.java:184-201`, under the head: the case `rail-button-screw`'s 18 flipped triangles); two
triangles each of the surfaces OUTSIDE and RIGHT of "Freeform Fin Set.8" of legacy v1.8's logo rocket face against
their normals;
the filled caps' texture coordinates in metres (`TubeGenerator.java:543-545`); `FinSetGenerator.java:101-102` starts the
outline's maximum x and y at `Float.MIN_VALUE` (the smallest positive subnormal, 1.4e-45, not C++'s
`std::numeric_limits<float>::min()`); the unreferenced vertices (an uncapped shoulder's ring cap) and the degenerate
triangles (nose tips, clamped insides, the zippers), which the counts include.

## figure3d-materials

The family pins the materials of OpenRocket's 3D view (Milestone 6, plan 13.1 and 13.3 "Materials and textures";
decisions O-M6-11, O-M6-12, O-M6-15 and O-M6-17): for each object of the scene, the material `AppearanceFactory`
makes of its appearance and, in each of the three display modes ("3D Finished" FINISHED, "3D Unfinished"
UNFINISHED, "3D Figure" XRAY), what `DefaultMaterialBinder.bind()` binds and how `GeometryPass` draws it, as QtRocket
binds and draws it: OpenRocket's, but where QtRocket fixes one of OpenRocket's bugs 115-117, whose values the tables
hold beside QtRocket's. Run 2's material model (`QtRocket/figure3d/`: Material3D, MaterialBinding, TransparencyPolicy,
the frame plan) is compared with it.

### The files

`tests/data/goldens/gui/figure3d-materials/` holds three kinds of JSON document, each with "schema", "schemaVersion"
(1), "generator" and "openrocket" ("commit"), one file per design as `figure3d-meshes` (a family of 1.5 MB: a file
per design keeps a design's change to its file, and run 2 compares design by design):

- `index.json` ("figure3d-materials-index"): "designs", the 66 designs of `OpenDesignsExitGolden` in `designs.py`'s
  order, each with "design", "kind", "file" and "pins", its document; an example's re-save whose values are its
  example's to the last character names the example's file and has "sameAs" (four do: the others name decal images
  their documents lack, below); "classDefaults", "motorDefaults" and "constants" (below); "toolFixes", every fix with
  "bug", "source", "java", "qtrocket", "rule" and "files"; "stats", the decals of the designs' own appearances by edge
  mode ("edgeModes") and the images whose bytes could not be read ("missingImages", "<design>: <name> (<exception>)").
- `<design>.json` ("figure3d-materials"): "design", "kind", "file", "configuration" (the selected flight
  configuration's id), "objects" and "toolFixes".
- `cases.json` ("figure3d-materials-cases"): "cases", in `cases.txt`'s order, each with "name", "inputs" ("design",
  "about", "steps") and "records", and "toolFixes".

### An object

The scene's objects are those of `RocketMeshBuilder.buildSnapshot()` (at HIGH; the parts do not depend on the
quality), one per material, in tree order (`figure3d-meshes`' index, the rocket 0): a component's parts, PRIMARY,
then SECONDARY where its inside appearance is separate and its mesh has inside triangles (the partition of
`figure3d-meshes`), then the mount's motor, MOTOR. Each has "tree", "class", "name" (the component's; a motor's its
mount's), "role", "instances" (the scene objects sharing the material: the component's instances, or the motor's),
"motor" (a MOTOR's "manufacturer", "designation" and "digest"), "material" and "modes" (FINISHED, UNFINISHED and XRAY;
a case's record only the modes its step names). `RocketMeshBuilder.prepareSnapshotObjects()` makes one material per
part and role (one per motor instance, all alike: one here). No design draws a motor in a mount that is no motor mount
(QtRocket's fix of bug 107 removes such a motor; the probe refuses one).

"material", `Appearance3D` (QtRocket's Material3D), of the role's appearance (`ComponentAppearancesSnapshot
.forRole()`: the component's appearance or its class's default; the SECONDARY role's the inside appearance or the
class's default) or the motor's (`DefaultAppearance.getDefaultAppearance(Motor)` with shine 0): "color" (the paint in
linear light, `ColorUtils.srgbToLinear()` of the paint's channels / 255f: floats through `Math.pow`), "opacity" (the
paint's alpha / 255f), "shine", "roughness" (the finish's `(size - 0.5e-6) / (500e-6 - 0.5e-6)` clamped to 0..1 for
an external component, else 0), "opacityAffectsTexture", "style" (TEXTURED when the decal's image loaded, else
SOLID), "texture" ("source": "document" or "builtin", "name": the image's, "edgeMode": the decal's REPEAT, MIRROR,
CLAMP or STICKER, "scaleFromTop": false for a fin set, "transform": `TextureTransform.getTransformMatrix()`, 16
floats in column-major order) and "missingImage" (the image of a decal whose bytes could not be read: no texture,
SOLID, as OpenRocket's loader gives none, `AppearanceFactory.java:230-237`). The images load as OpenRocket's loader
reads them (`DecalImage.getBytes()`, at least one byte), never decoded: every image the designs hold is a PNG, JPEG
or GIF that OpenRocket's STB and Qt's image readers decode (the M6 rendering scout's `run-images.txt`). The 22
re-saves and legacy designs that name images their file does not hold (12 example re-saves, plain XML from the golden
harness, and 10 legacy re-saves) draw those decals SOLID, as OpenRocket does.

### A binding

A mode's binding, what the binder sets (`MainShaderUniforms`) for the object: "color" (objectColor), "specular"
(materialSpecular), "style" (renderStyle), "shine", "roughnessScale" and "roughnessStrength"
(`GraphicsQualitySettings.getRoughnessFrequency()` and `getRoughnessStrength()` of the material's roughness at the
quality: HIGH for the designs), "opacityAffectsTexture" (textureOpacityAffectsAlpha), "opacity" (the effective
opacity, `TransparencyPolicy.getEffectiveOpacity()`), "xray" (xrayMode), "texture" when hasTexture is set ("source",
"name", "wrap" of S and T alike: REPEAT, MIRRORED_REPEAT, CLAMP_TO_EDGE or CLAMP_TO_BORDER, "border" with
CLAMP_TO_BORDER, "transform", the bound textureTransformMatrix) and "draws". The rules (`DefaultMaterialBinder.java:
47-130`, `TransparencyPolicy.java`), which `Figure3DMaterialPinsGolden.EveryBindingFollowsTheRules` checks on every
binding:

- FINISHED: the material's colour, shine, style, opacityAffectsTexture, texture and transform; specular (1, 1, 1);
  the opacity the material's.
- UNFINISHED: the class's default material ("classDefaults"' "unfinished", `AppearanceFactory.createDefaultFrom()`)
  for colour, specular (shine, shine, shine), style, shine, opacityAffectsTexture, texture, transform and wrap; the
  roughness and the opacity still the object's own material's (OpenRocket's quirk, kept), but a body tube's 0.2.
- XRAY: the colour the figure colour (the component's own, else its class's default from the preferences:
  "classDefaults"' "figureLinear" at the default preferences) in linear light; specular max(colour, 0.9) *
  max(shine, 0.15) per channel; SOLID, no texture; the shine the material's; the x-ray flag and the opacity 0.1 for a
  body tube and a transition that is no nose cone ("figureTransparent"), else 1.

"draws", `GeometryPass`'s (`GeometryPass.java:66-143, 202-240`; no rocket object renders on top), each "pass",
"cull" and "hideInnerSurfaces" (the uniform's final value): OPAQUE (the opaque pass) for an object of opacity 1;
OPAQUE_TEXELS (the opaque texels' pass, `TransparencyOutputMode.OPAQUE_TEXTURE_FRAGMENTS`) for a transparent one
that may hold opaque texels (`mayProduceOpaqueTextureFragments()`: UNFINISHED, or FINISHED textured with a texture
the opacity does not affect; never XRAY); TRANSPARENT (both passes of the weighted blended transparency) for a
transparent one. A draw culls back faces as the frame does (`RealisticRenderer.prepareFrameGLState()`: not in XRAY),
but the transparent and texel draws of a body shell (`isTransparentBodyComponent()`: a body tube or a transition, a
nose cone too) cull nothing and hide the inside surfaces unless the role is SECONDARY.

"classDefaults", for each of the 18 classes the 3D view draws: "unfinished" (`createDefaultFrom()`), "finished" (the
material of a new component of the class: its class's default with its default finish), "figureColor" (r, g, b, a of
the light theme's default colour, QtRocket's `Preferences::getDefaultColor()` at its defaults), "figureLinear",
"figureTransparent" and "bodyShell". "motorDefaults": the material of a motor of each manufacturer
`DefaultAppearance` knows (Estes, AeroTech, Klima) and of another (Cesaroni Technology: the reusable texture).
"constants": what every binding shares, checked by the probe: "quality" (HIGH), "backfaceCulling" (true),
"renderInternalSurfaces" (true: the binder's hideInnerSurfaces is false), "xrayOpacity" (0.1),
"unfinishedBodyTubeOpacity" (0.2), "minFilter" (LINEAR_MIPMAP_LINEAR) and "magFilter" (NEAREST) of every bound
texture.

The numbers are `figure3d-meshes`' (`shared/probe/CanonicalJson.java`): floats in their shortest decimal that reads
back through a double, every object's keys sorted. Java's values stand beside QtRocket's as in `figure3d-meshes`
("Java's values beside QtRocket's", `shared/annotated_json.py`): a draw list of another length is Java's whole, a
draw of another pass by its keys.

### QtRocket's fixes

`fixes.py` copies `DefaultMaterialBinder.java` and `TransparencyPolicy.java` into the package
`probe.fixedmaterials`, applies the probe's instruments (the binder's GL calls replaced by `BindRecorder`'s, its
uniforms by `ProbeUniforms`, the unfinished mode's class defaults made by the probe, a hook that empties the static
colour cache before each variant: no value changes) and then each fix as exact edits behind its switch. The edit is
the rule; run 2's material model makes its "on" branch, and each fix documented where QtRocket makes it names
"OpenRocket bug <n>".

- 115, "Repeat & Mirror" and "Sticker" (`AppearanceFactory.java:231-235`, `DefaultMaterialBinder.java:117-121`).
  OpenRocket's `Appearance3D` knows two texture modes, REPEAT for "Repeat" and STRETCH for any other edge mode, and
  wraps STRETCH as GL_CLAMP_TO_EDGE: MIRROR and STICKER are drawn as "Clamp Edge Pixels" (OpenRocket's renderer
  before 710b8c896 wrapped them as GL_MIRRORED_REPEAT and GL_CLAMP_TO_BORDER). QtRocket's material keeps the decal's
  edge mode and the bound wrap follows it: REPEAT -> REPEAT, MIRROR -> MIRRORED_REPEAT, CLAMP -> CLAMP_TO_EDGE,
  STICKER -> CLAMP_TO_BORDER with the border colour (0, 0, 0, 0), transparent, so that the paint shows outside the
  image. The wrap is the bound material's (the class default's, always REPEAT, in UNFINISHED). Its values: the
  stickers of the simulation extension and scripting examples and of "Tube fin rocket", the case `decal-mirror`
  (every MIRROR decal of the designs names an image its document lacks).
- 116, motors (`RocketMeshBuilder.java:163-167`, `DefaultMaterialBinder.java:55-62, 104-105`,
  `TransparencyPolicy.java:27-29`, `GeometryPass.java:114-117, 203`). A motor's scene object belongs to its mount
  (`getRocketComponent()`, for selection) and draws the motor's own material, but the mode rules read the mount: in
  UNFINISHED the motor is drawn as the mount class's default (an Estes motor in an inner tube as spiral-wound tube)
  and, in a body tube, at opacity 0.2; in XRAY a motor in a body tube or a transition at 0.1, with the x-ray flag.
  QtRocket's rules read the component whose appearance the object draws (`getAppearanceSourceComponent()`), which a
  motor has none of: a motor is never x-ray transparent or a body shell, its effective opacity is its material's (1)
  in every mode, and in UNFINISHED its material is its own (the unfinished branch with the motor's material: colour,
  specular (shine, shine, shine) = 0, style, shine, texture, transform, wrap). Its XRAY colour stays its mount's
  figure colour, as in OpenRocket (decided here: "3D Figure" draws an object in the figure colour of the component it
  belongs to, and a motor belongs to its mount; it has no figure colour of its own, and its paint, 1/255 grey under
  its texture, would draw it black). Its values: every motor's UNFINISHED binding and, in a body tube or transition,
  its XRAY one (the 50 designs with a motor; the cases `decal-mirror` and `translucent-paints`).
- 117, the x-ray default colour (`DefaultMaterialBinder.java:39, 132-141`). OpenRocket keeps each class's default
  colour in a static map for the process: after "Save as default style" (`AppearancePanel.java:370-383`: the
  component's colour becomes its class's default and the component's is cleared) or "Reset all preferences", the 2D
  figure shows the new default and "3D Figure" the old one until OpenRocket restarts. QtRocket reads the default
  colour from the preferences each time it binds. Its values: the case `save-as-default-style`'s record "saved".

### The cases

`cases.txt` (its head says the format) changes a design by a few steps and records its scene between them: the
"inputs" hold the steps as the probe ran them ("op" and its arguments: "record" "label", "quality", "modes";
"setColor" "tree", "color" or null; "setDefaultColor" "class", "color"; "setPaint" "tree", "color";
"setOpacityAffectsTexture" "tree", "value"; "setDecalEdgeMode" "tree", "edgeMode"; "setSeparateInside" "tree", "value";
"setInsidePaint" "tree", "color" or null; "setVisible" "tree", "value"; a colour r, g, b, a of 0 to 255), which run 2
replays with QtRocket's setters (an appearance changed keeps its other values; "setDefaultColor" is
`Preferences::setDefaultColor()` under the class's simple name, and the preferences are back at their defaults after
the case; "setSeparateInside" the component's `InsideColorComponentHandler::setSeparateInsideOutside()`;
"setInsidePaint" its inside appearance `Appearance(paint, 0.0)` (shine 0, no decal), or none for null, whose part then
takes DefaultAppearance's material; "setVisible" `RocketComponent::setVisible()`), one binder for the whole case.
Each "records" entry has its step's "label" and the scene's "objects". The cases: `save-as-default-style` (bug 117),
`decal-mirror` (bug 115 on a body tube and a fin set), `translucent-paints` (translucent paints in FINISHED: no design
has one), `qualities` (the roughness at LOW and MEDIUM), `fin-set-inside` (a fin set's separate inside appearance, its
SECONDARY object, the right side, whose texture is not scaled from the top: first DefaultAppearance's, then a blue
paint; no design separates a fin set's inside) and `hidden-component` (a hidden nose cone is no object).

### Tolerances (O-M6-12)

Names, flags, counts, the draws and their order are exact. A material's or a binding's float v (colours, shine,
opacity, roughness and its scale and strength) is compared within 1e-5 max(1, |v|), a texture transform's entries
within 1e-5 (a fin set's goes through the float sine of `(float) Math.PI`, 8.74e-8, which another sine may give
otherwise; a colour goes through `Math.pow`). `Figure3DMaterialPinChecks.h` compares a record with QtRocket's values
so.

### What QtRocket binds as OpenRocket does

Kept (no bug number): UNFINISHED uses the object's own material's roughness and opacity (a translucent paint stays
translucent in UNFINISHED, and the opaque texels' pass draws it); the shadows (off by default, run 4) use the
material's opacity, not the effective one; a nose cone stays opaque in XRAY; the textured defaults' paint is 1/255
grey (`DefaultAppearance.java:42-52`), which the texture's own colour covers; a decal whose image cannot be read draws
nothing of it (SOLID).

## figure3d-scene

The family pins the camera, the input and the picks of OpenRocket's 3D design view (Milestone 6, plan 13.1 and 13.3
"Camera and input" and "Selection"; decisions O-M6-11, O-M6-12 and O-M6-20) as QtRocket shows them: OpenRocket's, but
the picks are made on the meshes of `figure3d-meshes`, with QtRocket's fixes of OpenRocket's bugs 104-114, whose picks
the tables hold beside QtRocket's. Run 2's camera, controller, rocket rotation, input and picker (`QtRocket/figure3d/`:
Camera, CameraController, ViewportDimensions, RocketRotation, SceneInput, ScenePicker) are compared with it.

### The files

`tests/data/goldens/gui/figure3d-scene/` holds three kinds of JSON document, each with "schema", "schemaVersion" (1),
"generator" and "openrocket" ("commit"), one file per design as `figure3d-meshes` (a family of 1.3 MB):

- `index.json` ("figure3d-scene-index"): "designs", the 66 designs of `OpenDesignsExitGolden` in `designs.py`'s order,
  each with "design", "kind", "file" and "pins", its document; an example's re-save whose run is its example's to the
  last character (all sixteen) names the example's file and has "sameAs"; "cases" (`cases.json`); "toolFixes", the
  fixes that change a value of the family, each with `figure3d-meshes`' "bug", "source", "java", "qtrocket" and "rule"
  and the "files" whose values it changes; "constants" (what every run shares: "window", "grid" ("columns", "rows",
  "cell"), "codes", "steps", "picked", "rayCells", "sampleMargin", "sampleDepthGap" and "modes", below); "stats"
  ("largestComponentCount", 47 of the 89 codes, and "modesCompared").
- `<design>.json` ("figure3d-scene"): "design", "kind", "file", "configuration" (the selected flight configuration's
  id), the run ("settings", "bounds", "components", "viewport", "steps", "picks") and "toolFixes".
- `cases.json` ("figure3d-scene-cases"): "cases", each with "name", "kind" and "result": the six of `cases.txt` (kind
  "case", with "inputs" as `figure3d-meshes`' `cases.json` holds them, "result" a run), "scaled-1.25" (kind "scaled",
  with "design", "result" its run through every step), "sensitivity-2.5" and "sensitivity-0.3" (kind "sensitivity",
  with "design", "result" its run) and the two scenes of CameraPointOfInterestPassTest (kind "marker"); and
  "toolFixes".

### The scene

`ScenePinsProbe` makes the design view's scene as `Scene3DOrchestrator.create()` and `GLScenePanel.createScene()` do,
without GL: a viewport of 800 x 400 (window and framebuffer alike), a `Camera` of field of view `Math.toRadians(10)`,
the framebuffer's aspect, clipping planes 0.1 and 100 and a free centre of interest; a `RenderingConfiguration` with
the particle effects off and `Figure3DPreferences.applyDefaults()` of the design's preferences and the application's
(every design gets the preferences' defaults, "settings": quality HIGH, "Rotate rocket when dragging" on, the drag
sensitivity 1; none stores 3D settings, and none shows the light visualizers, which would be scene objects); a `Scene`
(its main light `Light.directional(-0.5, -1, -0.5)`); `CameraController.initialize()`; the scene objects of
`RocketMeshBuilder.buildSnapshot()` as `prepareSnapshotObjects()` makes them (each component instance with its model
matrix, then each motor instance, whose component for selection is its mount; the origin axes are never selectable),
with a renderable that draws nothing; `applyRocketRotationToRocketObjects()`; `focusOnRocket()`; a frame. The design
is settled first, as `figure3d-meshes` settles it. A frame is what `Scene3DOrchestrator.update()` does with the input:
`DefaultSceneInputProcessor.processInput()`, then `CameraController.update()` (the camera's `update()`).

"bounds" is `Rocket.getBoundingBox()` (the selected configuration's aerodynamic bounds, metres: min x, y, z, max x, y,
z), which the camera fits; "components", each component a scene object selects, in tree order (`figure3d-meshes`'
index, the rocket 0), with its "tree", "class", "name" and "code"; "viewport", the window's and the framebuffer's
width and height the run started in.

### The steps

The probe drives the scene through these steps (`ScenePinsProbe.steps()`), each consumed by one frame (the drags as
`GLScenePanel`'s mouse handler hands them over past its 5 pixel threshold: `dragJustStarted` and the delta), and
records the camera after each:

1. "initial": the scene made.
2. "rocket-drag": a left drag of (120, 40) pixels; the rocket turns about its pivot (`Scene.orbitRocket()`).
3. "light-drag": a right drag of (80, -40) (`isLightDragging`): the main light turns.
4. "wheel-out": `addScroll(-1, 600, 200)`, a notch towards the user at (600, 200).
5. "wheel-in-3": `addScroll(3, 600, 200)`, three notches away in one frame (one `handleScroll(3, ...)`).
6. "pan": a drag of (50, -30) with `isPanning` (a middle drag, Ctrl+drag or the pan mode).
7. "rocket-drag-zoomed": a left drag of (60, 25) at a zoom above 100 % (the sensitivity's zoom factor), which takes the
   yaw past pi/2 (the roll's direction flips).
8. "zoom-2", 9. "zoom-0.01", 10. "zoom-100": the zoom selector, `setZoomScale()` (the last two past the limits 5 % and
   2000 %).
11. "wheel-in-at-limit": `addScroll(1, 200, 100)` at the nearest distance: neither the distance nor the centre moves.
12. "zoom-to-fit": `resetRocketRotation()`, `resetView()`, `focusOnRocket()` (`resetViewAndFocusOnRocket()`).
13. "camera-orbit": "Rotate rocket when dragging" off, a left drag of (100, 50): the camera orbits.
14. "camera-orbit-pole": a left drag of (-30, 120): the pitch passes pi/2 (no clamp in the design view).
15. "focus-F": `focusOnRocket()`, the F key: the angles stay.
16. "zoom-1.5"; 17. "resize-600x400-unfitted": `Scene3DOrchestrator.resize()` to 600 x 400 while not fitting: the
   aspect alone changes; 18. "zoom-1": fitting again (`|scale - 1| < 0.01`); 19. "resize-400x400": a resize refits.
   A resize keeps the run's display scale: the framebuffer is the window's size times the run's framebuffer over 800 x
   400 (750 x 500 and 500 x 500 in the scaled run).

A step's record: "step", "viewport", the camera's "angleX" (yaw) and "angleY" (pitch), "distance", "fov", "aspect",
"near" and "far" (`getEffectiveNearPlane()`, `getEffectiveFarPlane()`), "minZoom" and "maxZoom" (the zoom limits of the
last fit), "centerOfInterest", "viewOffset", "lookAt" (`getEffectiveLookAt()`), "position", "view" and "projection"
(column-major: JOML's `get(float[])`), the controller's "zoomScale" (`getZoomScale()`), "focusedDistance" and
"fitting" (`isZoomFitting()`), "rotateRocketOnDrag", the scene's "rocketYaw" and "rocketRoll" (`rocketDragYaw`,
`rocketDragRoll`), "rocketTransform" (`getRocketRotationTransform()`: T(pivot) Ry(yaw) Rx(roll) T(-pivot)), "pivot"
(`getRocketRotationPivot()`), "marker" (`CameraPointOfInterestPass.getMarkerPosition()` of the drag mode: the pivot
with "Rotate rocket when dragging", else the look-at target) and "light" (the main light's direction). Every number is
a float of OpenRocket's. `Figure3DScenePinsGolden.EveryCameraFollowsTheRules` and `EveryStepDoesWhatItSays` check the
relations every record keeps (the eye at the look-at target plus the distance along (sin yaw cos pitch, sin pitch, cos
yaw cos pitch); the view matrix taking the eye to the origin and the target to (0, 0, -distance); JOML's perspective;
near = clamp(0.02 d, 0.002, 0.1), far = max(100, 25 d); the zoom scale the fitted distance over the distance, 1 while
fitting; the zoom limits max(0.1, 0.05 f) and max(20 min, 20 f) of the fitted distance f; the rocket transform; the
marker; a unit light) and what each step does.

What the port must do as OpenRocket does to give these values:

- The view matrix and the eye change only in `Camera.update()` (at the end of each frame, and in
  `setCenterOfInterest()`, `fitBounds()`, `setDistance()`): `orbit()` and `pan()` change the angles, the centre and the
  offset without it, `dolly()` updates the projection alone. So a pan moves along the axes of the last update's view
  matrix, and the wheel's `unprojectToCoIPlane()` combines the projection of the new distance with the view matrix and
  the eye of the last update (the old distance); the centre's x then moves by (1 - new / old) of the way to the
  cursor's point, and only when the distance changed by more than 1e-6.
- `getZoomScale()` is the float quotient focusedDistance / distance widened to a double;
  `computeZoomSensitivityFactor()` is (float) max(0.25, 1.0 / scale) in double where the scale exceeds 1, else 1; a
  drag turns by 0.01 * sensitivity * factor radians per pixel. `setZoomScale()` sets the distance to (float)
  (focusedDistance / scale), clamped to the zoom limits.
- `Scene.orbitRocket()`: yaw += dx s and roll += dy s in float, dy negated while `(float) MathUtil.reduce2Pi(yaw)` lies
  strictly between `(float) Math.PI / 2.0f` and `(float) (3.0 * Math.PI / 2.0)`. The pivot takes the centre's x
  (`updateRocketPivotFromCamera()`, at the start of a rotation drag, after a pan, a fit, a reset) only while the
  rocket is unrotated (|yaw| and |roll| at most 1e-4). OpenRocket applies the rotation to the objects' model matrices
  incrementally (T(p) R_new R_old^-1 T(-p) multiplied in at each drag); QtRocket may compose it directly: the picks'
  neighbour rule and the distances' tolerance absorb the difference.
- `focusOnRocket()` fits the unrotated bounds (their size times 20 in world units) at the current pitch and puts the
  centre at the rocket transform of the bounds' centre; `fitBounds()`: horizontal extent hypot(x, z), projected height
  |y| cos(pitch) + horizontal sin(pitch), the larger distance of the two field-of-view fits times 1.2.
- The wheel's notches of one frame are one `dolly()` and one move of the centre ("wheel-in-3"): QtRocket hands an event's
  `angleDelta() / 120` over as one call (U-M6-2: the step per notch kept, fractional notches accepted).
- `DefaultSceneInputProcessor` hands the wheel (`handleScroll()`) and the pan (`handlePan()`) the window's size and
  window coordinates, and the raycaster alone the framebuffer's: at a display scale other than 1 the camera moves as at
  1 ("scaled-1.25": every step's camera is the design's but for the viewport), and only the picks see the framebuffer.
- The drag sensitivity (the Graphics page's "3D drag sensitivity") enters every drag as 0.01f * sensitivity * factor
  in float ("sensitivity-2.5" and "sensitivity-0.3": at 2.5 the first drag's yaw of 3 already passes pi/2, so its roll
  turns back).

### The picks

After "initial", "rocket-drag" and "camera-orbit" ("constants"' "picked"), the component picked at the centre of each
of 40 x 20 cells of 20 pixels: "rows", 20 strings of 40 codes, row 0 at the top. The cell (r, c) is picked at the
window point (10 + 20 c, 10 + 20 r), taken to the framebuffer by `ViewportDimensions.windowToFramebufferX()` and `Y()`
(Java's `Math.round`, floor(x + 0.5)), its ray made by `DefaultRaycaster.update()` and its object by
`getIntersectedObject()` over the scene's objects (Moller-Trumbore on both faces of every triangle of every selectable
object under its model matrix, epsilon 1e-7, the nearest hit); a cell holds the code of the object's component
("components"; the codes "0" to "9", "a" to "z", "A" to "Z" and then punctuation, "constants"' "codes", in tree order),
a motor's hit its mount's, and "." where nothing is hit. "rays": the rays (DefaultRaycaster's "origin", the eye, and
unit "direction") of the cells (0, 0), (10, 20) and (19, 39). "samples": for each component picked, the first of its
cells in row-major order where it is picked robustly (the rays 2 window pixels left of, right of, above and below the
centre pick it too, and no other object lies along the centre's ray within a relative 1e-3 of its distance; a
component without such a cell has no sample), with its "tree", "cell" and "distance", the hit's distance along the ray
(world units, `intersects()` of the picked object).

The display modes do not change a pick ("constants"' "modes": FINISHED, UNFINISHED and XRAY): `buildSnapshot()` reads
no mode and the raycaster reads the objects' selectable flag alone; the probe checks on every design and case that the
three modes' snapshots have the same geometry and the same first pick, so a run has one set of picks. An inner
component is never picked through its body tube, in XRAY too: the nearest hit wins.

The probe passes `getIntersectedObject()` only the objects whose world bounds (widened by a thousandth) the ray meets,
which picks what all of them would: with `-Dprobe.allObjects=true` it passes them all, and the transcript is the same
(2026-12-05, all 66 designs: five minutes instead of fifteen seconds).

### QtRocket's fixes

The picks are made on `figure3d-meshes`' meshes, built by its copies of OpenRocket's sources that its `fixes.py` edits:
QtRocket's ("qtrocket", every fix on), Java's and each fix's alone. Of those fixes, the four that move geometry change
picks: 104 ("Tube fin rocket", legacy v1.7's tube fins, the case `tube-fins`), 106 (the case
`mass-component-off-axis`: no design has an off-axis mass object, and its mass component sticks out of its body tube,
which hides anything inside from every pick), 107 (the case `motor-in-unticked-mount`: no design draws a motor in an
unticked mount; its motor sticks out of the body tube's aft end) and 108 (the simulation extension and scripting
examples, legacy v1.6's simulation listeners and v1.7's twin of the examples, v1.0 and v1.4's roll-stabilized designs,
the case `fins-canted`). 109 to 114 and O-M6-13 change normals, windings and orders, which no pick sees (the probe
does not run a fix whose snapshot has Java's positions, matrices and triangles' sets of corners). The index lists the
four with `figure3d-meshes`' texts. Java's values stand beside QtRocket's as in `figure3d-meshes` (a pick's changed
rows as "java": {"rows": {"<i>": Java's row}}, a sample's changed values beside them), and each document's
"toolFixes" lists their pointers per fix. The camera reads no mesh, so no fix changes a step.

The scene's own fixes, 119 (Shift+click on a selected component deselects another) and 120 (a click inside a
multi-selection collapses the outline), are rules of the selection over these picks (run 4): they change no value here.

### The cases

`cases.txt` (`figure3d-meshes`' format, read by its `MeshCases`; its head says what each case shows) holds a design of
one component of interest per fix that moves geometry, then one with a hidden mount (its motor with it) and a hidden
fin set, and one whose booster stage is inactive, which are no scene objects (no pick reaches them), at HIGH; each runs
the whole sequence. "scaled-1.25" is "A simple model rocket" in a framebuffer of 1000 x 500 (a display scale of 1.25)
through every step: its camera is the design's at every step (the aspect is the same, and the wheel and the pan read
the window), and its picks are made at the rounded framebuffer pixels (12.5 rounds to 13), which move edges alone.
"sensitivity-2.5" and "sensitivity-0.3" are "A simple model rocket" with those drag sensitivities, through every step.
No fix changes a value of these three runs (the probe checks it). The two markers are CameraPointOfInterestPassTest's scenes (`rocketRotationModeUsesScenePivot`,
`cameraOrbitModeUsesEffectiveLookAtTarget`): `Camera.builder()`'s defaults (field of view 45 degrees, clipping 0.1 to
100, distance 8, yaw 25 and pitch 30 degrees) with an aspect of 1.6 and a free centre of interest, a `Scene` of a new
rocket, the centre (5, 0, 0), the pivot taken from the camera in the first, `pan(0, 100, 1000, 500)` (along the view
of `setCenterOfInterest()`'s update) and, in the first, `update()`: "pivot", "lookAt", "viewOffset",
"centerOfInterest", "position", "view", and the marker in both drag modes, "markerRotateRocket" and
"markerOrbitCamera". The test's third case (the Photo Studio's pivot override) is not ported.

### Tolerances (O-M6-12)

Names, flags, viewports and the codes' components are exact. A camera's float v (an angle, a distance, a coordinate, a
matrix entry, the light) is compared within 1e-5 max(1, |v|): world coordinates reach thousands at 5 % (an eye 3,757
units away, a far plane of 93,893), where one float's step far exceeds 1e-5; a ray's origin and direction alike. A pick may differ only to a
neighbouring cell's Java value: QtRocket's pick of a cell must be the pinned pick of the cell or of one of its eight
neighbours (an edge, between two components or a component and nothing, may move by a cell). A sample's component is
exact (it lies 2 pixels from any edge), its distance within 1e-4 max(1, |d|). The converse holds too: the pinned pick
of every cell must be QtRocket's pick of the cell or of one of its eight neighbours, so that a component Java picks only
in cells next to other values cannot vanish from QtRocket's picks (a picker that skips an object, or drops an
instance's transform, of a launch lug or a fin set one cell thin). `Figure3DScenePinChecks.h` compares a record with
QtRocket's values so; `Figure3DScenePinsGolden.TheChecksRefuseJavasPicksWhereAFixMovesTheGeometry` holds that the checks
refuse OpenRocket's own picks of each fix's case (its "java" values, `withJavaValues()`).

### What QtRocket shows as OpenRocket does

Kept (no bug number): the wheel's fixed step of one world unit (5 cm) per notch (U-M6-2); "Zoom to fit" resets the
orientation and the rocket's rotation where F keeps them; right and Alt drags turn the light, which nothing saves; a
pick never sees through the nearest surface.

## optimizer

Milestone 7's run 2, part O4: what OpenRocket's optimization services give and what its Rocket optimization dialog
(`GeneralOptimizationDialog`) shows of them, for QtRocket's services (`optimization/DefaultSimulationModifierService`,
`DefaultOptimizableParameterService`), run 3's dialog and run 4's `OptimizerExitGolden`. One JSON document,
`tests/data/goldens/gui/optimizer/optimizer.json`, written whole, from two probes that share
`optimizer/probe/OptimizerEnvironment.java` (the examples' environment of QtRocket's goldens, `GoldenExamples.h`: the
bundled motors, the six presets of the example designs, `MotorNameColumn` false, the recording translator; and
tools/openrocket-goldens' `AutomaticDimensions.settle()`).

`OptimizerModifiersProbe` (headless) loads and settles each of the 16 examples of `data/examples` and asks
`OptimizationServiceHelper` for the modifiers of its copy (`OpenRocketDocument.copy()`, settled), as the dialog does.
"designs" holds, per example in name order, its modifiers in the services' order: the component's tree path (child
indices from the rocket), name and Java class, the translation keys of the name and description (the keys the
translator was asked for, checked to be the key and the key followed by ".desc"), the English texts, the unit group
(`UnitGroup`'s field without `UNITS_`), the minimum and maximum, "rangeBase" (the current value in a new simulation
of the copy's rocket, which the default range is made from: the rocket's selected configuration) and "current" (in
the copy's first simulation, what the dialog shows first). 781 modifiers. "parameters" holds the nine parameters of
the services in their order: Java class, the key of the name, the name with the default units ("Stability (cm)") and
the unit group; "units" the default length unit.

`OptimizerDialogProbe` (under `xvfb-run`: a JDialog, made and never shown) makes the dialog over "A simple model
rocket", "Two stage high power rocket" and "Pods--airframes and winglets": "dialogs" holds, before and after the
first, the second and the last modifier node of the tree (pre-order) are selected and added with "Add" and the
table's first row selected, the dialog's walk (`SwingFacts`' format: `SwingEntryPin`) and its modifier tree (every
node of the tree's model in pre-order, shown or not: depth, kind (component, group, modifier), the renderer's text,
tooltip and font style, a component's class, whether it is visible, expanded, selected, and a modifier whether it is
among the chosen ones), and after, the table's rows (the four cells as their renderers show them and the model's
values) and the added modifiers.

QtRocket's fix of OpenRocket bug 167: OpenRocket's default range of a modifier (`setDefaultMinMax()`: the minimum v / 2,
then the maximum v * 2, with `AbstractSimulationModifier`'s setters, which lower the minimum to a maximum below it) is
the singular [2v, 2v] for a negative current value v; QtRocket sets the smaller end first, [2v, v / 2]. The generator
applies the fix: for every modifier with a default range (all but the keys of `FIXED_RANGE_KEYS`) it replays
OpenRocket's setters (`MathUtil.equals()` included) on the probe's texts of v / 2 and v * 2 and checks that the replay
gives the probe's range, then replays QtRocket's order for a negative v; a modifier whose range changes holds
QtRocket's minimum and maximum, with OpenRocket's beside them (`"java": {"min", "max"}`, as "Java's values beside
QtRocket's" under "figure3d-meshes"), and "toolFixes" lists the JSON pointers of the changed values. One modifier
changes: the cant angle of "Simulation extensions"' CONTROL fin set (its maximum). A current value of zero keeps
OpenRocket's [0, 0] (plan 14.4).

The tests compare kinds, keys, texts and unit groups exactly and the numbers within a relative 1e-9 (an absolute
1e-15 near zero); on Linux every number is the same to the bit.

## landing-dispersion

Milestone 7's run 4, part N5: what OpenRocket's Monte Carlo dialogs show (`gui/simulation/LandingDispersionDialog`,
`LandingDispersionResultsDialog` and its `MonteCarloMetricsPanel`), for QtRocket's dialogs of `dialogs/simulation/` and
the exit `MonteCarloExitGolden`. One JSON document, `tests/data/goldens/gui/landing-dispersion/landing-dispersion.json`,
written whole, from two probes under `xvfb-run` (JDialogs, made and never shown, over an owner never shown) that load the
designs in the family `optimizer`'s environment (`optimizer/probe/OptimizerEnvironment.java`, compiled with them:
`probe_sources` in `generate.sh`).

`LandingDispersionSetupProbe` makes the setup dialog over the first simulation of each of the 16 examples of
`data/examples` (loaded and settled), as the Simulations tab's Monte Carlo button makes it. No example holds Monte Carlo
settings and OpenRocket's process-wide analysis cache is empty, so every dialog opens with its defaults: 500 runs, a
random seed (`ThreadLocalRandom`) and the default spreads. The dialogs differ only in their titles (the simulation's
name), which the generator checks: "setup" holds the walk (`SwingFacts`' format: `SwingEntryPin`; the setup card, as
`CardLayout` hides the progress card) once, with "randomSeedEntry", the index of the seed field's entry, whose random
text the generator leaves out after checking that it is a signed 32-bit integer, and the parameter table's 13 rows: the
five cells as the renderers show them, which are bold (the group) and which editable (the distribution and the spread),
the "Selected parameter" box's text while the row is selected (the parameter's help, two spaces and the distribution's
explanation), and the distributions the row's editor offers (`DistributionComboBox` as its renderer shows each item:
its text, whether it is enabled, its tooltip; Log-normal is disabled on the parameters that are not relative) with the
editor's selected one. "designs" holds per example, in Java's `File` order, its file, the first simulation's name, the
number of simulations, and the dialog's title and modality.

`LandingDispersionResultsProbe` runs each case of `tools/openrocket-analysis`' family monte-carlo again as its
`MonteCarloGoldens` runs it (compiled with the probe: `cases()` and the constant `STABLE_TIME_STEP` by reflection,
`AnalysisEnvironment.settle()`; the UUIDs seeded with the case's name, the stable options, the settings with one
thread, `MonteCarloSimulationRunner.run()`), and makes the results dialog over the result with an elapsed time of 0 (a
new `MonteCarloResult` of the same settings and runs, as OpenRocket's JUnit tests make theirs), so that its runtime label
reads "Analysis runtime: 0.0 s" as QtRocket's of `GoldenMonteCarloCase::result()` does (U-M7-2: a GUI analysis draws
QtRocket's own samples; the exit compares the dialogs over OpenRocket's own results). The generator checks that each
case's CSV export (`LandingDispersionCsvExporter`) is the golden's byte for byte, and its run count, seed, example and
simulation the golden's, and leaves the CSV out. "results" holds per case, in the goldens' order: the case, example,
simulation, run count and seed; the dialog's title, modality and elapsed time; its walk of both tabs; per landing body
of the body combo box, selected in it, its summary text, the landing chart's title, subtitles, axis labels, series (name,
number of points, whether the legend lists it) and legend, and the run table's columns, their header tooltips
(`HeaderToolTipTable`'s provider) and rows as the renderers show them (the model's order: no sort); per flight branch of
the metrics panel, selected in it, the metrics table's columns, header tooltips and rows, and for each row, selected,
its histogram (title, subtitles, axis labels, the bins' starts, ends and counts, the markers in the foreground layer:
the 5 % to 95 % interval with its alpha, the nominal and mean values, and the fixed legend's labels) and its box plot
(the plot type's second item: title, subtitles, axis labels, the category and series keys, the box's mean, median,
quartiles and regular extremes, the markers and the legend's labels).

The tests compare texts exactly; the bins and the boxes are sums and quotients of the metric values (JFreeChart's
`HistogramDataset` and `BoxAndWhiskerCalculator`, which QtRocket's `plot/HistogramBins` and `BoxAndWhiskerStatistics`
port), compared exactly; the markers' quantiles too. No OpenRocket bug that QtRocket fixes changes what the table holds
(bug 157 is the run table's sort, which the walk does not use; bug 159 changes the metric charts' ranges, which the
table does not hold; no case meets bug 158).

## component-analysis

Milestone 7's run 4, part T1: what OpenRocket's component analysis dialog (`ComponentAnalysisDialog`, its General tab
`ComponentAnalysisGeneralPanel` and its Plot / Export tab `ComponentAnalysisPlotExportPanel` with `CAPlotPanel` and
`CAExportPanel`) shows over each of the 16 example designs, for QtRocket's exit `ComponentAnalysisExitGolden`. One JSON
document, `tests/data/goldens/gui/component-analysis/component-analysis.json`, written whole, from
`ComponentAnalysisDialogProbe` (under `xvfb-run`: a JDialog, made and never shown) in `shared/probe/DesignInjectors`'
environment (the designs' injector: the bundled motors, the six presets of the example designs, one `SwingPreferences`
of a fresh store, whose default Mach number is 0.3, `MotorNameColumn` false; DeterministicUuids reseeded from each
design's file name, although the table shows no UUID; FlatLaf Light; 3D off; no flight in the background). Each example
of `open-designs/designs.py`'s list (kind "example") is loaded and settled (tools/openrocket-goldens'
`AutomaticDimensions.settle()`), shown in a `RocketPanel` (its figure's rotation 0) of a `JFrame` that is never shown,
and the dialog is made over it as Tools > Component analysis makes it (`new ComponentAnalysisDialog(document,
rocketPanel)`). The probe reads the dialog's widgets, its tables' renderers and, by reflection, the panel's lists:

- "worst": the dialog as it opens (Worst on: the worst wind direction of the selected configuration);
- "fixed": 30, 5, 0.8 and 60 typed into the General tab's spinners in their default units, each committed as Enter
  commits it (the editor's `commitEdit()`, the spinner model parsing the text); typing the wind direction turns Worst
  off;
- the Plot / Export tab as it opens;
- "supersonic": 45, 10, 1.5 and 120 typed the same way.

These are the three sets of conditions of the core's component analysis goldens (`GoldenComponentAnalysis.h`;
`ComponentAnalysisGoldenTables.TheFixedAndSupersonicConditionsAreWhatAUserTypes` checks that typing them gives the
goldens' doubles), whose numbers the table shares: the generator checks every number the probe read (the parameters,
the wind direction and the reference length and area of the panel's `FlightConditions`, every row's name, depth and
values, the warnings) against `tests/data/goldens/analysis/component-analysis/<input>.json` of the design and the set,
bit for bit, and writes none of them. A regeneration of the family `component-analysis` of tools/openrocket-analysis is
followed by this family's `--check`, and the core's `ComponentAnalysisDialogPinsGolden` checks that the two tables have
the same rows and warnings.

The document holds "dialog" (the same for every design, checked: the title, the tabs, Close and the Plot / Export
tab's OK and whether it is shown on the General tab, the General tab's labels, the tables' tabs with their tool tips and
each table's headers with their tool tips, HTML as Java writes it) and "designs", in `designs.py`'s order: "name" (the
exit's name of the design), "file", "goldenInput", "rocket", "sets" (the three, each "general": the four condition rows'
spinner texts and units, Worst, the warning list's items as Java holds them (its "No warnings." is HTML), the stage
buttons (text, selected, enabled), the configuration box's text, the reference length and area as their value labels
show them, the selected table's tab; and "tables": the Stability, Drag characteristics and Roll dynamics rows, each the
cells' texts as their renderers show them, the Component cell's hierarchy depth (checked against its indent) and
whether it has an icon, the columns drawn in bold and striped and, for the drag table, each cell's background (null
where it is the table's own)) and "plotExport" (the X axis box's items, selection and tool tip, the Minimum, Maximum and
Step size spinners' texts, units and tool tips, the inner tabs, the plot tab's presets as their box's renderer shows
them and its rows (type, unit, axis, components), the export's variables (name, tick, unit, components) and its count
label).

The generator also checks each number cell's text against Java's formats of the golden number (`DecimalFormat("0.###")`,
HALF_EVEN on the exact double, "-0" for a negative value that rounds to zero; the drag table's share
`String.format("%.0f")`, HALF_UP; the masses in grams and the lengths in centimetres by `Unit.toUnit()`, a division),
and gives a cell whose number lies within the goldens' tolerance (a relative 1e-9; an absolute 1e-15 for a number that
is not exactly zero) of a rounding boundary the texts the numbers there give: "alternatives": {"<column>": [texts]},
which the exit accepts in place of the cell's text (124 cells, all CG and CP positions that end in a half of the third
decimal in centimetres).

The exit compares every text exactly but where QtRocket shows deliberately otherwise: the warnings and the plot tab's
presets without their HTML (OpenRocket's "No warnings." item is grey italic HTML, QtRocket's an item in grey italics;
its preset box shows "Total CD vs. Mach number" without the subscript), the drag table's backgrounds within one in each
channel (`ComponentAnalysisTableModel::dragHeatColor()`); and at "worst" QtRocket's own Worst may find another, equally
bad direction (the worst direction of a design whose CP is the same in every direction is rounding noise: 10 of the 16
examples), so the exit checks that it is one of `getWorstCP()`'s 360 directions with OpenRocket's CP of the rocket, then
types OpenRocket's direction into the wind direction's spinner (which turns Worst off) and compares the rest there.

## custom-expressions

Milestone 7's run 4, part T2: what OpenRocket's Custom Expressions dialog (`CustomExpressionDialog` over
`CustomExpressionPanel`, with the `ExpressionBuilderDialog` of each row) shows over designs with custom expressions, and
the types a run with custom expressions adds to the simulation dialog's plot and export tabs, for QtRocket's exit
`CustomExpressionsExitGolden`; what the probe `expression-builder` of tools/openrocket-probes pins already (the
operators, the selectors, the builder of a new expression and its LEDs field by field) is not pinned again, but for one
record: the builder of `builder-probe`'s first row is the probe's "builder of an existing expression" (its fields, LEDs
and OK), which the table holds too, so that it holds the builder of every row of every design and the exit compares
one table. One directory, `tests/data/goldens/gui/custom-expressions/`, written whole, from `CustomExpressionsDialogProbe` (under
`xvfb-run`: a JDialog, made and never shown) in `shared/probe/DesignInjectors`' environment (the bundled motors, the six
presets of the example designs, one `SwingPreferences` of a fresh store, `MotorNameColumn` false; DeterministicUuids
reseeded from each design's name; FlatLaf Light; 3D off; no flight in the background).

The probe makes three designs in OpenRocket, saves each as Save as saves it (`GeneralRocketSaver`, without simulation
data) and loads it again from the file it wrote, as QtRocket's File > Open loads it:

- `builder-probe`: the design of the probe `expression-builder` (a new rocket with the expressions `qtrProbeEk`, in
  joules, and `qtrProbeOdd`, in "furlongs", a unit no unit group knows: a `FixedUnitGroup`);
- `simple-model-rocket`: the example "A simple model rocket" with five expressions: `qtrExitH` ("h"), `qtrExitH1`
  ("h[1]", an index; a symbol with a digit, which the builder's symbol LED refuses), `qtrExitMeanH` ("mean(h[0:t])", a
  range in a function), `qtrExitTwiceH` ("qtrExitH*2", another expression's symbol) and `qtrExitEk` (".5*m*Vt^2", in
  joules);
- `unparsable`: a new rocket with an expression that does not parse ("h)(": the expression LED red).

OpenRocket's archive holds the document `rocket.ork`, the decal images the design names and the motors' thrust curves;
the directory keeps the document as a plain `.ork` file (`<design>.ork`, the OpenRocketSaver XML, which QtRocket and
OpenRocket both load: the gui reference's way, tools/openrocket-gui-reference/README.md, "Determinism") and the decal
images beside it in `decals/`, where the plain file's loaders read them. Over each loaded design the probe makes the
dialog as Tools > Custom expressions makes it (`new CustomExpressionDialog(document, frame)`) and reads its widgets, and
makes the builder of each row's expression as the row's Edit makes it (`new ExpressionBuilderDialog(dialog, document,
expression)`). It then runs the first simulation of `simple-model-rocket` with the expressions' listener, as
`SimulationRunDialog`'s worker runs it (`simulate(new CustomExpressionSimulationListener(expressions))`: a fresh flight
at OpenRocket's default step, of which the table holds the types alone, never a value), and makes its plot tab
(`SimulationPlotPanel.create()`) and export tab (`SimulationExportPanel.create()`).

`custom-expressions.json` holds "dialog" (the same for every design, checked: the title, the modality, the close
operation, the rows panel's tool tip, the buttons New expression, Import and Close with their tool tips) and "designs",
in the probe's order: "name", "file", "entries" (the archive's), "rocket", "simulations", "expressions" (as OpenRocket
loaded them), "rows" (the labels' texts as shown, the name and the symbol with their spaces; the unit selector's text and
its group's units, a `FixedUnitGroup`'s one unit; the Up, Down, Edit and Delete buttons' tool tips and whether they are
shown) and "builders" (each row's builder: title, modality, labels, fields, the LEDs by their icon's description, "OK"
or "Bad", their tool tips, and the buttons with whether they are enabled); and for `simple-model-rocket` "run": the
flight's types in `FlightDataBranch.getTypes()`' order (name, symbol, default unit, units, group), "plot" (the X axis
box's items in its model's order, which is a HashSet's, `GroupableAndSearchableComboBox.updateItemsFromModel()`; its
popup's groups with their items, sorted within a group by priority in that order, so that the expressions' types, all
of one priority, are not in their calculation order; the first Y row's box's items) and "export" (each row's name,
tick and unit).

The generator checks the records against each other (a row and a builder per expression with the expression's texts,
Up and Down shown as `updateExpressions()` shows them, OK enabled exactly when the three LEDs are green, the run's types
once each with every expression's type in the group Custom, the plot boxes and the export holding the run's types) and
writes them. The core's `CustomExpressionsDialogPinsGolden` checks the table against QtRocket's core: the designs load
without a warning and with OpenRocket's expressions, the LEDs are QtRocket's checks (`CustomExpression::checkName()`,
`checkUnit()` and `checkSymbol()`, `checkExpression()` over the document's other types), the rows' units and the run's
custom types are the expressions' types'.

The exit compares every text and state exactly. Its run is QtRocket's own fresh flight of "A simple model rocket" #1:
the types its tabs list must be the table's, the values of its expressions' columns are checked against QtRocket's own
evaluation of the expressions over the run's flight data, never against a pinned number.

## simulation-extensions

Milestone 7's run 4, part T3: what OpenRocket's simulation options tab (`SimulationOptionsPanel`: its list of the
simulation's extensions, each a `SimulationExtensionPanel` with its Configure, Help and Delete buttons, and the "Copy
extension" submenu of its "Add extension" menu) and its extension configurators (`AbstractSwingSimulationExtensionConfigurator`'s
dialog with `AirStartConfigurator` and `RollControlConfigurator`) show over the example designs whose simulations hold
extensions, and what the edits of QtRocket's exit `SimulationExtensionsExitGolden` leave; what the probes of
tools/openrocket-probes pin already is not pinned again (`extension-menu`: the whole "Add extension" menu over four of
these simulations and what its items add; `extension-configurators`: the configurators over new extensions;
`simulation-options`: the list's walk and the help dialogs), but for two parts, pinned twice on purpose: the rows (each
name with its Configure, Help and Delete) and the line shown without extensions of the six simulations, which
`simulation-options`' `EXT` lines pin too, and the "Copy extension" submenu of the four simulations `extension-menu`
walks, which its pins hold within the whole menu. The table holds both for every simulation and after every step of
the edits (where no probe has them), so that the exit compares each tab with one table, the unedited simulations as
the edited ones. One JSON document,
`tests/data/goldens/gui/simulation-extensions/simulation-extensions.json`, written whole, from
`SimulationExtensionsProbe` (under `xvfb-run`: a configurator's dialog is a JDialog, shown modal on the virtual display
and closed with its Close from a timer) in `shared/probe/DesignInjectors`' environment (the bundled motors, the six
presets of the example designs, one `SwingPreferences` of a fresh store; DeterministicUuids reseeded from each design's
name; FlatLaf Light; 3D off; no flight in the background).

The examples are "Simulation extensions" (Roll Control on its second simulation, Roll Control and Air-start on its
third) and "Simulation scripting" (JavaScript on its second and third); "Airstart timing" holds no extension (its air
start is a cluster's ignition delay). Each is loaded from `data/examples` with `GeneralRocketLoader`, and over each
simulation the probe makes the tab as the simulation settings dialog makes it (`new SimulationOptionsPanel(document,
simulation)`, never shown) and clicks each row's Configure but a script's (QtRocket runs no script and has no
configurator of one: the user's decision U-M7-1, O-M7-9). Then the edits of the exit on a fresh load of "Simulation
extensions", in three sessions (QtRocket makes each in a settings dialog of its own: Edit, the step, OK): the third
simulation's Air-start configured (the launch altitude typed as 250 m, Close) and its Roll Control (the desired roll
rate typed as -20 degrees per second, Close); the first simulation's "Copy extension" of the third's Air-start (its
configurator opens, Close); the second simulation's Roll Control deleted.

`simulation-extensions.json` holds "designs" (per example its file and, per simulation, "index", "name", "status",
"extensions" (id, name and the configuration's entries in order: key, Java type, Java's text of the value), "rows" (the
list's names with their buttons by icon: `CONFIGURE`, `HELP`, `DELETE`), "empty" (the line shown without extensions, or
null), "copyMenu" (the "Copy extension" submenu walked as `extension-menu` walks a menu, empty without one) and
"configurators" (each row's Configure but a script's: the dialog's title, modality, default button, Escape, whether it is
resizable, its widgets in order (LABEL, SPINNER with the editor's text and the model's value, UNIT, SLIDER with its range
and position, TEXT, BUTTON) and the configuration after Close)) and "edits" (each step with its session, action,
simulation, row or menu path, the field typed into with the text and unit, the dialog it opened, a configure's dialog
after the typing, and then every simulation's status and extensions and the edited simulation's rows, empty line and
"Copy extension" submenu).

QtRocket's fixes, which the generator applies (the values they change hold QtRocket's, with OpenRocket's beside them,
`"java": {...}`, as `optimizer` keeps them; "toolFixes" lists their JSON pointers by bug):
- OpenRocket bug 136: in OpenRocket adding, copying, configuring or deleting an extension is no change, and a
  simulation's status stays; QtRocket's record of a run keeps the extensions it ran with, so a simulation whose
  extensions are no longer the loaded design's is OUTDATED.
- OpenRocket bugs 139 and 140: every Roll Control slider spans 0..1000 SI units in OpenRocket (all stand at 0 here);
  QtRocket's spans its row's own range, the row's `DoubleModel`'s minimum and maximum (the Max Fin Angle's maximum
  `FinSet.MAX_CANT_RADIANS`, bug 140, where OpenRocket has 0.25 rad), and stands where Java's `ValueSliderModel` would
  over that range. The probe prints the models' values and ranges; the generator writes the positions.

The generator checks the records against each other (the rows the extensions' names with Delete last, the empty line
exactly without extensions, the "Copy extension" submenu the document's simulations with extensions, a configurator per
Configure but a script's, its title its extension's name, its Close no change of the configuration) and writes them; it
writes no number of its own but the counts and the fixed slider positions. The core's
`SimulationExtensionsDialogPinsGolden` checks the table against QtRocket's core (the examples load with the pinned
extensions, ids, names and configurations; the edits' configurations give QtRocket's extensions the pinned names).

The exit compares every text, state and slider position exactly, through File > Open, the Flight simulations tab's Edit
and the settings dialog's widgets; the menu itself against `extension-menu`'s pins.

## svg-options-dialog

Milestone 8's run 2, part G5: what OpenRocket's SVG Export Options dialog shows (`gui/export/SvgOptionsDialog` with its
options, `gui/components/SVGOptionPanel`, and its tree, `gui/main/componenttree/SelectableComponentTree`), for
QtRocket's `dialogs/SvgOptionsDialog`. One JSON document,
`tests/data/goldens/gui/svg-options-dialog/svg-options-dialog.json`, written whole, from `SvgOptionsDialogProbe` (under
`xvfb-run`: a JDialog, made and never shown, over an owner never shown) in the family `optimizer`'s environment
(`optimizer/probe/OptimizerEnvironment.java`, compiled with it: `probe_sources` in `generate.sh`).

The probe loads the example "A simple model rocket" and settles it, anew for each case, and makes the dialog as
`BasicFrame.exportSvgProfilesAction()` makes it (`new SvgOptionsDialog(frame, document, components)`, then
`setFromPreferences(preferences)`). Six cases. In four, the components the dialog is made with are the design's first
stage (a click on the stage in the window's tree before File > Export as > SVG) or none, and the SVG preferences are at
their defaults (the eight keys removed from the store) or hold the option set "crosshair" of the SVG export goldens
(`tests/data/goldens/interchange/svg-export/manifest.json`: every option another than its default: a red stroke of
0.25 mm, a blue crosshair of 5 mm, green labels, no part spacing), stored through `ApplicationPreferences`' setters. In
the other two nothing is selected, the crosshair is drawn and the three numbers lie outside the bounds of their fields:
"above-bounds" (a stroke of 20 mm, a crosshair of 200 mm, parts 2 m apart) and "below-bounds" (0.0001 mm, 0.01 mm and
-1 m), which the store's setters and getters take as they are.

`svg-options-dialog.json` holds "design" (the example's file, its rocket's name and the number of its components),
"noSelection" (the title and the text of the message that OK shows with no component selected, `SVGOptionPanel.
noSelection.title` and `.message`; the probe never opens it) and "cases", per case:
- "name", "preferences" ("defaults", "crosshair", "above-bounds" or "below-bounds") and "selection" (the components the
  dialog was made with, each by its golden path: "/" the rocket, "/0/1/3" the child indices from the rocket down);
- "stored": the eight SVG preferences as the store answers them (the colours as [r, g, b], the numbers Java's
  `Double.toString()`);
- "dialog": its title ("SVG Export Options", a literal of the Java source), modality, whether it is resizable, its
  default button's text (null: it has none), whether its root pane binds Escape (false: OpenRocket's dialog has no
  Escape, which QtRocket adds), its width and height after `pack()` and the 600-pixel rule, and the split pane's
  divider location (300) and resize weight (0.4). The sizes are FlatLaf's on xvfb's fonts: a test compares the rules
  (at least 600 wide, the divider at 300), never the pixels;
- "walk": the dialog's widgets in `SwingFacts`' format (`SwingEntryPin`): the options' rows in order (each label,
  colour button with its colour, spinner with its editor's text, its model's value and unit, unit selector and check
  box, with its tool tip, enabled state and MigLayout constraints), the tab "Components", the tree and the buttons in
  order: Select All, Select None, Cancel, OK;
- "options": what OK would answer for the fields as they open (`getExportOptions()`), in the form of "stored". With
  the defaults and with "crosshair" it is "stored" (both lie within the fields' bounds). Outside the bounds the
  crosshair's size and the part spacing are clamped (`DoubleModel.setValue()` in the panel's constructor: 100 mm and
  1 m, 0.1 mm and 0 m), and the stroke width is the stored one, while the field's text in the walk is the clamped one
  ("10" and "0.001"; `setFromPreferences()` sets the width past its model): `dialogs/SvgOptionPanel.h` says what
  QtRocket shows there;
- "tree": its "rows" (every row is shown: the tree is expanded), each with its golden path, depth, name, Java class
  and "offered" (drawn enabled by `SelectableComponentTreeRenderer` and selectable in `ToggleTreeSelectionModel`, which
  the generator checks to agree), and the components selected, by golden path in the order OK would answer them
  (`getSelectedComponents()`): "opened" (as the dialog opens: the offered ones of "selection"), "selectAll" (after the
  button's `doClick()`: every offered row, the Rocket's too) and "selectNone" (none).

The generator checks the records against each other and against the SVG export goldens (`tools/openrocket-interchange`,
family `svg-export`): the preferences a case stored are the goldens' option set ("dialog", the defaults, or
"crosshair") or the numbers outside the bounds above; the options are the stored ones by the rule above; the rows are
the design's components, the same in the case's three states; the offered rows are the components the goldens' export of
the example offers (`example-a-simple-model-rocket/export.json`'s "offered": golden path, Java class and name, in
order); the three selections are those above; and the walk holds one tree, one tab and the four buttons in order. It
writes no value of its own.

`SvgOptionsDialogGolden` (`tests/gui/dialogs/svg_options_dialog_golden_tests.cpp`, through `SvgOptionsDialogPins.h`)
makes QtRocket's dialog over the same design, settled, with each case's stored options and selection, and compares it
line by line (`SvgOptionsDialogTestSupport.h`: the title, the panel's rows, the tab, the tree's rows, the buttons, the
default button, the selection), with no line left out: its texts, tool tips, colours, values, units, states and tree
rows are OpenRocket's; then the components' golden paths and Java classes, the options OK answers and the selections of
Select All and Select None. It does not compare the texts' keys, the MigLayout constraints and the dialog's size in
pixels. What differs is named in the test (each documented where it is made, and in `docs/gui-differences.md`, "SVG
export"): a stroke width stored outside its field's bounds is shown as it is, the width the export takes
(`dialogs/SvgOptionPanel.h`); the title and the Cancel and OK buttons go through `tr()` (the table's entries of the two
buttons have no key: literals of the Java source) and Escape closes the dialog (`dialogs/SvgOptionsDialog.h`); a change
of the dialog's width is shared by the split's sides in proportion to their widths, not 40 % to the options; and the
tree's deviations are `tree/SelectableComponentTreeView.h`'s (no drag and drop, bug 134; Shift and the arrow keys),
which no row shows.

## print-dialog

Milestone 8's run 3, part D1: what OpenRocket's "Print or export" dialog shows (`gui/dialogs/PrintDialog` with its tree
of what can be printed, `gui/print/components/`: `RocketPrintTree`, `CheckTreeManager`, `CheckTreeSelectionModel`,
`CheckTreeCellRenderer` and `CheckBoxNode`), and its "Print settings" dialog (`gui/dialogs/PrintSettingsDialog`), for
QtRocket's `dialogs/print/`. One JSON document, `tests/data/goldens/gui/print-dialog/print-dialog.json`, written whole,
from `PrintDialogProbe` (under `xvfb-run`: JDialogs, made and never shown, over an owner never shown) in the family
`optimizer`'s environment (`optimizer/probe/OptimizerEnvironment.java`, compiled with it: `probe_sources` in
`generate.sh`), which loads and settles the 16 example designs.

What QtRocket fixes is there twice: "openrocket", as OpenRocket has it, and "fixed", as QtRocket must have it, which the
probe makes from OpenRocket's own classes:
- bug 246 (the ticks to print are read from state that only painting updates): the fixed selection is read from the
  check model (`isPathSelected(path, true)`), OpenRocket's (`getToBePrinted()`) after the whole tree was painted once
  into an image;
- bug 247 (a staged tree with one top-level stage starts with only the stage ticked) and bug 248 (with "Show by stage"
  off the stage kinds print stage 0 only; parallel stages are in neither tree): the fixed staged tree is made from
  `rocket.getStageList()`, OpenRocket's from `rocket.getChildren()` (`PrintDialog.java:121`), and the fixed selection of
  the unstaged tree has every stage's number for the two stage specific kinds;
- bug 249 (the print settings' Reset does not reset the two combo boxes): the fixed walk after Reset is that of a dialog
  made anew over the settings Reset left;
- bug 251 (Preview and Save are enabled by the last tree event, not by the shown tree): fixed, they are enabled exactly
  while the shown tree has a tick.

A click on a box is what `CheckTreeManager.mouseClicked()` does with the check model: the path removed when it is
selected (itself or through a parent), else added.

`print-dialog.json` holds:
- "fixes": those five bugs, by number, with their titles;
- "designs", per example: "file", "rocket" (its name), "stageCount" (`getStageCount()`), "stages" (`getStageList()`:
  "number", "name" and "class", the Java class) and "trees": "unstaged" (`RocketPrintTree.create(name)`) and, for a
  design of more than one stage, "staged" (`create(name, stages)`; else null), each with "openrocket" and "fixed": its
  "rows" as it opens (every row is shown: the tree is expanded) and its "selection", what the ticks choose to print. A
  row is its "depth" (0 at the first level), "text", "kind" (`OpenRocketPrintable`'s constant, or null for the rocket's
  and a stage's row), "stage" (in a staged tree the number of a stage's row and of the kinds below it, else null) and
  whether it is "ticked"; a selection's entry its "kind" and "stages" (`PrintableContext`'s, in its iterator's order).
  The staged trees' two forms differ for "Parallel booster staging" alone (9 rows, of which three are ticked, against
  13), the unstaged selections for the five designs with more than one stage;
- "steps": clicks on the boxes of three fixed trees, one after the other from the state the tree opens in ("A simple
  model rocket", unstaged; "Three stage low power rocket" and "Parallel booster staging", staged): each step's "row" (by
  its place from the top), "action" ("tick" or "untick"), "ticks" (every row's after it) and "selection". One step also
  has "unpainted": what `getToBePrinted()` still answers before the tree is painted again (bug 246);
- "dialogs": the real `PrintDialog` over those three designs: "dialog" (its title, modality, whether it is resizable,
  its default button's text and whether its root pane binds Escape), "walk" (its widgets as it opens, in `SwingFacts`'
  format, `SwingEntryPin`) and four "states": "opened", "nothingTicked" (every ticked box of the shown tree clicked,
  from the top down), "byStageClicked" ("Show by stage"'s `doClick()`, which does nothing to the disabled box of a
  design of one stage) and "byStageClickedAgain". A state is the "shown" tree ("staged" or "unstaged"), whether
  "settings", "preview" and "save" are enabled (the last two in both forms), the two check boxes ("enabled",
  "selected") and the shown tree in both forms: its "rows" and the "highlighted" ones (the tree's own selection, by
  their places from the top). OpenRocket's staged tree of "Parallel booster staging" (one stage below the rocket: no
  row for the rocket) opens with its last row highlighted, not its first;
- "settings": `PrintSettingsDialog` over settings unlike the defaults (red, blue, Legal, landscape): "dialog" as above,
  the two combo boxes' items ("paperSizes" and "orientations", each constant's name and text), the settings and the walk
  as it opens ("opened") and after a click on Reset ("reset", its walk in both forms). Reset takes the paper size of
  `PaperSize.getDefault()`, which reads the machine: `generate.sh` runs the probe with `PAPERSIZE=A4`, and the probe
  refuses to run without it.

The probe prints no size: the dialogs' follow the look and feel's font.

The generator checks the records against each other and refuses a table in which the two forms differ in anything but
what the fixes above change, one whose designs are not the examples, one in which the selection read from the ticks and
OpenRocket's own, read after a paint, differ after a step, and one in which the step read before a paint shows no
difference. It writes no value of its own but the fixes' titles.

`PrintTreeModelGolden` (`tests/gui/dialogs/print/print_tree_model_golden_tests.cpp`, through `PrintDialogPins.h`) makes
QtRocket's two trees over every example, settled, and compares their rows and selections with the fixed form, exactly;
`PrintTreeModelGoldenSteps` repeats the steps.
`PrintDialogGolden` and `PrintSettingsDialogGolden` (`print_dialog_golden_tests.cpp` and
`print_settings_dialog_golden_tests.cpp` in the same directory) compare the two dialogs, their facts, their walks and
their states or settings, with the fixed form, and check that OpenRocket's form differs from it by the fixed bugs alone.

## monte-carlo-report-options

Milestone 8's run 3, part D4: OpenRocket's choice of the simulations of the Monte Carlo report
(`gui/dialogs/MonteCarloReportOptionsPanel`, which `PrintDialog` shows in a JOptionPane when "Monte Carlo report" is
ticked), for QtRocket's `dialogs/print/`. One JSON document,
`tests/data/goldens/gui/monte-carlo-report-options/monte-carlo-report-options.json`, written whole, from
`MonteCarloReportOptionsProbe` (under `xvfb-run`) in the family `optimizer`'s environment
(`optimizer/probe/OptimizerEnvironment.java`, compiled with it: `probe_sources` in `generate.sh`). The panel's class and
its methods are package private: `MonteCarloReportOptionsAccess`, a class of the probe's own in the package
`info.openrocket.swing.gui.dialogs`, reaches them.

The probe loads the example "A simple model rocket", settles it, and configures its five simulations in every way the
panel tells apart: settings of 40 runs with their result in the cache; settings of 1500 runs with the result of 1000
runs there; settings of 25 runs without a result; and twice nothing. The results are made by hand: nothing is flown.
The panel is never shown. The Monte Carlo setup dialogs it opens are, on the virtual display; a timer finds each one,
stores the step's settings through the API, or none, and disposes it.

No bug of OpenRocket's that QtRocket fixes lies in the panel, so everything is there once, as OpenRocket has it.
`monte-carlo-report-options.json` holds:
- "design": the example's "file", its "rocket"'s name and its "simulations", each with its "name", the run count of its
  settings ("runs", or null) and that of the result in the cache ("cachedRuns", or null);
- "panel": its "preferredSize", its table's "columns" ("name", "preferredWidth", "maxWidth" or null for none, "class",
  the model's column class) and the text of its button, "configure";
- "states": the panel as it opens and after each of nine steps, one after the other. A state is its "action" ("open";
  "tick" and "untick", `JTable.setValueAt()` of the "row"'s first cell; "select", the row selected; "configure", the
  button's `doClick()`; "refresh", `refreshStatuses()` after the row's simulation lost its settings), the "setup" dialog
  the step opened (null, or the "simulation" it was opened for and the "runs" of the settings it stored, or null), the
  "rows" (each cell its "value" and Java "class"), "configureEnabled", the "selectedRow" (or null) and "chosen", the
  names `getSelectedSimulations()` answers. The steps: a tick taken away and given back; a tick on a simulation without
  settings whose setup dialog stores none (it stays unticked) and again with 60 runs (it is ticked); that tick taken
  away, and 90 runs stored through the button (it stays unticked); and settings that went (the row stays ticked, and is
  not chosen).

The generator refuses a table whose simulations or steps are other ones, or whose states contradict the panel's rules
(the status by the settings and the cache, what a tick and a setup dialog change, which simulations are chosen). It
writes no value of its own.

`MonteCarloReportOptionsGolden` (`tests/gui/dialogs/print/monte_carlo_report_options_golden_tests.cpp`, through
`MonteCarloReportOptionsPins.h`) repeats the steps in QtRocket's dialog over the same design and compares every state,
exactly. One difference is expected, after the last step: Java's `refreshStatuses()` clears the table's selection, which
disables Configure, and QtRocket's `refresh()` keeps both.

## Regenerating

Requirements:

- Linux. The probes get a fresh preferences store through `java.util.prefs.userRoot`, which only Linux's
  `FileSystemPreferences` reads: macOS keeps the store in a plist and Windows in the registry, where the
  probes' `clearPreferences()` and `storeAndApplyPreferences()` would act on your own OpenRocket preferences,
  so the script refuses to run elsewhere (OpenRocket's `-Dopenrocket.debug.prefs` is no way out: every
  `SwingPreferences` made under it removes the node the earlier ones hold, and three probes fail). The
  committed tables were made on x86_64: HotSpot's `Math.sin` and `Math.cos` intrinsics may differ in the last
  bit on another architecture, which changes the rotated scenarios' doubles (the script warns).
- JDK 17 (the script refuses another version: `Double.toString` changed in JDK 19).
- A checkout of OpenRocket at the commit of `tests/data/goldens/manifest.json` (5f164fd0e when the tables were
  written), with no modified tracked file and its preset submodule initialized at the commit the
  superproject records: clone with `--recurse-submodules`, or run `git submodule update --init` (never
  `--remote`; OpenRocket's own build runs `git submodule update --remote` when the submodule is missing,
  which moves it). The script refuses another commit (`ALLOW_OTHER_COMMIT=1` overrides; the headers then
  record the other commit and their tests fail until they are updated) and a modified checkout
  (`ALLOW_DIRTY=1`).
- OpenRocket's classes built from that checkout: the script reads `build.version` from core's
  `build.properties` on the class path (`<version>-SNAPSHOT-<short commit>`, stamped by OpenRocket's build)
  and refuses classes of another commit (`ALLOW_OTHER_COMMIT=1` overrides).
- `python3`, `clang-format` and, for `rocket-panel`, `thrust-curves`, `flight-config`, `preset-chooser`,
  `open-designs`, `simulation-table`, `simulation-dialog`, `plot-dialog`, `scale-dialog`, `design-tab`,
  `appearance-panel`, `materials`, `optimizer`, `landing-dispersion`, `component-analysis`, `custom-expressions`,
  `simulation-extensions`, `svg-options-dialog`, `print-dialog` and `monte-carlo-report-options`, `xvfb-run`;
  for `design-tab`, an Xvfb whose GLX gives OpenGL 3.3 (Mesa's llvmpipe does: OpenRocket's 3D view is made for its
  Milestone 6 surfaces; LWJGL's natives come from the jars of the class path).

```sh
OPENROCKET_DIR=/path/to/openrocket OPENROCKET_CLASSPATH=... tools/openrocket-gui-pins/generate.sh        # every family
OPENROCKET_DIR=/path/to/openrocket OPENROCKET_CLASSPATH=... tools/openrocket-gui-pins/generate.sh ribbon # some of them
OPENROCKET_DIR=/path/to/openrocket OPENROCKET_CLASSPATH=... tools/openrocket-gui-pins/generate.sh --check
```

`OPENROCKET_CLASSPATH` is the runtime class path of OpenRocket's swing module. The committed tables were
checked with one made by hand from a checkout built before: `core/build/classes/java/main`,
`core/build/resources/main`, `core/libs/script-api-1.0.jar`, `swing/build/classes/java/main`,
`swing/src/main/resources`, then every jar of `~/.gradle/caches/modules-2/files-2.1` whose path names one of
OpenRocket's dependencies (Guice, SLF4J, Logback, Jakarta Inject, AOP Alliance, Guava, Apache Commons,
OpenCSV, ICU4J, ClassGraph, JTS, de.javagl, ASM, Jakarta Activation, JAXB, Eclipse, Gson, SQLite (xerial),
CommonMark, GraalVM, Jakarta XML Bind, Jakarta JSON, istack, Error Prone, FindBugs, FlatLaf, MigLayout,
JFreeChart, iText, RSyntaxTextArea (fifesoft), weisj, g00fy2, Dansoftowner, JOML, LWJGL, LWJGLX, JNA, OSHI,
jangassen), sorted, without sources and javadoc jars. Without it the script runs Gradle in the checkout, as
`tools/openrocket-panel-pins/generate.sh` does (`./gradlew :swing:classes`, then a task of a temporary init
script prints the class path); that route was never run for these tables (it builds inside the checkout and
needs the submodule as above).

For each family the script compiles the probe with OpenRocket's `ServicesForTesting` (core's and swing's,
from their test sources) and `shared/`, against that class path, and runs it with a fixed locale, time zone
and encoding, a fresh `java.util.prefs` store and home directory, the desktop session its tables were made in
(`kde_families`; "Reproducibility"), OpenRocket's bundled motor database (`-Dprobe.motors`) and OpenRocket's log
on standard error (`logback.xml`), the transcript on standard output. A probe that makes dialogs runs on a virtual
display of its own, `xvfb-run -a -s "-screen 0 1280x1024x24 -dpi 96"`: 96 dpi on every machine, as Xvfb's own
default differs ("Reproducibility").
The generator writes the table into the work directory (a spliced test file into a copy of the committed
one, which `clang-format` formats with the repository's `.clang-format`); a table equal to the committed one
byte for byte (`cmp`) leaves it as it is, another one replaces it, and `--check` only reports (exit status 1
when a table differs). The head of `generate.sh` lists the other environment variables (`CLANG_FORMAT`,
`GUI_PINS_WORK`; a temporary work directory is kept when the script fails). All sixteen families take a few
minutes.

The tables in test code: `scale-figure` replaces the rows of `kFigureRows` (a "clang-format off" block),
`material-binding` the bodies of `kBulkRows`, `kBulkGroups`, `kLineRows`, `kLineGroups`, `kSurfaceRows` and
`kSurfaceGroups` (with their sizes; all six must be in the transcript), `component-editing` the bodies of
`makeActionsScenarios()` and of `clipboardScenarios()`'s `kScenarios`, `component-drop` that of
`dndScenarios()`'s `kScenarios` and `actions-rules` that of `kTranscripts` (with its size), then the file is
formatted. `MaterialComboBoxTests.cpp` assembles its tables by hand from `rows.py`'s lines, so
`material-combo` only checks them, exactly and in both directions: the "Doc foam" popup's group lines are
`kDocFoamGroups` and its searches `docFoamSearches()` (each text with its rows, in order) and
`kSearchNylon`; the "Balsa" and loose popups' lines are `kDocFoamGroups`' with their own Woods and Foams
lines (`kBalsaWoods`, `kBalsaFoams`, `kLooseWoods`, `kLooseFoams`), and their searches `kSearchBalsa` and
none. A change has to be made in the test by hand.

## Values pinned by hand

Three probes print more than their tables: `ScaleProbe` (everything but its `== figure` lines), `B2Probe`
(everything but the rows and groups of the six tables) and `B4Probe` (everything but the popups' menus and
searches). Tests pin those values by hand, as listed above, so they cannot be regenerated; the family keeps
the lines as the probe printed them when the tests were written in `hand-pinned.txt`
(`shared/check_hand_pins.py`), and every run compares the probe's lines with it, in write mode too. A
difference is reported (exit status 1) and never written: review the tests that pin the changed lines, then
copy the new lines (`<work>/<probe>.hand-pinned.txt`) over `hand-pinned.txt`. The three snapshots equal the
lines of the run-2 transcripts the tests were written from (`b2-probe.out`, `b4-probe.out` and G1's
`out.txt` in the Milestone 2 handoff).

`PlotWidgetsProbe` (`plot-widgets`) has no table either: the four tests above pin its whole transcript by hand,
and its `hand-pinned.txt` is that transcript.

`SimulationTableViewProbe` (`simulation-table`; its other probe, `SimulationTableProbe`, writes the family's
JSON table) has no table either: `SimulationColumnVisibilityTests.cpp` pins its COLS and MENU lines and
`SimulationTableViewTests.cpp` its BIND, KEY and HEADER lines, by hand, and the family's `hand-pinned.txt` is its
whole transcript.

`PlotDialogProbe` and `PlotTabProbe` (`plot-dialog`) have no table either: the tests above pin their whole
transcripts by hand, and the family's `hand-pinned.txt` is the two, `PlotTabProbe`'s after `PlotDialogProbe`'s.

`PresetGuiProbe`, `ConfigPresetRowProbe` and `PresetShownProbe` (`preset-chooser`; its other probe,
`PresetChooserProbe`, writes `PresetChooserPins.h`) have no table: the tests pin their whole transcripts by hand
(`TableUiPreferencesTests.cpp` the `TableUiProbe` part, `PresetBindingTests.cpp` the `PresetModelProbe` part,
`PresetComboBoxTests.cpp` the `PresetComboProbe` part, `TableRowTraversalTests.cpp` the `TableRowTraversalProbe`
part, the `ComponentPreset*Tests.cpp` of `tests/gui/dialogs/preset/` the `ComponentPresetTableProbe`,
`DialogKeysProbe`, `SpaceRobotProbe` and `PresetTableInputProbe` parts,
`tests/gui/configdialog/ComponentConfigDialogTests.cpp` the `NewComponentCancelProbe` part,
`tests/gui/configdialog/RocketComponentConfigTests.cpp` the `ConfigPresetRowProbe` part). The family's one
`hand-pinned.txt` keeps the three transcripts in this order (generate.sh checks them together, as
`PresetHandPins`).

## Reproducibility

Every probe prints the same transcript on every run, so every table regenerates byte for byte.

OpenRocket keys hash maps by components, whose `hashCode()` is that of their UUID, and a design a probe
builds (the `TestRockets` makers, a new design) draws random UUIDs; designs loaded from a file keep the UUIDs
stored in it. Two families print what such maps order: `figure-paint` (for `makeBeta`, the order of the
shapes of equal display order, of the two motors and of the hit points the probe picks from the painted
shapes) and `rocket-info` (the CG and CP are sums over such maps; unseeded, their last bits changed from run
to run, by up to 2 units in the last place, for `makeFalcon9Heavy`, `makeMultiStageEventTestRocket` and
`makeClusterPods`). Their probes install `DeterministicUuids` in `bootstrap()`, before the first UUID, as
`tools/openrocket-goldens` does (a seeded `SecureRandom` provider inserted first, which `UUID.randomUUID()`
then draws from), and reseed it from the scenario's name before each scenario's design, so that a scenario's
UUIDs depend neither on the run nor on the scenarios before it.

Their tables were first written from unseeded runs and rewritten once in the seeded order (the user's
decision of 2026-10-23): 36 lines of `RocketFigurePaintPins.h` changed (18 out, 18 in: the shapes of equal
display order and the hit points of `beta-side`; the two motors kept their order) and 30 of `RocketInfoPins.h`
(15 out, 15 in: 17 values of the three designs above, each 1 unit in the last place). The seeded order is one
of Java's hash orders, not QtRocket's: `rocket_figure_paint_golden_tests.cpp` compares a run of shapes of
equal display order as a set and looks every hit point up on its own, and `rocket_info_golden_tests.cpp`
compares the CG and CP within a relative 1e-9. The figure-paint test compares the motors in order, which holds
because the seeded order of `makeBeta`'s two motors is QtRocket's; another reseed key, a change of `makeBeta`
or another OpenRocket commit may swap them, and that test then fails.

The other nine families of Milestone 2 print nothing such a map orders, and their probes are not seeded: each
printed the same transcript in two unseeded runs and in four runs seeded with different keys (2026-10-23),
where the two seeded probes print another transcript for every other key. The families of Milestone 3 seed
their probes whatever they print (the rule since then): `thrust-curves` builds no design and prints nothing
a hash map orders, and installs `DeterministicUuids` in `bootstrap()` all the same. `flight-config`
reseeds from the scenario's name before each design, and builds each test rocket a second time, from the
key `"<scenario>#drawn"`, first; its operations probe reseeds before each scenario's design too (the new
configurations' ids, which the transcript names only by their row). The operations probe answers its dialogs
from a watcher thread, but what it prints does not depend on when the thread runs: each answer runs on the
event dispatch thread inside the dialog's modal loop, and the transcript holds no time. Two runs gave the
same transcript.
`motor-chooser` loads its designs (their UUIDs come from the files) and reseeds before each one all the same.
`open-designs` reseeds from the design's name before each design, and loads each a first time from the key
`"<name>#drawn"`, to tell a configuration id the loader draws from one the file stores (no row of the 66 designs
is drawn: every id is the file's); two runs gave the same transcript. Its parts-library probe reseeds from the
design's name before each example, as `PresetChooserProbe` reseeds before each scenario (what it prints depends on
no UUID); three runs gave the same transcript.
`simulation-table` (Milestone 4) reseeds from the design's name before each design, from the scenario's before
each scenario (a new simulation and a new design draw UUIDs; the transcript names a configuration id by its first
8 characters, all of them the files'); its one fresh flight's values are not in the table. Two runs gave the same
table. Its `SimulationTableViewProbe` reseeds from the design's file name before each load and before each new
design (it prints no UUID); two runs gave the same transcript.
`simulation-dialog` (Milestone 4) reseeds from the design's name before each design (its loads draw no UUID the
table shows); two runs gave the same table.
`scale-dialog` (Milestone 5) reseeds from the case's id before each case's load (the table shows no UUID); two runs
gave the same table, and the transcript is the same in a KDE session and outside one (it runs outside one).
`calipers` (Milestone 5) reseeds from the design and the scenario before each scenario's design (a test rocket
draws UUIDs; OpenRocket's collection order, which follows them, is sorted away); two runs gave the same table, and
so did a run in a KDE session (it prints no size that depends on the fonts).
`design-tab` and `appearance-panel` (Milestone 5) reseed from the design before each design (the new design, the
decal example, each of the 66 designs); two runs gave the same tables. `design-tab` prints the UI page's font size,
which follows the display's resolution and the desktop session (at 96 dpi 12 outside KDE, 14 in it), so it runs
outside any session, at 96 dpi, as the others do: the
spinner shows `SwingPreferences.getDefaultFontSize()`, the size of `UIManager`'s `defaultFont`, which OpenRocket's
theme sets from the session's UI font (`UITheme.setGlobalFont()`); `appearance-panel` gave the same table from a
KDE session. Neither prints a size or a position. Two of `design-tab`'s entries depend on the platform's desktop
integration: the Graphics page and the Edit decal dialog offer "System default" only where Java's `Desktop` can edit a file (`Desktop.Action.EDIT`), which it
cannot on xvfb (the tables hold Show Prompt and Command Line alone).
`materials` (Milestone 5) reseeds from the table's, dialog's or scenario's id before its designs; two runs gave the
same table, and so did a run in a KDE session (it prints no size). Its answers come from a timer, but what it
prints does not depend on when the timer fires: each answer runs inside the dialog's modal loop, and the
transcript holds no time. The in-use messages' design order, a `HashMap`'s of documents, is sorted away.
`optimizer` (Milestone 7) reseeds from the design's file name before each load (the table shows no UUID); its
transcripts hold no size and no time, and two runs gave the same table.
`landing-dispersion` (Milestone 7) reseeds from the design's file name before each load and from the case's name before
each case's (the results' landing bodies and branches are known by their components' UUIDs, which the CSV the generator
checks holds); its transcripts hold no size, and the time of the results is 0 by construction (the setup dialog's
random seed is left out). Two runs gave the same table.
`custom-expressions` (Milestone 7) reseeds from the design's name before it makes the design, so that its saved files
hold the same component ids on every run (the files of an example keep the example's own); OpenRocket's archive is not
kept (its entries carry the time of the save), only its document and decal images, and two runs gave the same
directory, byte for byte. Its run is a fresh flight, of which nothing but the types is written.
`simulation-extensions` (Milestone 7) reseeds from the design's name before each load (the table shows no UUID); its
dialogs are answered from a timer, but what it prints does not depend on when the timer fires (each answer runs inside
the dialog's modal loop), and it prints no size and no time. Two runs gave the same table.
`svg-options-dialog` (Milestone 8) reseeds from the design's file name before each load (`OptimizerEnvironment.
loadSettled()`; the table shows no UUID); the dialog is never shown, and its width and height, which follow OpenRocket's
UI font, are those outside any desktop session, where the family runs as the others do. Two runs gave the same table.
`print-dialog` (Milestone 8) reseeds from the design's file name before each load in the same way (the table shows no
UUID); it prints no size and no time, and the one thing it would read from the machine, the default paper size, is given
by `PAPERSIZE=A4`. Two runs gave the same table.
`monte-carlo-report-options` (Milestone 8) reseeds from the design's file name before its load in the same way (the
table shows no UUID); its setup dialogs are answered from a timer, but what it prints does not depend on when the timer
fires (the step waits for its modal dialog), and it prints no size but the panel's preferred one, a constant. Two runs
gave the same table.
`figure3d-meshes` (Milestone 6) reseeds from the design's name before each design and from "case <name>" before each
case (a case builds its design, which draws UUIDs; nothing it prints depends on them: the components are printed in
tree order); it runs headless, outside any desktop session as the other families, and prints nothing that depends on
a font. Two runs gave the same transcript and the same tables (and a run of the probe by hand, without generate.sh).
`figure3d-materials` (Milestone 6) reseeds from the design's name before each design and before each variant of a
case (a case loads its design again for each variant, and the preferences it changes are removed after it); it runs
headless, outside any desktop session, and prints nothing that depends on a font, an address or a time (the fake
textures' ids are never printed, the static colour cache is emptied before each variant). Two runs gave the same
tables.
`figure3d-scene` (Milestone 6) reseeds from the design's name before each design (and before the scaled and
sensitivity runs of "A simple model rocket") and from "case <name>" before each case (its UUIDs, which nothing it
prints holds); it runs headless, outside any desktop session, and prints nothing that
depends on a font, an address or a time (the scene's objects keep the snapshot's order, and the picks' codes follow
the tree). Two runs gave the same tables.
`design-tab`'s surfaces of Milestone 6 are made with OpenRocket's live 3D view (Mesa's llvmpipe on xvfb's GLX): the
probe waits until the view is made and has run every task queued for its render thread before it walks, and leaves
the keys the view's overlay asks for (whenever that thread posts a repaint) out of the surfaces' records (they print nothing that depends on
when it ran); three runs gave the same table.
`preferences`' pages of Milestone 5 gave the same tables in two runs and from a KDE session (the probe runs
headless: the UI page's font size is 12 in either, where `design-tab`, under a display of 96 dpi, would show 14 in
KDE: the table marks that line `value`).
`rocket-info`'s `RocketInfoFlightProbe` runs four fresh flights (the estimate's runs of Milestone 4's run 3,
part Y3). OpenRocket's flights at the default time step do not repeat from one set of component ids to another
(`tools/openrocket-goldens/README.md`, "Reproducibility of the simulations"); seeded, they repeated (two runs
printed the same transcript, the flights' values included), but the table holds none of their values all the
same: what it keeps of them (the statuses, three of them ABORTED with their causes, the document's states and
the texts of the block but for its three values) does not depend on the last bits of the flight.

A few tables depend on OpenRocket's UI font, whose size FlatLaf takes from the desktop session. FlatLaf's UI
scale divides the size of the system font (13 for the probes, which see no desktop settings: their home
directory is a fresh one) by 13 in a KDE session (`SystemInfo.isKDE`: `XDG_CURRENT_DESKTOP` holds "KDE", or
`KDE_FULL_SESSION` is set) and by 15 in any other, and the UI font of OpenRocket's `themes/FlatLaf.properties`,
14, is scaled by it: 14 in KDE, 12 elsewhere. On a display FlatLaf also takes the system font's size by the display's
resolution, unless the session is KDE: OpenRocket's UI font is 9 at 72 and 75 dpi, 12 at 92 and 96, 13 at 98 and 100,
and in KDE 14 at 96 as at 100. Xvfb's own default differs from one system to another (Fedora's has 100 dpi, others'
96), so `generate.sh` gives every virtual display `-dpi 96` (2026-12-29). The font size of `design-tab`'s UI page was
the only entry of the tables that changed with it; every other family that uses a display gave its table as it was.
`rocket-info`'s `RocketInfoPins.h` was made outside KDE
(Milestone 2): `RocketInfo`'s font is the UI font less 2 (at the default overlay font size), and its line
height, by which the table's rows above the bottom one are counted, is 14.5 px with a font of 10 and 17.4 px with
one of 12. `simulation-table`'s view widths (the Warnings column's 47) and `plot-dialog`'s hand pins were made in
KDE (Milestone 4). So `generate.sh` runs each probe in the session of its family's tables, whatever the session
it is started from: `kde_families` (`simulation-table`, `plot-dialog`) with `XDG_CURRENT_DESKTOP=KDE`, the others
without the session's variables (`XDG_CURRENT_DESKTOP`, `KDE_FULL_SESSION`, `GNOME_DESKTOP_SESSION_ID`). Every
other family gives the same tables in both sessions (2026-11-25). The drift of `RocketInfoPins.h` that Milestone
4's runs 2 and 3 saw from a KDE session (every row above the bottom one, `rowFromBottom` in lines, 7.9476 smaller
and one text's right alignment flipped; see History) came from the session alone: `--check` of all 25 families,
started from a KDE session on 2026-12-03 (Milestone 5's run 4), found every table the same, `RocketInfoPins.h`
included.

The tables are also compared on every platform CI builds, so what they pin must not depend on the platform's
libm. The view hashes of `preset-chooser` did: they hashed the bundled presets' digests, and a digest covers the
preset's material density, which `ComponentPresetFactory` derives for a nose cone with a HAACK or POWER shape and
a mass (the six nose cones of `internal/semroc-legacy.orc`) from the volume of that shape, through `acos`, `sin`
and `pow`. macOS gives BNC-55ACP a density 1 ulp above Linux's and Java's, which changed every nose cone view
that holds it (CI run 40560521356: the 1252 and 725 rows of `PresetChooserPins.h`, the NOSE_CONE view and sorts
of `hand-pinned.txt`). So a view hashes a key per row: the preset's digest, but for a preset of that rule
`<type>|<manufacturer's simple name>|<part number>` (the identity an `.ork` file stores for a preset, without the
digest): `ComponentPresetTableProbe.viewKey()` here, `presetViewKey()` in
`tests/gui/dialogs/preset/PresetTableTestSupport.h`, whose rule is the core preset golden's
`hasTranscendentalDensity()` (which compares those six densities within a tolerance and not their digests,
decision O-M3-14). Every other digest comes from `+ - * /`, `sqrt` and the files' texts. The six part numbers
differ, so a hash still sees each row's place. No view order or text filter depends on such a value: the only
cell that shows one, the Material's, rounds the density to 0.001 g/cm³, and none of the six lies within 3e-5
g/cm³ of a rounding boundary.

## History

The probes and generators were written by Milestone 2's parts G1 (`scale-figure`), G2 (`figure-paint`), G3
(`rocket-info`), G4 (`ribbon`), B2 (`material-binding`), B4 (`material-combo`), T3 (`ClipboardProbe` and the
component tables' generators) and the fixer of group T (`actions-rules`) of run 2, P1 (`rocket-panel`) and P2
(`preferences`) of run 3, and the M2 component-tree scout (`ActionsProbe`, `DndProbe`), and moved here in run
4, unchanged but for: the probes' package (`probe`); the motor database comes from `-Dprobe.motors` (it was a
path of the author's machine); OpenRocket's log goes to standard error, so the transcripts need no filtering;
the generators format with the repository's `.clang-format` wherever they write, name this directory in the
headers they write and read their probes' sources from it; the two component generators carry the run-2
amendments of the tables as `EDITS`; `figure-paint` and `rocket-info` seed OpenRocket's UUIDs. Every table
regenerated as committed, but for those two families, which until then compared apart from the unseeded
runs' noise (`compare_paint_pins.py`, `compare_info_pins.py`): their tables were rewritten once in the seeded
order, and they compare byte for byte like the others ("Reproducibility").

Milestone 3 added `thrust-curves` (run 1, part K5, from the M3 plot scout's `ThrustCurveChartProbe`): the
first family of a probe that runs under `xvfb-run` besides `rocket-panel`, and the first whose table pins
every motor set of the bundled database. The run's fixer had its generator write each table as a
`std::array` of a stated size instead of through `std::to_array` (the repository's other tables of hundreds
of rows are written so; MSVC had never evaluated a `std::to_array` of over a thousand rows), the rows
unchanged. Run 2's part M4 added `motor-chooser`, the first family whose probe runs OpenRocket twice, once as
it is and once with a QtRocket fix made from outside.

Run 2 added `flight-config` (part F2, from the M3 config-tab scout's `NamesProbe`, run on OpenRocket's own
table models and renderers instead of copies of their code, its output tab-separated, as the names hold
" | "), and its part 2 (part F3, from the scout's `TabProbe`: its scenarios split so that a step where
QtRocket's fix of an OpenRocket bug shows ends its scenario, the dialogs' answers read back from the dialogs,
the events' origins, the bug 5 and bug 6 EDITS, and the whole state after every step).

`preset-chooser` came in run 2 (group S): parts S1 to S3 wrote `PresetGuiProbe` and its five probes, whose
values the tests pin by hand; part S4 added `PresetChooserProbe` (from the M3 presets scout's
`PresetChooserProbe`, seeded, its scenarios kept and its transcript made a table) and `PresetChooserPins.h`;
part S5 added `NewComponentCancelProbe` to `PresetGuiProbe`. The group's fixer committed the scratch probes of
parts S4 and S5 that tests pinned by hand (`ConfigPresetRowProbe`, `DialogKeysProbe` and `SpaceRobotProbe`, their
transcripts as the parts printed them, under a section line each) and added `PresetTableInputProbe` and `PresetShownProbe`, with
`ShownChooser` for what the shown probes share. After the run's merge, macOS CI failed the nose cone views that
hold BNC-55ACP, one of the six presets whose digest is not the same on every platform, and the views took a key
per row instead of the digest ("Reproducibility"): the section line and 21 MD5s on 13 lines of `hand-pinned.txt`
and 9 views of `PresetChooserPins.h` changed.

Run 3's part Y1 added `open-designs` (from the M3 tests-exit scout's `ConfigTablesProbe`, which built OpenRocket's
real panel without a frame over the examples and the test rockets' makers: generalised to the exit suite's 66
loaded designs in their environments, seeded, with the panel of a `BasicFrame` as the `flight-config` operations
probe makes it, the design's selection after the tab took the spotlight, and the tables printed as
`FlightConfigurationTablesProbe` prints them). Part Y2 added its second probe, `OpenDesignsPartsLibraryProbe` (the
M3 tests-exit scout's E4: the parts library of each component of the examples, `PresetChooserProbe`'s dialog
made for the loaded and settled designs over the bundled presets). Its review moved the rows of the structs both
`flight-config` and `open-designs` write into the `flight-config` generator's row functions (both headers stayed
byte for byte the same).

Milestone 4's run 2, part T1, added `simulation-table` (from the M4 sim-tab scout's `SimTabProbe`: its table and
status scenarios, taking a list of designs, seeded, the scenarios' runs moved to the one simulation tests may run,
QtRocket's answers for bugs 23 and 25 beside OpenRocket's), the first family whose table is JSON
(`tests/data/goldens/gui/`) rather than a C++ header. Part T2 added its `SimulationTableViewProbe` (the column
chooser, the keys and the header of the table view; pinned by hand). Its review gave QtRocket's warnings order a
row without data last when descending (as `DefaultRowSorter` and QtRocket sort a missing value) and the scenarios
the warnings column's orders (the designs' rows stayed byte for byte the same). Run 3's part Y1 passed it the
whole list of `OpenDesignsExitGolden`'s 66 designs (the sixteen examples' tables stayed byte for byte the same), for
the suite's test of the "Flight simulations" tab.

Milestone 4's run 3, part Y2, added `simulation-dialog` (the M4 tests-exit scout's E4; the walk of the M4
sim-config scout's `SimConfigDialogWalk` in the form of run 2's probes `simulation-options` and
`simulation-warnings`, over every simulation of `OpenDesignsExitGolden`'s 66 designs as the tab's Edit opens it,
then cancelled), for the suite's test of the settings dialog of every simulation.

`rocket-info`'s second probe, `RocketInfoFlightProbe`, came in Milestone 4's run 2 (part G2: the flight block of
each design of `OpenDesignsExitGolden` and seven states of its own, the first JSON table of the family). Run 3's
part Y3 gave it the estimate's run of the four designs whose estimate runs, for the exit suite of the flight block
(`open_designs_flight_block_exit_tests.cpp`): the table's schema 2, with a `run` for each scenario (null but for
those four), the rest of it byte for byte the same. Runs 2 and 3 ran the probes from a KDE session, where
`RocketInfoPins.h`, the family's other table, made outside one, came out with every row above the bottom one
(`rowFromBottom`, in lines) 7.9476 smaller and one text's right alignment flipped (583 lines), while the tables
of two families made there, `simulation-table` and `plot-dialog`, differ outside a KDE session. Run 4's part A1
found the cause (FlatLaf's UI scale, "Reproducibility") and made `generate.sh` run each family in the
session of its tables (`kde_families`); since then every table regenerates byte for byte from either session.

Milestone 5's run 1, part C3, added `scale-dialog` (the M5 scale scout's `ScaleProbe`, which drove the real dialog
by reflection on its models: its cases generalised to steps a user takes in the dialog, the designs settled and
seeded, the changes placed as QtRocket's `placedLineChanges()` places them, the diameters of the initial size and
QtRocket's fix of bug 71 added), with the shared `DesignInjectors.java` (`simulation-dialog`'s set-up, copied).
Its review added the four `shoulder-*` cases (no case had scaled a transition's shoulders).

Milestone 5's run 1, part N2, added `calipers` (the M5 calipers scout's `CaliperSnapProbe`: its scenarios cut to the
table's size and two test rockets added, the fixes of bugs 86 and 87 computed by their rules, the searches run over
QtRocket's list in tree order, and the table made compact JSON).

Milestone 5's run 1, part N3, added `design-tab` (the M5 tests-exit scout's `DesignTabInventoryProbe`: its Rocket's
dialog fixed, the configuration dialog's header, the decal example, the selections' popups, the caliper panel and
popup, the dialogs of Milestone 5 and the M5 preference pages added, the configuration dialogs' other tabs walked
in summary, every entry with an id and the keys the translator was asked for) and `appearance-panel` (the scout's
`AppearancePanelProbe` over the 66 designs, every field's state, the dialog's tabs, shared walks), with
`shared/probe/SwingFacts.java` and `RecordingTranslator.java`.

Milestone 5's run 1, part N4, added `materials` (the M5 materials scout's `MaterialsProbe` and
`MaterialsFramesProbe` in one probe with real frames: their scenarios answered from inside the dialogs' modal loops
instead of a polling thread, each from a fresh application, seeded, with QtRocket's results of the fixes of bugs
73-85, the dialogs walked by `SwingFacts`, and the transcript made JSON) and the UI, Materials and Graphics pages to
`preferences` (from the M5 shell scout's `UiPageProbe`; the walks' marks, a probe-side table of what QtRocket shows).

Milestone 5's run 1, after its review: `calipers` reads the CG and CP from a headless `RocketPanel`'s carets (its
own computation kept as a check); `SwingFacts` gives no key to a text OpenRocket's translator was never asked for
(`RecordingTranslator` also records the keys of `get(base, text)`), and `design-tab` and `materials` name the widgets
that show a value by their model's property; `materials` pins bug 85 for Edit, Delete and Revert all too (saved
designs); `preferences`' UI page marks the font size `value` and its steps (`MARKS UI-STEPS`), and the Graphics
page's last typing is a step of its own. The tables changed only through their generators.

Milestone 5's run 3, part P3: `materials` pins bug 85 for the Delete the page refuses too (the scenario
`delete-document-material-in-use`, a document material in use: bugs 84 and 85, QtRocket's design left as it was,
saved with nothing to undo, where OpenRocket's MASS_CHANGE makes it modified and undoable); only that scenario's
`bugs`, `rules` and `qtRocket` lines changed. Two runs gave the same table.

Milestone 6's run 1, part N1, added `figure3d-meshes` (the M6 meshes scout's `MeshProbe`: its text made JSON of fixed
form, the 66 designs of the exit suite in their environments, seeded and settled, eight samples by a rule, the fin
faces recorded by their invariants, the small cases of `cases.txt` dumped in full, and QtRocket's fixes of bugs 104-114
built by edited copies of OpenRocket's sources), the first family whose probe compiles sources it does not hold
(`probe_sources` in `generate.sh`) and whose table is a directory (`finish_directory`).

Milestone 6's run 1, part N2, added `figure3d-materials` (the M6 rendering scout's `Material3DProbe`: the 66 designs
and four cases bound in the three modes by an instrumented copy of OpenRocket's binder, with QtRocket's fixes of bugs
115-117), and moved `CanonicalJson.java` and the generator's annotation of Java's values into `shared/`
(`figure3d-meshes`' tables unchanged: `--check` gave "same").

Milestone 6's run 1, part N3, added `figure3d-scene` (the M6 scene scout's `ScenePickProbe`: its camera lines and pick
grids made JSON of fixed form over the 66 designs and four cases, the steps extended to every operation of the design
view's camera, rays and samples added to the picks, the two scenes of CameraPointOfInterestPassTest, and the picks made
on `figure3d-meshes`' meshes with QtRocket's fixes, whose probe classes and copies it compiles).

Milestone 6's run 1, part N4, added the steps of the Graphics page's 3D group to `preferences` (with QtRocket's fix
of bug 124 and Java's line beside it) and the surfaces of the 3D views to `design-tab` (the design view with 3D
disabled, in 3D, with the pan mode on, and View settings with a live 3D view: OpenRocket's own 3D view under xvfb, as
the M6 settings scout's `Live3DProbe` showed); the earlier tables and surfaces stayed byte for byte the same.

Milestone 6's run 1, its fixer of group N (after the reviews): `figure3d-meshes` counts a fin set's face triangles
apart from the digests' (JTS keeps a repeated point as degenerate triangles that QtRocket's ear clipper of the welded
outline does not make: the faces record their welded points, and the probe checks that the triangles that are not
degenerate number them less two), counts each surface's "fragile" triangles (those the last bits of a position could
classify otherwise), records a case's totals, reads a second, inactive stage in `cases.txt`, and adds the cases of the
branches no design took (rail buttons without base, flange, inner cylinder or step; the straight-cone transition
shapes and HAACK; a fore shoulder on a curved hollow transition; a tube's edges partitioned with its inside; a hidden
component and an inactive stage; the carets at MEDIUM and HIGH); `figure3d-scene` runs the scaled design through every
step, adds the drag sensitivities 2.5 and 0.3 and the hidden and inactive-stage cases; `figure3d-materials` adds a fin
set's separate inside appearance and a hidden component (the steps `setSeparateInside`, `setInsidePaint`,
`setVisible`). Two runs of each gave the same tables.

Milestone 6's run 3, part S2 (the Graphics page's 3D group shown): `preferences` marks the group's walk lines `""`
but for the level of detail's combo, `items` (`kGraphicsPageWalkMarks`; the generator no longer accepts `M6`); the
walk's and the steps' lines stayed byte for byte the same. Two runs of `--check` gave the same table.

Milestone 7's run 2, part O4, added `optimizer` (from the M7 optimizer scout's `OptimizerProbe` part "modifiers" and
its `OptimizerDialogProbe`: the examples settled and their copies' modifiers with their keys, the current values in
the services' own simulation and the first one, the parameters with their keys, and the dialog's walk and modifier
tree before and after adding three modifiers); its generator applies QtRocket's fix of OpenRocket bug 167 (the default
range of a negative value) to OpenRocket's values. Two runs of `--check` gave the same table.

Milestone 7's run 4, part N5, added `landing-dispersion` (the Monte Carlo setup dialog over the 16 examples and the
results dialog over the monte-carlo goldens' own results, run again by the probe and checked against the goldens' CSV
exports). Two runs of `--check` gave the same table.

Milestone 7's run 4, part T2, added `custom-expressions` (OpenRocket's Custom Expressions dialog and the builder of
each row over three designs OpenRocket made and saved itself, kept beside the table, and the types of a run with
custom expressions in the simulation dialog's plot and export tabs). Two runs of `--check` gave the same directory.

Milestone 7's run 4, part T3, added `simulation-extensions` (OpenRocket's simulation options tab and configurators over
the simulations of the examples that hold extensions, and the edits of `SimulationExtensionsExitGolden`), with
QtRocket's fixes of OpenRocket bugs 136, 139 and 140 applied by the generator. Two runs of `--check` gave the same table.

Milestone 8's run 2, part G5, added `svg-options-dialog` (OpenRocket's SVG Export Options dialog over "A simple model
rocket", with and without a component selected, with the default options and with another set stored), checked against
the SVG export goldens of `tools/openrocket-interchange`; the run's review added the two cases whose stored numbers lie
outside the fields' bounds. Two runs of `--check` gave the same table.

Milestone 8's run 3, part D1, added `print-dialog` (OpenRocket's Print or export dialog over the 16 examples, its tree
of what can be printed in both shapes, clicks on the boxes of three of them, and the dialog and the Print settings
dialog themselves), each as OpenRocket has it and with QtRocket's fixes of OpenRocket bugs 246 to 249 and 251 made by
the probe. Two runs of `--check` gave the same table.

Milestone 8's run 3, part D4, added `monte-carlo-report-options` (OpenRocket's choice of the simulations of the Monte
Carlo report over "A simple model rocket", as it opens and after nine steps), as OpenRocket has it: no fix is applied.
Two runs of `--check` gave the same table.

Milestone 8's run 4, part F2, gave the virtual displays 96 dpi on every machine (Fedora's Xvfb has 100 by default,
which changed the tables) and wrote `design-tab` again: the UI page's font size, 12 at 96 dpi, had been 13. Every
other family that uses a display gave the same table.

The other generators of GUI-related tables: `tools/openrocket-panel-pins` (the configuration panels' pins),
`tools/openrocket-goldens/figure-pins` (the core's figure shapes), `tools/openrocket-component-factory`,
`tools/openrocket-fin-import`, `tools/openrocket-expression-parser` and `tools/openrocket-gui-reference`.
Probes whose output tests pin by hand without a table are in `tools/openrocket-probes`.
