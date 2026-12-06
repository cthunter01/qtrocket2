#pragma once

// From JOML (MIT), version 1.10.9: see JomlMath.h.

#include <array>

namespace QtRocket
{

class Matrix4f;

/// JOML's org.joml.Matrix3f, the part OpenRocket's 3D view uses: the normal matrix a Matrix4f's
/// normal() writes (the shaders' uNormalMatrix). Column-major as JOML: mCR is column C, row R, and
/// data() is the column-major array glUniformMatrix3fv takes (m00, m01, m02, m10, ...). Unlike
/// Matrix4f it tracks no properties.
class Matrix3f
{
public:
    /// The identity, as new Matrix3f().
    constexpr Matrix3f() noexcept = default;

    [[nodiscard]] constexpr float m00() const noexcept { return m_values[0]; }
    [[nodiscard]] constexpr float m01() const noexcept { return m_values[1]; }
    [[nodiscard]] constexpr float m02() const noexcept { return m_values[2]; }
    [[nodiscard]] constexpr float m10() const noexcept { return m_values[3]; }
    [[nodiscard]] constexpr float m11() const noexcept { return m_values[4]; }
    [[nodiscard]] constexpr float m12() const noexcept { return m_values[5]; }
    [[nodiscard]] constexpr float m20() const noexcept { return m_values[6]; }
    [[nodiscard]] constexpr float m21() const noexcept { return m_values[7]; }
    [[nodiscard]] constexpr float m22() const noexcept { return m_values[8]; }

    /// The nine values, column-major (get(FloatBuffer)'s order).
    [[nodiscard]] constexpr const std::array<float, 9>& data() const noexcept { return m_values; }

    /// set(float, ..., float): the nine values in column-major order (m00, m01, m02, m10, ...).
    constexpr Matrix3f& set(const std::array<float, 9>& columnMajor) noexcept
    {
        m_values = columnMajor;
        return *this;
    }

    /// set(Matrix4fc): the upper-left 3x3 of @p m.
    Matrix3f& set(const Matrix4f& m) noexcept;

    /// IEEE equality of the nine values.
    [[nodiscard]] friend constexpr bool operator==(const Matrix3f& a,
                                                   const Matrix3f& b) noexcept = default;

private:
    std::array<float, 9> m_values{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F};
};

}  // namespace QtRocket
