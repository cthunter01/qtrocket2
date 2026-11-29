// QtRocket's temporary files (util/TemporaryFiles): one directory of its own, made at the first
// file and removed with all it holds when the object goes, in which the decal editor's files
// ("OR_graphics...", as Java's File.createTempFile()) and Create texture's directories
// ("OR_texture_...", Files.createTempDirectory()) are made.

#include "QtRocket/gui/util/TemporaryFiles.h"

#include <filesystem>
#include <optional>
#include <string>
#include <system_error>

#include <QDir>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui
{

namespace
{

using TemporaryFilesTest = Gui::Test::GuiTest;

/// Whether @p path names something that exists.
[[nodiscard]] bool isThere(const std::filesystem::path& path)
{
    std::error_code error;
    return std::filesystem::exists(path, error);
}

/// The name of @p path's last part.
[[nodiscard]] std::string nameOf(const std::filesystem::path& path)
{
    return QtStrings::toUtf8(QtStrings::fromPath(path.filename()));
}

/// A new file of @p files; an empty path (with a test failure) when none was made.
[[nodiscard]] std::filesystem::path madeFile(TemporaryFiles& files, const QString& suffix)
{
    const std::optional<std::filesystem::path> file =
        files.createFile(QStringLiteral("OR_graphics"), suffix);
    if (!file.has_value())
    {
        ADD_FAILURE() << "no file made";
        return {};
    }
    return *file;
}

/// A new directory of @p files; an empty path (with a test failure) when none was made.
[[nodiscard]] std::filesystem::path madeDirectory(TemporaryFiles& files)
{
    const std::optional<std::filesystem::path> directory =
        files.createDirectory(QStringLiteral("OR_texture_"));
    if (!directory.has_value())
    {
        ADD_FAILURE() << "no directory made";
        return {};
    }
    return *directory;
}

/// The directory of @p files; an empty path when it has none.
[[nodiscard]] std::filesystem::path directoryOf(const TemporaryFiles& files)
{
    return files.directory().value_or(std::filesystem::path());
}

TEST_F(TemporaryFilesTest, TheDirectoryIsMadeAtTheFirstFile)
{
    TemporaryFiles files;
    EXPECT_FALSE(files.directory().has_value());

    const std::filesystem::path file      = madeFile(files, QStringLiteral(".png"));
    const std::filesystem::path directory = directoryOf(files);
    ASSERT_FALSE(directory.empty());
    EXPECT_TRUE(std::filesystem::is_directory(directory));
    // In the system's temporary directory, named "QtRocket-" and six characters.
    EXPECT_EQ(directory.parent_path(), QtStrings::toPath(QDir::tempPath()));
    const std::string directoryName = nameOf(directory);
    EXPECT_EQ(directoryName.size(), std::string("QtRocket-XXXXXX").size());
    EXPECT_TRUE(directoryName.starts_with("QtRocket-"));
    // The file: in it, empty, "OR_graphics", six characters and the suffix.
    EXPECT_EQ(file.parent_path(), directory);
    EXPECT_TRUE(isThere(file));
    EXPECT_EQ(std::filesystem::file_size(file), 0U);
    const std::string fileName = nameOf(file);
    EXPECT_TRUE(fileName.starts_with("OR_graphics"));
    EXPECT_TRUE(fileName.ends_with(".png"));
    EXPECT_EQ(fileName.size(), std::string("OR_graphicsXXXXXX.png").size());
}

TEST_F(TemporaryFilesTest, EveryFileIsANewOneInTheSameDirectory)
{
    TemporaryFiles              files;
    const std::filesystem::path first  = madeFile(files, QStringLiteral(".png"));
    const std::filesystem::path second = madeFile(files, QStringLiteral(".png"));
    // A suffix without a dot (Java's "tmp" for a name without an extension).
    const std::filesystem::path third = madeFile(files, QStringLiteral("tmp"));
    EXPECT_NE(first, second);
    EXPECT_EQ(first.parent_path(), second.parent_path());
    EXPECT_EQ(third.parent_path(), first.parent_path());
    EXPECT_TRUE(nameOf(third).ends_with("tmp"));
    EXPECT_EQ(nameOf(third).size(), std::string("OR_graphicsXXXXXXtmp").size());
}

TEST_F(TemporaryFilesTest, ASuffixThatNamesADirectoryGivesNoFile)
{
    // "decals/a.b/c": Java's suffix ".b/c" names a directory that does not exist.
    TemporaryFiles files;
    EXPECT_FALSE(
        files.createFile(QStringLiteral("OR_graphics"), QStringLiteral(".b/c")).has_value());
    // The directory itself was made.
    EXPECT_TRUE(files.directory().has_value());
}

TEST_F(TemporaryFilesTest, MakesDirectoriesForTheTextures)
{
    TemporaryFiles              files;
    const std::filesystem::path made = madeDirectory(files);
    EXPECT_TRUE(std::filesystem::is_directory(made));
    EXPECT_EQ(made.parent_path(), directoryOf(files));
    EXPECT_TRUE(nameOf(made).starts_with("OR_texture_"));
    EXPECT_EQ(nameOf(made).size(), std::string("OR_texture_XXXXXX").size());
    EXPECT_NE(madeDirectory(files), made);
}

TEST_F(TemporaryFilesTest, EverythingGoesWithTheObject)
{
    std::filesystem::path directory;
    std::filesystem::path file;
    std::filesystem::path textures;
    {
        TemporaryFiles files;
        file = files.createFile(QStringLiteral("OR_graphics"), QStringLiteral(".png"))
                   .value_or(std::filesystem::path());
        textures =
            files.createDirectory(QStringLiteral("OR_texture_")).value_or(std::filesystem::path());
        directory = files.directory().value_or(std::filesystem::path());
        ASSERT_FALSE(directory.empty());
        ASSERT_TRUE(isThere(file));
        ASSERT_TRUE(isThere(textures));
    }
    EXPECT_FALSE(isThere(file));
    EXPECT_FALSE(isThere(textures));
    EXPECT_FALSE(isThere(directory));
}

}  // namespace

}  // namespace QtRocket::Gui
