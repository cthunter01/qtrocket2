// The one way from the bytes of a picture inside a design to its pixels (util/DesignImageReader):
// the pictures Qt reads, by their content alone, and the SVGs it never does (decision O-M9-6).

#include "QtRocket/gui/util/DesignImageReader.h"

#include <cstddef>
#include <string_view>
#include <vector>

#include <QColor>
#include <QImage>
#include <QImageReader>
#include <QSize>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestPaths.h"
#include "figure3d/TextureTestSupport.h"
#include "util/SvgPictures.h"

namespace QtRocket::Gui
{

namespace
{

using DesignImageReaderTest = Test::GuiTest;

/// The bytes of the decal fixture @p file (tests/data/decals).
[[nodiscard]] std::vector<std::byte> fixtureBytes(std::string_view file)
{
    const Result<std::vector<std::byte>> bytes =
        readFile(QtRocket::Test::testDataDir() / "decals" / file);
    if (!bytes.has_value())
    {
        ADD_FAILURE() << bytes.error().message;
        return {};
    }
    return *bytes;
}

TEST_F(DesignImageReaderTest, ReadsThePicturesQtReads)
{
    struct Picture
    {
        std::string_view file;
        QSize            size;
    };
    for (const Picture& picture : {Picture{.file = "small.png", .size = {48, 32}},
                                   Picture{.file = "photo.jpg", .size = {64, 48}},
                                   Picture{.file = "pattern.gif", .size = {40, 30}}})
    {
        const std::vector<std::byte> bytes = fixtureBytes(picture.file);
        DesignImageReader            reader(bytes);
        EXPECT_EQ(reader.headerSize(), picture.size) << picture.file;
        const Result<QImage> image = reader.read();
        ASSERT_TRUE(image.has_value()) << picture.file << ": " << image.error().message;
        EXPECT_EQ(image->size(), picture.size) << picture.file;
    }
}

TEST_F(DesignImageReaderTest, ReadsThePixels)
{
    QImage source(2, 1, QImage::Format_ARGB32);
    source.setPixelColor(0, 0, QColor(120, 80, 40, 255));
    source.setPixelColor(1, 0, QColor(10, 20, 30, 128));
    const std::vector<std::byte> bytes = Gui::Test::encodedImage(source, "png");
    const Result<QImage>         image = DesignImageReader(bytes).read();
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_EQ(image->pixelColor(0, 0), QColor(120, 80, 40, 255));
    EXPECT_EQ(image->pixelColor(1, 0), QColor(10, 20, 30, 128));
}

TEST_F(DesignImageReaderTest, RefusesBytesThatAreNoPicture)
{
    for (const std::vector<std::byte>& bytes :
         {fixtureBytes("broken.png"), std::vector<std::byte>{}})
    {
        DesignImageReader reader(bytes);
        EXPECT_FALSE(reader.headerSize().isValid());
        const Result<QImage> image = reader.read();
        ASSERT_FALSE(image.has_value());
        EXPECT_EQ(image.error().code, ErrorCode::UNSUPPORTED_FORMAT);
        EXPECT_FALSE(image.error().message.empty());
    }
}

TEST_F(DesignImageReaderTest, RefusesEverySvgWhateverItsNameAndForm)
{
    for (const Gui::Test::SvgPicture& picture : Gui::Test::svgPictures())
    {
        DesignImageReader reader(picture.bytes);
        EXPECT_FALSE(reader.headerSize().isValid()) << picture.name;
        const Result<QImage> image = reader.read();
        ASSERT_FALSE(image.has_value()) << picture.name;
        EXPECT_EQ(image.error().code, ErrorCode::UNSUPPORTED_FORMAT) << picture.name;
    }
}

TEST_F(DesignImageReaderTest, QtItselfWouldReadTheSvgPicturesOfTheTests)
{
    // Without this the refusals above and in the three places that read a design's image would
    // prove nothing: Qt refuses an SVG it does not take for one, too.
    if (!QImageReader::supportedImageFormats().contains("svg"))
    {
        GTEST_SKIP() << "Qt's image plugin qsvg is not installed: Qt reads no SVG picture here";
    }
    for (const Gui::Test::SvgPicture& picture : Gui::Test::svgPictures())
    {
        const Gui::Test::ImageReadback image = Gui::Test::readImageBytes(picture.bytes);
        EXPECT_TRUE(image.valid) << picture.name << ": " << image.error.toStdString();
        EXPECT_TRUE(image.format.startsWith("svg")) << picture.name;
        EXPECT_EQ(image.size, QSize(48, 32)) << picture.name;
    }
}

}  // namespace

}  // namespace QtRocket::Gui
