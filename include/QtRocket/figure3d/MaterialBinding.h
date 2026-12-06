#pragma once

#include <optional>

#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureWrap.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/Color.h"

namespace QtRocket
{

class Preferences;
class UnfinishedMaterialCache;

/// The material values OpenRocket's DefaultMaterialBinder binds for one scene object in the
/// configuration's mode (DefaultMaterialBinder.bind(), DefaultMaterialBinder.java:47-130), as a
/// plain struct: the renderer (Milestone 6 run 3) sets each as the main shader's uniform of the
/// same name, binds the texture on unit 0 with its wrap (min filter GL_LINEAR_MIPMAP_LINEAR, mag
/// filter GL_NEAREST; a CLAMP_TO_BORDER texture with kStickerBorderColor) and sets hasTexture to
/// whether it bound one. The object's model and normal matrices (Matrix4f::normal()) are the
/// renderer's, not the material's.
///
/// The modes (compute()):
/// - "3D Finished" (FINISHED): the object's own material: its colour, specular (1, 1, 1), style,
///   shine, opacityAffectsTexture, texture transform and texture.
/// - "3D Unfinished" (UNFINISHED): the default material of the object's component class
///   (Material3DFactory::createDefaultFrom(), made once per class: UnfinishedMaterialCache) for
///   the colour, the specular (shine, shine, shine),
///   the style, shine, opacityAffectsTexture, texture transform and texture; the roughness and
///   the opacity stay the object's own material's (as Java).
/// - "3D Figure" (XRAY): the colour of the component's figure colour, else its class's default
///   colour, else (no component) yellow, converted to linear; the specular max(colour, 0.9) *
///   max(shine, 0.15) per channel with the object's own shine; SOLID, no texture; the x-ray flag
///   (back faces darkened, fragment.glsl) for a figure-transparent component.
/// In every mode the roughness scale and strength are the quality's for the object's own roughness
/// amount (GraphicsQualitySettings::getRoughnessFrequency(), getRoughnessStrength()), the opacity
/// is TransparencyPolicy::getEffectiveOpacity(), hideInnerSurfaces is the negation of
/// DisplaySettings::isRenderInternalSurfaces() (the renderer forces it on for a transparent body
/// shell drawn without culling unless the object is a SECONDARY role, GeometryPass.java:214-230)
/// and unlit is the object's own.
///
/// QtRocket's fixes:
/// - OpenRocket bug 115: the texture's wrap follows the bound material's decal edge mode
///   (textureWrapOf(): MIRROR mirrored, STICKER clamped to a transparent border), where Java wraps
///   anything but REPEAT as GL_CLAMP_TO_EDGE (DefaultMaterialBinder.java:117-119). The bound
///   material is the class default's in "3D Unfinished" (always REPEAT), the object's own in "3D
///   Finished"; "3D Figure" binds no texture.
/// - OpenRocket bug 116: a motor (MaterialSubject::motor) keeps its own material in "3D
///   Unfinished" (Java draws it with its mount class's default, DefaultMaterialBinder.java:58-62:
///   the motor's texture lost) and its own opacity, without the x-ray flag, in "3D Figure"
///   (TransparencyPolicy.h). Its "3D Figure" colour stays its mount's figure colour, as in
///   OpenRocket ("3D Figure" draws each object in the figure colour of the component it belongs
///   to; a motor has no figure colour of its own).
/// - OpenRocket bug 117: no process-wide cache of the class default colours. Java's "3D Figure"
///   keeps each class's default colour in a static map for the rest of the process
///   (DefaultMaterialBinder.java:39, 132-141), so after "Save as default style" or "Reset all
///   preferences" the 2D figure shows the new default and "3D Figure" the old one; here the
///   default is read from the preferences each time the object is bound (figureSourceColor()).
/// - Found while porting: an object of no component (the origin axes, the light visualizers) in "3D
///   Unfinished" makes Java fail with a NullPointerException (DefaultMaterialBinder.java:86-87
///   reads the style of its null default appearance). Here its colour and shine are its own and its
///   specular (0, 0, 0), as Java's null fallbacks give (:163-177), and the style,
///   opacityAffectsTexture, texture transform and texture, which Java fails on, are its own
///   material's.
struct MaterialBinding
{
    /// The texture to bind on unit 0 (Java: hasTexture 1, textureSampler 0): its image and wrap.
    struct Texture
    {
        TextureSource source{};
        TextureWrap   wrap{TextureWrap::CLAMP_TO_EDGE};

