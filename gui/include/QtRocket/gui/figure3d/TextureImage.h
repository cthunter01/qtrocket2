#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// An image decoded for a texture of the 3D view: the decoding half of OpenRocket's
/// Texture(ByteBuffer) (Texture.java:587-631), without OpenGL. GlTexture uploads it; the decal
/// texture lookup (DecalTextureLookup) decodes every image once per version with decode().
///
/// decode() takes the encoded bytes of an image (a design's decal image, one of OpenRocket's
/// built-in textures: BuiltinTextures), as Java's texture takes them from AppearanceFactory's
/// loadTextureUncached():
/// 1. more than kMaxEncodedBytes bytes are refused (AppearanceFactory's MAX_DECAL_IMAGE_BYTES:
///    FileUtils.readBytes() throws, and the texture is not made);
/// 2. the size the image's header gives is checked against the limits (validateDimensions(),
///    validateCompressedTextureDimensions(): STB's stbi_info_from_memory() first), so that an image
///    too large is never decoded;
/// 3. the image is decoded into 8-bit RGBA texels (STB's stbi_load_from_memory() with four
///    channels): every row of width() texels, four bytes a texel (red, green, blue, alpha, not
///    premultiplied), the rows bottom first (stbi_set_flip_vertically_on_load(true): OpenGL's
///    first row is the image's last);
/// 4. the transparent texels take the colour of their opaque neighbours (bleedTransparentRgb()), so
///    that filtering and mipmaps blend no black in at an edge.
/// Every refusal is an error with the reason (Java throws, and the texture is not made), never an
/// exception.
///
/// Deviations from OpenRocket:
/// - Qt's image readers decode (QImageReader, the format decided from the content), not STB: the
///   formats are Qt's (PNG, JPEG, GIF, BMP and the others of the platform's plugins) where STB
///   reads PNG, JPEG, GIF, BMP, TGA, PSD, HDR, PIC and PNM; both ignore an image's orientation
///   metadata (QImageReader's autoTransform off: STB applies none) and its colour profile, and
///   take a GIF's first frame. An SVG, which STB does not read, is refused, also where Qt has a
///   plugin for it (util/DesignImageReader). A JPEG's texels may differ from STB's in their last
///   bits (another decoder), and a 16-bit image is rounded to 8 bits where STB truncates.
/// - The size is checked again after decoding: a format whose header Qt cannot read without
///   decoding is decoded first (Qt's allocation limit, QImageReader::allocationLimit(), bounds it)
///   and refused afterwards.
///
/// A value: copied and moved freely. Qt-free in its interface; decode() needs a QGuiApplication
/// (Qt's image plugins), and runs on the GUI thread.
class TextureImage
{
public:
    /// The most texels a decoded image may have (Texture.MAX_COMPRESSED_TEXTURE_PIXELS, 16 Mi).
    static constexpr std::int64_t kMaxDecodedPixels = std::int64_t{16} * 1024 * 1024;
    /// The most bytes an encoded image may have (AppearanceFactory.MAX_DECAL_IMAGE_BYTES, 32 MiB).
    static constexpr std::size_t kMaxEncodedBytes = std::size_t{32} * 1024 * 1024;
    /// The bytes of a texel: red, green, blue and alpha.
    static constexpr std::size_t kBytesPerTexel = 4;

    /// The image of @p width x @p height texels @p texels (kBytesPerTexel bytes each, the rows
    /// bottom first), as decode() makes it; a test's own image. Its sizes must be positive and
    /// @p texels exactly that many texels: a BugError otherwise.
    TextureImage(int width, int height, std::vector<std::uint8_t> texels);

    /// Decodes @p encoded for a texture no wider and no higher than @p maxTextureSize texels (the
    /// GPU's GL_MAX_TEXTURE_SIZE): the image, or why it cannot be one (see the class comment). An
    /// error of ErrorCode::IO for too many bytes, INVALID_ARGUMENT for a size beyond the limits,
    /// UNSUPPORTED_FORMAT for bytes Qt reads no image format from and for an SVG, and PARSE for an
    /// image that does not decode.
    [[nodiscard]] static Result<TextureImage> decode(std::span<const std::byte> encoded,
                                                     int                        maxTextureSize);

    /// Whether an image of @p width x @p height texels may be a texture on a GPU whose largest
    /// texture is @p maxTextureSize texels wide and high (validateCompressedTextureDimensions(),
    /// Texture.java:247-255): both sizes positive and at most @p maxTextureSize, and at most
    /// kMaxDecodedPixels texels, counted without overflowing; else an error of
    /// ErrorCode::INVALID_ARGUMENT with Java's message.
    [[nodiscard]] static Result<void> validateDimensions(int width, int height, int maxTextureSize);

    /// Gives every transparent texel (alpha 0) of the @p width x @p height texels @p texels the
    /// mean red, green and blue (each an integer division, rounded down) of its neighbours that
    /// are not transparent, of the eight around it, and leaves a texel without such a neighbour and
    /// every alpha as they are (bleedTransparentRgb(), Texture.java:194-245). A texel's new colour
    /// never feeds another's: only opaque texels count, and only transparent ones change. Sizes
    /// that are not positive, or texels fewer than they need, are a BugError (Java's
    /// IllegalArgumentException).
    static void bleedTransparentRgb(std::span<std::uint8_t> texels, int width, int height);

    /// The texels in a row.
    [[nodiscard]] int width() const noexcept { return m_width; }
    /// The rows.
    [[nodiscard]] int height() const noexcept { return m_height; }
    /// Every texel, kBytesPerTexel bytes each (red, green, blue, alpha), row by row from the
    /// bottom row (OpenGL's order).
    [[nodiscard]] std::span<const std::uint8_t> texels() const noexcept { return m_texels; }

    [[nodiscard]] friend bool operator==(const TextureImage&, const TextureImage&) = default;

private:
    int                       m_width;
    int                       m_height;
    std::vector<std::uint8_t> m_texels;
};

}  // namespace QtRocket::Gui
