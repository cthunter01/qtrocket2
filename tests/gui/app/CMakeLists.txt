# The tests of the GUI area app (gui/src/app): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    ApplicationContextTests.cpp
    ApplicationSessionTests.cpp
    ApplicationTests.cpp
    ApplicationThemeTests.cpp
    DataPathsTests.cpp
    DesktopExternalLauncherTests.cpp
    design_text_integration_tests.cpp
    design_window_integration_tests.cpp
    ManualStartupClock.cpp
    MotorDatabaseMetadataIOTests.cpp
    ScaleFactorEnvironmentTests.cpp
    simulation_window_integration_tests.cpp
    SplashWindowTests.cpp
    StartupClockTests.cpp
    StartupGuardTests.cpp
    StartupSplashTests.cpp
    StartupWorkTimerTests.cpp
    WindowPreferencesOpenerTests.cpp
)
