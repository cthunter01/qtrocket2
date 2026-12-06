#include "QtRocket/figure3d/Matrix4f.h"

#include <array>
#include <cmath>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"

// Each operation is JOML 1.10.9's (read from its bytecode): the same float operations in the same
// order. JOML writes its results through a chain of _mXY() setters, reading this matrix between
// them; every operation here computes all sixteen values first and then assigns them, which gives
// the same bits also when the destination is this matrix: in every ported chain a value is read
// only before the setter of its own element runs (checked method by method against the bytecode).

namespace QtRocket
{

using JomlMath::fma;

namespace
{

/// The properties of new Matrix4f() and identity().
constexpr int kIdentityProperties = Matrix4f::kPropertyIdentity | Matrix4f::kPropertyTranslation |
                                    Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal;
/// The properties of translation(): an orthonormal affine translation.
constexpr int kTranslationProperties =
    Matrix4f::kPropertyTranslation | Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal;
/// The properties of a rotation alone (rotationX(), setLookAt(), ...).
constexpr int kRotationProperties = Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal;
/// What a rotation or a lookAt of a general matrix keeps (JOML's & ~13, written -14): the affine
/// and orthonormal bits.
constexpr int kKeptByRotate = ~(Matrix4f::kPropertyPerspective | Matrix4f::kPropertyIdentity |
                                Matrix4f::kPropertyTranslation);
/// What translate() and setTranslation() keep (& ~5, written -6).
constexpr int kKeptByTranslate = ~(Matrix4f::kPropertyPerspective | Matrix4f::kPropertyIdentity);

}  // namespace

void Matrix4f::setIdentityValues() noexcept
{
    m_values = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
}

Matrix4f& Matrix4f::assign(const std::array<float, 16>& columnMajor, int properties) noexcept
{
    m_values     = columnMajor;
    m_properties = properties;
    return *this;
}

Matrix4f& Matrix4f::identity() noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return *this;
    }
    setIdentityValues();
    m_properties = kIdentityProperties;
    return *this;
}

Matrix4f& Matrix4f::set(const Matrix4f& m) noexcept
{
    m_values     = m.m_values;
    m_properties = m.m_properties;
    return *this;
}

Matrix4f& Matrix4f::set(const std::array<float, 16>& columnMajor) noexcept
{
    m_values = columnMajor;
    return determineProperties();
}

Matrix4f& Matrix4f::determineProperties() noexcept
{
    int properties = 0;
    if (m03() == 0.0F && m13() == 0.0F)
    {
        if (m23() == 0.0F && m33() == 1.0F)
        {
            properties |= kPropertyAffine;
            if (m00() == 1.0F && m01() == 0.0F && m02() == 0.0F && m10() == 0.0F && m11() == 1.0F &&
                m12() == 0.0F && m20() == 0.0F && m21() == 0.0F && m22() == 1.0F)
            {
                properties |= kPropertyTranslation | kPropertyOrthonormal;
                if (m30() == 0.0F && m31() == 0.0F && m32() == 0.0F)
                {
                    properties |= kPropertyIdentity;
                }
            }
        }
        else if (m01() == 0.0F && m02() == 0.0F && m10() == 0.0F && m12() == 0.0F &&
                 m20() == 0.0F && m21() == 0.0F && m30() == 0.0F && m31() == 0.0F && m33() == 0.0F)
        {
            properties |= kPropertyPerspective;
        }
    }
    m_properties = properties;
    return *this;
}

// --- products ---

Matrix4f& Matrix4f::mul(const Matrix4f& right) noexcept
{
    return mul(right, *this);
}

Matrix4f& Matrix4f::mul(const Matrix4f& right, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.set(right);
    }
    if ((right.m_properties & kPropertyIdentity) != 0)
    {
        return dest.set(*this);
    }
    if ((m_properties & kPropertyTranslation) != 0 && (right.m_properties & kPropertyAffine) != 0)
    {
        return mulTranslationAffine(right, dest);
    }
    if ((m_properties & kPropertyAffine) != 0 && (right.m_properties & kPropertyAffine) != 0)
    {
        return mulAffine(right, dest);
    }
    if ((m_properties & kPropertyPerspective) != 0 && (right.m_properties & kPropertyAffine) != 0)
    {
        return mulPerspectiveAffine(right, dest);
    }
    if ((right.m_properties & kPropertyAffine) != 0)
    {
        return mulAffineR(right, dest);
    }
    return mulGeneric(right, dest);
}

Matrix4f& Matrix4f::mulTranslationAffine(const Matrix4f& right, Matrix4f& dest) const noexcept
{
    return dest.assign({right.m00(), right.m01(), right.m02(), m03(),  //
                        right.m10(), right.m11(), right.m12(), m13(),  //
                        right.m20(), right.m21(), right.m22(), m23(),  //
                        right.m30() + m30(), right.m31() + m31(), right.m32() + m32(), m33()},
                       kPropertyAffine | (right.m_properties & kPropertyOrthonormal));
}

Matrix4f& Matrix4f::mulAffine(const Matrix4f& right, Matrix4f& dest) const noexcept
{
    const float m00v = m00();
    const float m01v = m01();
    const float m02v = m02();
    const float m10v = m10();
    const float m11v = m11();
    const float m12v = m12();
    const float m20v = m20();
    const float m21v = m21();
    const float m22v = m22();
    const float r00  = right.m00();
    const float r01  = right.m01();
    const float r02  = right.m02();
    const float r10  = right.m10();
    const float r11  = right.m11();
    const float r12  = right.m12();
    const float r20  = right.m20();
    const float r21  = right.m21();
    const float r22  = right.m22();
    const float r30  = right.m30();
    const float r31  = right.m31();
    const float r32  = right.m32();
    return dest.assign(
        {fma(m00v, r00, fma(m10v, r01, m20v * r02)), fma(m01v, r00, fma(m11v, r01, m21v * r02)),
         fma(m02v, r00, fma(m12v, r01, m22v * r02)), m03(),
         fma(m00v, r10, fma(m10v, r11, m20v * r12)), fma(m01v, r10, fma(m11v, r11, m21v * r12)),
         fma(m02v, r10, fma(m12v, r11, m22v * r12)), m13(),
         fma(m00v, r20, fma(m10v, r21, m20v * r22)), fma(m01v, r20, fma(m11v, r21, m21v * r22)),
         fma(m02v, r20, fma(m12v, r21, m22v * r22)), m23(),
         fma(m00v, r30, fma(m10v, r31, fma(m20v, r32, m30()))),
         fma(m01v, r30, fma(m11v, r31, fma(m21v, r32, m31()))),
         fma(m02v, r30, fma(m12v, r31, fma(m22v, r32, m32()))), m33()},
        kPropertyAffine | (m_properties & right.m_properties & kPropertyOrthonormal));
}

