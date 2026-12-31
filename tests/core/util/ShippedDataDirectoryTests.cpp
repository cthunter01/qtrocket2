// Tests of util/ShippedDataDirectory.h, where a program finds the data it ships with. QtRocket's
// own. The rule goes by the path alone, so the macOS bundle is tested on every system.

#include "QtRocket/util/ShippedDataDirectory.h"

#include <filesystem>

#include <gtest/gtest.h>

namespace
{

using QtRocket::ShippedDataDirectory;

/// The root of the paths below, "/" (on Windows a root without a drive).
[[nodiscard]] std::filesystem::path root()
{
    return {"/"};
}

TEST(ShippedDataDirectory, IsInShareBesideTheDirectoryOfTheProgram)
{
    const std::filesystem::path prefix = root() / "opt" / "Qt Rocket";
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(prefix / "bin"),
              prefix / "share" / "QtRocket");
    // An AppImage's, mounted or unpacked.
    EXPECT_EQ(
        ShippedDataDirectory::forProgramDirectory(root() / "tmp" / ".mount_QtRock" / "usr" / "bin"),
        root() / "tmp" / ".mount_QtRock" / "usr" / "share" / "QtRocket");
}

TEST(ShippedDataDirectory, IsInTheResourcesOfAMacApplication)
{
    const std::filesystem::path contents = root() / "Applications" / "QtRocket.app" / "Contents";
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(contents / "MacOS"),
              contents / "Resources" / "QtRocket");
    // Under another name, as a user or the Finder gives a second copy.
    const std::filesystem::path copy =
        root() / "Applications" / "QtRocket 0.9.app copy.app" / "Contents";
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(copy / "MacOS"),
              copy / "Resources" / "QtRocket");
}

TEST(ShippedDataDirectory, TakesOnlyAWholeBundleForOne)
{
    const std::filesystem::path application = root() / "Applications" / "QtRocket.app";
    // Another directory of the bundle.
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(application / "Contents" / "Helpers"),
              application / "Contents" / "share" / "QtRocket");
    // The same names in another order, or without the bundle around them.
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(application / "MacOS"),
              application / "share" / "QtRocket");
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(root() / "opt" / "Contents" / "MacOS"),
              root() / "opt" / "Contents" / "share" / "QtRocket");
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(root() / "QtRocket.app" / "bin"),
              root() / "QtRocket.app" / "share" / "QtRocket");
    // A hidden directory named ".app" has no name before the extension.
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(root() / ".app" / "Contents" / "MacOS"),
              root() / ".app" / "Contents" / "share" / "QtRocket");
}

TEST(ShippedDataDirectory, NormalisesThePathBeforeItLooks)
{
    const std::filesystem::path contents = root() / "QtRocket.app" / "Contents";
    // A separator at the end is no directory of its own.
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(contents / "MacOS" / ""),
              contents / "Resources" / "QtRocket");
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(root() / "opt" / "bin" / ""),
              root() / "opt" / "share" / "QtRocket");
    EXPECT_EQ(
        ShippedDataDirectory::forProgramDirectory(contents / "Resources" / ".." / "MacOS" / "."),
        contents / "Resources" / "QtRocket");
}

TEST(ShippedDataDirectory, KeepsARelativePathRelative)
{
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory("bin"),
              std::filesystem::path("share") / "QtRocket");
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(std::filesystem::path("QtRocket.app") /
                                                        "Contents" / "MacOS"),
              std::filesystem::path("QtRocket.app") / "Contents" / "Resources" / "QtRocket");
    const std::filesystem::path above = std::filesystem::path("..") / "share" / "QtRocket";
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(""), above);
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory("."), above);
    EXPECT_EQ(ShippedDataDirectory::forProgramDirectory(root()), root() / "share" / "QtRocket");
}

}  // namespace
