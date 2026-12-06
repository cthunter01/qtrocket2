#pragma once

// From JOML (MIT), version 1.10.9: see JomlMath.h.

#include <array>

namespace QtRocket
{

class Matrix3f;
class Vector3f;
class Vector4f;

/// JOML's org.joml.Matrix4f, the operations OpenRocket's 3D view calls (the mesh builder's model
/// matrices, the camera's view and projection, picking, the texture transform, the scene's rocket
/// rotation, the light and shadow matrices, the normal matrix).
///
/// Column-major as JOML: mCR() is column C, row R (m30(), m31(), m32() hold the translation), and
/// data() is the column-major array glUniformMatrix4fv takes. Operations post-multiply as JOML's
/// do: `m.translate(t).rotateX(a)` is M * T * Rx, so a point is rotated first, then translated.
///
/// Like JOML, a matrix carries properties (kPropertyIdentity, kPropertyTranslation,
/// kPropertyAffine, kPropertyOrthonormal, kPropertyPerspective) that every operation keeps up to
/// date, and the operations pick their formula by them: invert() inverts a translation by negating
/// it, an orthonormal matrix by transposing it, an affine one with invertAffine()'s 3x3 formula, a
/// perspective projection with invertPerspective() and anything else with the general cofactor
/// formula; mul() takes mulTranslationAffine, mulAffine, mulPerspectiveAffine, mulAffineR or the
/// general product; rotateX() of a translation sets a rotation and puts the translation back. The
/// formulas round differently in the last bits, so the properties are part of the result: a matrix
/// built by the same calls as in Java has Java's bits (where no sin, cos or tan is involved: those
/// are libm's).
///
/// Every formula, with its float arithmetic and operation order, is JOML's (JomlMath::fma is a * b
/// + c with two roundings). An operation that has a destination may write into this matrix itself
/// or into another one; one without writes into this matrix and returns it for chaining.
class Matrix4f
{
public:
    /// The matrix is a perspective projection (perspective(), or set() with the shape of one).
    static constexpr int kPropertyPerspective = 1;
    /// The last row is (0, 0, 0, 1).
    static constexpr int kPropertyAffine = 2;
    /// The identity.
    static constexpr int kPropertyIdentity = 4;
    /// A translation alone (the upper 3x3 is the identity).
    static constexpr int kPropertyTranslation = 8;
    /// The upper 3x3 is orthonormal (a rotation, possibly with a translation).
    static constexpr int kPropertyOrthonormal = 16;

    /// The identity, as new Matrix4f() (properties: identity, translation, affine, orthonormal).
    constexpr Matrix4f() noexcept = default;

    [[nodiscard]] constexpr float m00() const noexcept { return m_values[0]; }
    [[nodiscard]] constexpr float m01() const noexcept { return m_values[1]; }
    [[nodiscard]] constexpr float m02() const noexcept { return m_values[2]; }
    [[nodiscard]] constexpr float m03() const noexcept { return m_values[3]; }
    [[nodiscard]] constexpr float m10() const noexcept { return m_values[4]; }
    [[nodiscard]] constexpr float m11() const noexcept { return m_values[5]; }
    [[nodiscard]] constexpr float m12() const noexcept { return m_values[6]; }
    [[nodiscard]] constexpr float m13() const noexcept { return m_values[7]; }
    [[nodiscard]] constexpr float m20() const noexcept { return m_values[8]; }
    [[nodiscard]] constexpr float m21() const noexcept { return m_values[9]; }
    [[nodiscard]] constexpr float m22() const noexcept { return m_values[10]; }
    [[nodiscard]] constexpr float m23() const noexcept { return m_values[11]; }
    [[nodiscard]] constexpr float m30() const noexcept { return m_values[12]; }
    [[nodiscard]] constexpr float m31() const noexcept { return m_values[13]; }
    [[nodiscard]] constexpr float m32() const noexcept { return m_values[14]; }
    [[nodiscard]] constexpr float m33() const noexcept { return m_values[15]; }

    /// The kProperty* bits JOML keeps for this matrix (properties()).
    [[nodiscard]] constexpr int properties() const noexcept { return m_properties; }

    /// The sixteen values, column-major (get(float[]) and get(FloatBuffer)'s order: m00, m01, m02,
    /// m03, m10, ...).
    [[nodiscard]] constexpr const std::array<float, 16>& data() const noexcept { return m_values; }

