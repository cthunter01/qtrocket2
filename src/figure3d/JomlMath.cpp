#include "QtRocket/figure3d/JomlMath.h"

#include <bit>
#include <cmath>
#include <cstdint>

#include "QtRocket/util/MathUtil.h"

namespace QtRocket::JomlMath
{

namespace
{

/// Java's Float.floatToIntBits: the raw bits, with every NaN collapsed to the canonical 0x7fc00000.
std::uint32_t floatToIntBits(float value) noexcept
{
    if (std::isnan(value))
    {
        return 0x7fc00000U;
    }
    return std::bit_cast<std::uint32_t>(value);
}

}  // namespace

float sin(float rad) noexcept
{
    return static_cast<float>(std::sin(static_cast<double>(rad)));
}

float cos(float rad) noexcept
{
    return static_cast<float>(std::cos(static_cast<double>(rad)));
}

float cosFromSin(float sin, float angle) noexcept
{
    // cosFromSinInternal: Options.FASTMATH is false.
    const float cos = sqrt(1.0F - (sin * sin));
    const float a   = angle + kPiOver2;
    // (int) (a / PI2) is Java's f2i: NaN gives 0 and the int range saturates (a plain cast would be
    // undefined there); a float widens to double exactly, so javaIntCast() of the double is the
    // same.
    float b = a - (static_cast<float>(MathUtil::javaIntCast(static_cast<double>(a / kPiTimes2))) *
                   kPiTimes2);
    if (static_cast<double>(b) < 0.0)
    {
        b = kPiTimes2 + b;
    }
    if (b >= kPi)
    {
        return -cos;
    }
    return cos;
}

float tan(float r) noexcept
{
    return static_cast<float>(std::tan(static_cast<double>(r)));
}

float sqrt(float r) noexcept
{
    return static_cast<float>(std::sqrt(static_cast<double>(r)));
}

float invsqrt(float r) noexcept
{
    return 1.0F / static_cast<float>(std::sqrt(static_cast<double>(r)));
}

bool absEqualsOne(float r) noexcept
{
    return (std::bit_cast<std::uint32_t>(r) & 0x7fffffffU) == 0x3f800000U;
}

bool equals(float a, float b, float delta) noexcept
{
    if (floatToIntBits(a) == floatToIntBits(b))
    {
        return true;
    }
    return std::abs(a - b) <= delta;
}

}  // namespace QtRocket::JomlMath
