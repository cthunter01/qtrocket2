#include "QtRocket/figure3d/Light.h"

#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

Light::Light(LightType type, const Vector3f& positionOrDirection, const Vector3f& color) noexcept
  : m_color{color}, m_type{type}
{
    if (type == LightType::DIRECTIONAL)
    {
        m_direction = positionOrDirection;
        m_direction.normalize();
        // m_position stays (0, 0, 0): new Vector3f().
    }
    else
    {
        m_position = positionOrDirection;
        // m_direction stays (0, 0, 0).
    }
}

Light Light::directional(float x, float y, float z) noexcept
{
    return Light{LightType::DIRECTIONAL, Vector3f{x, y, z}, Vector3f{1.0F}};
}

Light Light::point(const Vector3f& position, const Vector3f& color) noexcept
{
    return Light{LightType::POINT, position, color};
}

void Light::setPosition(float x, float y, float z) noexcept
{
    m_position.set(x, y, z);
}

void Light::setDirection(float x, float y, float z) noexcept
{
    m_direction.set(x, y, z).normalize();
}

void Light::setColor(float r, float g, float b) noexcept
{
    m_color.set(r, g, b);
}

}  // namespace QtRocket
