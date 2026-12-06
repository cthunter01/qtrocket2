#pragma once

#include <optional>

#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

class Appearance;
class DefaultAppearance;

/// An appearance as the 3D view's material factory reads it, captured as plain values: what
/// AppearanceFactory reads of the Appearance its ComponentAppearanceSnapshot holds (the paint, the
/// shine, opacityAffectsTexture and the decal's image, edge mode and placement), from either a
/// component's own Appearance or a class's or a motor's DefaultAppearance.
///
/// Java's snapshot holds the Appearance itself: a component's own, whose decal names an image of
/// the design, or its class default (DefaultAppearance.getDefaultAppearance()), whose decal is a
/// ResourceDecalImage of OpenRocket's own textures. QtRocket's DefaultAppearance keeps its texture
/// apart from its Appearance (a built-in image never reaches a component: DefaultAppearance.h), so
/// both are captured into this one shape, the image named by a TextureSource of its kind. Holding
/// values (never a component) is the scene's rule (O-M6-7): the snapshot outlives the component.
struct CapturedAppearance
{
    /// A decal as the factory reads it (Java: Decal, with its image's name).
    struct Texture
    {
        TextureSource source{};
        /// The image offset, centre and scale (x = u, y = v), and the rotation in radians, as the
        /// Decal holds them (doubles; the factory casts them to float).
        Coordinate      offset{0.0, 0.0};
        Coordinate      center{0.0, 0.0};
        Coordinate      scale{1.0, 1.0};
        double          rotation{0.0};
        Decal::EdgeMode edgeMode{Decal::EdgeMode::REPEAT};

        [[nodiscard]] friend bool operator==(const Texture& a, const Texture& b) = default;
    };

    Color                  paint{Color::black()};
    double                 shine{0.0};
    bool                   opacityAffectsTexture{false};
    std::optional<Texture> texture;

    /// A component's own @p appearance: its paint, shine and opacityAffectsTexture, and its decal
    /// with the image a TextureSource::Kind::DOCUMENT_IMAGE of the decal's image name.
    [[nodiscard]] static CapturedAppearance of(const Appearance& appearance);

    /// A class's or a motor's @p defaultAppearance as Java's getDefaultAppearance() gives it: its
    /// paint and shine, opacityAffectsTexture false, and its built-in texture (if any) with the
    /// image a TextureSource::Kind::BUILT_IN of its resource name.
    [[nodiscard]] static CapturedAppearance of(const DefaultAppearance& defaultAppearance);

    [[nodiscard]] friend bool operator==(const CapturedAppearance& a,
                                         const CapturedAppearance& b) = default;
};

}  // namespace QtRocket
