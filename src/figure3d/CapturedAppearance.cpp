#include "QtRocket/figure3d/CapturedAppearance.h"

#include <optional>
#include <string>
#include <utility>

#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/DefaultAppearance.h"

namespace QtRocket
{

CapturedAppearance CapturedAppearance::of(const Appearance& appearance)
{
    std::optional<Texture> captured;
    if (const std::optional<Decal>& decal = appearance.getTexture(); decal.has_value())
    {
        captured = Texture{
            .source   = TextureSource{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                      .name = decal->getImageName()},
            .offset   = decal->getOffset(),
            .center   = decal->getCenter(),
            .scale    = decal->getScale(),
            .rotation = decal->getRotation(),
            .edgeMode = decal->getEdgeMode(),
        };
    }
    return {.paint                 = appearance.getPaint(),
            .shine                 = appearance.getShine(),
            .opacityAffectsTexture = appearance.isOpacityAffectsTexture(),
            .texture               = std::move(captured)};
}

CapturedAppearance CapturedAppearance::of(const DefaultAppearance& defaultAppearance)
{
    std::optional<Texture> captured;
    if (const std::optional<DefaultAppearance::Texture>& builtIn = defaultAppearance.getTexture();
        builtIn.has_value())
    {
        captured = Texture{
            .source   = TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                      .name = std::string{builtIn->resourceName}},
            .offset   = builtIn->offset,
            .center   = builtIn->center,
            .scale    = builtIn->scale,
            .rotation = builtIn->rotation,
            .edgeMode = builtIn->edgeMode,
        };
    }
    const Appearance& withoutTexture = defaultAppearance.withoutTexture();
    return {.paint                 = withoutTexture.getPaint(),
            .shine                 = withoutTexture.getShine(),
            .opacityAffectsTexture = withoutTexture.isOpacityAffectsTexture(),
            .texture               = std::move(captured)};
}

}  // namespace QtRocket
