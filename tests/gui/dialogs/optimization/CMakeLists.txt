# The tests of the rocket optimizer's dialogs (gui/src/dialogs/optimization), a subdirectory of the GUI area dialogs:
# XTests.cpp for the class X, lower_snake_case_tests.cpp for tests about no one class, and their helpers, in
# alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    GeneralOptimizationDialogTests.cpp
    OptimizationDialogInput.cpp
    OptimizationDialogWindows.cpp
    OptimizationPlotDialogTests.cpp
    OptimizationSavePathPins.cpp
    OptimizationTestSupport.cpp
    OptimizationWorkerTests.cpp
    optimizer_flight_goal_tests.cpp
    optimizer_save_path_tests.cpp
    ParameterSelectionTableModelTests.cpp
    ParameterSelectionTableTests.cpp
    simulation_modifier_tree_golden_tests.cpp
    SimulationModifierTreeModelTests.cpp
    SimulationModifierTreeTests.cpp
)
