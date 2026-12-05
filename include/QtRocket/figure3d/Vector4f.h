#pragma once

// From JOML (MIT), version 1.10.9: see JomlMath.h.

namespace QtRocket
{

class Matrix4f;

/// JOML's org.joml.Vector4f, the part OpenRocket's 3D view calls: a mutable homogeneous float
/// vector (the picking ray's clip, eye and world coordinates, a colour with alpha), its products
/// with a Matrix4f and the division by its w. Standard layout, four floats and nothing else.
class Vector4f
{
public:
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    /// 1, as new Vector4f() in JOML.
    float w{1.0F};

    /// (0, 0, 0, 1), as new Vector4f().
    constexpr Vector4f() noexcept = default;

    constexpr Vector4f(float xValue, float yValue, float zValue, float wValue) noexcept
      : x{xValue}, y{yValue}, z{zValue}, w{wValue}
    {
    }

    /// set(Vector4fc).
    constexpr Vector4f& set(const Vector4f& v) noexcept
    {
        x = v.x;
        y = v.y;
        z = v.z;
        w = v.w;
        return *this;
    }

    /// set(float, float, float, float).
    constexpr Vector4f& set(float xValue, float yValue, float zValue, float wValue) noexcept
    {
        x = xValue;
        y = yValue;
        z = zValue;
        w = wValue;
        return *this;
    }

    /// div(float): every component times 1 / @p scalar (JOML multiplies by the reciprocal).
    constexpr Vector4f& div(float scalar) noexcept { return div(scalar, *this); }

    /// div(float, Vector4f).
    constexpr Vector4f& div(float scalar, Vector4f& dest) const noexcept
    {
        const float inverse = 1.0F / scalar;
        dest.x              = x * inverse;
        dest.y              = y * inverse;
        dest.z              = z * inverse;
        dest.w              = w * inverse;
        return dest;
    }

    /// mul(Matrix4fc): @p mat times this; Matrix4f's properties pick the identity (unchanged), the
    /// translation, the affine or the general formula (mulTranslation, mulAffine, mulGeneric).
    /// Matrix4f::transform() calls it.
    Vector4f& mul(const Matrix4f& mat) noexcept;
    Vector4f& mul(const Matrix4f& mat, Vector4f& dest) const noexcept;

    /// IEEE equality of the four components (0 equals -0, NaN equals nothing), unlike Java's
    /// equals(Object), which compares Float.floatToIntBits.
    [[nodiscard]] friend constexpr bool operator==(const Vector4f& a,
                                                   const Vector4f& b) noexcept = default;
};

}  // namespace QtRocket