Matrix4f& Matrix4f::mulPerspectiveAffine(const Matrix4f& right, Matrix4f& dest) const noexcept
{
    return dest.assign({m00() * right.m00(), m11() * right.m01(), m22() * right.m02(),
                        m23() * right.m02(),  //
                        m00() * right.m10(), m11() * right.m11(), m22() * right.m12(),
                        m23() * right.m12(),  //
                        m00() * right.m20(), m11() * right.m21(), m22() * right.m22(),
                        m23() * right.m22(),  //
                        m00() * right.m30(), m11() * right.m31(), (m22() * right.m32()) + m32(),
                        m23() * right.m32()},
                       0);
}

Matrix4f& Matrix4f::mulAffineR(const Matrix4f& right, Matrix4f& dest) const noexcept
{
    return dest.assign(
        {fma(m00(), right.m00(), fma(m10(), right.m01(), m20() * right.m02())),
         fma(m01(), right.m00(), fma(m11(), right.m01(), m21() * right.m02())),
         fma(m02(), right.m00(), fma(m12(), right.m01(), m22() * right.m02())),
         fma(m03(), right.m00(), fma(m13(), right.m01(), m23() * right.m02())),
         fma(m00(), right.m10(), fma(m10(), right.m11(), m20() * right.m12())),
         fma(m01(), right.m10(), fma(m11(), right.m11(), m21() * right.m12())),
         fma(m02(), right.m10(), fma(m12(), right.m11(), m22() * right.m12())),
         fma(m03(), right.m10(), fma(m13(), right.m11(), m23() * right.m12())),
         fma(m00(), right.m20(), fma(m10(), right.m21(), m20() * right.m22())),
         fma(m01(), right.m20(), fma(m11(), right.m21(), m21() * right.m22())),
         fma(m02(), right.m20(), fma(m12(), right.m21(), m22() * right.m22())),
         fma(m03(), right.m20(), fma(m13(), right.m21(), m23() * right.m22())),
         fma(m00(), right.m30(), fma(m10(), right.m31(), fma(m20(), right.m32(), m30()))),
         fma(m01(), right.m30(), fma(m11(), right.m31(), fma(m21(), right.m32(), m31()))),
         fma(m02(), right.m30(), fma(m12(), right.m31(), fma(m22(), right.m32(), m32()))),
         fma(m03(), right.m30(), fma(m13(), right.m31(), fma(m23(), right.m32(), m33())))},
        m_properties & ~(kPropertyPerspective | kPropertyIdentity | kPropertyTranslation |
                         kPropertyOrthonormal));
}

Matrix4f& Matrix4f::mulGeneric(const Matrix4f& right, Matrix4f& dest) const noexcept
{
    // mul0
    return dest.assign({fma(m00(), right.m00(),
                            fma(m10(), right.m01(), fma(m20(), right.m02(), m30() * right.m03()))),
                        fma(m01(), right.m00(),
                            fma(m11(), right.m01(), fma(m21(), right.m02(), m31() * right.m03()))),
                        fma(m02(), right.m00(),
                            fma(m12(), right.m01(), fma(m22(), right.m02(), m32() * right.m03()))),
                        fma(m03(), right.m00(),
                            fma(m13(), right.m01(), fma(m23(), right.m02(), m33() * right.m03()))),
                        fma(m00(), right.m10(),
                            fma(m10(), right.m11(), fma(m20(), right.m12(), m30() * right.m13()))),
                        fma(m01(), right.m10(),
                            fma(m11(), right.m11(), fma(m21(), right.m12(), m31() * right.m13()))),
                        fma(m02(), right.m10(),
                            fma(m12(), right.m11(), fma(m22(), right.m12(), m32() * right.m13()))),
                        fma(m03(), right.m10(),
                            fma(m13(), right.m11(), fma(m23(), right.m12(), m33() * right.m13()))),
                        fma(m00(), right.m20(),
                            fma(m10(), right.m21(), fma(m20(), right.m22(), m30() * right.m23()))),
                        fma(m01(), right.m20(),
                            fma(m11(), right.m21(), fma(m21(), right.m22(), m31() * right.m23()))),
                        fma(m02(), right.m20(),
                            fma(m12(), right.m21(), fma(m22(), right.m22(), m32() * right.m23()))),
                        fma(m03(), right.m20(),
                            fma(m13(), right.m21(), fma(m23(), right.m22(), m33() * right.m23()))),
                        fma(m00(), right.m30(),
                            fma(m10(), right.m31(), fma(m20(), right.m32(), m30() * right.m33()))),
                        fma(m01(), right.m30(),
                            fma(m11(), right.m31(), fma(m21(), right.m32(), m31() * right.m33()))),
                        fma(m02(), right.m30(),
                            fma(m12(), right.m31(), fma(m22(), right.m32(), m32() * right.m33()))),
                        fma(m03(), right.m30(),
                            fma(m13(), right.m31(), fma(m23(), right.m32(), m33() * right.m33())))},
                       0);
}

// --- inverses and the transpose ---

Matrix4f& Matrix4f::invert() noexcept
{
    return invert(*this);
}

Matrix4f& Matrix4f::invert(Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.identity();
    }
    if ((m_properties & kPropertyTranslation) != 0)
    {
        return invertTranslation(dest);
    }
    if ((m_properties & kPropertyOrthonormal) != 0)
    {
        return invertOrthonormal(dest);
    }
    if ((m_properties & kPropertyAffine) != 0)
    {
        return invertAffine(dest);
    }
    if ((m_properties & kPropertyPerspective) != 0)
    {
        return invertPerspective(dest);
    }
    return invertGeneric(dest);
}

Matrix4f& Matrix4f::invertTranslation(Matrix4f& dest) const noexcept
{
    std::array<float, 16> values = m_values;
    values[12]                   = -m30();
    values[13]                   = -m31();
    values[14]                   = -m32();
    return dest.assign(values, kTranslationProperties);
}

Matrix4f& Matrix4f::invertOrthonormal(Matrix4f& dest) const noexcept
{
    const float nm30 = -(((m00() * m30()) + (m01() * m31())) + (m02() * m32()));
    const float nm31 = -(((m10() * m30()) + (m11() * m31())) + (m12() * m32()));
    const float nm32 = -(((m20() * m30()) + (m21() * m31())) + (m22() * m32()));
    return dest.assign({m00(), m10(), m20(), 0.0F,  //
                        m01(), m11(), m21(), 0.0F,  //
                        m02(), m12(), m22(), 0.0F,  //
                        nm30, nm31, nm32, 1.0F},
                       kRotationProperties);
}

Matrix4f& Matrix4f::invertAffine() noexcept
{
    return invertAffine(*this);
}

