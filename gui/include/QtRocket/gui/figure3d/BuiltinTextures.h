#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include <QString>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// OpenRocket's built-in textures, the images of the class and motor defaults
/// (rocket/DefaultAppearance's Texture::resourceName, "/datafiles/textures/balsa.jpg" and the nine
/// others of DefaultAppearance::builtInTextureNames()), which the 3D view draws for a component
/// without an appearance of its own, in "3D Unfinished" and for every motor (O-M6-17).
///
/// OpenRocket reads them from its class path (ResourceDecalImage.getBytes(),
/// ResourceDecalImage.java:46-53: the name without its leading '/'); QtRocket ships them, byte for
/// byte, as Qt resources at kResourcePrefix followed by the name
/// (":/textures/datafiles/textures/balsa.jpg"; gui/resources/textures/, whose README lists them).
/// A name that is not one of builtInTextureNames() is none of them: QtRocket's built-in images
/// come from the defaults only (TextureSource::Kind::BUILT_IN), where Java would read any resource
/// of its class path.
///
/// Where a design has an image of the same name (a component's own decal that names it: 'Parallel
/// booster staging' stores six of them), the design's image wins: DecalTextureLookup decides that,
/// not this class.
///
/// For the GUI thread (Qt's resource system).
class BuiltinTextures
{
public:
    BuiltinTextures() = delete;

    /// The prefix of the textures' resource paths, before the resource name.
    static constexpr std::string_view kResourcePrefix = ":/textures";

    /// Whether @p name is one of DefaultAppearance::builtInTextureNames().
    [[nodiscard]] static bool isBuiltIn(std::string_view name) noexcept;

    /// The Qt resource path of the built-in image @p name (kResourcePrefix + @p name), or nullopt
    /// when @p name is none (isBuiltIn()).
    [[nodiscard]] static std::optional<QString> resourcePath(std::string_view name);

    /// The bytes of the built-in image @p name (ResourceDecalImage.getBytes()): an error of
    /// ErrorCode::NOT_FOUND when @p name is none or its resource is missing.
    [[nodiscard]] static Result<std::vector<std::byte>> bytes(std::string_view name);
};

}  // namespace QtRocket::Gui
