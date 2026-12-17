#pragma once

// What OpenRocket's "Add extension" menu of the simulation options tab shows and does: the
// transcript of the probe tools/openrocket-probes/extension-menu (ExtensionMenuProbe, OpenRocket
// 5f164fd0e, SwingPreferences of a fresh store, FlatLaf Light, under xvfb), section by section
// ("== <section>" there), pinned by hand: copied from its expected.txt. A change of the probe's
// transcript is reviewed against these pins (tools/openrocket-probes/README.md).

#include <array>
#include <string_view>

namespace QtRocket::Gui::Test::SimulationExtensionMenuPins
{

// clang-format off
/// menu A simple model rocket, Simulation 1
inline constexpr std::array<std::string_view, 14> kMenuSimpleModelRocket{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
};

/// menu Simulation extensions, No controlling
inline constexpr std::array<std::string_view, 20> kMenuNoControlling{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
    "  MENU [Copy extension] enabled=true",
    "    MENU [Active roll control] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "    MENU [Roll control + air-start] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "      ITEM [Air-start (100 m, 50 m/s)] enabled=true icon=false tip=null",
};

/// menu Simulation extensions, Active roll control
inline constexpr std::array<std::string_view, 20> kMenuActiveRollControl{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
    "  MENU [Copy extension] enabled=true",
    "    MENU [Active roll control] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "    MENU [Roll control + air-start] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "      ITEM [Air-start (100 m, 50 m/s)] enabled=true icon=false tip=null",
};

/// menu Simulation extensions, Roll control + air-start
inline constexpr std::array<std::string_view, 20> kMenuRollControlAndAirStart{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
    "  MENU [Copy extension] enabled=true",
    "    MENU [Active roll control] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "    MENU [Roll control + air-start] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "      ITEM [Air-start (100 m, 50 m/s)] enabled=true icon=false tip=null",
};

/// menu Simulation scripting, No controlling
inline constexpr std::array<std::string_view, 20> kMenuScripting{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
    "  MENU [Copy extension] enabled=true",
    "    MENU [Active roll control] enabled=true",
    "      ITEM [JavaScript script] enabled=true icon=false tip=null",
    "    MENU [Roll control + air-start] enabled=true",
    "      ITEM [JavaScript script] enabled=true icon=false tip=null",
    "      ITEM [JavaScript script] enabled=true icon=false tip=null",
};

/// popup
inline constexpr std::array<std::string_view, 1> kPopup{
    "  POPUP visible=true at x=5 y=24 button height=24",
};

/// add A simple model rocket, Simulation 1
inline constexpr std::array<std::string_view, 6> kAdds{
    "  STEP add [Launch conditions > Air-start] dialog=[Air-start (100 m, 50 m/s)] | added name=[Air-start (100 m, 50 m/s)] id=info.openrocket.core.simulation.extension.example.AirStart config={ } extensions=1",
    "  STEP add [Reports > CSV Save] dialog=none | added name=[CSVSave] id=info.openrocket.core.simulation.extension.example.CSVSave config={ } extensions=2",
    "  STEP add [Reports > Print Simulation] dialog=none | added name=[Print Simulation Values] id=info.openrocket.core.simulation.extension.example.PrintSimulation config={ } extensions=3",
    "  STEP add [Deprecated > Damping moment coefficient (Cdm) (built-in)] dialog=none | added name=[Damping moment coefficient (Cdm) (built-in)] id=info.openrocket.core.simulation.extension.example.DampingMoment config={ } extensions=4",
    "  STEP add [Control Enhancements > Roll Control] dialog=[Roll Control] | added name=[Roll Control] id=info.openrocket.core.simulation.extension.example.RollControl config={ } extensions=5",
    "  STEP add [Simulation Conditions > Stop Simulation] dialog=[Stop Simulation] | added name=[Stop Simulation] id=info.openrocket.core.simulation.extension.example.StopSimulation config={ } extensions=6",
};

/// menu after the adds: A simple model rocket, Simulation 1
inline constexpr std::array<std::string_view, 22> kMenuAfterTheAdds{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
    "  MENU [Copy extension] enabled=true",
    "    MENU [Simulation 1] enabled=true",
    "      ITEM [Air-start (100 m, 50 m/s)] enabled=true icon=false tip=null",
    "      ITEM [CSVSave] enabled=true icon=false tip=null",
    "      ITEM [Print Simulation Values] enabled=true icon=false tip=null",
    "      ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "      ITEM [Stop Simulation] enabled=true icon=false tip=null",
};

/// copy
inline constexpr std::array<std::string_view, 1> kCopy{
    "  STEP copy [Copy extension > Roll control + air-start > Air-start (100 m, 50 m/s)] dialog=[Air-start (100 m, 50 m/s)] | same object=false name=[Air-start (100 m, 50 m/s)] id=info.openrocket.core.simulation.extension.example.AirStart config={ } extensions=1",
};

/// menu after the copy: Simulation extensions, No controlling
inline constexpr std::array<std::string_view, 22> kMenuAfterTheCopy{
    "  MENU [Launch conditions] enabled=true",
    "    ITEM [Air-start] enabled=true icon=false tip=null",
    "  MENU [Reports] enabled=true",
    "    ITEM [CSV Save] enabled=true icon=false tip=null",
    "    ITEM [Print Simulation] enabled=true icon=false tip=null",
    "  MENU [Deprecated] enabled=true",
    "    ITEM [Damping moment coefficient (Cdm) (built-in)] enabled=true icon=false tip=null",
    "  MENU [Control Enhancements] enabled=true",
    "    ITEM [Roll Control] enabled=true icon=false tip=null",
    "  MENU [Simulation Conditions] enabled=true",
    "    ITEM [Stop Simulation] enabled=true icon=false tip=null",
    "  MENU [Scripts] enabled=true",
    "    ITEM [Java listeners] enabled=true icon=false tip=null",
    "    ITEM [JavaScript] enabled=true icon=false tip=null",
    "  MENU [Copy extension] enabled=true",
    "    MENU [No controlling] enabled=true",
    "      ITEM [Air-start (100 m, 50 m/s)] enabled=true icon=false tip=null",
    "    MENU [Active roll control] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "    MENU [Roll control + air-start] enabled=true",
    "      ITEM [Roll Control] enabled=true icon=false tip=null",
    "      ITEM [Air-start (100 m, 50 m/s)] enabled=true icon=false tip=null",
};

/// configure Simulation extensions, Roll control + air-start
inline constexpr std::array<std::string_view, 2> kConfigure{
    "  STEP configure [Roll Control] buttons=3 dialog=[Roll Control]",
    "  STEP configure [Air-start (100 m, 50 m/s)] buttons=3 dialog=[Air-start (100 m, 50 m/s)]",
};
// clang-format on

}  // namespace QtRocket::Gui::Test::SimulationExtensionMenuPins
