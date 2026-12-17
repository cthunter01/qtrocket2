# GUI area 10, dialogs: the custom expressions' dialogs (OpenRocket's swing gui/customexpression/: the expression
# builder, its operator and variable selectors and their tables; the custom expressions dialog and its panel), a
# subdirectory of the area.
# Each source with its header (${gui_include_dir}/dialogs/customexpression/X.h): AUTOMOC reads only the headers listed
# here.
target_sources(QtRocket_gui PRIVATE
    CustomExpressionDialog.cpp ${gui_include_dir}/dialogs/customexpression/CustomExpressionDialog.h
    CustomExpressionPanel.cpp ${gui_include_dir}/dialogs/customexpression/CustomExpressionPanel.h
    ExpressionBuilderDialog.cpp ${gui_include_dir}/dialogs/customexpression/ExpressionBuilderDialog.h
    ExpressionSelectorDialog.cpp ${gui_include_dir}/dialogs/customexpression/ExpressionSelectorDialog.h
    OperatorSelector.cpp ${gui_include_dir}/dialogs/customexpression/OperatorSelector.h
    OperatorTableModel.cpp ${gui_include_dir}/dialogs/customexpression/OperatorTableModel.h
    SelectorRowSorter.cpp ${gui_include_dir}/dialogs/customexpression/SelectorRowSorter.h
    VariableSelector.cpp ${gui_include_dir}/dialogs/customexpression/VariableSelector.h
    VariableTableModel.cpp ${gui_include_dir}/dialogs/customexpression/VariableTableModel.h
)
