#include "QtRocket/print/PageTiling.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::PageTiling
{

namespace
{

/// float wPage = pageSize.getWidth() - 2 * margin (and the same of the height): float arithmetic.
[[nodiscard]] float usableSide(float side) noexcept
{
    return side - static_cast<float>(2 * kMargin);
}

/// A BugError unless the page less its margins is at least a point wide and high (false for a
/// NaN too).
void requireUsablePage(const PageSize& pageSize)
{
    QTROCKET_ASSERT(usableSide(pageSize.width) >= 1.0F && usableSide(pageSize.height) >= 1.0F);
}

/// Java's (int) of a float.
[[nodiscard]] int intOf(float value) noexcept
{
    return MathUtil::javaIntCast(static_cast<double>(value));
}

/// (int) (a + b) of two ints summed as doubles (Rectangle.getWidth() + getX()).
[[nodiscard]] int intOfSum(int a, int b) noexcept
{
    return MathUtil::javaIntCast(static_cast<double>(a) + static_cast<double>(b));
}

/// The number of crops along a side of @p imageSide points of which a crop takes at most
/// @p usable points (cut to an int).
[[nodiscard]] std::int64_t cropsAlong(std::int64_t imageSide, float usable) noexcept
{
    const std::int64_t step = intOf(usable);
    return (imageSide + step - 1) / step;
}

}  // namespace

std::vector<IntRectangle> crops(int imageWidth, int imageHeight, const PageSize& pageSize)
{
    requireUsablePage(pageSize);
    std::vector<IntRectangle> result;
    if (imageWidth <= 0 || imageHeight <= 0)
    {
        return result;
    }

    const float wPage  = usableSide(pageSize.width);
    const float hPage  = usableSide(pageSize.height);
    const auto  wImage = static_cast<float>(imageWidth);
    const auto  hImage = static_cast<float>(imageHeight);

    // Every value below is positive and finite, so Math.min of floats is std::min.
    IntRectangle crop{.x      = 0,
                      .y      = 0,
                      .width  = intOf(std::min(wPage, wImage)),
                      .height = intOf(std::min(hPage, hImage))};
    while (true)
    {
        result.push_back(crop);

        const int newImageX = intOfSum(crop.width, crop.x);
        if (static_cast<float>(newImageX) < wImage)
        {
            // Spans multiple pages horizontally
            const float subImageWidth = std::min(wImage - static_cast<float>(newImageX), wPage);
            crop                      = IntRectangle{
                .x = newImageX, .y = crop.y, .width = intOf(subImageWidth), .height = crop.height};
        }
        else
        {
            // Spans multiple pages vertically
            const int newImageY = intOfSum(crop.height, crop.y);
            if (static_cast<float>(newImageY) < hImage)
            {
                const float subImageHeight =
                    std::min(hImage - static_cast<float>(newImageY), hPage);
                crop = IntRectangle{.x      = 0,
                                    .y      = newImageY,
                                    .width  = intOf(std::min(wPage, wImage)),
                                    .height = intOf(subImageHeight)};
            }
            else
            {
                break;
            }
        }
    }
    return result;
}

std::int64_t cropCount(std::int64_t imageWidth, std::int64_t imageHeight, const PageSize& pageSize)
{
    requireUsablePage(pageSize);
    if (imageWidth <= 0 || imageHeight <= 0)
    {
        return 0;
    }
    return cropsAlong(imageWidth, usableSide(pageSize.width)) *
           cropsAlong(imageHeight, usableSide(pageSize.height));
}

}  // namespace QtRocket::PageTiling