    /// identity(): the identity (nothing to do when the matrix already is one by its properties).
    Matrix4f& identity() noexcept;

    /// set(Matrix4fc): the values and properties of @p m.
    Matrix4f& set(const Matrix4f& m) noexcept;

    /// set(float, ..., float) and set(float[]): the sixteen values in column-major order, then
    /// determineProperties().
    Matrix4f& set(const std::array<float, 16>& columnMajor) noexcept;

    /// determineProperties(): the properties read off the values (affine when the last row is (0,
    /// 0, 0, 1); orthonormal and a translation when the upper 3x3 is also the identity, the
    /// identity when the translation is zero too; a perspective projection for a non-affine matrix
    /// of perspective()'s shape).
    Matrix4f& determineProperties() noexcept;

    /// mul(Matrix4fc): this * right.
    Matrix4f& mul(const Matrix4f& right) noexcept;
    /// mul(Matrix4fc, Matrix4f): dest = this * right, by the two matrices' properties: the identity
    /// on either side copies the other, a translation times an affine matrix takes
    /// mulTranslationAffine, two affine ones mulAffine, a perspective projection times an affine
    /// one mulPerspectiveAffine, anything times an affine one mulAffineR, and the rest the general
    /// product.
    Matrix4f& mul(const Matrix4f& right, Matrix4f& dest) const noexcept;

    /// mulAffine(Matrix4fc, Matrix4f): dest = this * right for two matrices whose last row is (0,
    /// 0, 0, 1), whatever their properties say (mul() takes it when both are affine).
    Matrix4f& mulAffine(const Matrix4f& right, Matrix4f& dest) const noexcept;

    /// invert(): the inverse, by the properties (see the class).
    Matrix4f& invert() noexcept;
    /// invert(Matrix4f).
    Matrix4f& invert(Matrix4f& dest) const noexcept;

    /// invertAffine(Matrix4f): the inverse of an affine matrix, whatever its properties say.
    Matrix4f& invertAffine(Matrix4f& dest) const noexcept;
    Matrix4f& invertAffine() noexcept;

    /// transpose(): the identity stays one, anything else is transposed (properties: none).
    Matrix4f& transpose() noexcept;
    Matrix4f& transpose(Matrix4f& dest) const noexcept;

    /// translation(float, float, float): the translation (x, y, z) alone.
    Matrix4f& translation(float x, float y, float z) noexcept;

    /// translate(float, float, float): this * T(x, y, z); the identity becomes translation(x, y,
    /// z).
    Matrix4f& translate(float x, float y, float z) noexcept;
    /// translate(Vector3fc).
    Matrix4f& translate(const Vector3f& offset) noexcept;
    /// translate(float, float, float, Matrix4f).
    Matrix4f& translate(float x, float y, float z, Matrix4f& dest) const noexcept;

    /// setTranslation(float, float, float): m30, m31, m32 replaced (the identity and perspective
    /// properties dropped).
    Matrix4f& setTranslation(float x, float y, float z) noexcept;
    /// setTranslation(Vector3fc).
    Matrix4f& setTranslation(const Vector3f& xyz) noexcept;

    /// rotationX(float): a rotation about x by @p angle radians alone (sin and cosFromSin).
    Matrix4f& rotationX(float angle) noexcept;
    /// rotationY(float).
    Matrix4f& rotationY(float angle) noexcept;
    /// rotationZ(float).
    Matrix4f& rotationZ(float angle) noexcept;
    /// rotation(float, float, float, float): a rotation by @p angle about the normalized axis (x,
    /// y, z) alone; an axis that is exactly +-x, +-y or +-z takes rotationX/Y/Z.
    Matrix4f& rotation(float angle, float x, float y, float z) noexcept;

    /// rotateX(float): this * Rx(angle); the identity becomes rotationX(angle) and a translation T
    /// becomes T * Rx(angle) through rotationX() and setTranslation().
    Matrix4f& rotateX(float angle) noexcept;
    Matrix4f& rotateX(float angle, Matrix4f& dest) const noexcept;
    /// rotateY(float), as rotateX().
    Matrix4f& rotateY(float angle) noexcept;
    Matrix4f& rotateY(float angle, Matrix4f& dest) const noexcept;
    /// rotateZ(float), as rotateX().
    Matrix4f& rotateZ(float angle) noexcept;
    Matrix4f& rotateZ(float angle, Matrix4f& dest) const noexcept;

