# The tests of the GUI area main (gui/src/main): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    ComponentAddButtonsTests.cpp
    ComponentAnalysisRequestsTests.cpp
    ComponentEditingTests.cpp
    ConfigDialogRequestsTests.cpp
    CustomExpressionRequestsTests.cpp
    DecalExportTests.cpp
    DesignPanelTests.cpp
    display_settings_window_tests.cpp
    DocumentFileOperationsTests.cpp
    ExampleDesignsMenuTests.cpp
    ExampleDesignsTests.cpp
    FileMenusTestSupport.cpp
    flight_configuration_window_tests.cpp
    MainMenusTests.cpp
    MainWindowTests.cpp
    motor_chooser_prompt_tests.cpp
    OpenRocketClipboardTests.cpp
    OptimizationRequestsTests.cpp
    preferences_dialog_golden_tests.cpp
    preferences_window_tests.cpp
    PrintRequestsTests.cpp
    RecentFilesMenuTests.cpp
    RecentFilesTests.cpp
    rocket_panel_window_tests.cpp
    RocketActionsTests.cpp
    RockSimExportRequestsTests.cpp
    SaveFileNamesTests.cpp
    simulations_window_tests.cpp
    SplitPaneTests.cpp
    SvgExportRequestsTests.cpp
    UndoRedoActionsTests.cpp
    WidgetUserPromptsTests.cpp
    window_shortcuts_tests.cpp
    WindowManagerTests.cpp
)
