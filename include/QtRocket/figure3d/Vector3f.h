#pragma once

// From JOML (MIT), version 1.10.9: see JomlMath.h.

#include "QtRocket/figure3d/JomlMath.h"

namespace QtRocket
{

class Matrix4f;

/// JOML's org.joml.Vector3f, the part OpenRocket's 3D view calls: a mutable float vector whose
/// operations change it and return it for chaining, as in Java (`Vector3f(a).sub(b).normalize()`),
/// or write into a destination (`a.cross(b, dest)`). Every formula is JOML's, with its float
/// arithmetic and operation order (JomlMath::fma is a * b + c): normalize() multiplies by 1 / sqrt
/// of x * x + (y * y + z * z), cross() uses fma(y, v.z, -z * v.y), and so on. A component whose
/// result depends on sin or cos is libm's to the last bit.
///
/// Standard layout, three floats and nothing else: a MeshVertex's position and normal (offsets 0
/// and 12).
class Vector3f
{
public:
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};

    /// (0, 0, 0), as new Vector3f().
    constexpr Vector3f() noexcept = default;

    constexpr Vector3f(float xValue, float yValue, float zValue) noexcept
      : x{xValue}, y{yValue}, z{zValue}
    {
    }

    /// new Vector3f(float d): all three components @p d.
    constexpr explicit Vector3f(float d) noexcept : x{d}, y{d}, z{d} { }

    /// set(Vector3fc).
    constexpr Vector3f& set(const Vector3f& v) noexcept
    {
        x = v.x;
        y = v.y;
        z = v.z;
        return *this;
    }

    /// set(float, float, float).
    constexpr Vector3f& set(float xValue, float yValue, float zValue) noexcept
    {
        x = xValue;
        y = yValue;
        z = zValue;
        return *this;
    }

    /// zero(): (0, 0, 0).
    constexpr Vector3f& zero() noexcept { return set(0.0F, 0.0F, 0.0F); }

    /// add(Vector3fc): this + v.
    constexpr Vector3f& add(const Vector3f& v) noexcept { return add(v, *this); }

    /// add(Vector3fc, Vector3f): dest = this + v.
    constexpr Vector3f& add(const Vector3f& v, Vector3f& dest) const noexcept
    {
        dest.x = x + v.x;
        dest.y = y + v.y;
        dest.z = z + v.z;
        return dest;
    }

    /// add(float, float, float).
    constexpr Vector3f& add(float xValue, float yValue, float zValue) noexcept
    {
        x = x + xValue;
        y = y + yValue;
        z = z + zValue;
        return *this;
    }

    /// sub(Vector3fc): this - v.
    constexpr Vector3f& sub(const Vector3f& v) noexcept { return sub(v, *this); }

    /// sub(Vector3fc, Vector3f): dest = this - v.
    constexpr Vector3f& sub(const Vector3f& v, Vector3f& dest) const noexcept
    {
        dest.x = x - v.x;
        dest.y = y - v.y;
        dest.z = z - v.z;
        return dest;
    }

    /// sub(float, float, float).
    constexpr Vector3f& sub(float xValue, float yValue, float zValue) noexcept
    {
        x = x - xValue;
        y = y - yValue;
        z = z - zValue;
        return *this;
    }

    /// mul(float): every component times @p scalar.
    constexpr Vector3f& mul(float scalar) noexcept { return mul(scalar, *this); }

    /// mul(float, Vector3f).
    constexpr Vector3f& mul(float scalar, Vector3f& dest) const noexcept
    {
        dest.x = x * scalar;
        dest.y = y * scalar;
        dest.z = z * scalar;
        return dest;
    }

    /// mul(Vector3fc): component-wise product.
    constexpr Vector3f& mul(const Vector3f& v) noexcept { return mul(v, *this); }

    /// mul(Vector3fc, Vector3f).
    constexpr Vector3f& mul(const Vector3f& v, Vector3f& dest) const noexcept
    {
        dest.x = x * v.x;
        dest.y = y * v.y;
        dest.z = z * v.z;
        return dest;
    }

    /// div(float): every component times 1 / @p scalar (JOML multiplies by the reciprocal).
    constexpr Vector3f& div(float scalar) noexcept { return div(scalar, *this); }