Matrix4f& Matrix4f::invertAffine(Matrix4f& dest) const noexcept
{
    const float m11m00 = m00() * m11();
    const float m10m01 = m01() * m10();
    const float m10m02 = m02() * m10();
    const float m12m00 = m00() * m12();
    const float m12m01 = m01() * m12();
    const float m11m02 = m02() * m11();
    const float det =
        (((m11m00 - m10m01) * m22()) + ((m10m02 - m12m00) * m21())) + ((m12m01 - m11m02) * m20());
    const float s      = 1.0F / det;
    const float m10m22 = m10() * m22();
    const float m10m21 = m10() * m21();
    const float m11m22 = m11() * m22();
    const float m11m20 = m11() * m20();
    const float m12m21 = m12() * m21();
    const float m12m20 = m12() * m20();
    const float m20m02 = m20() * m02();
    const float m20m01 = m20() * m01();
    const float m21m02 = m21() * m02();
    const float m21m00 = m21() * m00();
    const float m22m01 = m22() * m01();
    const float m22m00 = m22() * m00();
    const float nm31 =
        ((((((m20m02 * m31()) - (m20m01 * m32())) + (m21m00 * m32())) - (m21m02 * m30())) +
          (m22m01 * m30())) -
         (m22m00 * m31())) *
        s;
    const float nm32 =
        ((((((m11m02 * m30()) - (m12m01 * m30())) + (m12m00 * m31())) - (m10m02 * m31())) +
          (m10m01 * m32())) -
         (m11m00 * m32())) *
        s;
    const float nm30 =
        ((((((m10m22 * m31()) - (m10m21 * m32())) + (m11m20 * m32())) - (m11m22 * m30())) +
          (m12m21 * m30())) -
         (m12m20 * m31())) *
        s;
    return dest.assign({(m11m22 - m12m21) * s, (m21m02 - m22m01) * s, (m12m01 - m11m02) * s, 0.0F,
                        (m12m20 - m10m22) * s, (m22m00 - m20m02) * s, (m10m02 - m12m00) * s, 0.0F,
                        (m10m21 - m11m20) * s, (m20m01 - m21m00) * s, (m11m00 - m10m01) * s, 0.0F,
                        nm30, nm31, nm32, 1.0F},
                       kPropertyAffine);
}

Matrix4f& Matrix4f::invertPerspective(Matrix4f& dest) const noexcept
{
    const float a = 1.0F / (m00() * m11());
    const float l = -1.0F / (m23() * m32());
    // set(float x16) then _properties(0): set()'s determineProperties() is overwritten at once.
    return dest.assign({m11() * a, 0.0F, 0.0F, 0.0F,   //
                        0.0F, m00() * a, 0.0F, 0.0F,   //
                        0.0F, 0.0F, 0.0F, -m23() * l,  //
                        0.0F, 0.0F, -m32() * l, m22() * l},
                       0);
}

Matrix4f& Matrix4f::invertGeneric(Matrix4f& dest) const noexcept
{
    // invertGenericThis and invertGenericNonThis compute the same values.
    const float a   = (m00() * m11()) - (m01() * m10());
    const float b   = (m00() * m12()) - (m02() * m10());
    const float c   = (m00() * m13()) - (m03() * m10());
    const float d   = (m01() * m12()) - (m02() * m11());
    const float e   = (m01() * m13()) - (m03() * m11());
    const float f   = (m02() * m13()) - (m03() * m12());
    const float g   = (m20() * m31()) - (m21() * m30());
    const float h   = (m20() * m32()) - (m22() * m30());
    const float i   = (m20() * m33()) - (m23() * m30());
    const float j   = (m21() * m32()) - (m22() * m31());
    const float k   = (m21() * m33()) - (m23() * m31());
    const float l   = (m22() * m33()) - (m23() * m32());
    const float det = 1.0F / ((((((a * l) - (b * k)) + (c * j)) + (d * i)) - (e * h)) + (f * g));
    return dest.assign({fma(m11(), l, fma(-m12(), k, m13() * j)) * det,
                        fma(-m01(), l, fma(m02(), k, -m03() * j)) * det,
                        fma(m31(), f, fma(-m32(), e, m33() * d)) * det,
                        fma(-m21(), f, fma(m22(), e, -m23() * d)) * det,
                        fma(-m10(), l, fma(m12(), i, -m13() * h)) * det,
                        fma(m00(), l, fma(-m02(), i, m03() * h)) * det,
                        fma(-m30(), f, fma(m32(), c, -m33() * b)) * det,
                        fma(m20(), f, fma(-m22(), c, m23() * b)) * det,
                        fma(m10(), k, fma(-m11(), i, m13() * g)) * det,
                        fma(-m00(), k, fma(m01(), i, -m03() * g)) * det,
                        fma(m30(), e, fma(-m31(), c, m33() * a)) * det,
                        fma(-m20(), e, fma(m21(), c, -m23() * a)) * det,
                        fma(-m10(), j, fma(m11(), h, -m12() * g)) * det,
                        fma(m00(), j, fma(-m01(), h, m02() * g)) * det,
                        fma(-m30(), d, fma(m31(), b, -m32() * a)) * det,
                        fma(m20(), d, fma(-m21(), b, m22() * a)) * det},
                       0);
}

Matrix4f& Matrix4f::transpose() noexcept
{
    return transpose(*this);
}

Matrix4f& Matrix4f::transpose(Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.identity();
    }
    return dest.assign({m00(), m10(), m20(), m30(),  //
                        m01(), m11(), m21(), m31(),  //
                        m02(), m12(), m22(), m32(),  //
                        m03(), m13(), m23(), m33()},
                       0);
}

// --- translations ---

Matrix4f& Matrix4f::translation(float x, float y, float z) noexcept
{
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[12] = x;
    m_values[13] = y;
    m_values[14] = z;
    m_properties = kTranslationProperties;
    return *this;
}

Matrix4f& Matrix4f::translate(float x, float y, float z) noexcept
{
    return translate(x, y, z, *this);
}

Matrix4f& Matrix4f::translate(const Vector3f& offset) noexcept
{
    return translate(offset.x, offset.y, offset.z);
}

Matrix4f& Matrix4f::translate(float x, float y, float z, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.translation(x, y, z);
    }
    return translateGeneric(x, y, z, dest);
}

Matrix4f& Matrix4f::translateGeneric(float x, float y, float z, Matrix4f& dest) const noexcept
{
    std::array<float, 16> values = m_values;
    values[12]                   = fma(m00(), x, fma(m10(), y, fma(m20(), z, m30())));
    values[13]                   = fma(m01(), x, fma(m11(), y, fma(m21(), z, m31())));
    values[14]                   = fma(m02(), x, fma(m12(), y, fma(m22(), z, m32())));
    values[15]                   = fma(m03(), x, fma(m13(), y, fma(m23(), z, m33())));
    return dest.assign(values, m_properties & kKeptByTranslate);
}

