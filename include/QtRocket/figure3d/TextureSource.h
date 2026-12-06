#pragma once

#include <cstdint>
#include <string>

namespace QtRocket
{

/// Where the image of a 3D material's texture comes from (Java's Appearance3D.textureSourceImage,
/// a DecalImage: an image of the design, or a ResourceDecalImage of OpenRocket's own textures). The
/// core names the image; the GUI finds and decodes its bytes (Milestone 6 run 3, the texture
/// cache).
struct TextureSource
{
    /// Which images a name is looked up in.
    enum class Kind : std::uint8_t
    {
        /// An image of the design, which a component's decal names (Decal::getImageName()); the
        /// design's decal registry holds its bytes (OpenRocketDocument::findDecalImage()). Nothing
        /// else is looked at: an image the design lacks gives no texture (in Java its bytes are
        /// missing and the texture fails to load).
        DOCUMENT_IMAGE,
        /// One of OpenRocket's built-in images, which a class's or a motor's default names
        /// (DefaultAppearance::Texture::resourceName, e.g. "/datafiles/textures/balsa.jpg"; every
        /// such name is in DefaultAppearance::builtInTextureNames()). The GUI ships their bytes as
        /// Qt resources at the name minus its leading '/'; an image of the design with the same
        /// name wins ('Parallel booster staging' stores six of them, byte for byte; O-M6-17).
        BUILT_IN,
    };

    Kind kind{Kind::DOCUMENT_IMAGE};
    /// The image's name: the decal registry's name of a design's image, or the resource name of a
    /// built-in one (Java: DecalImage.getName()).
    std::string name;

    [[nodiscard]] friend bool operator==(const TextureSource& a, const TextureSource& b) = default;
};

}  // namespace QtRocket
