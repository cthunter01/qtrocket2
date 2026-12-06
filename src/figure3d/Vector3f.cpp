#include "QtRocket/figure3d/Vector3f.h"

#include <cmath>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix4f.h"

namespace QtRocket
{

namespace
{

/// JOML's a < b ? a : b, with the cases in which it gives b whatever the comparison decided first:
/// a NaN on either side (b), and two zeros (b's sign). MSVC's optimiser makes the bare ternary a
/// minss and gave 0.0 for 0.0 and -0.0 (CLAUDE.md's Portability; MathUtil::javaMin()).
[[nodiscard]] float lessOrSecond(float a, float b) noexcept
{
    if (std::isnan(a) || std::isnan(b))
    {
        return b;
    }
    if (a == 0.0F && b == 0.0F)
    {
        return std::copysign(0.0F, b);
    }
    return a < b ? a : b;
}

/// JOML's a > b ? a : b, as lessOrSecond().
[[nodiscard]] float greaterOrSecond(float a, float b) noexcept
{
    if (std::isnan(a) || std::isnan(b))
    {
        return b;
    }
    if (a == 0.0F && b == 0.0F)
    {
        return std::copysign(0.0F, b);
    }
    return a > b ? a : b;
}

}  // namespace

float Vector3f::length(float xValue, float yValue, float zValue) noexcept
{
    return JomlMath::sqrt(lengthSquared(xValue, yValue, zValue));
}

float Vector3f::length() const noexcept
{
    return JomlMath::sqrt(lengthSquared(x, y, z));
}

Vector3f& Vector3f::normalize() noexcept
{
    return normalize(*this);
}

Vector3f& Vector3f::normalize(Vector3f& dest) const noexcept
{
    const float scalar = JomlMath::invsqrt(JomlMath::fma(x, x, JomlMath::fma(y, y, z * z)));
    dest.x             = x * scalar;
    dest.y             = y * scalar;
    dest.z             = z * scalar;
    return dest;
}

Vector3f& Vector3f::min(const Vector3f& v, Vector3f& dest) const noexcept
{
    const float xValue = x;
    const float yValue = y;
    const float zValue = z;
    dest.x             = lessOrSecond(xValue, v.x);
    dest.y             = lessOrSecond(yValue, v.y);
    dest.z             = lessOrSecond(zValue, v.z);
    return dest;
}

Vector3f& Vector3f::max(const Vector3f& v, Vector3f& dest) const noexcept
{
    const float xValue = x;
    const float yValue = y;
    const float zValue = z;
    dest.x             = greaterOrSecond(xValue, v.x);
    dest.y             = greaterOrSecond(yValue, v.y);
    dest.z             = greaterOrSecond(zValue, v.z);
    return dest;
}

Vector3f& Vector3f::rotateX(float angle) noexcept
{
    return rotateX(angle, *this);
}

Vector3f& Vector3f::rotateX(float angle, Vector3f& dest) const noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    const float ry  = (y * cos) - (z * sin);
    const float rz  = (y * sin) + (z * cos);
    dest.x          = x;
    dest.y          = ry;
    dest.z          = rz;
    return dest;
}

Vector3f& Vector3f::rotateY(float angle) noexcept
{
    return rotateY(angle, *this);
}

Vector3f& Vector3f::rotateY(float angle, Vector3f& dest) const noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    const float rx  = (x * cos) + (z * sin);
    const float rz  = (-x * sin) + (z * cos);
    dest.x          = rx;
    dest.y          = y;
    dest.z          = rz;
    return dest;
}

Vector3f& Vector3f::rotateZ(float angle) noexcept
{
    return rotateZ(angle, *this);
}

Vector3f& Vector3f::rotateZ(float angle, Vector3f& dest) const noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    const float rx  = (x * cos) - (y * sin);
    const float ry  = (x * sin) + (y * cos);
    dest.x          = rx;
    dest.y          = ry;
    dest.z          = z;
    return dest;
}

Vector3f& Vector3f::rotateAxis(float angle, float ax, float ay, float az) noexcept
{
    return rotateAxis(angle, ax, ay, az, *this);
}

Vector3f& Vector3f::rotateAxis(float angle, float ax, float ay, float az,
                               Vector3f& dest) const noexcept
{
    if (ay == 0.0F && az == 0.0F && JomlMath::absEqualsOne(ax))
    {
        return rotateX(ax * angle, dest);
    }
    if (ax == 0.0F && az == 0.0F && JomlMath::absEqualsOne(ay))
    {
        return rotateY(ay * angle, dest);
    }
    if (ax == 0.0F && ay == 0.0F && JomlMath::absEqualsOne(az))
    {
        return rotateZ(az * angle, dest);
    }
    // rotateAxisInternal: the rotation as the quaternion (ax, ay, az) sin(angle / 2), cos(angle /
    // 2).
    const float halfAngle = angle * 0.5F;
    const float sinAngle  = JomlMath::sin(halfAngle);
    const float qx        = ax * sinAngle;
    const float qy        = ay * sinAngle;
    const float qz        = az * sinAngle;
    const float qw        = JomlMath::cosFromSin(sinAngle, halfAngle);
    const float w2        = qw * qw;
    const float x2        = qx * qx;
    const float y2        = qy * qy;
    const float z2        = qz * qz;
    const float zw        = qz * qw;
    const float xy        = qx * qy;
    const float xz        = qx * qz;
    const float yw        = qy * qw;
    const float yz        = qy * qz;
    const float xw        = qx * qw;
    const float nx        = x;
    const float ny        = y;
    const float nz        = z;
    dest.x                = (((((w2 + x2) - z2) - y2) * nx) + ((((-zw + xy) - zw) + xy) * ny)) +
                            ((((yw + xz) + xz) + yw) * nz);
    dest.y                = (((((xy + zw) + zw) + xy) * nx) + ((((y2 - z2) + w2) - x2) * ny)) +
                            ((((yz + yz) - xw) - xw) * nz);
    dest.z                = (((((xz - yw) + xz) - yw) * nx) + ((((yz + yz) + xw) + xw) * ny)) +
                            ((((z2 - y2) - x2) + w2) * nz);
    return dest;
}