Matrix4f& Matrix4f::setTranslation(float x, float y, float z) noexcept
{
    m_values[12] = x;
    m_values[13] = y;
    m_values[14] = z;
    m_properties &= kKeptByTranslate;
    return *this;
}

Matrix4f& Matrix4f::setTranslation(const Vector3f& xyz) noexcept
{
    return setTranslation(xyz.x, xyz.y, xyz.z);
}

// --- rotations ---

Matrix4f& Matrix4f::rotationX(float angle) noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[5]  = cos;
    m_values[6]  = sin;
    m_values[9]  = -sin;
    m_values[10] = cos;
    m_properties = kRotationProperties;
    return *this;
}

Matrix4f& Matrix4f::rotationY(float angle) noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[0]  = cos;
    m_values[2]  = -sin;
    m_values[8]  = sin;
    m_values[10] = cos;
    m_properties = kRotationProperties;
    return *this;
}

Matrix4f& Matrix4f::rotationZ(float angle) noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[0]  = cos;
    m_values[1]  = sin;
    m_values[4]  = -sin;
    m_values[5]  = cos;
    m_properties = kRotationProperties;
    return *this;
}

Matrix4f& Matrix4f::rotationTowardsXY(float dirX, float dirY) noexcept
{
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[0]  = dirY;
    m_values[1]  = dirX;
    m_values[4]  = -dirX;
    m_values[5]  = dirY;
    m_properties = kRotationProperties;
    return *this;
}

Matrix4f& Matrix4f::rotation(float angle, float x, float y, float z) noexcept
{
    if (y == 0.0F && z == 0.0F && JomlMath::absEqualsOne(x))
    {
        return rotationX(x * angle);
    }
    if (x == 0.0F && z == 0.0F && JomlMath::absEqualsOne(y))
    {
        return rotationY(y * angle);
    }
    if (x == 0.0F && y == 0.0F && JomlMath::absEqualsOne(z))
    {
        return rotationZ(z * angle);
    }
    return rotationInternal(angle, x, y, z);
}

Matrix4f& Matrix4f::rotationInternal(float angle, float x, float y, float z) noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    const float c   = 1.0F - cos;
    const float xy  = x * y;
    const float xz  = x * z;
    const float yz  = y * z;
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[0]  = cos + ((x * x) * c);
    m_values[4]  = (xy * c) - (z * sin);
    m_values[8]  = (xz * c) + (y * sin);
    m_values[1]  = (xy * c) + (z * sin);
    m_values[5]  = cos + ((y * y) * c);
    m_values[9]  = (yz * c) - (x * sin);
    m_values[2]  = (xz * c) - (y * sin);
    m_values[6]  = (yz * c) + (x * sin);
    m_values[10] = cos + ((z * z) * c);
    m_properties = kRotationProperties;
    return *this;
}

Matrix4f& Matrix4f::rotateX(float angle) noexcept
{
    return rotateX(angle, *this);
}

Matrix4f& Matrix4f::rotateX(float angle, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.rotationX(angle);
    }
    if ((m_properties & kPropertyTranslation) != 0)
    {
        const float x = m30();
        const float y = m31();
        const float z = m32();
        return dest.rotationX(angle).setTranslation(x, y, z);
    }
    return rotateXInternal(angle, dest);
}

Matrix4f& Matrix4f::rotateXInternal(float angle, Matrix4f& dest) const noexcept
{
    const float sin  = JomlMath::sin(angle);
    const float cos  = JomlMath::cosFromSin(sin, angle);
    const float lm10 = m10();
    const float lm11 = m11();
    const float lm12 = m12();
    const float lm13 = m13();
    const float lm20 = m20();
    const float lm21 = m21();
    const float lm22 = m22();
    const float lm23 = m23();
    return dest.assign(
        {m00(), m01(), m02(), m03(),  //
         fma(lm10, cos, lm20 * sin), fma(lm11, cos, lm21 * sin), fma(lm12, cos, lm22 * sin),
         fma(lm13, cos, lm23 * sin), fma(lm10, -sin, lm20 * cos), fma(lm11, -sin, lm21 * cos),
         fma(lm12, -sin, lm22 * cos), fma(lm13, -sin, lm23 * cos), m30(), m31(), m32(), m33()},
        m_properties & kKeptByRotate);
}

Matrix4f& Matrix4f::rotateY(float angle) noexcept
{
    return rotateY(angle, *this);
}

Matrix4f& Matrix4f::rotateY(float angle, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.rotationY(angle);
    }
    if ((m_properties & kPropertyTranslation) != 0)
    {
        const float x = m30();
        const float y = m31();
        const float z = m32();
        return dest.rotationY(angle).setTranslation(x, y, z);
    }
    return rotateYInternal(angle, dest);
}

Matrix4f& Matrix4f::rotateYInternal(float angle, Matrix4f& dest) const noexcept
{
    const float sin  = JomlMath::sin(angle);
    const float cos  = JomlMath::cosFromSin(sin, angle);
    const float nm00 = fma(m00(), cos, m20() * -sin);
    const float nm01 = fma(m01(), cos, m21() * -sin);
    const float nm02 = fma(m02(), cos, m22() * -sin);
    const float nm03 = fma(m03(), cos, m23() * -sin);
    return dest.assign(
        {nm00, nm01, nm02, nm03,  //
         m10(), m11(), m12(), m13(), fma(m00(), sin, m20() * cos), fma(m01(), sin, m21() * cos),
         fma(m02(), sin, m22() * cos), fma(m03(), sin, m23() * cos), m30(), m31(), m32(), m33()},
        m_properties & kKeptByRotate);
}

Matrix4f& Matrix4f::rotateZ(float angle) noexcept
{
    return rotateZ(angle, *this);
}

Matrix4f& Matrix4f::rotateZ(float angle, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.rotationZ(angle);
    }
    if ((m_properties & kPropertyTranslation) != 0)
    {
        const float x = m30();
        const float y = m31();
        const float z = m32();
        return dest.rotationZ(angle).setTranslation(x, y, z);
    }
    // rotateZInternal
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    return rotateTowardsXY(sin, cos, dest);
}

