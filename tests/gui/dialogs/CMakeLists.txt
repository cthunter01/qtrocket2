# The tests of the GUI area dialogs (gui/src/dialogs): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    CaptureDesignViewDialogTests.cpp
    DecalNotFoundDialogTests.cpp
    DefaultUnitSelectorTests.cpp
    DeploymentSelectionDialogTests.cpp
    DesignPreferencesPanelTests.cpp
    DetailDialogTests.cpp
    DisplaySettingsDialogTests.cpp
    DisplaySettingsTestSupport.cpp
    ErrorWarningDialogTests.cpp
    FlightConfigurationValueDialogTests.cpp
    GeneralPreferencesPanelTests.cpp
    IgnitionSelectionDialogTests.cpp
    InternalErrorDialogTests.cpp
    LaunchPreferencesPanelTests.cpp
    MessageListTests.cpp
    ModalDialogTests.cpp
    OptionDialogTests.cpp
    PrefChoiceSelectorTests.cpp
    preferences_pages_golden_tests.cpp
    PreferencesDialogTests.cpp
    PreferencesPageTranscript.cpp
    PreferencesStoreTests.cpp
    RenameConfigDialogTests.cpp
    SaveDesignInfoDialogTests.cpp
    SeparationSelectionDialogTests.cpp
    SimulationPreferencesPanelTests.cpp
    StorageOptionsDialogTests.cpp
    ThrustCurveMotorPlotDialogTests.cpp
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
