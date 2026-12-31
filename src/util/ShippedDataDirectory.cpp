#include "QtRocket/util/ShippedDataDirectory.h"

#include <filesystem>

namespace QtRocket
{

namespace
{

/// Whether @p directory, normalised and without a separator at its end, is the directory of the
/// programs of a macOS application bundle: <name>.app/Contents/MacOS.
[[nodiscard]] bool isProgramDirectoryOfABundle(const std::filesystem::path& directory)
{
    const std::filesystem::path contents = directory.parent_path();
    return directory.filename() == std::filesystem::path("MacOS") &&
           contents.filename() == std::filesystem::path("Contents") &&
           contents.parent_path().extension() == std::filesystem::path(".app");
}

}  // namespace

std::filesystem::path ShippedDataDirectory::forProgramDirectory(
    const std::filesystem::path& programDirectory)
{
    std::filesystem::path directory = programDirectory.lexically_normal();
    if (!directory.has_filename() && directory.has_relative_path())
    {
        // A separator at the end: an empty last element.
        directory = directory.parent_path();
    }
    const std::filesystem::path place =
        isProgramDirectoryOfABundle(directory) ? "Resources" : "share";
    return (directory / ".." / place / "QtRocket").lexically_normal();
}

}  // namespace QtRocket
