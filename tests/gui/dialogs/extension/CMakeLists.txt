# The tests of the simulation extensions' configurators (gui/src/dialogs/extension), a subdirectory of the GUI area
# dialogs: XTests.cpp for the class X, lower_snake_case_tests.cpp for tests about no one class, and their helpers, in
# alphabetical order (ignoring case).
target_sources(QtRocket_gui_tests PRIVATE
    AbstractSimulationExtensionConfiguratorTests.cpp
    AirStartConfiguratorTests.cpp
    ExtensionConfiguratorTestSupport.cpp
    RollControlConfiguratorTests.cpp
    SimulationExtensionConfiguratorDialogTests.cpp
    SimulationExtensionConfiguratorsTests.cpp
    StopSimulationConfiguratorTests.cpp
)
