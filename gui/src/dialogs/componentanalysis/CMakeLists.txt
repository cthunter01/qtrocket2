# GUI area 9, dialogs: the component analysis' dialogs (OpenRocket's swing gui/dialogs/componentanalysis/: the
# component analysis dialog, its tabs and their panels, the component chooser and the plot dialog), a subdirectory of
# the area. The plot itself (CAPlot) is the area plot/'s.
# Each source with its header (${gui_include_dir}/dialogs/componentanalysis/X.h): AUTOMOC reads only the headers
# listed here.
target_sources(QtRocket_gui PRIVATE
    CAPlotDialog.cpp ${gui_include_dir}/dialogs/componentanalysis/CAPlotDialog.h
    ComponentAnalysisDialog.cpp ${gui_include_dir}/dialogs/componentanalysis/ComponentAnalysisDialog.h
    ComponentAnalysisGeneralPanel.cpp ${gui_include_dir}/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h
    ComponentAnalysisTableDelegate.cpp ${gui_include_dir}/dialogs/componentanalysis/ComponentAnalysisTableDelegate.h
    ComponentAnalysisTableModel.cpp ${gui_include_dir}/dialogs/componentanalysis/ComponentAnalysisTableModel.h
)
