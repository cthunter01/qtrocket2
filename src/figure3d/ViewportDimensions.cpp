#include "QtRocket/figure3d/ViewportDimensions.h"

#include <algorithm>
#include <cstdint>
#include <limits>

#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// Java's Math.round(float): floor(value + 1/2) computed exactly (a float widens to a double
/// exactly, and MathUtil::javaRound() is Math.round(double), the same floor on the bits), then
/// Java's (int) narrowing: NaN 0, saturated to the int range.
[[nodiscard]] int javaRoundFloat(float value) noexcept
{
    const std::int64_t rounded = MathUtil::javaRound(static_cast<double>(value));
    return static_cast<int>(std::clamp<std::int64_t>(rounded, std::numeric_limits<int>::min(),
                                                     std::numeric_limits<int>::max()));
}

}  // namespace

ViewportDimensions::ViewportDimensions(int windowWidth, int windowHeight, int framebufferWidth,
                                       int framebufferHeight) noexcept
  : m_windowWidth{windowWidth},
    m_windowHeight{windowHeight},
    m_framebufferWidth{framebufferWidth},
    m_framebufferHeight{framebufferHeight}
{
}

void ViewportDimensions::update(int windowWidth, int windowHeight, int framebufferWidth,
                                int framebufferHeight) noexcept
{
    m_windowWidth       = windowWidth;
    m_windowHeight      = windowHeight;
    m_framebufferWidth  = framebufferWidth;
    m_framebufferHeight = framebufferHeight;
}

float ViewportDimensions::getAspectRatio() const noexcept
{
    return m_framebufferHeight > 0
               ? static_cast<float>(m_framebufferWidth) / static_cast<float>(m_framebufferHeight)
               : 1.0F;
}

float ViewportDimensions::getHorizontalScale() const noexcept
{
    return m_windowWidth > 0
               ? static_cast<float>(m_framebufferWidth) / static_cast<float>(m_windowWidth)
               : 1.0F;
}

float ViewportDimensions::getVerticalScale() const noexcept
{
    return m_windowHeight > 0
               ? static_cast<float>(m_framebufferHeight) / static_cast<float>(m_windowHeight)
               : 1.0F;
}

int ViewportDimensions::windowToFramebufferX(int windowX) const noexcept
{
    return javaRoundFloat(static_cast<float>(windowX) * getHorizontalScale());
}

int ViewportDimensions::windowToFramebufferY(int windowY) const noexcept
{
    return javaRoundFloat(static_cast<float>(windowY) * getVerticalScale());
}

}  // namespace QtRocket
