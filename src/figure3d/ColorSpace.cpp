#include "QtRocket/figure3d/ColorSpace.h"

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/MathUtil.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/utils/
// ColorUtils.java (commit 5f164fd0e).

namespace QtRocket::ColorSpace
{

float srgbChannelToLinear(float srgb)
{
    if (srgb <= 0.04045F)
    {
        return srgb / 12.92F;
    }
    return static_cast<float>(MathUtil::javaPow(static_cast<double>((srgb + 0.055F) / 1.055F),
                                                static_cast<double>(2.4F)));
}

float linearChannelToSrgb(float linear)
{
    if (linear <= 0.0031308F)
    {
        return linear * 12.92F;
    }
    return (1.055F * static_cast<float>(MathUtil::javaPow(static_cast<double>(linear),
                                                          static_cast<double>(1.0F / 2.4F)))) -
           0.055F;
}

Vector3f srgbToLinear(const Vector3f& srgb)
{
    return {srgbChannelToLinear(srgb.x), srgbChannelToLinear(srgb.y), srgbChannelToLinear(srgb.z)};
}

Vector4f srgbToLinear(const Vector4f& srgb)
{
    return {srgbChannelToLinear(srgb.x), srgbChannelToLinear(srgb.y), srgbChannelToLinear(srgb.z),
            srgb.w};
}

}  // namespace QtRocket::ColorSpace
