# The tests of the plot dialog and the plot tab's panels (gui/src/dialogs/plot), a subdirectory of the GUI area
# dialogs: XTests.cpp for the class X, lower_snake_case_tests.cpp for tests about no one class, and their helpers, in
# alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    FlightEventTableModelTests.cpp
    GenericPlotPanelTests.cpp
    PlotDialogTests.cpp
    PlotDialogTestSupport.cpp
    PlotPanelTests.cpp
    PlotPanelTestSupport.cpp
    PlotTypeSelectorTests.cpp
    simulation_plot_panel_golden_tests.cpp
    simulation_plot_presets_golden_tests.cpp
    SimulationPlotDialogTests.cpp
    SimulationPlotPanelTests.cpp
    SimulationPlotTypeSelectorTests.cpp
)