    /// rotate(float, float, float, float): this * R(angle, axis) for the normalized axis (x, y, z),
    /// by the properties: the identity becomes rotation(), a translation rotateTranslation, an
    /// affine matrix rotateAffine and anything else rotateGeneric (each takes rotateX/Y/Z, or
    /// rotationX/Y/Z, for an axis of exactly +-x, +-y or +-z).
    Matrix4f& rotate(float angle, float x, float y, float z) noexcept;
    Matrix4f& rotate(float angle, float x, float y, float z, Matrix4f& dest) const noexcept;

    /// scaling(float, float, float): the scale (x, y, z) alone (orthonormal when every factor is
    /// +-1).
    Matrix4f& scaling(float x, float y, float z) noexcept;

    /// scale(float): this * S(xyz, xyz, xyz).
    Matrix4f& scale(float xyz) noexcept;
    /// scale(float, float, float): this * S(x, y, z); the identity becomes scaling(x, y, z).
    Matrix4f& scale(float x, float y, float z) noexcept;
    Matrix4f& scale(float x, float y, float z, Matrix4f& dest) const noexcept;

    /// setLookAt(float, ..., float): a view matrix alone, looking from @p eye at @p center with @p
    /// up.
    Matrix4f& setLookAt(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                        float centerZ, float upX, float upY, float upZ) noexcept;
    /// lookAt(Vector3fc, Vector3fc, Vector3fc): this * the view matrix; the identity becomes
    /// setLookAt(), a perspective projection takes lookAtPerspective and anything else
    /// lookAtGeneric.
    Matrix4f& lookAt(const Vector3f& eye, const Vector3f& center, const Vector3f& up) noexcept;
    Matrix4f& lookAt(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                     float centerZ, float upX, float upY, float upZ, Matrix4f& dest) const noexcept;

    /// setPerspective(float, float, float, float, boolean): an OpenGL perspective projection alone,
    /// @p fovy radians tall, NDC depth -1..+1 (or 0..1 with @p zZeroToOne); an infinite @p zFar or
    /// @p zNear gives JOML's limit with epsilon 1e-6.
    Matrix4f& setPerspective(float fovy, float aspect, float zNear, float zFar,
                             bool zZeroToOne = false) noexcept;
    /// perspective(float, float, float, float): this * the projection; the identity becomes
    /// setPerspective().
    Matrix4f& perspective(float fovy, float aspect, float zNear, float zFar,
                          bool zZeroToOne = false) noexcept;
    Matrix4f& perspective(float fovy, float aspect, float zNear, float zFar, bool zZeroToOne,
                          Matrix4f& dest) const noexcept;

    /// setOrtho(float, ..., boolean): an OpenGL orthographic projection alone.
    Matrix4f& setOrtho(float left, float right, float bottom, float top, float zNear, float zFar,
                       bool zZeroToOne = false) noexcept;
    /// ortho(float, ..., float): this * the projection; the identity becomes setOrtho().
    Matrix4f& ortho(float left, float right, float bottom, float top, float zNear, float zFar,
                    bool zZeroToOne = false) noexcept;
    Matrix4f& ortho(float left, float right, float bottom, float top, float zNear, float zFar,
                    bool zZeroToOne, Matrix4f& dest) const noexcept;

    /// rotationTowards(Vector3fc, Vector3fc): the rotation alone that turns +z towards @p direction
    /// with @p up.
    Matrix4f& rotationTowards(const Vector3f& direction, const Vector3f& up) noexcept;
    Matrix4f& rotationTowards(float dirX, float dirY, float dirZ, float upX, float upY,
                              float upZ) noexcept;

    /// transformPosition(Vector3f): @p v as a point (w = 1) through this matrix
    /// (Vector3f::mulPosition()).
    Vector3f& transformPosition(Vector3f& v) const noexcept;
    Vector3f& transformPosition(const Vector3f& v, Vector3f& dest) const noexcept;
    /// transformDirection(Vector3f): @p v as a direction (w = 0) (Vector3f::mulDirection()).
    Vector3f& transformDirection(Vector3f& v) const noexcept;
    Vector3f& transformDirection(const Vector3f& v, Vector3f& dest) const noexcept;
    /// transformProject(Vector3f): @p v as a point, divided by w (Vector3f::mulProject()).
    Vector3f& transformProject(Vector3f& v) const noexcept;
    Vector3f& transformProject(const Vector3f& v, Vector3f& dest) const noexcept;
    /// transform(Vector4f): this * @p v (Vector4f::mul()).
    Vector4f& transform(Vector4f& v) const noexcept;
    Vector4f& transform(const Vector4f& v, Vector4f& dest) const noexcept;

