# GUI area 10, dialogs: the simulation extensions' configurators (OpenRocket's swing simulation/extension/: the
# configurator interface, its base and dialog, and the Air-start, Roll Control and Stop Simulation configurators of
# example/), a subdirectory of the area.
# Each source with its header (${gui_include_dir}/dialogs/extension/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    AbstractSimulationExtensionConfigurator.cpp
    ${gui_include_dir}/dialogs/extension/AbstractSimulationExtensionConfigurator.h
    AirStartConfigurator.cpp ${gui_include_dir}/dialogs/extension/AirStartConfigurator.h
    RollControlConfigurator.cpp ${gui_include_dir}/dialogs/extension/RollControlConfigurator.h
    ${gui_include_dir}/dialogs/extension/SimulationExtensionConfigurator.h
    SimulationExtensionConfiguratorDialog.cpp
    ${gui_include_dir}/dialogs/extension/SimulationExtensionConfiguratorDialog.h
    SimulationExtensionConfigurators.cpp ${gui_include_dir}/dialogs/extension/SimulationExtensionConfigurators.h
    StopSimulationConfigurator.cpp ${gui_include_dir}/dialogs/extension/StopSimulationConfigurator.h
)