Matrix4f& Matrix4f::rotateTowardsXY(float dirX, float dirY, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.rotationTowardsXY(dirX, dirY);
    }
    const float nm00 = fma(m00(), dirY, m10() * dirX);
    const float nm01 = fma(m01(), dirY, m11() * dirX);
    const float nm02 = fma(m02(), dirY, m12() * dirX);
    const float nm03 = fma(m03(), dirY, m13() * dirX);
    return dest.assign({nm00, nm01, nm02, nm03,  //
                        fma(m00(), -dirX, m10() * dirY), fma(m01(), -dirX, m11() * dirY),
                        fma(m02(), -dirX, m12() * dirY), fma(m03(), -dirX, m13() * dirY), m20(),
                        m21(), m22(), m23(),  //
                        m30(), m31(), m32(), m33()},
                       m_properties & kKeptByRotate);
}

Matrix4f& Matrix4f::rotate(float angle, float x, float y, float z) noexcept
{
    return rotate(angle, x, y, z, *this);
}

Matrix4f& Matrix4f::rotate(float angle, float x, float y, float z, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.rotation(angle, x, y, z);
    }
    if ((m_properties & kPropertyTranslation) != 0)
    {
        return rotateTranslation(angle, x, y, z, dest);
    }
    if ((m_properties & kPropertyAffine) != 0)
    {
        return rotateAffine(angle, x, y, z, dest);
    }
    return rotateGeneric(angle, x, y, z, dest);
}

namespace
{

/// The upper 3x3 of the rotation by @p angle about (x, y, z), as rotateTranslationInternal,
/// rotateAffineInternal and rotateGenericInternal compute it (column-major: r[0] = rm00, r[1] =
/// rm01, ..., r[8] = rm22).
std::array<float, 9> axisRotation(float angle, float x, float y, float z) noexcept
{
    const float sin = JomlMath::sin(angle);
    const float cos = JomlMath::cosFromSin(sin, angle);
    const float c   = 1.0F - cos;
    const float xx  = x * x;
    const float xy  = x * y;
    const float xz  = x * z;
    const float yy  = y * y;
    const float yz  = y * z;
    const float zz  = z * z;
    return {(xx * c) + cos,       (xy * c) + (z * sin), (xz * c) - (y * sin),
            (xy * c) - (z * sin), (yy * c) + cos,       (yz * c) + (x * sin),
            (xz * c) + (y * sin), (yz * c) - (x * sin), (zz * c) + cos};
}

}  // namespace

Matrix4f& Matrix4f::rotateTranslation(float angle, float x, float y, float z,
                                      Matrix4f& dest) const noexcept
{
    const float tx = m30();
    const float ty = m31();
    const float tz = m32();
    if (y == 0.0F && z == 0.0F && JomlMath::absEqualsOne(x))
    {
        return dest.rotationX(x * angle).setTranslation(tx, ty, tz);
    }
    if (x == 0.0F && z == 0.0F && JomlMath::absEqualsOne(y))
    {
        return dest.rotationY(y * angle).setTranslation(tx, ty, tz);
    }
    if (x == 0.0F && y == 0.0F && JomlMath::absEqualsOne(z))
    {
        return dest.rotationZ(z * angle).setTranslation(tx, ty, tz);
    }
    // rotateTranslationInternal
    const std::array<float, 9> r = axisRotation(angle, x, y, z);
    return dest.assign({r[0], r[1], r[2], 0.0F,  //
                        r[3], r[4], r[5], 0.0F,  //
                        r[6], r[7], r[8], 0.0F,  //
                        m30(), m31(), m32(), 1.0F},
                       m_properties & kKeptByRotate);
}

Matrix4f& Matrix4f::rotateAffine(float angle, float x, float y, float z,
                                 Matrix4f& dest) const noexcept
{
    if (y == 0.0F && z == 0.0F && JomlMath::absEqualsOne(x))
    {
        return rotateX(x * angle, dest);
    }
    if (x == 0.0F && z == 0.0F && JomlMath::absEqualsOne(y))
    {
        return rotateY(y * angle, dest);
    }
    if (x == 0.0F && y == 0.0F && JomlMath::absEqualsOne(z))
    {
        return rotateZ(z * angle, dest);
    }
    // rotateAffineInternal
    const std::array<float, 9> r = axisRotation(angle, x, y, z);
    return dest.assign({((m00() * r[0]) + (m10() * r[1])) + (m20() * r[2]),
                        ((m01() * r[0]) + (m11() * r[1])) + (m21() * r[2]),
                        ((m02() * r[0]) + (m12() * r[1])) + (m22() * r[2]), 0.0F,
                        ((m00() * r[3]) + (m10() * r[4])) + (m20() * r[5]),
                        ((m01() * r[3]) + (m11() * r[4])) + (m21() * r[5]),
                        ((m02() * r[3]) + (m12() * r[4])) + (m22() * r[5]), 0.0F,
                        ((m00() * r[6]) + (m10() * r[7])) + (m20() * r[8]),
                        ((m01() * r[6]) + (m11() * r[7])) + (m21() * r[8]),
                        ((m02() * r[6]) + (m12() * r[7])) + (m22() * r[8]), 0.0F,  //
                        m30(), m31(), m32(), 1.0F},
                       m_properties & kKeptByRotate);
}

Matrix4f& Matrix4f::rotateGeneric(float angle, float x, float y, float z,
                                  Matrix4f& dest) const noexcept
{
    if (y == 0.0F && z == 0.0F && JomlMath::absEqualsOne(x))
    {
        return rotateX(x * angle, dest);
    }
    if (x == 0.0F && z == 0.0F && JomlMath::absEqualsOne(y))
    {
        return rotateY(y * angle, dest);
    }
    if (x == 0.0F && y == 0.0F && JomlMath::absEqualsOne(z))
    {
        return rotateZ(z * angle, dest);
    }
    // rotateGenericInternal
    const std::array<float, 9> r = axisRotation(angle, x, y, z);
    return dest.assign(
        {((m00() * r[0]) + (m10() * r[1])) + (m20() * r[2]),
         ((m01() * r[0]) + (m11() * r[1])) + (m21() * r[2]),
         ((m02() * r[0]) + (m12() * r[1])) + (m22() * r[2]),
         ((m03() * r[0]) + (m13() * r[1])) + (m23() * r[2]),
         ((m00() * r[3]) + (m10() * r[4])) + (m20() * r[5]),
         ((m01() * r[3]) + (m11() * r[4])) + (m21() * r[5]),
         ((m02() * r[3]) + (m12() * r[4])) + (m22() * r[5]),
         ((m03() * r[3]) + (m13() * r[4])) + (m23() * r[5]),
         ((m00() * r[6]) + (m10() * r[7])) + (m20() * r[8]),
         ((m01() * r[6]) + (m11() * r[7])) + (m21() * r[8]),
         ((m02() * r[6]) + (m12() * r[7])) + (m22() * r[8]),
         ((m03() * r[6]) + (m13() * r[7])) + (m23() * r[8]), m30(), m31(), m32(), m33()},
        m_properties & kKeptByRotate);
}

