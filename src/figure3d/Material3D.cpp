#include "QtRocket/figure3d/Material3D.h"

#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/MathUtil.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/materials/
// Appearance3D.java (commit 5f164fd0e), without its GL texture.

namespace QtRocket
{
namespace
{

/// MathUtil.clamp(float, 0.0f, 1.0f): the double overload gives the same float (the comparisons
/// of a widened float are exact and it returns either a bound or the value; a NaN and -0 stay).
[[nodiscard]] float clampUnit(float value) noexcept
{
    return static_cast<float>(MathUtil::clamp(static_cast<double>(value), 0.0, 1.0));
}

}  // namespace

Material3D::Material3D(const Vector3f& srgbColor)
{
    setColor(srgbColor);
}

void Material3D::setColor(const Vector3f& srgbColor)
{
    m_color = ColorSpace::srgbToLinear(srgbColor);
}

void Material3D::setShine(float shine) noexcept
{
    m_shine = clampUnit(shine);
}

void Material3D::setRoughnessAmount(float roughnessAmount) noexcept
{
    m_roughnessAmount = clampUnit(roughnessAmount);
}

void Material3D::setOpacity(float opacity) noexcept
{
    m_opacity = clampUnit(opacity);
}

}  // namespace QtRocket
