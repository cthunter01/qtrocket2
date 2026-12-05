#pragma once

// From JOML (MIT): https://github.com/JOML-CI/JOML, version 1.10.9 (the one OpenRocket's 3D view
// uses). The formulas of figure3d's float math (JomlMath, Vector2f, Vector3f, Vector4f, Matrix3f,
// Matrix4f) are ported from JOML's compiled classes (joml-1.10.9.jar, read with javap), keeping its
// float arithmetic and its operation order. JOML is MIT-licensed; NOTICE credits it.

#include <numbers>

/// The helpers of org.joml.Math that figure3d's float math calls, with the options OpenRocket runs
/// JOML with: joml.fastmath, joml.sinLookup and joml.useMathFma all false (Options.java's defaults;
/// OpenRocket sets none).
///
/// So JOML's Math.fma(a, b, c) is a * b + c with two roundings (Runtime.HAS_Math_fma is false),
/// never std::fma: QtRocket builds with -ffp-contract=off (cmake/ProjectOptions.cmake), so the
/// compiler keeps both roundings, and every float + - * / and sqrt here gives Java's bits on every
/// platform. sin, cos and tan go through double and are rounded to float, as JOML does; their last
/// bits are libm's, which differs between platforms (tests compare what depends on them with a
/// tolerance).
namespace QtRocket::JomlMath
{

/// org.joml.Math.PI_f: (float) Math.PI, 3.1415927f.
inline constexpr float kPi = std::numbers::pi_v<float>;
/// org.joml.Math.PI_TIMES_2_f: (float) (Math.PI * 2), 6.2831855f (doubling is exact, so it is
/// 2 * kPi).
inline constexpr float kPiTimes2 = 2.0F * std::numbers::pi_v<float>;
/// org.joml.Math.PI_OVER_2_f: (float) (Math.PI / 2), 1.5707964f.
inline constexpr float kPiOver2 = std::numbers::pi_v<float> / 2.0F;

/// Math.fma(float, float, float) with joml.useMathFma false: a * b + c, the product rounded before
/// the sum.
[[nodiscard]] constexpr float fma(float a, float b, float c) noexcept
{
    return (a * b) + c;
}

/// Math.sin(float): (float) java.lang.Math.sin((double) rad).
[[nodiscard]] float sin(float rad) noexcept;

/// Math.cos(float): (float) java.lang.Math.cos((double) rad).
[[nodiscard]] float cos(float rad) noexcept;

/// Math.cosFromSin(float, float) (cosFromSinInternal without joml.fastmath): the cosine of @p angle
/// from its sine @p sin, sqrt(1 - sin * sin) in float with the sign of the quadrant of @p angle.
/// The matrix and vector rotations take their cosine from here, so it is not always the float of
/// std::cos(angle) (at 1 radian it is one ulp above).
[[nodiscard]] float cosFromSin(float sin, float angle) noexcept;

/// Math.tan(float): (float) java.lang.Math.tan((double) r).
[[nodiscard]] float tan(float r) noexcept;

/// Math.sqrt(float): (float) java.lang.Math.sqrt((double) r), the correctly rounded float square
/// root.
[[nodiscard]] float sqrt(float r) noexcept;

/// Math.invsqrt(float): 1.0f / (float) java.lang.Math.sqrt((double) r).
[[nodiscard]] float invsqrt(float r) noexcept;

/// Math.absEqualsOne(float): true when |r| is exactly 1 (the bits without the sign are those
/// of 1.0f).
[[nodiscard]] bool absEqualsOne(float r) noexcept;

/// Runtime.equals(float, float, float), which Vector3f.equals(v, delta) uses: true when the two
/// floats have the same Float.floatToIntBits (every NaN equal to every NaN, -0 unequal to +0) or
/// differ by at most @p delta.
[[nodiscard]] bool equals(float a, float b, float delta) noexcept;

}  // namespace QtRocket::JomlMath
