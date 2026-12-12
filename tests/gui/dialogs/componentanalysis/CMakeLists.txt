# The tests of the component analysis' dialogs (gui/src/dialogs/componentanalysis), a subdirectory of the GUI area
# dialogs: XTests.cpp for the class X, lower_snake_case_tests.cpp for tests about no one class, and their helpers, in
# alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    CAPlotDialogTests.cpp
    ComponentAnalysisDialogTests.cpp
    ComponentAnalysisGeneralPanelTests.cpp
    ComponentAnalysisPlotExportPanelTests.cpp
    ComponentAnalysisTableModelTests.cpp
    ComponentAnalysisTestSupport.cpp
    ComponentSelectionDialogTests.cpp
)