    /// div(float, Vector3f).
    constexpr Vector3f& div(float scalar, Vector3f& dest) const noexcept
    {
        const float inverse = 1.0F / scalar;
        dest.x              = x * inverse;
        dest.y              = y * inverse;
        dest.z              = z * inverse;
        return dest;
    }

    /// negate().
    constexpr Vector3f& negate() noexcept { return negate(*this); }

    /// negate(Vector3f).
    constexpr Vector3f& negate(Vector3f& dest) const noexcept
    {
        dest.x = -x;
        dest.y = -y;
        dest.z = -z;
        return dest;
    }

    /// dot(Vector3fc): fma(x, v.x, fma(y, v.y, z * v.z)).
    [[nodiscard]] constexpr float dot(const Vector3f& v) const noexcept
    {
        return JomlMath::fma(x, v.x, JomlMath::fma(y, v.y, z * v.z));
    }

    /// cross(Vector3fc): this x v.
    constexpr Vector3f& cross(const Vector3f& v) noexcept { return cross(v.x, v.y, v.z, *this); }

    /// cross(Vector3fc, Vector3f): dest = this x v (computed before anything is written, so @p dest
    /// may be this or
    /// @p v).
    constexpr Vector3f& cross(const Vector3f& v, Vector3f& dest) const noexcept
    {
        return cross(v.x, v.y, v.z, dest);
    }

    /// cross(float, float, float): this x (vx, vy, vz).
    constexpr Vector3f& cross(float vx, float vy, float vz) noexcept
    {
        return cross(vx, vy, vz, *this);
    }

    /// cross(float, float, float, Vector3f).
    constexpr Vector3f& cross(float vx, float vy, float vz, Vector3f& dest) const noexcept
    {
        const float rx = JomlMath::fma(y, vz, -z * vy);
        const float ry = JomlMath::fma(z, vx, -x * vz);
        const float rz = JomlMath::fma(x, vy, -y * vx);
        dest.x         = rx;
        dest.y         = ry;
        dest.z         = rz;
        return dest;
    }

    /// lengthSquared(float, float, float): fma(x, x, fma(y, y, z * z)).
    [[nodiscard]] static constexpr float lengthSquared(float xValue, float yValue,
                                                       float zValue) noexcept
    {
        return JomlMath::fma(xValue, xValue, JomlMath::fma(yValue, yValue, zValue * zValue));
    }

    /// lengthSquared().
    [[nodiscard]] constexpr float lengthSquared() const noexcept { return lengthSquared(x, y, z); }

    /// length(float, float, float): sqrt(lengthSquared(x, y, z)).
    [[nodiscard]] static float length(float xValue, float yValue, float zValue) noexcept;

    /// length().
    [[nodiscard]] float length() const noexcept;

    /// normalize(): this times invsqrt(lengthSquared()). A zero vector becomes NaN, as in Java.
    Vector3f& normalize() noexcept;

    /// normalize(Vector3f).
    Vector3f& normalize(Vector3f& dest) const noexcept;

    /// lerp(Vector3fc, float): fma(other - this, t, this) per component.
    constexpr Vector3f& lerp(const Vector3f& other, float t) noexcept
    {
        return lerp(other, t, *this);
    }

    /// lerp(Vector3fc, float, Vector3f).
    constexpr Vector3f& lerp(const Vector3f& other, float t, Vector3f& dest) const noexcept
    {
        dest.x = JomlMath::fma(other.x - x, t, x);
        dest.y = JomlMath::fma(other.y - y, t, y);
        dest.z = JomlMath::fma(other.z - z, t, z);
        return dest;
    }

    /// fma(float, Vector3fc): this + a * b per component (fma(a, b.x, x), ...).
    constexpr Vector3f& fma(float a, const Vector3f& b) noexcept { return fma(a, b, *this); }

    /// fma(float, Vector3fc, Vector3f).
    constexpr Vector3f& fma(float a, const Vector3f& b, Vector3f& dest) const noexcept
    {
        dest.x = JomlMath::fma(a, b.x, x);
        dest.y = JomlMath::fma(a, b.y, y);
        dest.z = JomlMath::fma(a, b.z, z);
        return dest;
    }