    /// positiveX(Vector3f): the direction +x points to before this matrix is applied (the camera's
    /// right vector of a view matrix): the first row of an orthonormal matrix, else the normalized
    /// cross product of the inverse.
    Vector3f& positiveX(Vector3f& dest) const noexcept;
    /// positiveY(Vector3f): as positiveX() for +y (a view matrix's up vector).
    Vector3f& positiveY(Vector3f& dest) const noexcept;
    /// positiveZ(Vector3f): as positiveX() for +z.
    Vector3f& positiveZ(Vector3f& dest) const noexcept;

    /// normal(Matrix3f): the normal matrix, the transposed inverse of the upper 3x3: the upper 3x3
    /// itself for an orthonormal matrix, else JOML's cofactor formula (normalGeneric).
    Matrix3f& normal(Matrix3f& dest) const noexcept;

    /// IEEE equality of the sixteen values and the same properties.
    [[nodiscard]] friend constexpr bool operator==(const Matrix4f& a,
                                                   const Matrix4f& b) noexcept = default;

private:
    Matrix4f& mulTranslationAffine(const Matrix4f& right, Matrix4f& dest) const noexcept;
    Matrix4f& mulPerspectiveAffine(const Matrix4f& right, Matrix4f& dest) const noexcept;
    Matrix4f& mulAffineR(const Matrix4f& right, Matrix4f& dest) const noexcept;
    Matrix4f& mulGeneric(const Matrix4f& right, Matrix4f& dest) const noexcept;
    Matrix4f& invertTranslation(Matrix4f& dest) const noexcept;
    Matrix4f& invertOrthonormal(Matrix4f& dest) const noexcept;
    Matrix4f& invertPerspective(Matrix4f& dest) const noexcept;
    Matrix4f& invertGeneric(Matrix4f& dest) const noexcept;
    Matrix4f& translateGeneric(float x, float y, float z, Matrix4f& dest) const noexcept;
    Matrix4f& rotateXInternal(float angle, Matrix4f& dest) const noexcept;
    Matrix4f& rotateYInternal(float angle, Matrix4f& dest) const noexcept;
    Matrix4f& rotateTowardsXY(float dirX, float dirY, Matrix4f& dest) const noexcept;
    Matrix4f& rotationTowardsXY(float dirX, float dirY) noexcept;
    Matrix4f& rotationInternal(float angle, float x, float y, float z) noexcept;
    Matrix4f& rotateTranslation(float angle, float x, float y, float z,
                                Matrix4f& dest) const noexcept;
    Matrix4f& rotateAffine(float angle, float x, float y, float z, Matrix4f& dest) const noexcept;
    Matrix4f& rotateGeneric(float angle, float x, float y, float z, Matrix4f& dest) const noexcept;
    Matrix4f& scaleGeneric(float x, float y, float z, Matrix4f& dest) const noexcept;
    Matrix4f& lookAtGeneric(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                            float centerZ, float upX, float upY, float upZ,
                            Matrix4f& dest) const noexcept;
    Matrix4f& lookAtPerspective(float eyeX, float eyeY, float eyeZ, float centerX, float centerY,
                                float centerZ, float upX, float upY, float upZ,
                                Matrix4f& dest) const noexcept;
    Matrix4f& perspectiveGeneric(float fovy, float aspect, float zNear, float zFar, bool zZeroToOne,
                                 Matrix4f& dest) const noexcept;
    Matrix4f& orthoGeneric(float left, float right, float bottom, float top, float zNear,
                           float zFar, bool zZeroToOne, Matrix4f& dest) const noexcept;
    /// MemUtil.identity(): the identity's values, the properties untouched.
    void setIdentityValues() noexcept;
    /// The sixteen values and the properties at once (JOML's chains of _mXY() setters).
    Matrix4f& assign(const std::array<float, 16>& columnMajor, int properties) noexcept;

    std::array<float, 16> m_values{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                                   0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    int                   m_properties{kPropertyIdentity | kPropertyTranslation | kPropertyAffine |
                                       kPropertyOrthonormal};
};

}  // namespace QtRocket
