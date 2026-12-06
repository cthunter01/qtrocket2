#pragma once

#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

/// A light of the 3D view (OpenRocket's figure3d/scene/graph/Light): a directional light, whose
/// direction is kept normalized, or a point light at a position, each with a colour whose
/// components may exceed 1 (an intensity). The renderer gives the main shader one lights[i] per
/// light (SceneLightingUniforms); LightModel holds a view's lights.
///
/// A value: Java's Light is an object whose getters hand out its own mutable vectors, and the light
/// manager keys its visualizers by that object's identity; here the getters give const references,
/// the setters change a light, and LightModel names a light by its index. Equality compares the
/// values (IEEE: a NaN direction makes a light unequal to itself).
class Light
{
public:
    /// directional(x, y, z): a directional light along (@p x, @p y, @p z) normalized
    /// (Vector3f::normalize(): a zero vector becomes NaN, as in Java), white (1, 1, 1), at the
    /// position (0, 0, 0).
    [[nodiscard]] static Light directional(float x, float y, float z) noexcept;

    /// point(position, color): a point light at @p position of @p color, with the direction
    /// (0, 0, 0).
    [[nodiscard]] static Light point(const Vector3f& position, const Vector3f& color) noexcept;

    /// getType()
    [[nodiscard]] LightType getType() const noexcept { return m_type; }

    /// getPosition(): where a point light is (meaningful for point lights only).
    [[nodiscard]] const Vector3f& getPosition() const noexcept { return m_position; }

    /// setPosition(x, y, z), as it is (meaningful for point lights only).
    void setPosition(float x, float y, float z) noexcept;

    /// getDirection(): the normalized direction a directional light shines in (meaningful for
    /// directional lights only).
    [[nodiscard]] const Vector3f& getDirection() const noexcept { return m_direction; }

    /// setDirection(x, y, z): (@p x, @p y, @p z) normalized, whatever the type (Java normalizes a
    /// point light's direction too).
    void setDirection(float x, float y, float z) noexcept;

    /// getColor(): the colour and intensity (linear; components may exceed 1).
    [[nodiscard]] const Vector3f& getColor() const noexcept { return m_color; }

    /// setColor(r, g, b), as it is.
    void setColor(float r, float g, float b) noexcept;

    /// The same type, colour, position and direction (IEEE equality of the floats).
    [[nodiscard]] friend bool operator==(const Light& a, const Light& b) noexcept = default;

private:
    /// Java's private constructor: a directional light keeps @p positionOrDirection normalized as
    /// its direction and the position (0, 0, 0); a point light keeps it as its position and the
    /// direction (0, 0, 0).
    Light(LightType type, const Vector3f& positionOrDirection, const Vector3f& color) noexcept;

    Vector3f  m_color;
    Vector3f  m_position;
    Vector3f  m_direction;
    LightType m_type{LightType::DIRECTIONAL};
};

}  // namespace QtRocket
