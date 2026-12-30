# The tests of the dialogs of Print design info (gui/src/dialogs/print), a subdirectory of the GUI area dialogs:
# XTests.cpp for the class X, lower_snake_case_tests.cpp for tests about no one class, and their helpers, in
# alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    monte_carlo_report_options_golden_tests.cpp
    MonteCarloReportOptionsDialogTests.cpp
    MonteCarloReportOptionsPins.cpp
    MonteCarloReportRunDialogTests.cpp
    MonteCarloReportTableModelTests.cpp
    print_dialog_golden_tests.cpp
    print_settings_dialog_golden_tests.cpp
    print_tree_model_golden_tests.cpp
    PrintDialogPins.cpp
    PrintDialogTests.cpp
    PrintedReportTextsTests.cpp
    PrintSettingsDialogTests.cpp
    PrintTreeModelTests.cpp
    PrintTreeViewTests.cpp
)
