#include "FrameCoverage.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <format>
#include <string>
#include <vector>

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

#include <gtest/gtest.h>

namespace QtRocket::Gui::Test
{

namespace
{

/// "(left, top)-(right, bottom)" of @p rect, its last pixels included; "none" for a null one.
[[nodiscard]] std::string describeBounds(const QRect& rect)
{
    if (rect.isNull())
    {
        return "none";
    }
    return std::format("({}, {})-({}, {})", rect.left(), rect.top(), rect.right(), rect.bottom());
}

/// Whether @p actual is within @p tolerance of @p expected.
[[nodiscard]] bool edgeWithin(int actual, int expected, int tolerance)
{
    return std::abs(actual - expected) <= tolerance;
}

}  // namespace

FrameCoverage frameCoverage(const QImage& image, QRgb background)
{
    FrameCoverage coverage{
        .size = image.size(), .valid = !image.isNull(), .uniform = false, .drawnBounds = {}};
    if (!coverage.valid)
    {
        return coverage;
    }
    // Format_ARGB32 holds each pixel as a QRgb, a row of them in a scan line.
    const QImage      pixels = image.convertToFormat(QImage::Format_ARGB32);
    const int         width  = pixels.width();
    std::vector<QRgb> row(static_cast<std::size_t>(width));
    int               left   = width;
    int               top    = pixels.height();
    int               right  = -1;
    int               bottom = -1;
    for (int y = 0; y < pixels.height(); ++y)
    {
        std::memcpy(row.data(), pixels.constScanLine(y), row.size() * sizeof(QRgb));
        for (int x = 0; x < width; ++x)
        {
            if (row[static_cast<std::size_t>(x)] != background)
            {
                left   = std::min(left, x);
                right  = std::max(right, x);
                top    = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    coverage.uniform = right < 0;
    if (!coverage.uniform)
    {
        coverage.drawnBounds = QRect(QPoint(left, top), QPoint(right, bottom));
    }
    return coverage;
}

::testing::AssertionResult boundsWithin(const QRect& actual, const QRect& expected, int tolerance)
{
    if (!actual.isNull() && !expected.isNull() &&
        edgeWithin(actual.left(), expected.left(), tolerance) &&
        edgeWithin(actual.top(), expected.top(), tolerance) &&
        edgeWithin(actual.right(), expected.right(), tolerance) &&
        edgeWithin(actual.bottom(), expected.bottom(), tolerance))
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << "drawn " << describeBounds(actual) << ", expected " << describeBounds(expected)
           << " within " << tolerance << " pixels";
}

}  // namespace QtRocket::Gui::Test
