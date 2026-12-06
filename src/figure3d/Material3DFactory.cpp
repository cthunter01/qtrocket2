#include "QtRocket/figure3d/Material3DFactory.h"

#include <optional>

#include "QtRocket/figure3d/CapturedAppearance.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/TextureTransform.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/MathUtil.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/materials/
// AppearanceFactory.java (commit 5f164fd0e), without its GL decal texture cache (DecalTextureCache,
// the texture loader, withDecalTextureCache() and clearCachedDecalTextures(): the GUI's).

namespace QtRocket::Material3DFactory
{
namespace
{

/// updateTexture(): the decal's image, and when it loads its edge mode, the style TEXTURED and
/// its transform (AppearanceFactory.java:219-245).
void updateTexture(Material3D& material, const CapturedAppearance::Texture& decal,
                   const TextureLoadCheck& loads)
{
    // Java keeps the image whether or not its texture loaded (setTextureSourceImage()).
    material.setTextureSource(decal.source);
    if (loads && !loads(decal.source))
    {
        return;
    }
    // OpenRocket bug 115: Java sets TextureMode.REPEAT for EdgeMode.REPEAT and STRETCH (drawn as
    // CLAMP) for the other three; the material keeps the decal's own edge mode (TextureWrap.h).
    material.setEdgeMode(decal.edgeMode);
    material.setRenderStyle(Material3D::RenderStyle::TEXTURED);

    TextureTransform& transform = material.getTextureTransform();
    transform.setScale(static_cast<float>(decal.scale.x), static_cast<float>(decal.scale.y));
    transform.setOffset(static_cast<float>(decal.offset.x), static_cast<float>(decal.offset.y));
    transform.setCenter(static_cast<float>(decal.center.x), static_cast<float>(decal.center.y));
    transform.setRotation(static_cast<float>(decal.rotation));
}

/// applyOrAppearanceToAppearance3D() (AppearanceFactory.java:186-217). Java's null paint cannot
/// occur here (an Appearance always has a Color).
void applyAppearance(Material3D& material, const CapturedAppearance& appearance,
                     const std::optional<Finish>& finish, const TextureLoadCheck& loads)
{
    material.setRenderStyle(Material3D::RenderStyle::SOLID);

    // Map color and opacity from ORColor: each int channel / 255.0f in float.
    const Color& paint = appearance.paint;
    material.setColor(Vector3f(static_cast<float>(paint.red()) / 255.0F,
                               static_cast<float>(paint.green()) / 255.0F,
                               static_cast<float>(paint.blue()) / 255.0F));
    material.setOpacity(static_cast<float>(paint.alpha()) / 255.0F);
    material.setOpacityAffectsTexture(appearance.opacityAffectsTexture);

    material.setShine(static_cast<float>(appearance.shine));

    if (appearance.texture.has_value())
    {
        updateTexture(material, *appearance.texture, loads);
    }
    else
    {
        material.clearTexture();
    }

    // Roughness. Only external components carry a surface finish; everything else (internal
    // components, motors) renders smooth.
    material.setRoughnessAmount(finish.has_value() ? roughnessAmountOf(*finish) : 0.0F);
}

/// captureComponentAppearance(component, appearance): @p appearance with @p component's finish
/// (an ExternalComponent's) and scale from the top (not for a FinSet).
[[nodiscard]] ComponentAppearanceSnapshot captureWith(const RocketComponent&    component,
                                                      const CapturedAppearance& appearance)
{
    std::optional<Finish> finish;
    if (const auto* external = dynamic_cast<const ExternalComponent*>(&component))
    {
        finish = external->getFinish();
    }
    return {.appearance          = appearance,
            .finish              = finish,
            .scaleTextureFromTop = dynamic_cast<const FinSet*>(&component) == nullptr};
}

/// getAppearance(): @p component's own appearance, else its class's default.
[[nodiscard]] CapturedAppearance appearanceOf(const RocketComponent& component)
{
    const std::optional<Appearance>& own = component.getAppearance();
    return own.has_value() ? CapturedAppearance::of(*own)
                           : CapturedAppearance::of(DefaultAppearance::of(component));
}

}  // namespace

Material3D createFrom(const RocketComponent& component, const TextureLoadCheck& loads)
{
    return createFrom(captureComponentAppearance(component), loads);
}

Material3D createFrom(const ComponentAppearanceSnapshot& snapshot, const TextureLoadCheck& loads)
{
    Material3D material;
    updateFrom(material, snapshot, loads);
    return material;
}

void updateFrom(Material3D& material, const RocketComponent& component,
                const TextureLoadCheck& loads)
{
    updateFrom(material, captureComponentAppearance(component), loads);
}

void updateFrom(Material3D& material, const ComponentAppearanceSnapshot& snapshot,
                const TextureLoadCheck& loads)
{
    applyAppearance(material, snapshot.appearance, snapshot.finish, loads);
    material.getTextureTransform().setScaleFromTop(snapshot.scaleTextureFromTop);
}

ComponentAppearanceSnapshot captureComponentAppearance(const RocketComponent& component)
{
    return captureWith(component, appearanceOf(component));
}

ComponentAppearancesSnapshot captureComponentAppearances(const RocketComponent& component)
{
    const ComponentAppearanceSnapshot primary = captureComponentAppearance(component);
    const auto* inside = dynamic_cast<const InsideColorComponent*>(&component);
    if (inside == nullptr)
    {
        return {.primary               = primary,
                .secondary             = primary,
                .separateInsideOutside = false,
                .edgesSameAsInside     = false};
    }

    const InsideColorComponentHandler& handler          = inside->getInsideColorComponentHandler();
    const std::optional<Appearance>&   insideAppearance = handler.getInsideAppearance();
    const CapturedAppearance           secondaryAppearance =
        insideAppearance.has_value() ? CapturedAppearance::of(*insideAppearance)
                                     : CapturedAppearance::of(DefaultAppearance::of(component));
    return {.primary               = primary,
            .secondary             = captureWith(component, secondaryAppearance),
            .separateInsideOutside = handler.isSeparateInsideOutside(),
            .edgesSameAsInside     = handler.isEdgesSameAsInside()};
}

Material3D createDefaultFrom(const RocketComponent& component, const TextureLoadCheck& loads)
{
    Material3D material;
    applyAppearance(material, CapturedAppearance::of(DefaultAppearance::of(component)),
                    std::nullopt, loads);
    material.getTextureTransform().setScaleFromTop(dynamic_cast<const FinSet*>(&component) ==
                                                   nullptr);
    return material;
}

Material3D createDefaultFrom(ComponentKind kind, const TextureLoadCheck& loads)
{
    Material3D material;
    applyAppearance(material, CapturedAppearance::of(DefaultAppearance::of(kind)), std::nullopt,
                    loads);
    material.getTextureTransform().setScaleFromTop(!isFinSet(kind));
    return material;
}

Material3D createFrom(const Motor& motor, const TextureLoadCheck& loads)
{
    Material3D material;
    applyAppearance(material, CapturedAppearance::of(DefaultAppearance::of(motor)), std::nullopt,
                    loads);
    material.setShine(0.0F);
    return material;
}

float roughnessAmountOf(Finish finish) noexcept
{
    // Only how rough the surface is; the grain size and bump strength it gets drawn with depend
    // on the render quality and are decided by the renderer.
    return static_cast<float>(MathUtil::clamp(
        (roughnessSize(finish) - kRoughnessSizeMin) / (kRoughnessSizeMax - kRoughnessSizeMin), 0.0,
        1.0));
}

}  // namespace QtRocket::Material3DFactory