Vector3f& Vector3f::mulPosition(const Matrix4f& mat) noexcept
{
    return mulPosition(mat, *this);
}

Vector3f& Vector3f::mulPosition(const Matrix4f& mat, Vector3f& dest) const noexcept
{
    const int properties = mat.properties();
    if ((properties & Matrix4f::kPropertyIdentity) != 0)
    {
        // The identity: dest = this.
        return dest.set(*this);
    }
    if ((properties & Matrix4f::kPropertyTranslation) != 0)
    {
        // mulPositionTranslation
        dest.x = x + mat.m30();
        dest.y = y + mat.m31();
        dest.z = z + mat.m32();
        return dest;
    }
    // mulPositionGeneric
    const float px = x;
    const float py = y;
    const float pz = z;
    dest.x = JomlMath::fma(mat.m00(), px,
                           JomlMath::fma(mat.m10(), py, JomlMath::fma(mat.m20(), pz, mat.m30())));
    dest.y = JomlMath::fma(mat.m01(), px,
                           JomlMath::fma(mat.m11(), py, JomlMath::fma(mat.m21(), pz, mat.m31())));
    dest.z = JomlMath::fma(mat.m02(), px,
                           JomlMath::fma(mat.m12(), py, JomlMath::fma(mat.m22(), pz, mat.m32())));
    return dest;
}

Vector3f& Vector3f::mulDirection(const Matrix4f& mat) noexcept
{
    return mulDirection(mat, *this);
}

Vector3f& Vector3f::mulDirection(const Matrix4f& mat, Vector3f& dest) const noexcept
{
    const float px = x;
    const float py = y;
    const float pz = z;
    dest.x         = JomlMath::fma(mat.m00(), px, JomlMath::fma(mat.m10(), py, mat.m20() * pz));
    dest.y         = JomlMath::fma(mat.m01(), px, JomlMath::fma(mat.m11(), py, mat.m21() * pz));
    dest.z         = JomlMath::fma(mat.m02(), px, JomlMath::fma(mat.m12(), py, mat.m22() * pz));
    return dest;
}

Vector3f& Vector3f::mulProject(const Matrix4f& mat) noexcept
{
    return mulProject(mat, *this);
}

Vector3f& Vector3f::mulProject(const Matrix4f& mat, Vector3f& dest) const noexcept
{
    const int properties = mat.properties();
    if ((properties & Matrix4f::kPropertyIdentity) != 0)
    {
        // The identity: dest = this.
        return dest.set(*this);
    }
    if ((properties & Matrix4f::kPropertyTranslation) != 0)
    {
        // mulProjectTranslation: mulPositionTranslation.
        dest.x = x + mat.m30();
        dest.y = y + mat.m31();
        dest.z = z + mat.m32();
        return dest;
    }
    const float px = x;
    const float py = y;
    const float pz = z;
    if ((properties & Matrix4f::kPropertyAffine) != 0)
    {
        // mulProjectAffine
        dest.x =
            JomlMath::fma(mat.m00(), px, JomlMath::fma(mat.m10(), py, mat.m20() * pz)) + mat.m30();
        dest.y =
            JomlMath::fma(mat.m01(), px, JomlMath::fma(mat.m11(), py, mat.m21() * pz)) + mat.m31();
        dest.z =
            JomlMath::fma(mat.m02(), px, JomlMath::fma(mat.m12(), py, mat.m22() * pz)) + mat.m32();
        return dest;
    }
    // mulProjectGeneric
    const float inverseW =
        1.0F / JomlMath::fma(mat.m03(), px,
                             JomlMath::fma(mat.m13(), py, JomlMath::fma(mat.m23(), pz, mat.m33())));
    dest.x = JomlMath::fma(mat.m00(), px,
                           JomlMath::fma(mat.m10(), py, JomlMath::fma(mat.m20(), pz, mat.m30()))) *
             inverseW;
    dest.y = JomlMath::fma(mat.m01(), px,
                           JomlMath::fma(mat.m11(), py, JomlMath::fma(mat.m21(), pz, mat.m31()))) *
             inverseW;
    dest.z = JomlMath::fma(mat.m02(), px,
                           JomlMath::fma(mat.m12(), py, JomlMath::fma(mat.m22(), pz, mat.m32()))) *
             inverseW;
    return dest;
}

bool Vector3f::equals(const Vector3f& v, float delta) const noexcept
{
    return JomlMath::equals(x, v.x, delta) && JomlMath::equals(y, v.y, delta) &&
           JomlMath::equals(z, v.z, delta);
}

}  // namespace QtRocket