// --- scales ---

Matrix4f& Matrix4f::scaling(float x, float y, float z) noexcept
{
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    const bool one =
        JomlMath::absEqualsOne(x) && JomlMath::absEqualsOne(y) && JomlMath::absEqualsOne(z);
    m_values[0]  = x;
    m_values[5]  = y;
    m_values[10] = z;
    m_properties = kPropertyAffine | (one ? kPropertyOrthonormal : 0);
    return *this;
}

Matrix4f& Matrix4f::scale(float xyz) noexcept
{
    return scale(xyz, xyz, xyz);
}

Matrix4f& Matrix4f::scale(float x, float y, float z) noexcept
{
    return scale(x, y, z, *this);
}

Matrix4f& Matrix4f::scale(float x, float y, float z, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.scaling(x, y, z);
    }
    return scaleGeneric(x, y, z, dest);
}

Matrix4f& Matrix4f::scaleGeneric(float x, float y, float z, Matrix4f& dest) const noexcept
{
    const bool one =
        JomlMath::absEqualsOne(x) && JomlMath::absEqualsOne(y) && JomlMath::absEqualsOne(z);
    return dest.assign({m00() * x, m01() * x, m02() * x, m03() * x,  //
                        m10() * y, m11() * y, m12() * y, m13() * y,  //
                        m20() * z, m21() * z, m22() * z, m23() * z,  //
                        m30(), m31(), m32(), m33()},
                       m_properties & ~(kPropertyPerspective | kPropertyIdentity |
                                        kPropertyTranslation | (one ? 0 : kPropertyOrthonormal)));
}

// --- views and projections ---

namespace
{

/// The rotation part of a view matrix, as setLookAt, lookAtGeneric and lookAtPerspective compute
/// it: the normalized direction from the centre to the eye, the normalized left vector (up x dir)
/// and the up vector (dir x left).
struct LookAtBasis
{
    float dirX;
    float dirY;
    float dirZ;
    float leftX;
    float leftY;
    float leftZ;
    float upnX;
    float upnY;
    float upnZ;
};

LookAtBasis lookAtBasis(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                        float centerZ, float upX, float upY, float upZ) noexcept
{
    float       dirX         = eyeX - centerX;
    float       dirY         = eyeY - centerY;
    float       dirZ         = eyeZ - centerZ;
    const float invDirLength = JomlMath::invsqrt(((dirX * dirX) + (dirY * dirY)) + (dirZ * dirZ));
    dirX                     = dirX * invDirLength;
    dirY                     = dirY * invDirLength;
    dirZ                     = dirZ * invDirLength;
    float       leftX        = (upY * dirZ) - (upZ * dirY);
    float       leftY        = (upZ * dirX) - (upX * dirZ);
    float       leftZ        = (upX * dirY) - (upY * dirX);
    const float invLeftLength =
        JomlMath::invsqrt(((leftX * leftX) + (leftY * leftY)) + (leftZ * leftZ));
    leftX = leftX * invLeftLength;
    leftY = leftY * invLeftLength;
    leftZ = leftZ * invLeftLength;
    return {.dirX  = dirX,
            .dirY  = dirY,
            .dirZ  = dirZ,
            .leftX = leftX,
            .leftY = leftY,
            .leftZ = leftZ,
            .upnX  = (dirY * leftZ) - (dirZ * leftY),
            .upnY  = (dirZ * leftX) - (dirX * leftZ),
            .upnZ  = (dirX * leftY) - (dirY * leftX)};
}

}  // namespace

Matrix4f& Matrix4f::setLookAt(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                              float centerZ, float upX, float upY, float upZ) noexcept
{
    const LookAtBasis v = lookAtBasis(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ);
    return assign({v.leftX, v.upnX, v.dirX, 0.0F,  //
                   v.leftY, v.upnY, v.dirY, 0.0F,  //
                   v.leftZ, v.upnZ, v.dirZ, 0.0F,  //
                   -(((v.leftX * eyeX) + (v.leftY * eyeY)) + (v.leftZ * eyeZ)),
                   -(((v.upnX * eyeX) + (v.upnY * eyeY)) + (v.upnZ * eyeZ)),
                   -(((v.dirX * eyeX) + (v.dirY * eyeY)) + (v.dirZ * eyeZ)), 1.0F},
                  kRotationProperties);
}

Matrix4f& Matrix4f::lookAt(const Vector3f& eye, const Vector3f& center, const Vector3f& up) noexcept
{
    return lookAt(eye.x, eye.y, eye.z, center.x, center.y, center.z, up.x, up.y, up.z, *this);
}

Matrix4f& Matrix4f::lookAt(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                           float centerZ, float upX, float upY, float upZ,
                           Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.setLookAt(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ);
    }
    if ((m_properties & kPropertyPerspective) != 0)
    {
        return lookAtPerspective(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ, dest);
    }
    return lookAtGeneric(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ, dest);
}

Matrix4f& Matrix4f::lookAtGeneric(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                                  float centerZ, float upX, float upY, float upZ,
                                  Matrix4f& dest) const noexcept
{
    const LookAtBasis v = lookAtBasis(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ);
    const float       rm30 = -(((v.leftX * eyeX) + (v.leftY * eyeY)) + (v.leftZ * eyeZ));
    const float       rm31 = -(((v.upnX * eyeX) + (v.upnY * eyeY)) + (v.upnZ * eyeZ));
    const float       rm32 = -(((v.dirX * eyeX) + (v.dirY * eyeY)) + (v.dirZ * eyeZ));
    return dest.assign({((m00() * v.leftX) + (m10() * v.upnX)) + (m20() * v.dirX),
                        ((m01() * v.leftX) + (m11() * v.upnX)) + (m21() * v.dirX),
                        ((m02() * v.leftX) + (m12() * v.upnX)) + (m22() * v.dirX),
                        ((m03() * v.leftX) + (m13() * v.upnX)) + (m23() * v.dirX),
                        ((m00() * v.leftY) + (m10() * v.upnY)) + (m20() * v.dirY),
                        ((m01() * v.leftY) + (m11() * v.upnY)) + (m21() * v.dirY),
                        ((m02() * v.leftY) + (m12() * v.upnY)) + (m22() * v.dirY),
                        ((m03() * v.leftY) + (m13() * v.upnY)) + (m23() * v.dirY),
                        ((m00() * v.leftZ) + (m10() * v.upnZ)) + (m20() * v.dirZ),
                        ((m01() * v.leftZ) + (m11() * v.upnZ)) + (m21() * v.dirZ),
                        ((m02() * v.leftZ) + (m12() * v.upnZ)) + (m22() * v.dirZ),
                        ((m03() * v.leftZ) + (m13() * v.upnZ)) + (m23() * v.dirZ),
                        (((m00() * rm30) + (m10() * rm31)) + (m20() * rm32)) + m30(),
                        (((m01() * rm30) + (m11() * rm31)) + (m21() * rm32)) + m31(),
                        (((m02() * rm30) + (m12() * rm31)) + (m22() * rm32)) + m32(),
                        (((m03() * rm30) + (m13() * rm31)) + (m23() * rm32)) + m33()},
                       m_properties & kKeptByRotate);
}

