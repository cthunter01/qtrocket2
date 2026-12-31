#include "QtRocket/gui/figure3d/TextureImage.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include <QColor>
#include <QImage>
#include <QRgb>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "TextureTestSupport.h"
#include "util/SvgPictures.h"

// The decoding half of OpenRocket's texture (Texture.java:587-631): the limits, the vertical flip,
// the bleed of the transparent texels, the orientation metadata ignored, and the refusals. The
// texels checked are those of lossless images the tests encode themselves (stored data, never a
// drawn frame).

namespace QtRocket::Gui
{

namespace
{

using TextureImageTest = Test::GuiTest;

/// The texels of @p image as a vector, for a comparison.
[[nodiscard]] std::vector<std::uint8_t> texelsOf(const TextureImage& image)
{
    const std::span<const std::uint8_t> texels = image.texels();
    return {texels.begin(), texels.end()};
}

/// @p jpeg with an EXIF orientation of 6 (turned by 90 degrees clockwise): an APP1 segment of 34
/// bytes after the start of the image, "Exif", a big-endian TIFF header and one IFD entry, the
/// orientation (0x0112), a SHORT of value 6.
[[nodiscard]] std::vector<std::byte> withTurningOrientation(const std::vector<std::byte>& jpeg)
{
    constexpr std::array<std::uint8_t, 36> kExif{
        0xFF, 0xE1, 0x00, 0x22, 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 0x2A, 0, 0, 0, 8,
        0,    1,    0x01, 0x12, 0,   3,   0,   0,   0, 1, 0,   6,   0, 0,    0, 0, 0, 0};
    std::vector<std::byte> bytes(jpeg.begin(), jpeg.begin() + 2);
    for (const std::uint8_t byte : kExif)
    {
        bytes.push_back(std::byte{byte});
    }
    bytes.insert(bytes.end(), jpeg.begin() + 2, jpeg.end());
    return bytes;
}

/// Makes an image of @p width x @p height texels of @p bytes bytes, and lets it go.
void makeImage(int width, int height, std::size_t bytes)
{
    const TextureImage image(width, height, std::vector<std::uint8_t>(bytes, 1));
}

// Port of TextureDimensionsTest.acceptsTextureWithinGpuAndPixelLimits.
TEST_F(TextureImageTest, AcceptsTextureWithinGpuAndPixelLimits)
{
    EXPECT_TRUE(TextureImage::validateDimensions(4096, 4096, 8192).has_value());
}

// Port of TextureDimensionsTest.rejectsTextureBeyondGpuDimensionLimit.
TEST_F(TextureImageTest, RejectsTextureBeyondGpuDimensionLimit)
{
    const Result<void> valid = TextureImage::validateDimensions(8193, 1, 8192);
    ASSERT_FALSE(valid.has_value());
    EXPECT_EQ(valid.error().code, ErrorCode::INVALID_ARGUMENT);
}

// Port of TextureDimensionsTest.rejectsTextureBeyondDecodedPixelBudgetWithoutOverflowing.
TEST_F(TextureImageTest, RejectsTextureBeyondDecodedPixelBudgetWithoutOverflowing)
{
    constexpr int      kMax  = std::numeric_limits<int>::max();
    const Result<void> valid = TextureImage::validateDimensions(kMax, kMax, kMax);
    ASSERT_FALSE(valid.has_value());
    EXPECT_EQ(valid.error().code, ErrorCode::INVALID_ARGUMENT);
}

// Port of TextureDimensionsTest.bleedsOpaqueNeighborColorIntoTransparentPixelInPlace.
TEST_F(TextureImageTest, BleedsOpaqueNeighborColorIntoTransparentPixelInPlace)
{
    std::array<std::uint8_t, 8> image{};
    image[0] = 120;
    image[1] = 80;
    image[2] = 40;
    image[3] = 255;

    TextureImage::bleedTransparentRgb(image, 2, 1);

    EXPECT_EQ(image[4], 120);
    EXPECT_EQ(image[5], 80);
    EXPECT_EQ(image[6], 40);
    EXPECT_EQ(image[7], 0);
}

TEST_F(TextureImageTest, TheMeanOfTheOpaqueNeighboursIsRoundedDownAndFeedsNoOther)
{
    // 3 x 1: opaque (10, 20, 30), transparent, opaque (21, 41, 61): the middle takes the means
    // rounded down, (15, 30, 45), and keeps its alpha.
    std::array<std::uint8_t, 12> image{10, 20, 30, 255, 0, 0, 0, 0, 21, 41, 61, 7};
    TextureImage::bleedTransparentRgb(image, 3, 1);
    EXPECT_EQ((std::array<std::uint8_t, 12>{10, 20, 30, 255, 15, 30, 45, 0, 21, 41, 61, 7}), image);

    // Two transparent texels side by side: the first takes its opaque neighbour's colour; the
    // second has no opaque neighbour (the first, bled, still counts as transparent) and stays.
    std::array<std::uint8_t, 12> pair{90, 60, 30, 1, 0, 0, 0, 0, 0, 0, 0, 0};
    TextureImage::bleedTransparentRgb(pair, 3, 1);
    EXPECT_EQ((std::array<std::uint8_t, 12>{90, 60, 30, 1, 90, 60, 30, 0, 0, 0, 0, 0}), pair);
}

TEST_F(TextureImageTest, TheBleedRefusesSizesItsTexelsDoNotHave)
{
    std::array<std::uint8_t, 4> image{};
    EXPECT_THROW(TextureImage::bleedTransparentRgb(image, 2, 1), BugError);
    EXPECT_THROW(TextureImage::bleedTransparentRgb(image, 0, 1), BugError);
}

TEST_F(TextureImageTest, AnImageIsMadeOfAsManyTexelsAsItsSizesSay)
{
    const TextureImage image(2, 1, std::vector<std::uint8_t>(8, 1));
    EXPECT_EQ(image.width(), 2);
    EXPECT_EQ(image.height(), 1);
    EXPECT_EQ(image.texels().size(), 8U);
    EXPECT_THROW(makeImage(2, 1, 7), BugError);
    EXPECT_THROW(makeImage(0, 1, 0), BugError);
}

TEST_F(TextureImageTest, DecodesItsRowsBottomFirstInRgba)
{
    // 2 x 2, opaque: the top row red and green, the bottom row blue and a grey.
    QImage source(2, 2, QImage::Format_ARGB32);
    source.setPixelColor(0, 0, QColor(255, 0, 0));
    source.setPixelColor(1, 0, QColor(0, 255, 0));
    source.setPixelColor(0, 1, QColor(0, 0, 255));
    source.setPixelColor(1, 1, QColor(50, 60, 70));

    const Result<TextureImage> image = TextureImage::decode(Gui::Test::encodedImage(source, "png"),
                                                            Gui::Test::kTestMaxTextureSize);
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_EQ(image->width(), 2);
    EXPECT_EQ(image->height(), 2);
    EXPECT_EQ(texelsOf(*image), (std::vector<std::uint8_t>{0, 0, 255, 255, 50, 60, 70, 255, 255, 0,
                                                           0, 255, 0, 255, 0, 255}));
}

TEST_F(TextureImageTest, BleedsTheTransparentTexelsOfADecodedImage)
{
    QImage source(2, 1, QImage::Format_ARGB32);
    source.setPixelColor(0, 0, QColor(120, 80, 40, 255));
    source.setPixelColor(1, 0, QColor(0, 0, 0, 0));

    const Result<TextureImage> image = TextureImage::decode(Gui::Test::encodedImage(source, "png"),
                                                            Gui::Test::kTestMaxTextureSize);
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_EQ(texelsOf(*image), (std::vector<std::uint8_t>{120, 80, 40, 255, 120, 80, 40, 0}));

    // A palette image (Indexed8, as wadding.png) decodes into RGBA as well.
    QImage palette(2, 1, QImage::Format_Indexed8);
    palette.setColorTable({qRgba(120, 80, 40, 255), qRgba(0, 0, 0, 0)});
    palette.setPixel(0, 0, 0);
    palette.setPixel(1, 0, 1);
    const Result<TextureImage> indexed = TextureImage::decode(
        Gui::Test::encodedImage(palette, "png"), Gui::Test::kTestMaxTextureSize);
    ASSERT_TRUE(indexed.has_value()) << indexed.error().message;
    EXPECT_EQ(texelsOf(*indexed), texelsOf(*image));
}

TEST_F(TextureImageTest, IgnoresTheOrientationOfItsMetadata)
{
    // A 4 x 2 JPEG whose EXIF orientation (6) says it is to be turned by 90 degrees: STB applies no
    // orientation, nor does the decode (4 x 2, as the pixels are stored).
    QImage source(4, 2, QImage::Format_RGB32);
    source.fill(QColor(10, 20, 30));
    const Result<TextureImage> image =
        TextureImage::decode(withTurningOrientation(Gui::Test::encodedImage(source, "jpeg")),
                             Gui::Test::kTestMaxTextureSize);
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_EQ(image->width(), 4);
    EXPECT_EQ(image->height(), 2);
}

TEST_F(TextureImageTest, RefusesAnImageBeyondTheLimitsBeforeDecodingIt)
{
    const std::vector<std::byte> png     = Gui::Test::solidPng(3, 2);
    const Result<TextureImage>   tooWide = TextureImage::decode(png, 2);
    ASSERT_FALSE(tooWide.has_value());
    EXPECT_EQ(tooWide.error().code, ErrorCode::INVALID_ARGUMENT);
    EXPECT_TRUE(TextureImage::decode(png, 3).has_value());
}

TEST_F(TextureImageTest, RefusesMoreBytesThanAnImageMayHave)
{
    const std::vector<std::byte> tooMany(TextureImage::kMaxEncodedBytes + 1, std::byte{0});
    const Result<TextureImage>   image =
        TextureImage::decode(tooMany, Gui::Test::kTestMaxTextureSize);
    ASSERT_FALSE(image.has_value());
    EXPECT_EQ(image.error().code, ErrorCode::IO);
}

TEST_F(TextureImageTest, RefusesBytesThatAreNoImage)
{
    const std::vector<std::byte> garbage(16, std::byte{0x5A});
    const Result<TextureImage>   image =
        TextureImage::decode(garbage, Gui::Test::kTestMaxTextureSize);
    ASSERT_FALSE(image.has_value());
    EXPECT_EQ(image.error().code, ErrorCode::UNSUPPORTED_FORMAT);

    const Result<TextureImage> empty = TextureImage::decode({}, Gui::Test::kTestMaxTextureSize);
    ASSERT_FALSE(empty.has_value());
    EXPECT_EQ(empty.error().code, ErrorCode::UNSUPPORTED_FORMAT);
}

TEST_F(TextureImageTest, RefusesAnSvgPicture)
{
    for (const Gui::Test::SvgPicture& picture : Gui::Test::svgPictures())
    {
        const Result<TextureImage> image =
            TextureImage::decode(picture.bytes, Gui::Test::kTestMaxTextureSize);
        ASSERT_FALSE(image.has_value()) << picture.name;
        EXPECT_EQ(image.error().code, ErrorCode::UNSUPPORTED_FORMAT) << picture.name;
    }
}

}  // namespace

}  // namespace QtRocket::Gui
