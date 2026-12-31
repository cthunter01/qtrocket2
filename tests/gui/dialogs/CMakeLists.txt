# The tests of the GUI area dialogs (gui/src/dialogs): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    AboutDialogTests.cpp
    BugReportDialogTests.cpp
    BugReportEditTests.cpp
    CaptureDesignViewDialogTests.cpp
    custom_material_dialog_golden_tests.cpp
    CustomMaterialDialogTests.cpp
    DecalNotFoundDialogTests.cpp
    DefaultUnitSelectorTests.cpp
    DeploymentSelectionDialogTests.cpp
    DesignPreferencesPanelTests.cpp
    DesignTabSurfaceLines.cpp
    DetailDialogTests.cpp
    DisplaySettingsDialogTests.cpp
    DisplaySettingsTestSupport.cpp
    EditDecalDialogTests.cpp
    ErrorWarningDialogTests.cpp
    ExportDecalSelectionDialogTests.cpp
    FlightConfigurationValueDialogTests.cpp
    GeneralPreferencesPanelTests.cpp
    GraphicsPreferencesPanelTests.cpp
    HelpDialogTestSupport.cpp
    IgnitionSelectionDialogTests.cpp
    InternalErrorDialogTests.cpp
    LaunchPreferencesPanelTests.cpp
    LicenseDialogTests.cpp
    material_edit_panel_golden_tests.cpp
    MaterialEditPanelTests.cpp
    MaterialTableModelTests.cpp
    MessageListTests.cpp
    ModalDialogTests.cpp
    OptionDialogTests.cpp
    PrefChoiceSelectorTests.cpp
    preferences_pages_golden_tests.cpp
    PreferencesDialogTests.cpp
    PreferencesPageTranscript.cpp
    PreferencesPageWalks.cpp
    PreferencesStoreTests.cpp
    RenameConfigDialogTests.cpp
    SaveDesignInfoDialogTests.cpp
    scale_dialog_golden_tests.cpp
    ScaleDialogTests.cpp
    SeparationSelectionDialogTests.cpp
    SimulationPreferencesPanelTests.cpp
    StorageOptionsDialogTests.cpp
    svg_options_dialog_golden_tests.cpp
    SvgOptionPanelTests.cpp
    SvgOptionsDialogPins.cpp
    SvgOptionsDialogTests.cpp
    SvgOptionsDialogTestSupport.cpp
    TextureCreationDialogTests.cpp
    ThrustCurveMotorPlotDialogTests.cpp
    ui_preferences_panel_golden_tests.cpp
    UIPreferencesPanelTests.cpp
    UIPreviewPanelTests.cpp
    UnitsPreferencesPanelTests.cpp
    WarningDialogTests.cpp
    WarningsPreferencesPanelTests.cpp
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
