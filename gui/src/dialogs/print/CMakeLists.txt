# GUI area dialogs: the dialogs of Print design info (OpenRocket's swing gui/dialogs/PrintDialog and its tree,
# gui/print/components/), a subdirectory of the area.
# Each source with its header (${gui_include_dir}/dialogs/print/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    MonteCarloReportOptionsDialog.cpp ${gui_include_dir}/dialogs/print/MonteCarloReportOptionsDialog.h
    MonteCarloReportRunDialog.cpp ${gui_include_dir}/dialogs/print/MonteCarloReportRunDialog.h
    MonteCarloReportTableModel.cpp ${gui_include_dir}/dialogs/print/MonteCarloReportTableModel.h
    PrintDialog.cpp ${gui_include_dir}/dialogs/print/PrintDialog.h
    PrintedReportTexts.cpp ${gui_include_dir}/dialogs/print/PrintedReportTexts.h
    PrintSettingsDialog.cpp ${gui_include_dir}/dialogs/print/PrintSettingsDialog.h
    PrintTreeModel.cpp ${gui_include_dir}/dialogs/print/PrintTreeModel.h
    PrintTreeView.cpp ${gui_include_dir}/dialogs/print/PrintTreeView.h
)
