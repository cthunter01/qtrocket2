# GUI area dialogs: the other dialogs (errors, warnings, storage options, preferences, ...).
# Each source with its header (${gui_include_dir}/dialogs/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    ${gui_include_dir}/dialogs/ModalDialog.h
    AboutDialog.cpp ${gui_include_dir}/dialogs/AboutDialog.h
    BugReportDialog.cpp ${gui_include_dir}/dialogs/BugReportDialog.h
    BugReportEdit.cpp ${gui_include_dir}/dialogs/BugReportEdit.h
    CaptureDesignViewDialog.cpp ${gui_include_dir}/dialogs/CaptureDesignViewDialog.h
    CustomMaterialDialog.cpp ${gui_include_dir}/dialogs/CustomMaterialDialog.h
    DecalNotFoundDialog.cpp ${gui_include_dir}/dialogs/DecalNotFoundDialog.h
    DefaultUnitSelector.cpp ${gui_include_dir}/dialogs/DefaultUnitSelector.h
    DeploymentSelectionDialog.cpp ${gui_include_dir}/dialogs/DeploymentSelectionDialog.h
    DesignPreferencesPanel.cpp ${gui_include_dir}/dialogs/DesignPreferencesPanel.h
    DetailDialog.cpp ${gui_include_dir}/dialogs/DetailDialog.h
    DisplaySettingsDialog.cpp ${gui_include_dir}/dialogs/DisplaySettingsDialog.h
    EditDecalDialog.cpp ${gui_include_dir}/dialogs/EditDecalDialog.h
    ErrorWarningDialog.cpp ${gui_include_dir}/dialogs/ErrorWarningDialog.h
    ExportDecalSelectionDialog.cpp ${gui_include_dir}/dialogs/ExportDecalSelectionDialog.h
    FlightConfigurationValueDialog.cpp ${gui_include_dir}/dialogs/FlightConfigurationValueDialog.h
    GeneralPreferencesPanel.cpp ${gui_include_dir}/dialogs/GeneralPreferencesPanel.h
    GraphicsPreferencesPanel.cpp ${gui_include_dir}/dialogs/GraphicsPreferencesPanel.h
    IgnitionSelectionDialog.cpp ${gui_include_dir}/dialogs/IgnitionSelectionDialog.h
    InternalErrorDialog.cpp ${gui_include_dir}/dialogs/InternalErrorDialog.h
    LaunchPreferencesPanel.cpp ${gui_include_dir}/dialogs/LaunchPreferencesPanel.h
    LicenseDialog.cpp ${gui_include_dir}/dialogs/LicenseDialog.h
    MaterialEditPanel.cpp ${gui_include_dir}/dialogs/MaterialEditPanel.h
    MaterialTableModel.cpp ${gui_include_dir}/dialogs/MaterialTableModel.h
    MessageList.cpp ${gui_include_dir}/dialogs/MessageList.h
    OptionDialog.cpp ${gui_include_dir}/dialogs/OptionDialog.h
    PrefChoiceSelector.cpp ${gui_include_dir}/dialogs/PrefChoiceSelector.h
    PreferencesDialog.cpp ${gui_include_dir}/dialogs/PreferencesDialog.h
    PreferencesStore.cpp ${gui_include_dir}/dialogs/PreferencesStore.h
    RenameConfigDialog.cpp ${gui_include_dir}/dialogs/RenameConfigDialog.h
    SaveDesignInfoDialog.cpp ${gui_include_dir}/dialogs/SaveDesignInfoDialog.h
    ScaleDialog.cpp ${gui_include_dir}/dialogs/ScaleDialog.h
    SeparationSelectionDialog.cpp ${gui_include_dir}/dialogs/SeparationSelectionDialog.h
    SimulationPreferencesPanel.cpp ${gui_include_dir}/dialogs/SimulationPreferencesPanel.h
    StorageOptionsDialog.cpp ${gui_include_dir}/dialogs/StorageOptionsDialog.h
    SvgOptionPanel.cpp ${gui_include_dir}/dialogs/SvgOptionPanel.h
    SvgOptionsDialog.cpp ${gui_include_dir}/dialogs/SvgOptionsDialog.h
    TextureCreationDialog.cpp ${gui_include_dir}/dialogs/TextureCreationDialog.h
    ThrustCurveMotorPlotDialog.cpp ${gui_include_dir}/dialogs/ThrustCurveMotorPlotDialog.h
    UIPreferencesPanel.cpp ${gui_include_dir}/dialogs/UIPreferencesPanel.h
    UIPreviewPanel.cpp ${gui_include_dir}/dialogs/UIPreviewPanel.h
    UnitsPreferencesPanel.cpp ${gui_include_dir}/dialogs/UnitsPreferencesPanel.h
    WarningDialog.cpp ${gui_include_dir}/dialogs/WarningDialog.h
    WarningsPreferencesPanel.cpp ${gui_include_dir}/dialogs/WarningsPreferencesPanel.h
)

# The motor chooser (dialogs/motor/).
add_subdirectory(motor)

# The parts library (dialogs/preset/).
add_subdirectory(preset)

# The simulations' dialogs (dialogs/simulation/).
add_subdirectory(simulation)

# The plot dialog and the plot tab's panels (dialogs/plot/).
add_subdirectory(plot)

# The component analysis' dialogs (dialogs/componentanalysis/).
add_subdirectory(componentanalysis)

# The custom expressions' dialogs (dialogs/customexpression/).
add_subdirectory(customexpression)

# The simulation extensions' configurators (dialogs/extension/).
add_subdirectory(extension)

# The rocket optimizer's dialogs (dialogs/optimization/).
add_subdirectory(optimization)

# The dialogs of Print design info (dialogs/print/).
add_subdirectory(print)
