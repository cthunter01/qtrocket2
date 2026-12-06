#pragma once

#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector2f.h"

namespace QtRocket
{

/// Where a decal's image sits in a mesh's (u, v) texture space (OpenRocket's
/// figure3d/materials/TextureTransform): the decal's offset, centre, scale (as floats, Java's
/// (float) casts of the Decal's doubles) and rotation in radians, and whether its scale grows from
/// the top of the image. Material3D holds one; getTransformMatrix() gives the shader's
/// textureTransformMatrix.
///
/// scaleFromTop is true except for the fin sets' materials: Material3DFactory sets it from the
/// captured snapshot's scaleTextureFromTop (AppearanceFactory.java:137), false for a FinSet
/// (:167), and createDefaultFrom() sets it the same way (:174).
///
/// Java keeps the offset, centre and scale as public Vector2f fields and the rotation as a public
/// float; here they are private with getters and setters. Java's three scratch matrices are locals.
class TextureTransform
{
public:
    /// Offset (0, 0), centre (0, 0), scale (1, 1), rotation 0, scale from the top (Java's
    /// field initializers).
    TextureTransform() = default;

    [[nodiscard]] const Vector2f& getOffset() const noexcept { return m_offset; }
    void                          setOffset(float u, float v) noexcept { m_offset.set(u, v); }

    [[nodiscard]] const Vector2f& getCenter() const noexcept { return m_center; }
    void                          setCenter(float u, float v) noexcept { m_center.set(u, v); }

    [[nodiscard]] const Vector2f& getScale() const noexcept { return m_scale; }
    void                          setScale(float u, float v) noexcept { m_scale.set(u, v); }

    /// The rotation, in radians.
    [[nodiscard]] float getRotation() const noexcept { return m_rotation; }
    void                setRotation(float radians) noexcept { m_rotation = radians; }

    [[nodiscard]] bool isScaleFromTop() const noexcept { return m_scaleFromTop; }
    void setScaleFromTop(bool scaleFromTop) noexcept { m_scaleFromTop = scaleFromTop; }

    /// getTransformMatrix(Matrix4f): writes the transform into @p dest and returns it, line by
    /// line as TextureTransform.java:31-58 with JOML's calls (Matrix4f): L = identity
    /// .translate(-centre).rotate(rotation, 0, 0, 1).translate(centre).scale(scale, 1)
    /// .translate(offset); F = identity.translate(1, 1, 0).scale(-1, -1, 1) (u -> 1 - u, v -> 1 -
    /// v, the saved decals' opposite orientation); dest = F * L * F; then, unless the scale is from
    /// the top, dest * H with H = identity.translate(0.5, 0.5, 0).rotate((float) Math.PI, 0, 0, 1)
    /// .translate(-0.5, -0.5, 0), a half turn about (0.5, 0.5) whose float sine is not 0 (so its
    /// values are a little off the exact flip). The matrix carries JOML's properties.
    Matrix4f& getTransformMatrix(Matrix4f& dest) const noexcept;

    /// The transform as a new matrix (getTransformMatrix(new Matrix4f())).
    [[nodiscard]] Matrix4f transformMatrix() const noexcept;

    /// Every field equal (the floats IEEE-equal).
    [[nodiscard]] friend bool operator==(const TextureTransform& a,
                                         const TextureTransform& b) noexcept = default;

private:
    Vector2f m_offset{0.0F, 0.0F};
    Vector2f m_center{0.0F, 0.0F};
    Vector2f m_scale{1.0F, 1.0F};
    float    m_rotation{0.0F};
    bool     m_scaleFromTop{true};
};

}  // namespace QtRocket
