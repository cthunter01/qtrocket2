# GUI area dialogs: the simulations' dialogs (OpenRocket's swing gui/simulation/: the simulation settings dialog
# and its panels, the wind editor and its CSV import, the aerodynamic lookup, the run dialog, the export panel), a
# subdirectory of the area. It comes before the area simulation (the tab), which it never includes.
# Each source with its header (${gui_include_dir}/dialogs/simulation/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    AerodynamicLookupDialog.cpp ${gui_include_dir}/dialogs/simulation/AerodynamicLookupDialog.h
    CsvImportSettingsDialog.cpp ${gui_include_dir}/dialogs/simulation/CsvImportSettingsDialog.h
    CsvOptionsDialog.cpp ${gui_include_dir}/dialogs/simulation/CsvOptionsDialog.h
    LandingDispersionDialog.cpp ${gui_include_dir}/dialogs/simulation/LandingDispersionDialog.h
    LandingDispersionParameterModel.cpp ${gui_include_dir}/dialogs/simulation/LandingDispersionParameterModel.h
    LandingDispersionResultsDialog.cpp ${gui_include_dir}/dialogs/simulation/LandingDispersionResultsDialog.h
    LandingDispersionRunTableModel.cpp ${gui_include_dir}/dialogs/simulation/LandingDispersionRunTableModel.h
    LandingDispersionRunTableSorter.cpp ${gui_include_dir}/dialogs/simulation/LandingDispersionRunTableSorter.h
    MonteCarloAnalysisDriver.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloAnalysisDriver.h
    MonteCarloDistributionComboBox.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloDistributionComboBox.h
    MonteCarloDistributionDelegate.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloDistributionDelegate.h
    MonteCarloLabels.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloLabels.h
    MonteCarloMetricsPanel.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloMetricsPanel.h
    MonteCarloMetricTableModel.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloMetricTableModel.h
    MonteCarloTableView.cpp ${gui_include_dir}/dialogs/simulation/MonteCarloTableView.h
    MultiLevelWindEditDialog.cpp ${gui_include_dir}/dialogs/simulation/MultiLevelWindEditDialog.h
    MultiLevelWindTableModel.cpp ${gui_include_dir}/dialogs/simulation/MultiLevelWindTableModel.h
    MultiLevelWindTableView.cpp ${gui_include_dir}/dialogs/simulation/MultiLevelWindTableView.h
    RandomSeedControls.cpp ${gui_include_dir}/dialogs/simulation/RandomSeedControls.h
    RecoveryWarningsPanel.cpp ${gui_include_dir}/dialogs/simulation/RecoveryWarningsPanel.h
    SimulationConditionsPanel.cpp ${gui_include_dir}/dialogs/simulation/SimulationConditionsPanel.h
    SimulationConfigDialog.cpp ${gui_include_dir}/dialogs/simulation/SimulationConfigDialog.h
    SimulationExportPanel.cpp ${gui_include_dir}/dialogs/simulation/SimulationExportPanel.h
    SimulationExtensionList.cpp ${gui_include_dir}/dialogs/simulation/SimulationExtensionList.h
    SimulationExtensionMenu.cpp ${gui_include_dir}/dialogs/simulation/SimulationExtensionMenu.h
    SimulationOptionsPanel.cpp ${gui_include_dir}/dialogs/simulation/SimulationOptionsPanel.h
    SimulationRunDialog.cpp ${gui_include_dir}/dialogs/simulation/SimulationRunDialog.h
    SimulationWarningsPanel.cpp ${gui_include_dir}/dialogs/simulation/SimulationWarningsPanel.h
    TurbulenceIntensityText.cpp ${gui_include_dir}/dialogs/simulation/TurbulenceIntensityText.h
    WindLevelSummary.cpp ${gui_include_dir}/dialogs/simulation/WindLevelSummary.h
)
