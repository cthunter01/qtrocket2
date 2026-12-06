#include "QtRocket/figure3d/MaterialBinding.h"

#include <optional>

#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/figure3d/TransparencyPolicy.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/MathUtil.h"

// Port of the values OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/
// rendering/DefaultMaterialBinder.java (commit 5f164fd0e) binds, without its GL calls, with
// QtRocket's fixes of OpenRocket bugs 115, 116 and 117 (MaterialBinding.h).

namespace QtRocket
{
namespace
{

/// Java's Math.max(float, float): the double overload gives the same float (NaN when either is
/// NaN, +0 over -0).
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

}  // namespace

MaterialBinding MaterialBinding::compute(const MaterialSubject& subject, const Material3D& material,
                                         const RenderingConfiguration&              config,
                                         const Preferences&                         preferences,
                                         const Material3DFactory::TextureLoadCheck& loads)
{
    UnfinishedMaterialCache unfinishedMaterials{loads};
    return compute(subject, material, config, preferences, unfinishedMaterials);
}

MaterialBinding MaterialBinding::compute(const MaterialSubject& subject, const Material3D& material,
                                         const RenderingConfiguration& config,
                                         const Preferences&            preferences,
                                         UnfinishedMaterialCache&      unfinishedMaterials)
{
    const RenderMode mode           = config.getDisplay().getMode();
    const bool       unfinishedMode = mode == RenderMode::UNFINISHED;
    const bool       isFigureMode   = mode == RenderMode::XRAY;
    // OpenRocket bug 116: never for a motor (TransparencyPolicy).
    const bool isXray = isFigureMode && TransparencyPolicy::isFigureTransparentComponent(subject);
    const std::optional<Color> figureColor =
        isFigureMode ? figureSourceColor(subject, preferences) : std::nullopt;

    // Java's unfinishedAppearance: the class default of the object's component (made once per
    // class and kept, as Java's binder keeps it per renderer), or none for an object of no
    // component. OpenRocket bug 116: a motor's is its own material.
    const Material3D* unfinishedMaterial = nullptr;
    if (unfinishedMode && subject.componentKind.has_value())
    {
        unfinishedMaterial =
            subject.motor ? &material : &unfinishedMaterials.materialFor(*subject.componentKind);
    }
    // Where Java reads the null default of an object of no component (and fails), its own material
    // (found while porting; MaterialBinding.h).
    const Material3D& boundMaterial =
        unfinishedMode && unfinishedMaterial != nullptr ? *unfinishedMaterial : material;

    MaterialBinding binding;
    binding.unlit    = material.isUnlit();
    binding.xrayMode = isXray;

    // Colors and material properties
    // (unfinished: the bound material's; figure: the figure colour's; finished: the object's own)
    binding.objectColor      = boundMaterial.getColor();
    binding.materialSpecular = kDefaultSpecularColor;
    binding.renderStyle      = boundMaterial.getStyle();
    if (unfinishedMode)
    {
        binding.materialSpecular = unfinishedSpecular(unfinishedMaterial);
    }
    else if (isFigureMode)
    {
        binding.objectColor      = figureXrayBaseColor(figureColor);
        binding.materialSpecular = figureXraySpecular(binding.objectColor, material.getShine());
        binding.renderStyle      = Material3D::RenderStyle::SOLID;
    }
    binding.shine = boundMaterial.getShine();
    // The material carries how rough the surface is; the quality level decides the grain size
    // and bump strength that roughness is drawn with.
    const float roughnessAmount        = material.getRoughnessAmount();
    binding.roughnessScale             = config.getQuality().getRoughnessFrequency(roughnessAmount);
    binding.roughnessStrength          = config.getQuality().getRoughnessStrength(roughnessAmount);
    binding.textureOpacityAffectsAlpha = boundMaterial.isOpacityAffectsTexture();
    binding.hideInnerSurfaces          = !config.getDisplay().isRenderInternalSurfaces();
    binding.opacity = TransparencyPolicy::getEffectiveOpacity(subject, material, config);

    boundMaterial.getTextureTransform().getTransformMatrix(binding.textureTransform);

    // Base texture. OpenRocket bug 115: the wrap of the bound material's edge mode.
    if (!isFigureMode && binding.renderStyle == Material3D::RenderStyle::TEXTURED &&
        boundMaterial.getTextureSource().has_value())
    {
        binding.texture = Texture{.source = *boundMaterial.getTextureSource(),
                                  .wrap   = textureWrapOf(boundMaterial.getEdgeMode())};
    }
    return binding;
}

std::optional<Color> MaterialBinding::figureSourceColor(const MaterialSubject& subject,
                                                        const Preferences&     preferences)
{
    if (!subject.componentKind.has_value())
    {
        return std::nullopt;
    }
    if (subject.figureColor.has_value())
    {
        return subject.figureColor;
    }
    // OpenRocket bug 117: Java caches this per class for the process (FIGURE_DEFAULT_COLOR_CACHE).
    return preferences.getDefaultColor(componentClassChain(*subject.componentKind));
}

Vector3f MaterialBinding::figureXrayBaseColor(const std::optional<Color>& figureColor)
{
    if (!figureColor.has_value())
    {
        return ColorSpace::srgbToLinear(Vector3f(1.0F, 1.0F, 0.0F));
    }

    const float srgbR = static_cast<float>(figureColor->red()) / 255.0F;
    const float srgbG = static_cast<float>(figureColor->green()) / 255.0F;
    const float srgbB = static_cast<float>(figureColor->blue()) / 255.0F;
    return ColorSpace::srgbToLinear(Vector3f(srgbR, srgbG, srgbB));
}

Vector3f MaterialBinding::figureXraySpecular(const Vector3f& figureColor, float objectShine)
{
    const float shineMix = javaMaxFloat(objectShine, 0.15F);
    return {javaMaxFloat(figureColor.x, 0.9F) * shineMix,
            javaMaxFloat(figureColor.y, 0.9F) * shineMix,
            javaMaxFloat(figureColor.z, 0.9F) * shineMix};
}

Vector3f MaterialBinding::unfinishedSpecular(const Material3D* material) noexcept
{
    const float shine = material != nullptr ? material->getShine() : 0.0F;
    return {shine, shine, shine};
}

bool MaterialBinding::roughnessBumpEnabled(const GraphicsQualitySettings& quality,
                                           bool reduceInteractionEffects) noexcept
{
    return quality.isRoughnessBumpRendered() && !reduceInteractionEffects;
}

}  // namespace QtRocket
