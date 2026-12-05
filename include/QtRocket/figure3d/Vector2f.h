#pragma once

// From JOML (MIT), version 1.10.9: see JomlMath.h.

namespace QtRocket
{

/// JOML's org.joml.Vector2f, the part OpenRocket's 3D view uses: a mutable pair of floats, a mesh
/// vertex's texture coordinates (MeshVertex::uv) and a texture transform's offset, centre and
/// scale. Standard layout, two floats and nothing else (MeshVertex depends on its size).
class Vector2f
{
public:
    float x{0.0F};
    float y{0.0F};

    /// (0, 0), as new Vector2f().
    constexpr Vector2f() noexcept = default;

    constexpr Vector2f(float xValue, float yValue) noexcept : x{xValue}, y{yValue} { }

    /// set(float, float).
    constexpr Vector2f& set(float xValue, float yValue) noexcept
    {
        x = xValue;
        y = yValue;
        return *this;
    }

    /// set(Vector2fc).
    constexpr Vector2f& set(const Vector2f& v) noexcept
    {
        x = v.x;
        y = v.y;
        return *this;
    }

    /// IEEE equality of both components (0 equals -0, NaN equals nothing), unlike Java's
    /// equals(Object), which compares Float.floatToIntBits.
    [[nodiscard]] friend constexpr bool operator==(const Vector2f& a,
                                                   const Vector2f& b) noexcept = default;
};

}  // namespace QtRocket
