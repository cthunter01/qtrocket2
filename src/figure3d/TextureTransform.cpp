#include "QtRocket/figure3d/TextureTransform.h"

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix4f.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/materials/
// TextureTransform.java (commit 5f164fd0e).

namespace QtRocket
{

Matrix4f& TextureTransform::getTransformMatrix(Matrix4f& dest) const noexcept
{
    // T(-center) * R * T(center) * S * T(offset)
    Matrix4f legacyMatrix;
    legacyMatrix.identity()
        .translate(-m_center.x, -m_center.y, 0.0F)
        .rotate(m_rotation, 0.0F, 0.0F, 1.0F)
        .translate(m_center.x, m_center.y, 0.0F)
        .scale(m_scale.x, m_scale.y, 1.0F)
        .translate(m_offset.x, m_offset.y, 0.0F);

    // Saved decal transforms use the opposite UV orientation. Conjugating the transform preserves
    // offset, scale origin, center, and rotation together.
    Matrix4f flipUvMatrix;
    flipUvMatrix.identity().translate(1.0F, 1.0F, 0.0F).scale(-1.0F, -1.0F, 1.0F);

    dest.set(flipUvMatrix).mul(legacyMatrix).mul(flipUvMatrix);

    if (!m_scaleFromTop)
    {
        // Java's (float) Math.PI is JOML's PI_f, JomlMath::kPi.
        Matrix4f halfTurnMatrix;
        halfTurnMatrix.identity()
            .translate(0.5F, 0.5F, 0.0F)
            .rotate(JomlMath::kPi, 0.0F, 0.0F, 1.0F)
            .translate(-0.5F, -0.5F, 0.0F);
        dest.mul(halfTurnMatrix);
    }

    return dest;
}

Matrix4f TextureTransform::transformMatrix() const noexcept
{
    Matrix4f matrix;
    getTransformMatrix(matrix);
    return matrix;
}

}  // namespace QtRocket
