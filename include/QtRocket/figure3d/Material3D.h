#pragma once

#include <cstdint>
#include <optional>
#include <utility>

#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureTransform.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/Decal.h"

namespace QtRocket
{

/// How a scene object of the 3D view is drawn, ready for the renderer (OpenRocket's
/// figure3d/materials/Appearance3D, a render-ready appearance derived from a component's
/// Appearance): its colour in linear space, whether it is lit, solid or textured, its shine,
/// roughness and opacity, whether the opacity also fades its texture, and the texture's image,
/// edge mode and transform. Material3DFactory makes one from a component's appearance, its class
/// default or a motor's default; MaterialBinding turns one into the values the renderer binds in a
/// mode.
///
/// A plain value of the GUI thread, without GL: Java's Appearance3D also owns the GL Texture (and
/// whether it owns it); here the texture is named by its TextureSource, and the GUI's texture cache
/// (Milestone 6 run 3) holds the GL objects. getStyle() is TEXTURED only when the factory's texture
/// check found the image loadable, as Java's style is TEXTURED only when a texture loaded.
///
/// Deviation (OpenRocket bug 115, see TextureWrap.h): Java's texture mode is STRETCH or REPEAT;
/// here the decal's own Decal::EdgeMode is kept, so that each of the four is drawn as named. The
/// default edge mode is CLAMP, which draws as Java's default STRETCH does (GL_CLAMP_TO_EDGE).
class Material3D
{
public:
    /// Appearance3D.RenderStyle; the shader's renderStyle is the value (getShaderValue()).
    enum class RenderStyle : std::uint8_t
    {
        SOLID    = 0,
        TEXTURED = 1,
    };

    /// Java's Appearance3D(): white (sRGB (1, 1, 1), which is linear (1, 1, 1)), lit, SOLID, shine
    /// 0.5, roughness 0, opacity 1, the opacity not affecting the texture, no texture, edge mode
    /// CLAMP (Java's STRETCH), the identity texture transform scaled from the top.
    Material3D() = default;

    /// Java's Appearance3D(Vector3f srgbColor): as Material3D() with the colour @p srgbColor,
    /// converted to linear (setColor()).
    explicit Material3D(const Vector3f& srgbColor);

    /// setColor(Vector3f): the colour from sRGB, converted to and kept in linear space
    /// (ColorSpace::srgbToLinear()).
    void setColor(const Vector3f& srgbColor);

    /// The colour in linear space (getColor()).
    [[nodiscard]] const Vector3f& getColor() const noexcept { return m_color; }

    /// Whether the shader skips lighting (the origin axes and the light visualizers are unlit).
    [[nodiscard]] bool isUnlit() const noexcept { return m_unlit; }
    void               setUnlit(bool unlit) noexcept { m_unlit = unlit; }

    [[nodiscard]] RenderStyle getStyle() const noexcept { return m_style; }
    void                      setRenderStyle(RenderStyle style) noexcept { m_style = style; }

    /// How shiny the surface is: 0 matte to 1 mirror-like.
    [[nodiscard]] float getShine() const noexcept { return m_shine; }
    /// setShine(): @p shine clamped to [0, 1] as MathUtil.clamp(float) does (a NaN and -0 stay).
    void setShine(float shine) noexcept;

    /// The surface roughness of the component's finish, normalised to 0 (mirror) .. 1 (roughest):
    /// the physical property; the grain size and bump strength it is drawn with depend on the
    /// render quality (GraphicsQualitySettings::getRoughnessFrequency(), getRoughnessStrength()).
    [[nodiscard]] float getRoughnessAmount() const noexcept { return m_roughnessAmount; }
    /// setRoughnessAmount(): clamped to [0, 1] as setShine().
    void setRoughnessAmount(float roughnessAmount) noexcept;

    /// The opacity, the paint's alpha / 255.
    [[nodiscard]] float getOpacity() const noexcept { return m_opacity; }
    /// setOpacity(): clamped to [0, 1] as setShine().
    void setOpacity(float opacity) noexcept;

    /// Whether the opacity also fades the texture's pixels (else the texture is a layer over the
    /// translucent paint; fragment.glsl).
    [[nodiscard]] bool isOpacityAffectsTexture() const noexcept { return m_opacityAffectsTexture; }
    void setOpacityAffectsTexture(bool affects) noexcept { m_opacityAffectsTexture = affects; }

    /// The image of the texture (Java: getTextureSourceImage()), or nullopt. Set whenever the
    /// appearance has a decal, also when its image did not load (Java keeps the image then too,
    /// with no texture and the style SOLID).
    [[nodiscard]] const std::optional<TextureSource>& getTextureSource() const noexcept
    {
        return m_textureSource;
    }
    void setTextureSource(std::optional<TextureSource> source) noexcept
    {
        m_textureSource = std::move(source);
    }

    /// clearTexture(): forgets the texture's image (the GL texture is the GUI's). The style, edge
    /// mode and transform stay, as Java's do.
    void clearTexture() noexcept { m_textureSource.reset(); }

    /// The decal's edge mode (Java: getTextureMode(), REPEAT or STRETCH). OpenRocket bug 115.
    [[nodiscard]] Decal::EdgeMode getEdgeMode() const noexcept { return m_edgeMode; }
    void setEdgeMode(Decal::EdgeMode edgeMode) noexcept { m_edgeMode = edgeMode; }

    [[nodiscard]] TextureTransform& getTextureTransform() noexcept { return m_textureTransform; }
    [[nodiscard]] const TextureTransform& getTextureTransform() const noexcept
    {
        return m_textureTransform;
    }

    /// Every field equal (the floats IEEE-equal). Java has none (identity); for tests and the
    /// scene's appearance updates.
    [[nodiscard]] friend bool operator==(const Material3D& a, const Material3D& b) = default;

private:
    Vector3f                     m_color{1.0F, 1.0F, 1.0F};
    bool                         m_unlit{false};
    RenderStyle                  m_style{RenderStyle::SOLID};
    float                        m_shine{0.5F};
    float                        m_roughnessAmount{0.0F};
    float                        m_opacity{1.0F};
    bool                         m_opacityAffectsTexture{false};
    std::optional<TextureSource> m_textureSource;
    Decal::EdgeMode              m_edgeMode{Decal::EdgeMode::CLAMP};
    TextureTransform             m_textureTransform;
};

}  // namespace QtRocket