        [[nodiscard]] friend bool operator==(const Texture& a, const Texture& b) = default;
    };

    /// DEFAULT_SPECULAR_COLOR: the specular colour of "3D Finished".
    static constexpr Vector3f kDefaultSpecularColor{1.0F, 1.0F, 1.0F};

    /// isUnlit
    bool unlit{false};
    /// xrayMode
    bool xrayMode{false};
    /// objectColor, linear
    Vector3f objectColor;
    /// materialSpecular
    Vector3f materialSpecular;
    /// renderStyle
    Material3D::RenderStyle renderStyle{Material3D::RenderStyle::SOLID};
    /// shine
    float shine{0.0F};
    /// roughnessScale
    float roughnessScale{0.0F};
    /// roughnessStrength
    float roughnessStrength{0.0F};
    /// textureOpacityAffectsAlpha
    bool textureOpacityAffectsAlpha{false};
    /// hideInnerSurfaces
    bool hideInnerSurfaces{false};
    /// opacity
    float opacity{1.0F};
    /// textureTransformMatrix (set whether or not a texture is bound, as Java)
    Matrix4f textureTransform;
    /// The texture, or nullopt for hasTexture 0: bound outside "3D Figure" when the bound material
    /// is TEXTURED and has an image.
    std::optional<Texture> texture;

    /// bind(): the values for @p material, the object's own material, of an object of @p subject
    /// in @p config's mode (the struct comment). @p preferences gives the class default colours of
    /// "3D Figure" when it is called; @p unfinishedMaterials gives the class default materials of
    /// "3D Unfinished", each made once (Java's per-binder unfinishedAppearanceCache). The renderer
    /// binds through this overload with the one cache it keeps for its GL context.
    [[nodiscard]] static MaterialBinding compute(const MaterialSubject&        subject,
                                                 const Material3D&             material,
                                                 const RenderingConfiguration& config,
                                                 const Preferences&            preferences,
                                                 UnfinishedMaterialCache&      unfinishedMaterials);

    /// compute() with a cache of its own, made for this call: in "3D Unfinished" the class default
    /// is made again and @p loads asked again on every call (Material3DFactory; empty: every
    /// texture loads), so it is for one-off values (the tests, the pins), never a frame's binds.
    [[nodiscard]] static MaterialBinding compute(
        const MaterialSubject& subject, const Material3D& material,
        const RenderingConfiguration& config, const Preferences& preferences,
        const Material3DFactory::TextureLoadCheck& loads = {});

    /// getFigureSourceColor(): the colour "3D Figure" draws @p subject's component in: its own
    /// figure colour, else its class's default colour (Preferences::getDefaultColor() along its
    /// class chain, read now: OpenRocket bug 117), or nullopt for an object of no component.
    [[nodiscard]] static std::optional<Color> figureSourceColor(const MaterialSubject& subject,
                                                                const Preferences&     preferences);

    /// getFigureXrayBaseColor(): @p figureColor's red, green and blue / 255.0f converted to linear,
    /// or linear yellow (1, 1, 0) for nullopt. The alpha is not read.
    [[nodiscard]] static Vector3f figureXrayBaseColor(const std::optional<Color>& figureColor);

    /// toFigureXraySpecular(): each channel Math.max(channel, 0.9f) * Math.max(@p objectShine,
    /// 0.15f) in float (a NaN shine gives NaN).
    [[nodiscard]] static Vector3f figureXraySpecular(const Vector3f& figureColor,
                                                     float           objectShine);

    /// getUnfinishedSpecularColor(): (shine, shine, shine) of @p material, or (0, 0, 0) for none.
    [[nodiscard]] static Vector3f unfinishedSpecular(const Material3D* material) noexcept;

    /// The frame's enableRoughnessBump (SceneLighting.java:91-92, bound once per frame, not per
    /// object): the bump is drawn (GraphicsQualitySettings::isRoughnessBumpRendered(): wanted and
    /// above LOW) and the frame is not one of an interaction that reduces effects.
    [[nodiscard]] static bool roughnessBumpEnabled(const GraphicsQualitySettings& quality,
                                                   bool reduceInteractionEffects) noexcept;

    [[nodiscard]] friend bool operator==(const MaterialBinding& a,
                                         const MaterialBinding& b) = default;
};

}  // namespace QtRocket