    /// min(Vector3fc): per component, this one when it is smaller, otherwise v's (so v's for a NaN
    /// or two equal zeros).
    constexpr Vector3f& min(const Vector3f& v) noexcept { return min(v, *this); }

    /// min(Vector3fc, Vector3f).
    constexpr Vector3f& min(const Vector3f& v, Vector3f& dest) const noexcept
    {
        const float xValue = x;
        const float yValue = y;
        const float zValue = z;
        dest.x             = xValue < v.x ? xValue : v.x;
        dest.y             = yValue < v.y ? yValue : v.y;
        dest.z             = zValue < v.z ? zValue : v.z;
        return dest;
    }

    /// max(Vector3fc): per component, this one when it is larger, otherwise v's.
    constexpr Vector3f& max(const Vector3f& v) noexcept { return max(v, *this); }

    /// max(Vector3fc, Vector3f).
    constexpr Vector3f& max(const Vector3f& v, Vector3f& dest) const noexcept
    {
        const float xValue = x;
        const float yValue = y;
        const float zValue = z;
        dest.x             = xValue > v.x ? xValue : v.x;
        dest.y             = yValue > v.y ? yValue : v.y;
        dest.z             = zValue > v.z ? zValue : v.z;
        return dest;
    }

    /// rotateX(float): rotation about the x axis by @p angle radians (sin, cosFromSin).
    Vector3f& rotateX(float angle) noexcept;
    Vector3f& rotateX(float angle, Vector3f& dest) const noexcept;

    /// rotateY(float): rotation about the y axis (the light drag of DefaultSceneInputProcessor).
    Vector3f& rotateY(float angle) noexcept;
    Vector3f& rotateY(float angle, Vector3f& dest) const noexcept;

    /// rotateZ(float).
    Vector3f& rotateZ(float angle) noexcept;
    Vector3f& rotateZ(float angle, Vector3f& dest) const noexcept;

    /// rotateAxis(float, float, float, float): rotation by @p angle about the axis (@p ax, @p ay,
    /// @p az), which must be normalized. An axis that is exactly +-x, +-y or +-z takes rotateX/Y/Z
    /// (angle times the axis' sign); any other the quaternion formula of rotateAxisInternal.
    Vector3f& rotateAxis(float angle, float ax, float ay, float az) noexcept;
    Vector3f& rotateAxis(float angle, float ax, float ay, float az, Vector3f& dest) const noexcept;

    /// mulPosition(Matrix4fc): this as a point (w = 1) through @p mat's top three rows; Matrix4f's
    /// properties pick the identity (unchanged), the translation (this + the translation) or the
    /// general formula.
    Vector3f& mulPosition(const Matrix4f& mat) noexcept;
    Vector3f& mulPosition(const Matrix4f& mat, Vector3f& dest) const noexcept;

    /// mulDirection(Matrix4fc): this as a direction (w = 0) through @p mat's upper 3x3.
    Vector3f& mulDirection(const Matrix4f& mat) noexcept;
    Vector3f& mulDirection(const Matrix4f& mat, Vector3f& dest) const noexcept;

    /// mulProject(Matrix4fc): this as a point through @p mat, divided by the resulting w; the
    /// identity, a translation and an affine matrix take JOML's shortcuts (an affine one computes
    /// fma(m00, x, fma(m10, y, m20 * z)) + m30, which may round otherwise than the general
    /// formula).
    Vector3f& mulProject(const Matrix4f& mat) noexcept;
    Vector3f& mulProject(const Matrix4f& mat, Vector3f& dest) const noexcept;

    /// equals(Vector3fc, float): JomlMath::equals() per component (the same Float.floatToIntBits,
    /// or a difference of at most @p delta).
    [[nodiscard]] bool equals(const Vector3f& v, float delta) const noexcept;

    /// IEEE equality of the three components (0 equals -0, NaN equals nothing), unlike Java's
    /// equals(Object), which compares Float.floatToIntBits.
    [[nodiscard]] friend constexpr bool operator==(const Vector3f& a,
                                                   const Vector3f& b) noexcept = default;
};

}  // namespace QtRocket
