# The exit suites of Milestone 2 (plan section 9.5): a rocket designed from scratch in QtRocket's GUI
# (FromScratchExitGolden; the scenario's driver FromScratchScenario, its questions FromScratchPrompts and their tests)
# and the designs of OpenRocket opened in QtRocket's GUI (OpenDesignsExitGolden, with its list of designs OpenDesigns
# and its windows OpenDesignWindows; Milestone 4's flight block of their design views with the estimate on,
# OpenDesignsFlightBlockExitGolden; Milestone 5's checks of the Appearance tab and the same-colour selections,
# OpenDesignAppearanceChecks, and of the examples' decal images, OpenDesignDecalChecks; Milestone 6's 3D views of the
# same designs on the tests' headless 3D backend against the figure3d pins, OpenDesigns3DExitGolden, and the gl exit of
# a few of them on the application's OpenGL 3D backend, OpenDesigns3DExitOpenGl and OpenDesigns3DExitOpenGlEach with
# RocketPanel3DStressOpenGl, a gl file that gui.opengl runs, and the headless ports of RocketPanel3DStressTest);
# Milestone 3's scenarios of the Motors & Configuration tab (FlightConfigurationsExitGolden:
# FlightConfigurationScenario, FlightConfigurationPrompts), Milestone 4's of the Flight simulations tab
# (SimulationsExitGolden: SimulationsScenario, SimulationsPrompts and the driver's tests), Milestone 5's of the Design
# tab (DesignTabExitGolden, the reference scenario design-tab-edits: DesignTabScenario, DesignTabPrompts and the
# driver's tests, DesignTabScenarioTest) and Milestone 6's of the design view's 3D views (DesignView3DExitGolden, the
# reference scenario design-view-3d: DesignView3DScenario, on DesignTabScenario, and the driver's tests,
# DesignView3DScenarioTest), with what their drivers do with the widgets (ScenarioInput); and Milestone 5's checklist
# of the Design tab's entries (DesignTabChecklistGolden: DesignTabChecklist, its tables DesignTabChecklistTables and
# the unit suite of its rules, DesignTabChecklist; Milestone 6's test of the view combo box's items among its tests),
# in alphabetical order (ignoring case). Their exit suites (the *ExitGolden* suites and DesignTabChecklistGolden) carry
# "Golden" in their names, so that tests/gui/CMakeLists.txt gives them the labels gui and golden (the flight block's
# test on the application's threads, OpenDesignsFlightBlockThreadsTest, is one of its threaded suites instead); the gl
# suites (*OpenGl*) run in the ctest gui.opengl, labels gui and gl; the other suites (the drivers' tests,
# *ScenarioTest, the unit suite DesignTabChecklist, the headless RocketPanel3DStressTest) have the label gui alone. The
# DISABLED_ writers of the interop check's saves (the suites *InteropSave, beside their scenarios, DesignTabInteropSave
# and DesignView3DInteropSave among them, FlightDataInteropSave, the flights QtRocket's GUI runs,
# flight_data_interop_tests.cpp, and Milestone 6's View3DSettingsInteropSave, the 3D document preferences View settings
# sets, view3d_settings_interop_tests.cpp; where they write: InteropSaves) carry no "Golden": ctest lists them disabled.
# Milestone 7: the component analysis through Tools > Component analysis over OpenRocket's examples against the gui-pins
# family component-analysis and the core's goldens (ComponentAnalysisExitGolden; its pin checks
# ComponentAnalysisDialogPinChecks).
# Milestone 7: the custom expressions through Tools > Custom expressions over designs OpenRocket saved, their edits, a
# run and its save, against the gui-pins family custom-expressions (CustomExpressionsExitGolden; its pin checks
# CustomExpressionsDialogPinChecks).
# Milestone 7: the simulation extensions in the simulation settings dialog over OpenRocket's examples, their edits, undo,
# save and a flight with extensions added through the menu, against the gui-pins family simulation-extensions
# (SimulationExtensionsExitGolden; its pin checks SimulationExtensionsDialogPinChecks).
# Milestone 7: the Monte Carlo analysis through the Flight simulations tab over OpenRocket's examples and the
# monte-carlo goldens' own results, against the gui-pins family landing-dispersion (MonteCarloExitGolden).
# Milestone 7: the rocket optimizer through Tools > Rocket optimization over OpenRocket's examples and the optimizer
# goldens' stability cases, against the gui-pins family optimizer (OptimizerExitGolden).
# Milestone 7: the DISABLED_ writers of the interop check's saves of examples changed with the analysis tools
# (ExtensionsInteropSave, CustomExpressionsInteropSave, OptimizedInteropSave and LandingDispersionInteropSave,
# analysis_interop_tests.cpp), each in an application of its own (InteropApplication).
# Milestone 7: the analysis tools in the GUI reference's scenario analysis-tools (schema version 6: the custom
# expressions, the simulation extensions, the Monte Carlo settings, the component analysis' conditions and a stability
# optimization with Apply, saved; AnalysisToolsExitGolden; its driver AnalysisToolsScenario, on DesignTabScenario, and
# the driver's tests AnalysisToolsScenarioTest; the DISABLED_ writer of its save for the interop check,
# AnalysisToolsInteropSave, beside it).
# Milestone 7: what those exits and writers share (AnalysisExitSupport: the services of the exits' windows, the settings
# dialog's sessions, the Flight simulations tab's buttons, the run dialog, the "Add extension" menu).
# Milestone 8: the RockSim import through File > Import > RockSim over the eleven RockSim design files of
# tests/data/rkt, against OpenRocket's own import of each (the goldens rocksim-<file>: its warnings and design,
# load.json, and its re-save; RockSimImportExitGolden, rocksim_import_exit_tests.cpp, whose windows open a file
# through OpenDesignWindows::openThroughFileImport()).
# Milestone 8: the SVG parts export through File > Export as > SVG, the tree's popup menu and the configuration dialog's
# menu over the 18 inputs of the SVG export goldens (the 16 examples and two synthetic designs), each opened through
# File > Open and exported as it opens, against OpenRocket's own sheets and single exports (SvgExportExitGolden with
# SvgExportExitGoldenSingles, SvgExportExitGoldenDialog and SvgExportExitGoldenInputs, svg_export_exit_tests.cpp, whose
# windows' exports the application's SvgExportRequests answers).
# Milestone 8: the RockSim export through File > Export as > RockSim over the 20 designs of the RockSim export goldens
# (the 16 examples and four synthetic designs), each opened through File > Open and exported as it opens, against
# OpenRocket's own export with QtRocket's fixes, and the warnings of what the format has no place for
# (RockSimExportExitGolden with RockSimExportExitGoldenCancelled and RockSimExportExitGoldenDesigns,
# rocksim_export_exit_tests.cpp, whose windows' exports the application's RockSimExportRequests answers).
# Milestone 8: the DISABLED_ writers of the interop check's saves of a RockSim design imported and of an example
# exported as RockSim (RockSimImportInteropSave and RockSimExportInteropSave, rocksim_interop_tests.cpp), each in an
# application of its own (InteropApplication), and an enabled twin of each, which does the same into a temporary
# directory.
# Milestone 8: Print design info through File > Print design info over the designs of the print goldens, each opened
# through File > Open and printed as it opens, with "Save as PDF" and with "Preview & Print", against OpenRocket's own
# pages with QtRocket's fixes (PrintExitGoldenDesigns, a test per design; PrintExitGoldenList checks the list);
# the Monte Carlo report of OpenRocket's own results through the window's cache (PrintExitGoldenMonteCarlo) and of an
# analysis run on the way, and every way out of the flow (PrintExitGoldenMonteCarloFlow, PrintExitGolden):
# print_exit_tests.cpp, whose windows' items the application's PrintRequests answers, with PrintExitSupport.
target_sources(QtRocket_gui_tests PRIVATE
    analysis_interop_tests.cpp
    analysis_tools_exit_tests.cpp
    AnalysisExitSupport.cpp
    AnalysisToolsScenario.cpp
    AnalysisToolsScenarioTests.cpp
    component_analysis_exit_tests.cpp
    ComponentAnalysisDialogPinChecks.cpp
    custom_expressions_exit_tests.cpp
    CustomExpressionsDialogPinChecks.cpp
    design_tab_checklist_exit_tests.cpp
    design_tab_exit_tests.cpp
    design_view_3d_exit_tests.cpp
    DesignTabChecklist.cpp
    DesignTabChecklistTables.cpp
    DesignTabChecklistTests.cpp
    DesignTabPrompts.cpp
    DesignTabScenario.cpp
    DesignTabScenarioTests.cpp
    DesignView3DScenario.cpp
    DesignView3DScenarioTests.cpp
    flight_configurations_exit_tests.cpp
    flight_data_interop_tests.cpp
    FlightConfigurationPrompts.cpp
    FlightConfigurationScenario.cpp
    FlightConfigurationScenarioTests.cpp
    from_scratch_exit_tests.cpp
    FromScratchPrompts.cpp
    FromScratchScenario.cpp
    FromScratchScenarioTests.cpp
    InteropApplication.cpp
    InteropSaves.cpp
    monte_carlo_exit_tests.cpp
    open_designs_3d_exit_tests.cpp
    open_designs_exit_tests.cpp
    open_designs_flight_block_exit_tests.cpp
    OpenDesignAppearanceChecks.cpp
    OpenDesignDecalChecks.cpp
    OpenDesigns.cpp
    OpenDesigns3DExitOpenGlTests.cpp
    OpenDesignWindows.cpp
    optimizer_exit_tests.cpp
    pasted_motor_mount_tests.cpp
    print_exit_tests.cpp
    PrintExitSupport.cpp
    rocket_panel_3d_stress_tests.cpp
    rocksim_export_exit_tests.cpp
    rocksim_import_exit_tests.cpp
    rocksim_interop_tests.cpp
    ScenarioInput.cpp
    simulation_extensions_exit_tests.cpp
    SimulationExtensionsDialogPinChecks.cpp
    simulations_exit_tests.cpp
    SimulationsPrompts.cpp
    SimulationsScenario.cpp
    SimulationsScenarioTests.cpp
    svg_export_exit_tests.cpp
    view3d_settings_interop_tests.cpp
)
