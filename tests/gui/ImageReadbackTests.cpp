// An image read back from a file, bytes or the clipboard (the helper of run 2's previews,
// captures and decals), on the decal fixtures (tests/data/decals/README.md).

#include "ImageReadback.h"

#include <cstddef>
#include <filesystem>
#include <vector>

#include <QByteArray>
#include <QClipboard>
#include <QColor>
#include <QFile>
#include <QGuiApplication>
#include <QIODevice>
#include <QImage>
#include <QSize>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "TestPaths.h"

namespace QtRocket::Gui
{

namespace
{

using ImageReadbackTest = Test::GuiTest;
using Test::ImageReadback;
using Test::readClipboardImage;
using Test::readImageBytes;
using Test::readImageFile;

/// tests/data/decals/@p name.
[[nodiscard]] std::filesystem::path decal(const char* name)
{
    return QtRocket::Test::testDataDir() / "decals" / name;
}

/// The bytes of the file @p file.
[[nodiscard]] QByteArray fileBytes(const std::filesystem::path& file)
{
    QFile input(QtStrings::fromPath(file));
    if (!input.open(QIODevice::ReadOnly))
    {
        ADD_FAILURE() << "cannot read " << file.string();
        return {};
    }
    return input.readAll();
}

/// Expects @p readback to be a valid image of @p format and @p size.
void expectImage(const ImageReadback& readback, const char* format, QSize size)
{
    EXPECT_TRUE(readback.valid) << readback.error.toStdString();
    EXPECT_EQ(readback.format, QByteArray(format));
    EXPECT_EQ(readback.size, size);
    EXPECT_EQ(readback.image.size(), size);
    EXPECT_TRUE(readback.error.isEmpty());
}

TEST_F(ImageReadbackTest, ReadsEachFixtureFromItsFile)
{
    expectImage(readImageFile(decal("small.png")), "png", QSize(48, 32));
    expectImage(readImageFile(decal("wide.png")), "png", QSize(300, 200));
    expectImage(readImageFile(decal("tall.png")), "png", QSize(40, 160));
    expectImage(readImageFile(decal("photo.jpg")), "jpeg", QSize(64, 48));
    expectImage(readImageFile(decal("pattern.gif")), "gif", QSize(40, 30));
}

TEST_F(ImageReadbackTest, ABrokenFileIsNoImage)
{
    // Named .png, holding text: Qt finds no format and reads nothing (without a warning).
    const ImageReadback broken = readImageFile(decal("broken.png"));
    EXPECT_FALSE(broken.valid);
    EXPECT_TRUE(broken.format.isEmpty());
    EXPECT_TRUE(broken.size.isEmpty());
    EXPECT_TRUE(broken.image.isNull());
    EXPECT_FALSE(broken.error.isEmpty());
    // A missing file neither.
    const ImageReadback missing = readImageFile(decal("missing.png"));
    EXPECT_FALSE(missing.valid);
    EXPECT_FALSE(missing.error.isEmpty());
}

TEST_F(ImageReadbackTest, TheFormatComesFromTheContentNotTheName)
{
    // A zip entry or a decal's bytes have no name; a file's name may lie.
    expectImage(readImageBytes(fileBytes(decal("photo.jpg"))), "jpeg", QSize(64, 48));
    expectImage(readImageBytes(fileBytes(decal("pattern.gif"))), "gif", QSize(40, 30));
    const ImageReadback broken = readImageBytes(fileBytes(decal("broken.png")));
    EXPECT_FALSE(broken.valid);
    EXPECT_FALSE(readImageBytes(QByteArray()).valid);
}

TEST_F(ImageReadbackTest, ReadsTheCoresBytes)
{
    // DecalImage::getBytes() gives std::byte.
    const QByteArray       bytes = fileBytes(decal("small.png"));
    std::vector<std::byte> core;
    core.reserve(static_cast<std::size_t>(bytes.size()));
    for (const char byte : bytes)
    {
        core.push_back(static_cast<std::byte>(byte));
    }
    expectImage(readImageBytes(core), "png", QSize(48, 32));
    EXPECT_FALSE(readImageBytes(std::vector<std::byte>()).valid);
}

TEST_F(ImageReadbackTest, ReadsTheClipboardsImage)
{
    // A capture copied to the clipboard; the test clears it afterwards.
    QClipboard& clipboard = *QGuiApplication::clipboard();
    EXPECT_FALSE(readClipboardImage().valid);
    QImage image(QSize(30, 20), QImage::Format_ARGB32);
    image.fill(QColor(Qt::blue));
    clipboard.setImage(image);
    const ImageReadback copied = readClipboardImage();
    EXPECT_TRUE(copied.valid);
    EXPECT_EQ(copied.size, QSize(30, 20));
    EXPECT_TRUE(copied.format.isEmpty());
    clipboard.clear();
    EXPECT_FALSE(readClipboardImage().valid);
}

TEST_F(ImageReadbackTest, TheFixturesAreSmall)
{
    // tests/data/decals/README.md: each under 10 KB.
    for (const char* name :
         {"small.png", "wide.png", "tall.png", "photo.jpg", "pattern.gif", "broken.png"})
    {
        EXPECT_LT(std::filesystem::file_size(decal(name)), 10U * 1024U) << name;
    }
}

}  // namespace

}  // namespace QtRocket::Gui
