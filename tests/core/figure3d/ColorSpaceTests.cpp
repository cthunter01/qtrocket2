#include "QtRocket/figure3d/ColorSpace.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"

// ColorSpace (OpenRocket's ColorUtils, which no JUnit test covers). Every channel value of a
// paint and the transfer function's edges are compared with OpenRocket's own in
// figure3d_material_model_probe_tests.cpp; these pin the branches by hand with the probe's bits.

namespace QtRocket
{
namespace
{

[[nodiscard]] std::uint32_t bitsOf(float value)
{
    return std::bit_cast<std::uint32_t>(value);
}

// The linear segment up to 0.04045 is a float division by 12.92 (exact to the bit); above it the
// curve, through pow (the probe's bits: 16/255 3ba9c9b7, within 1 ulp of a math library's).
TEST(ColorSpace, SrgbToLinearHasALinearSegmentAndACurve)
{
    EXPECT_EQ(0.0F, ColorSpace::srgbChannelToLinear(0.0F));
    EXPECT_EQ(0.04045F / 12.92F, ColorSpace::srgbChannelToLinear(0.04045F));
    EXPECT_EQ(1.0F, ColorSpace::srgbChannelToLinear(1.0F));
    EXPECT_NEAR(0.005181517F, ColorSpace::srgbChannelToLinear(16.0F / 255.0F), 1.0e-9F);
    EXPECT_EQ(0x399f22b4U, bitsOf(ColorSpace::srgbChannelToLinear(1.0F / 255.0F)));
}

// The reverse transfer: linear up to 0.0031308, a curve above, 1 back to 1 within an ulp.
TEST(ColorSpace, LinearToSrgbHasALinearSegmentAndACurve)
{
    EXPECT_EQ(0.001F * 12.92F, ColorSpace::linearChannelToSrgb(0.001F));
    EXPECT_NEAR(1.0F, ColorSpace::linearChannelToSrgb(1.0F), 1.0e-6F);
    EXPECT_NEAR(0.5F, ColorSpace::linearChannelToSrgb(ColorSpace::srgbChannelToLinear(0.5F)),
                1.0e-6F);
}

// NaN and the infinities: NaN stays NaN, -inf takes the linear segment, +inf the curve.
TEST(ColorSpace, NonFiniteChannels)
{
    constexpr float kInf = std::numeric_limits<float>::infinity();
    EXPECT_TRUE(
        std::isnan(ColorSpace::srgbChannelToLinear(std::numeric_limits<float>::quiet_NaN())));
    EXPECT_EQ(-kInf, ColorSpace::srgbChannelToLinear(-kInf));
    EXPECT_EQ(kInf, ColorSpace::srgbChannelToLinear(kInf));
}

// The vector forms convert x, y and z and keep w.
TEST(ColorSpace, VectorsConvertTheirColourChannels)
{
    const Vector3f three = ColorSpace::srgbToLinear(Vector3f(0.2F, 0.5F, 0.9F));
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(0.2F), three.x);
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(0.5F), three.y);
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(0.9F), three.z);
    const Vector4f four = ColorSpace::srgbToLinear(Vector4f(0.01F, 0.6F, 1.0F, 0.25F));
    EXPECT_EQ(0.01F / 12.92F, four.x);
    EXPECT_EQ(ColorSpace::srgbChannelToLinear(0.6F), four.y);
    EXPECT_EQ(1.0F, four.z);
    EXPECT_EQ(0.25F, four.w);
}

}  // namespace
}  // namespace QtRocket
