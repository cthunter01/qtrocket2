# The tests of the custom expressions' dialogs (gui/src/dialogs/customexpression), a subdirectory of the GUI area
# dialogs: XTests.cpp for the class X, lower_snake_case_tests.cpp for tests about no one class, and their helpers, in
# alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    CustomExpressionDialogTests.cpp
    CustomExpressionDialogTestSupport.cpp
    CustomExpressionPanelTests.cpp
    ExpressionBuilderDialogTests.cpp
    OperatorSelectorTests.cpp
    OperatorTableModelTests.cpp
    SelectorRowSorterTests.cpp
    VariableSelectorTests.cpp
    VariableTableModelTests.cpp
)
