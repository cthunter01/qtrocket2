# GUI area 9, dialogs: the rocket optimizer's dialogs (OpenRocket's swing gui/dialogs/optimization/: the Rocket
# optimization dialog, its tree of available parameters and its table of the parameters to optimize), a subdirectory
# of the area.
# Each source with its header (${gui_include_dir}/dialogs/optimization/X.h): AUTOMOC reads only the headers listed
# here.
target_sources(QtRocket_gui PRIVATE
    GeneralOptimizationDialog.cpp ${gui_include_dir}/dialogs/optimization/GeneralOptimizationDialog.h
    OptimizationPlotDialog.cpp ${gui_include_dir}/dialogs/optimization/OptimizationPlotDialog.h
    OptimizationWorker.cpp ${gui_include_dir}/dialogs/optimization/OptimizationWorker.h
    ParameterSelectionTable.cpp ${gui_include_dir}/dialogs/optimization/ParameterSelectionTable.h
    ParameterSelectionTableModel.cpp ${gui_include_dir}/dialogs/optimization/ParameterSelectionTableModel.h
    SimulationModifierTree.cpp ${gui_include_dir}/dialogs/optimization/SimulationModifierTree.h
    SimulationModifierTreeModel.cpp ${gui_include_dir}/dialogs/optimization/SimulationModifierTreeModel.h
)