Matrix4f& Matrix4f::lookAtPerspective(float eyeX, float eyeY, float eyeZ, float centerX,
                                      float centerY, float centerZ, float upX, float upY, float upZ,
                                      Matrix4f& dest) const noexcept
{
    const LookAtBasis v = lookAtBasis(eyeX, eyeY, eyeZ, centerX, centerY, centerZ, upX, upY, upZ);
    const float       rm30 = -(((v.leftX * eyeX) + (v.leftY * eyeY)) + (v.leftZ * eyeZ));
    const float       rm31 = -(((v.upnX * eyeX) + (v.upnY * eyeY)) + (v.upnZ * eyeZ));
    const float       rm32 = -(((v.dirX * eyeX) + (v.dirY * eyeY)) + (v.dirZ * eyeZ));
    return dest.assign({m00() * v.leftX, m11() * v.upnX, m22() * v.dirX, m23() * v.dirX,
                        m00() * v.leftY, m11() * v.upnY, m22() * v.dirY, m23() * v.dirY,
                        m00() * v.leftZ, m11() * v.upnZ, m22() * v.dirZ, m23() * v.dirZ,
                        m00() * rm30, m11() * rm31, (m22() * rm32) + m32(), m23() * rm32},
                       0);
}

namespace
{

/// The terms m22 and m32 of a perspective projection, as setPerspective and perspectiveGeneric
/// compute them (an infinite far or near plane gives JOML's limit with epsilon 1e-6).
struct PerspectiveDepth
{
    float m22;
    float m32;
};

PerspectiveDepth perspectiveDepth(float zNear, float zFar, bool zZeroToOne) noexcept
{
    const bool farInf  = zFar > 0.0F && std::isinf(zFar);
    const bool nearInf = zNear > 0.0F && std::isinf(zNear);
    if (farInf)
    {
        const float e = 1.0E-6F;
        return {.m22 = e - 1.0F, .m32 = (e - (zZeroToOne ? 1.0F : 2.0F)) * zNear};
    }
    if (nearInf)
    {
        const float e = 1.0E-6F;
        return {.m22 = (zZeroToOne ? 0.0F : 1.0F) - e,
                .m32 = ((zZeroToOne ? 1.0F : 2.0F) - e) * zFar};
    }
    return {.m22 = (zZeroToOne ? zFar : zFar + zNear) / (zNear - zFar),
            .m32 = ((zZeroToOne ? zFar : zFar + zFar) * zNear) / (zNear - zFar)};
}

}  // namespace

Matrix4f& Matrix4f::setPerspective(float fovy, float aspect, float zNear, float zFar,
                                   bool zZeroToOne) noexcept
{
    const float            h     = JomlMath::tan(fovy * 0.5F);
    const PerspectiveDepth depth = perspectiveDepth(zNear, zFar, zZeroToOne);
    return assign({1.0F / (h * aspect), 0.0F, 0.0F, 0.0F,  //
                   0.0F, 1.0F / h, 0.0F, 0.0F,             //
                   0.0F, 0.0F, depth.m22, -1.0F,           //
                   0.0F, 0.0F, depth.m32, 0.0F},
                  kPropertyPerspective);
}

Matrix4f& Matrix4f::perspective(float fovy, float aspect, float zNear, float zFar,
                                bool zZeroToOne) noexcept
{
    return perspective(fovy, aspect, zNear, zFar, zZeroToOne, *this);
}

Matrix4f& Matrix4f::perspective(float fovy, float aspect, float zNear, float zFar, bool zZeroToOne,
                                Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.setPerspective(fovy, aspect, zNear, zFar, zZeroToOne);
    }
    return perspectiveGeneric(fovy, aspect, zNear, zFar, zZeroToOne, dest);
}

Matrix4f& Matrix4f::perspectiveGeneric(float fovy, float aspect, float zNear, float zFar,
                                       bool zZeroToOne, Matrix4f& dest) const noexcept
{
    const float            h     = JomlMath::tan(fovy * 0.5F);
    const float            rm00  = 1.0F / (h * aspect);
    const float            rm11  = 1.0F / h;
    const PerspectiveDepth depth = perspectiveDepth(zNear, zFar, zZeroToOne);
    return dest.assign({m00() * rm00, m01() * rm00, m02() * rm00, m03() * rm00,  //
                        m10() * rm11, m11() * rm11, m12() * rm11, m13() * rm11,  //
                        (m20() * depth.m22) - m30(), (m21() * depth.m22) - m31(),
                        (m22() * depth.m22) - m32(), (m23() * depth.m22) - m33(), m20() * depth.m32,
                        m21() * depth.m32, m22() * depth.m32, m23() * depth.m32},
                       m_properties & ~(kPropertyAffine | kPropertyIdentity | kPropertyTranslation |
                                        kPropertyOrthonormal));
}

Matrix4f& Matrix4f::setOrtho(float left, float right, float bottom, float top, float zNear,
                             float zFar, bool zZeroToOne) noexcept
{
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[0]  = 2.0F / (right - left);
    m_values[5]  = 2.0F / (top - bottom);
    m_values[10] = (zZeroToOne ? 1.0F : 2.0F) / (zNear - zFar);
    m_values[12] = (right + left) / (left - right);
    m_values[13] = (top + bottom) / (bottom - top);
    m_values[14] = (zZeroToOne ? zNear : zFar + zNear) / (zNear - zFar);
    m_properties = kPropertyAffine;
    return *this;
}

Matrix4f& Matrix4f::ortho(float left, float right, float bottom, float top, float zNear, float zFar,
                          bool zZeroToOne) noexcept
{
    return ortho(left, right, bottom, top, zNear, zFar, zZeroToOne, *this);
}

Matrix4f& Matrix4f::ortho(float left, float right, float bottom, float top, float zNear, float zFar,
                          bool zZeroToOne, Matrix4f& dest) const noexcept
{
    if ((m_properties & kPropertyIdentity) != 0)
    {
        return dest.setOrtho(left, right, bottom, top, zNear, zFar, zZeroToOne);
    }
    return orthoGeneric(left, right, bottom, top, zNear, zFar, zZeroToOne, dest);
}

