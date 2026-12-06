#pragma once

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"

/// The sRGB transfer function of the 3D view (OpenRocket's figure3d/utils/ColorUtils): the view
/// lights in linear space, so a component's paint and the design view's colours are converted from
/// sRGB when they are bound, and the present pass converts the frame back.
///
/// Java's float semantics: the linear segments are float divisions and multiplications, the curves
/// (float) Math.pow of the float expression widened to double with the float exponent 2.4f (or
/// 1.0f / 2.4f) widened, then narrowed back. Those go through pow, whose last bit is the math
/// library's (MathUtil::javaPow); everything else is exact.
namespace QtRocket::ColorSpace
{

/// srgbChannelToLinear(): @p srgb / 12.92f up to 0.04045f, else (float) Math.pow((srgb + 0.055f) /
/// 1.055f, 2.4f). A NaN stays NaN, -inf is the first branch's.
[[nodiscard]] float srgbChannelToLinear(float srgb);

/// linearChannelToSrgb(): @p linear * 12.92f up to 0.0031308f, else 1.055f * (float)
/// Math.pow(linear, 1.0f / 2.4f) - 0.055f.
[[nodiscard]] float linearChannelToSrgb(float linear);

/// srgbToLinear(Vector3f): each channel through srgbChannelToLinear(), as a new vector.
[[nodiscard]] Vector3f srgbToLinear(const Vector3f& srgb);

/// srgbToLinear(Vector4f): x, y and z through srgbChannelToLinear(), w (the alpha) as it is.
[[nodiscard]] Vector4f srgbToLinear(const Vector4f& srgb);

}  // namespace QtRocket::ColorSpace
