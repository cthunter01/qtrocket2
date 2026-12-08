#include "QtRocket/gui/figure3d/TextureImage.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QBuffer>
#include <QByteArray>
#include <QIODevice>
#include <QImage>
#include <QImageReader>
#include <QSize>
#include <QString>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The bytes of @p encoded in a QByteArray of their own.
[[nodiscard]] QByteArray toByteArray(std::span<const std::byte> encoded)
{
    QByteArray data(static_cast<qsizetype>(encoded.size()), '\0');
    if (!encoded.empty())
    {
        std::memcpy(data.data(), encoded.data(), encoded.size());
    }
    return data;
}

/// The error code of an image QImageReader could not read.
[[nodiscard]] ErrorCode readErrorCode(QImageReader::ImageReaderError error)
{
    switch (error)
    {
        case QImageReader::FileNotFoundError:
        case QImageReader::DeviceError:
            return ErrorCode::IO;
        case QImageReader::UnsupportedFormatError:
            return ErrorCode::UNSUPPORTED_FORMAT;
        case QImageReader::InvalidDataError:
        case QImageReader::UnknownError:
            break;
    }
    return ErrorCode::PARSE;
}

/// The texels of @p image (of the format RGBA8888) with its rows bottom first.
[[nodiscard]] std::vector<std::uint8_t> flippedTexels(const QImage& image)
{
    const auto                width    = static_cast<std::size_t>(image.width());
    const auto                height   = static_cast<std::size_t>(image.height());
    const auto                rowBytes = width * TextureImage::kBytesPerTexel;
    std::vector<std::uint8_t> texels(rowBytes * height);
    for (std::size_t row = 0; row < height; ++row)
    {
        // The image's last row is OpenGL's first (stbi_set_flip_vertically_on_load(true)).
        const std::span<const std::uint8_t> source(
            image.constScanLine(static_cast<int>(height - 1 - row)), rowBytes);
        std::ranges::copy(source, texels.begin() + static_cast<std::ptrdiff_t>(row * rowBytes));
    }
    return texels;
}

/// The index of a texel's alpha.
constexpr std::size_t kAlpha = 3;
/// A texel's red, green and blue.
using Rgb = std::array<std::uint8_t, 3>;

/// Texels of an image, kBytesPerTexel bytes each, row by row.
struct TexelGrid
{
    std::span<std::uint8_t> texels;
    int                     width;
    int                     height;

    /// The bytes of the texel in the column @p x and the row @p y.
    [[nodiscard]] std::span<std::uint8_t> at(int x, int y) const
    {
        const std::size_t texel = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width)) +
                                  static_cast<std::size_t>(x);
        return texels.subspan(texel * TextureImage::kBytesPerTexel, TextureImage::kBytesPerTexel);
    }
};

/// The mean red, green and blue (each an integer division) of the neighbours of the texel (@p x,
/// @p y), of the eight around it, whose alpha is not 0; nullopt when none is
/// (Texture.bleedTransparentRgb()'s inner loops).
[[nodiscard]] std::optional<Rgb> opaqueNeighborMean(const TexelGrid& grid, int x, int y)
{
    int red          = 0;
    int green        = 0;
    int blue         = 0;
    int contributors = 0;
    for (int oy = -1; oy <= 1; ++oy)
    {
        for (int ox = -1; ox <= 1; ++ox)
        {
            const int nx = x + ox;
            const int ny = y + oy;
            if ((ox == 0 && oy == 0) || nx < 0 || nx >= grid.width || ny < 0 || ny >= grid.height)
            {
                continue;
            }
            const std::span<const std::uint8_t> neighbor = grid.at(nx, ny);
            if (neighbor[kAlpha] == 0)
            {
                continue;
            }
            red += neighbor[0];
            green += neighbor[1];
            blue += neighbor[2];
            ++contributors;
        }
    }
    if (contributors == 0)
    {
        return std::nullopt;
    }
    return Rgb{static_cast<std::uint8_t>(red / contributors),
               static_cast<std::uint8_t>(green / contributors),
               static_cast<std::uint8_t>(blue / contributors)};
}

}  // namespace

