#pragma once

// Where the GUI tests' DISABLED_ writers of the interop check put their saves (plan sections 7,
// 9.5, 10.5, 11.6 E7, 12.6 E8, 13.6 E6 and E7; tools/openrocket-goldens/README.md, "Interop
// check"): the writers FromScratchInteropSave (from_scratch_exit_tests.cpp),
// FlightConfigurationsInteropSave (flight_configurations_exit_tests.cpp), SimulationsInteropSave
// (simulations_exit_tests.cpp), DesignTabInteropSave (design_tab_exit_tests.cpp),
// DesignView3DInteropSave (design_view_3d_exit_tests.cpp, Milestone 6: the scenario of the design
// view in 3D), AnalysisToolsInteropSave (analysis_tools_exit_tests.cpp, Milestone 7: the scenario
// of the analysis tools, plan section 14.6), FlightDataInteropSave (flight_data_interop_tests.cpp),
// View3DSettingsInteropSave (view3d_settings_interop_tests.cpp, Milestone 6: a design whose 3D
// document preferences View settings set) and ExtensionsInteropSave,
// CustomExpressionsInteropSave, OptimizedInteropSave and LandingDispersionInteropSave
// (analysis_interop_tests.cpp, Milestone 7: examples changed with the analysis tools, plan section
// 14.6) and RockSimImportInteropSave and RockSimExportInteropSave (rocksim_interop_tests.cpp,
// Milestone 8: a RockSim design imported and saved, and an example exported as RockSim, the one
// file that is no .ork archive), which the filter '*InteropSave*' runs, after the core's
// OrkInteropSaves (tests/core/goldens/ork_interop_saves_tests.cpp), which removes their saves of
// an earlier run with its own (guiInteropInputs() of tests/core/goldens/GuiInteropInputs.h names
// their inputs).

#include <filesystem>
#include <string>
#include <string_view>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

/// The directory of the interop check's saves: the one the command-line argument
/// --interop-saves=<directory> of the test program names (GoogleTest keeps the arguments it does
/// not know), else interop-saves in the build tree, the directory above the bin/ of the test
/// program (build/<preset>/interop-saves, the default directory of interop.sh), as for the core's
/// saves.
[[nodiscard]] std::filesystem::path interopSavesDirectory();

/// InteropCheck's name of a GUI save of the input @p input: an .ork archive (a GUI's Save as saves
/// one) with the simulation data when @p withSimulationData, "<input>.zip-data.ork", else
/// "<input>.zip-nodata.ork".
[[nodiscard]] std::string interopArchiveName(std::string_view input, bool withSimulationData);

/// Copies @p file into interopSavesDirectory(), which it makes when it is missing, as @p name
/// ("<input>.<form>.ork", InteropCheck's name of the save, or guiRockSimExportFile() of
/// tests/core/goldens/GuiInteropInputs.h for the RockSim export), replacing the file of that name
/// an earlier run wrote; no other file is touched. The file written, or what went wrong (an IO
/// error).
[[nodiscard]] Result<std::filesystem::path> writeInteropSave(const std::filesystem::path& file,
                                                             std::string_view             name);

}  // namespace QtRocket::Gui::Test