Matrix4f& Matrix4f::orthoGeneric(float left, float right, float bottom, float top, float zNear,
                                 float zFar, bool zZeroToOne, Matrix4f& dest) const noexcept
{
    const float rm00 = 2.0F / (right - left);
    const float rm11 = 2.0F / (top - bottom);
    const float rm22 = (zZeroToOne ? 1.0F : 2.0F) / (zNear - zFar);
    const float rm30 = (left + right) / (left - right);
    const float rm31 = (top + bottom) / (bottom - top);
    const float rm32 = (zZeroToOne ? zNear : zFar + zNear) / (zNear - zFar);
    return dest.assign({m00() * rm00, m01() * rm00, m02() * rm00, m03() * rm00,  //
                        m10() * rm11, m11() * rm11, m12() * rm11, m13() * rm11,  //
                        m20() * rm22, m21() * rm22, m22() * rm22, m23() * rm22,  //
                        (((m00() * rm30) + (m10() * rm31)) + (m20() * rm32)) + m30(),
                        (((m01() * rm30) + (m11() * rm31)) + (m21() * rm32)) + m31(),
                        (((m02() * rm30) + (m12() * rm31)) + (m22() * rm32)) + m32(),
                        (((m03() * rm30) + (m13() * rm31)) + (m23() * rm32)) + m33()},
                       m_properties & ~(kPropertyPerspective | kPropertyIdentity |
                                        kPropertyTranslation | kPropertyOrthonormal));
}

Matrix4f& Matrix4f::rotationTowards(const Vector3f& direction, const Vector3f& up) noexcept
{
    return rotationTowards(direction.x, direction.y, direction.z, up.x, up.y, up.z);
}

Matrix4f& Matrix4f::rotationTowards(float dirX, float dirY, float dirZ, float upX, float upY,
                                    float upZ) noexcept
{
    const float invDirLength = JomlMath::invsqrt(((dirX * dirX) + (dirY * dirY)) + (dirZ * dirZ));
    const float ndirX        = dirX * invDirLength;
    const float ndirY        = dirY * invDirLength;
    const float ndirZ        = dirZ * invDirLength;
    float       leftX        = (upY * ndirZ) - (upZ * ndirY);
    float       leftY        = (upZ * ndirX) - (upX * ndirZ);
    float       leftZ        = (upX * ndirY) - (upY * ndirX);
    const float invLeftLength =
        JomlMath::invsqrt(((leftX * leftX) + (leftY * leftY)) + (leftZ * leftZ));
    leftX            = leftX * invLeftLength;
    leftY            = leftY * invLeftLength;
    leftZ            = leftZ * invLeftLength;
    const float upnX = (ndirY * leftZ) - (ndirZ * leftY);
    const float upnY = (ndirZ * leftX) - (ndirX * leftZ);
    const float upnZ = (ndirX * leftY) - (ndirY * leftX);
    if ((m_properties & kPropertyIdentity) == 0)
    {
        setIdentityValues();
    }
    m_values[0]  = leftX;
    m_values[1]  = leftY;
    m_values[2]  = leftZ;
    m_values[4]  = upnX;
    m_values[5]  = upnY;
    m_values[6]  = upnZ;
    m_values[8]  = ndirX;
    m_values[9]  = ndirY;
    m_values[10] = ndirZ;
    m_properties = kRotationProperties;
    return *this;
}

// --- transforms of vectors ---

Vector3f& Matrix4f::transformPosition(Vector3f& v) const noexcept
{
    return v.mulPosition(*this);
}

Vector3f& Matrix4f::transformPosition(const Vector3f& v, Vector3f& dest) const noexcept
{
    return v.mulPosition(*this, dest);
}

Vector3f& Matrix4f::transformDirection(Vector3f& v) const noexcept
{
    return v.mulDirection(*this);
}

Vector3f& Matrix4f::transformDirection(const Vector3f& v, Vector3f& dest) const noexcept
{
    return v.mulDirection(*this, dest);
}

Vector3f& Matrix4f::transformProject(Vector3f& v) const noexcept
{
    return v.mulProject(*this);
}

Vector3f& Matrix4f::transformProject(const Vector3f& v, Vector3f& dest) const noexcept
{
    return v.mulProject(*this, dest);
}

Vector4f& Matrix4f::transform(Vector4f& v) const noexcept
{
    return v.mul(*this);
}

Vector4f& Matrix4f::transform(const Vector4f& v, Vector4f& dest) const noexcept
{
    return v.mul(*this, dest);
}

Vector3f& Matrix4f::positiveX(Vector3f& dest) const noexcept
{
    if ((m_properties & kPropertyOrthonormal) != 0)
    {
        return dest.set(m00(), m10(), m20());
    }
    return dest
        .set((m11() * m22()) - (m12() * m21()), (m02() * m21()) - (m01() * m22()),
             (m01() * m12()) - (m02() * m11()))
        .normalize();
}

Vector3f& Matrix4f::positiveY(Vector3f& dest) const noexcept
{
    if ((m_properties & kPropertyOrthonormal) != 0)
    {
        return dest.set(m01(), m11(), m21());
    }
    return dest
        .set((m12() * m20()) - (m10() * m22()), (m00() * m22()) - (m02() * m20()),
             (m02() * m10()) - (m00() * m12()))
        .normalize();
}

Vector3f& Matrix4f::positiveZ(Vector3f& dest) const noexcept
{
    if ((m_properties & kPropertyOrthonormal) != 0)
    {
        return dest.set(m02(), m12(), m22());
    }
    return dest
        .set((m10() * m21()) - (m11() * m20()), (m20() * m01()) - (m21() * m00()),
             (m00() * m11()) - (m01() * m10()))
        .normalize();
}

Matrix3f& Matrix4f::normal(Matrix3f& dest) const noexcept
{
    if ((m_properties & kPropertyOrthonormal) != 0)
    {
        // normalOrthonormal: Matrix3f.set(Matrix4fc), the upper 3x3.
        return dest.set(*this);
    }
    // normalGeneric
    const float det = ((((m00() * m11()) - (m01() * m10())) * m22()) +
                       (((m02() * m10()) - (m00() * m12())) * m21())) +
                      (((m01() * m12()) - (m02() * m11())) * m20());
    const float s   = 1.0F / det;
    return dest.set(std::array<float, 9>{
        ((m11() * m22()) - (m21() * m12())) * s, ((m20() * m12()) - (m10() * m22())) * s,
        ((m10() * m21()) - (m20() * m11())) * s, ((m21() * m02()) - (m01() * m22())) * s,
        ((m00() * m22()) - (m20() * m02())) * s, ((m20() * m01()) - (m00() * m21())) * s,
        ((m01() * m12()) - (m02() * m11())) * s, ((m02() * m10()) - (m00() * m12())) * s,
        ((m00() * m11()) - (m01() * m10())) * s});
}

}  // namespace QtRocket