TextureImage::TextureImage(int width, int height, std::vector<std::uint8_t> texels)
  : m_width(width), m_height(height), m_texels(std::move(texels))
{
    QTROCKET_ASSERT(width > 0 && height > 0);
    QTROCKET_ASSERT(m_texels.size() == static_cast<std::size_t>(width) *
                                           static_cast<std::size_t>(height) * kBytesPerTexel);
}

Result<TextureImage> TextureImage::decode(std::span<const std::byte> encoded, int maxTextureSize)
{
    // AppearanceFactory.loadTextureUncached(): FileUtils.readBytes(stream, MAX_DECAL_IMAGE_BYTES).
    if (encoded.size() > kMaxEncodedBytes)
    {
        return fail(ErrorCode::IO,
                    std::format("Input exceeds maximum size of {} bytes", kMaxEncodedBytes));
    }
    QByteArray data = toByteArray(encoded);
    QBuffer    buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    // STB applies no orientation of the image's metadata.
    reader.setAutoTransform(false);
    // stbi_info_from_memory() and validateCompressedTextureDimensions() before the image is
    // decoded, where the header says the size.
    if (const QSize header = reader.size(); header.isValid())
    {
        if (Result<void> valid =
                validateDimensions(header.width(), header.height(), maxTextureSize);
            !valid.has_value())
        {
            return std::unexpected(std::move(valid.error()));
        }
    }
    const QImage image = reader.read();
    if (image.isNull())
    {
        return fail(readErrorCode(reader.error()), "Failed to load texture from memory: " +
                                                       QtStrings::toUtf8(reader.errorString()));
    }
    if (Result<void> valid = validateDimensions(image.width(), image.height(), maxTextureSize);
        !valid.has_value())
    {
        return std::unexpected(std::move(valid.error()));
    }
    // Four channels of 8 bits, not premultiplied (stbi_load_from_memory(..., 4)).
    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    if (rgba.isNull())
    {
        return fail(ErrorCode::PARSE, "Failed to load texture from memory: out of memory");
    }
    TextureImage decoded(rgba.width(), rgba.height(), flippedTexels(rgba));
    bleedTransparentRgb(decoded.m_texels, decoded.m_width, decoded.m_height);
    return decoded;
}

Result<void> TextureImage::validateDimensions(int width, int height, int maxTextureSize)
{
    const std::int64_t pixelCount = std::int64_t{width} * std::int64_t{height};
    if (width <= 0 || height <= 0 || width > maxTextureSize || height > maxTextureSize ||
        pixelCount > kMaxDecodedPixels)
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("Compressed texture dimensions exceed the supported limit: {}x{} "
                                "(maximum dimension {}, maximum pixels {})",
                                width, height, maxTextureSize, kMaxDecodedPixels));
    }
    return {};
}

void TextureImage::bleedTransparentRgb(std::span<std::uint8_t> texels, int width, int height)
{
    const std::int64_t requiredBytes = std::int64_t{width} * std::int64_t{height} * 4;
    if (width <= 0 || height <= 0 || requiredBytes > std::numeric_limits<int>::max() ||
        static_cast<std::size_t>(requiredBytes) > texels.size())
    {
        bug(std::format("Invalid RGBA image dimensions: {}x{}", width, height));
    }

    const TexelGrid grid{.texels = texels, .width = width, .height = height};
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const std::span<std::uint8_t> texel = grid.at(x, y);
            if (texel[kAlpha] != 0)
            {
                continue;
            }
            if (const std::optional<Rgb> mean = opaqueNeighborMean(grid, x, y); mean.has_value())
            {
                std::ranges::copy(*mean, texel.begin());
            }
        }
    }
}

}  // namespace QtRocket::Gui
