// The checks of the preview image of QtRocket's GUI saves (SavedPreviewChecks.h, plan 12.6 E6) on
// archives made here.

#include "SavedPreviewChecks.h"

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QColor>
#include <QImage>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using SavedPreviewChecks = Gui::Test::GuiTest;

/// The bytes of @p text.
[[nodiscard]] std::span<const std::byte> previewCheckBytes(std::string_view text)
{
    return std::as_bytes(std::span(text));
}

/// A PNG image of @p width x @p height, or no bytes with a test failure.
[[nodiscard]] std::vector<std::byte> previewCheckPng(int width, int height)
{
    QImage image(width, height, QImage::Format_ARGB32);
    image.fill(QColor(255, 255, 255));
    Result<std::vector<std::byte>> png = DesignViewImage::pngBytes(image);
    if (!png.has_value())
    {
        ADD_FAILURE() << png.error().toString();
        return {};
    }
    return *png;
}

/// An entry of an archive made here.
struct PreviewCheckEntry
{
    std::string            name;
    std::vector<std::byte> bytes;
};

/// The archive of @p entries, in their order, or no bytes with a test failure.
[[nodiscard]] std::vector<std::byte> previewCheckArchive(
    const std::vector<PreviewCheckEntry>& entries)
{
    ZipWriter writer;
    for (const PreviewCheckEntry& entry : entries)
    {
        writer.add(entry.name, entry.bytes);
    }
    Result<std::vector<std::byte>> archive = writer.finish();
    if (!archive.has_value())
    {
        ADD_FAILURE() << archive.error().toString();
        return {};
    }
    return *archive;
}

/// The entry rocket.ork of an archive made here.
[[nodiscard]] PreviewCheckEntry previewCheckDocument()
{
    const std::span<const std::byte> text = previewCheckBytes("<openrocket/>");
    return {.name = "rocket.ork", .bytes = std::vector<std::byte>(text.begin(), text.end())};
}

TEST_F(SavedPreviewChecks, AnArchiveWithAPreviewRightAfterTheDocumentPasses)
{
    for (const int height : {DesignViewImage::kPreviewMinHeight, DesignViewImage::kUnlaidHeight,
                             DesignViewImage::kPreviewMaxHeight})
    {
        const std::vector<std::byte> archive =
            previewCheckArchive({previewCheckDocument(),
                                 {.name  = "preview.png",
                                  .bytes = previewCheckPng(DesignViewImage::kPreviewWidth, height)},
                                 {.name = "thrustcurves/a.rse", .bytes = {std::byte{1}}}});
        EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfBytes(archive), "") << height;
    }
}

TEST_F(SavedPreviewChecks, AMissingOrMisplacedPreviewIsADifference)
{
    const std::vector<std::byte> png =
        previewCheckPng(DesignViewImage::kPreviewWidth, DesignViewImage::kUnlaidHeight);
    EXPECT_EQ(
        Gui::Test::savedPreviewDifferenceOfBytes(previewCheckArchive({previewCheckDocument()})),
        "the archive's entries are [rocket.ork], not rocket.ork, then preview.png");
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfBytes(
                  previewCheckArchive({previewCheckDocument(),
                                       {.name = "decals/a.png", .bytes = png},
                                       {.name = "preview.png", .bytes = png}})),
              "the archive's entries are [rocket.ork, decals/a.png, preview.png], not rocket.ork, "
              "then preview.png");
    EXPECT_NE(Gui::Test::savedPreviewDifferenceOfBytes(previewCheckBytes("no archive")), "");
}

TEST_F(SavedPreviewChecks, APreviewOfAnotherSizeOrNoImageIsADifference)
{
    EXPECT_EQ(
        Gui::Test::savedPreviewDifferenceOfBytes(previewCheckArchive(
            {previewCheckDocument(), {.name = "preview.png", .bytes = previewCheckPng(999, 700)}})),
        "its preview.png is 999 x 700, not 1000 x 600..800");
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfBytes(previewCheckArchive(
                  {previewCheckDocument(),
                   {.name = "preview.png", .bytes = previewCheckPng(1000, 801)}})),
              "its preview.png is 1000 x 801, not 1000 x 600..800");
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfBytes(previewCheckArchive(
                  {previewCheckDocument(),
                   {.name = "preview.png", .bytes = previewCheckPng(1000, 599)}})),
              "its preview.png is 1000 x 599, not 1000 x 600..800");
    const std::span<const std::byte> text = previewCheckBytes("not an image");
    EXPECT_NE(
        Gui::Test::savedPreviewDifferenceOfBytes(previewCheckArchive(
            {previewCheckDocument(),
             {.name = "preview.png", .bytes = std::vector<std::byte>(text.begin(), text.end())}})),
        "");
}

TEST_F(SavedPreviewChecks, OpenRocketsEntriesGetThePreviewAfterTheDocument)
{
    EXPECT_EQ(Gui::Test::withSavedPreviewEntry({"rocket.ork"}),
              (std::vector<std::string>{"rocket.ork", "preview.png"}));
    EXPECT_EQ(
        Gui::Test::withSavedPreviewEntry({"rocket.ork", "decals/a.png", "thrustcurves/b.rse"}),
        (std::vector<std::string>{"rocket.ork", "preview.png", "decals/a.png",
                                  "thrustcurves/b.rse"}));
    const Result<ZipArchive> archive = ZipArchive::fromBytes(previewCheckArchive(
        {previewCheckDocument(), {.name = "decals/a.png", .bytes = {std::byte{2}}}}));
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();
    EXPECT_EQ(Gui::Test::archiveEntryNames(*archive),
              (std::vector<std::string>{"rocket.ork", "decals/a.png"}));
}

TEST_F(SavedPreviewChecks, AnArchiveFileIsReadOrSaysWhyNot)
{
    // savedArchiveOf(): the archive a file holds; the file's error or the archive's when it cannot
    // be read as one, which savedPreviewDifferenceOfFile() gives as its difference.
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   saved = directory.resolve("saved.ork");
    const std::vector<std::byte>  png =
        previewCheckPng(DesignViewImage::kPreviewWidth, DesignViewImage::kUnlaidHeight);
    const std::vector<std::byte> bytes =
        previewCheckArchive({previewCheckDocument(), {.name = "preview.png", .bytes = png}});
    ASSERT_TRUE(writeFile(saved, bytes).has_value());
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(saved);
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();
    EXPECT_EQ(Gui::Test::archiveEntryNames(*archive),
              (std::vector<std::string>{"rocket.ork", "preview.png"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(saved), "");

    const std::filesystem::path missing = directory.resolve("missing.ork");
    EXPECT_FALSE(Gui::Test::savedArchiveOf(missing).has_value());
    EXPECT_TRUE(Gui::Test::savedPreviewDifferenceOfFile(missing).starts_with("no archive: "));
    const std::filesystem::path text = directory.write("text.ork", "no archive");
    EXPECT_FALSE(Gui::Test::savedArchiveOf(text).has_value());
    EXPECT_TRUE(Gui::Test::savedPreviewDifferenceOfFile(text).starts_with("no archive: "));
}

}  // namespace

}  // namespace QtRocket::Gui
