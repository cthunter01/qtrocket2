#pragma once

#include <filesystem>

namespace QtRocket
{

/// Where a program of QtRocket finds the data it ships with (the repository's data/: the motor
/// database, the component presets, the example designs and the fonts of the printed pages), seen
/// from the place of the program itself. QtRocket's own: OpenRocket reads its data from its jar.
/// Both programs ask here, the command-line tool (cli/DataDirectory) and the GUI
/// (gui/app/DataPaths):
///
/// - a program in <name>.app/Contents/MacOS, a macOS application bundle, has its data in
///   <name>.app/Contents/Resources/QtRocket, as Apple wants the files of an application in
///   Contents/Resources: the GUI of every macOS build, and the tool beside it in the packaged
///   application (packaging/macos/Target.cmake);
/// - every other program has it in ../share/QtRocket: an archive, an AppImage, an installation and
///   the build tree have <prefix>/share beside <prefix>/bin.
///
/// The path of the program alone decides, on every system alike, so the tests of each cover both
/// places. Nothing on the disk is looked at: whoever asks gives the program's own directory, not
/// that of a link it was started through, and gets a path whether or not the data is there.
class ShippedDataDirectory
{
public:
    ShippedDataDirectory() = delete;

    /// The data directory of a program that lies in the directory @p programDirectory, normalised.
    [[nodiscard]] static std::filesystem::path forProgramDirectory(
        const std::filesystem::path& programDirectory);
};

}  // namespace QtRocket
