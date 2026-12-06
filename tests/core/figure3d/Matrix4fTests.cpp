#include "QtRocket/figure3d/Matrix4f.h"

#include <array>
#include <cstddef>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"

// The formulas themselves are pinned against JOML in joml_probe_tests.cpp; these tests hold the
// structure: the layout, the properties every operation leaves, the destinations and the identities
// the 3D code relies on.

namespace QtRocket
{
namespace
{

constexpr int kIdentity = Matrix4f::kPropertyIdentity | Matrix4f::kPropertyTranslation |
                          Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal;
constexpr int kTranslation =
    Matrix4f::kPropertyTranslation | Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal;
constexpr int kRotation = Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal;

/// Every value of @p actual within @p tolerance of @p expected's.
void expectNearMatrix(const Matrix4f& expected, const Matrix4f& actual, float tolerance)
{
    for (std::size_t i = 0; i < expected.data().size(); ++i)
    {
        EXPECT_NEAR(static_cast<double>(expected.data().at(i)),
                    static_cast<double>(actual.data().at(i)), static_cast<double>(tolerance))
            << "value " << i;
    }
}

TEST(Matrix4f, DefaultIsTheIdentity)
{
    const Matrix4f m;
    EXPECT_EQ((std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}), m.data());
    EXPECT_EQ(kIdentity, m.properties());
}

TEST(Matrix4f, ColumnMajorWithTheTranslationInColumnThree)
{
    Matrix4f m;
    m.translation(5.0F, 6.0F, 7.0F);
    EXPECT_EQ(5.0F, m.m30());
    EXPECT_EQ(6.0F, m.m31());
    EXPECT_EQ(7.0F, m.m32());
    EXPECT_EQ(5.0F, m.data().at(12));
    EXPECT_EQ(6.0F, m.data().at(13));
    EXPECT_EQ(7.0F, m.data().at(14));
    EXPECT_EQ(kTranslation, m.properties());
}

TEST(Matrix4f, PropertiesOfTheModelMatrixChain)
{
    // RocketMeshBuilder: new Matrix4f().translate(p).mul(rotation).scale(20).
    Matrix4f rotation;
    rotation.rotateX(-0.3F).rotateY(-0.2F).rotateZ(-0.1F);
    EXPECT_EQ(kRotation, rotation.properties());
    Matrix4f model;
    model.translate(Vector3f(1.0F, 2.0F, 3.0F));
    EXPECT_EQ(kTranslation, model.properties());
    model.mul(rotation);
    EXPECT_EQ(kRotation, model.properties());
    model.scale(20.0F);
    EXPECT_EQ(Matrix4f::kPropertyAffine, model.properties());
}

TEST(Matrix4f, PropertiesOfTheCamera)
{
    Matrix4f view;
    view.identity().lookAt(Vector3f(10.0F, 2.0F, 5.0F), Vector3f(0.0F, 0.0F, 0.0F),
                           Vector3f(0.0F, 1.0F, 0.0F));
    EXPECT_EQ(kRotation, view.properties());
    Matrix4f projection;
    projection.identity().perspective(0.17453292F, 2.0F, 0.5F, 750.0F);
    EXPECT_EQ(Matrix4f::kPropertyPerspective, projection.properties());
    Matrix4f viewProjection = projection;
    viewProjection.mul(view);
    EXPECT_EQ(0, viewProjection.properties());
}

TEST(Matrix4f, IdentityIsANoOpOnAnIdentity)
{
    Matrix4f m;
    m.translate(1.0F, 0.0F, 0.0F).identity();
    EXPECT_EQ(Matrix4f(), m);
}

TEST(Matrix4f, SetDeterminesTheProperties)
{
    Matrix4f m;
    EXPECT_EQ(kIdentity, m.set({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}).properties());
    EXPECT_EQ(kTranslation, m.set({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 4, 5, 6, 1}).properties());
    EXPECT_EQ(Matrix4f::kPropertyAffine,
              m.set({2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 4, 5, 6, 1}).properties());
    EXPECT_EQ(Matrix4f::kPropertyPerspective,
              m.set({2, 0, 0, 0, 0, 3, 0, 0, 0, 0, -1.5F, -1, 0, 0, -0.2F, 0}).properties());
    EXPECT_EQ(0, m.set({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}).properties());
    // A rotation has no property set() could tell: affine only.
    Matrix4f rotation;
    rotation.rotationY(0.5F);
    EXPECT_EQ(Matrix4f::kPropertyAffine, Matrix4f().set(rotation.data()).properties());
}

TEST(Matrix4f, InverseTimesMatrixIsTheIdentity)
{
    Matrix4f model;
    model.translate(3.0F, -1.0F, 2.0F).rotateY(0.7F).rotateX(-0.2F).scale(20.0F, 2.0F, 0.5F);
    Matrix4f inverse;
    model.invert(inverse);
    EXPECT_EQ(Matrix4f::kPropertyAffine, inverse.properties());
    expectNearMatrix(Matrix4f(), Matrix4f(model).mul(inverse), 1e-5F);

    Matrix4f projection;
    projection.perspective(0.6F, 1.5F, 0.1F, 100.0F);
    Matrix4f viewProjection = projection;
    viewProjection.mul(model);
    Matrix4f inverseViewProjection;
    viewProjection.invert(inverseViewProjection);
    EXPECT_EQ(0, inverseViewProjection.properties());
    expectNearMatrix(Matrix4f(), Matrix4f(inverseViewProjection).mul(viewProjection), 1e-4F);

    Matrix4f inverseProjection;
    projection.invert(inverseProjection);
    expectNearMatrix(Matrix4f(), Matrix4f(inverseProjection).mul(projection), 1e-5F);
}

TEST(Matrix4f, InverseOfARotationIsItsTranspose)
{
    Matrix4f rotation;
    rotation.rotateY(0.8F).rotateX(-0.4F);
    Matrix4f inverse = rotation;
    inverse.invert();
    EXPECT_EQ(kRotation, inverse.properties());
    EXPECT_EQ(rotation.m10(), inverse.m01());
    EXPECT_EQ(rotation.m21(), inverse.m12());
    EXPECT_EQ(rotation.m02(), inverse.m20());
}

TEST(Matrix4f, DestinationOverloadsLeaveThisAlone)
{
    Matrix4f m;
    m.translate(1.0F, 2.0F, 3.0F).scale(2.0F);
    const Matrix4f before = m;
    Matrix4f       dest;
    m.rotateX(0.4F, dest);
    m.translate(1.0F, 1.0F, 1.0F, dest);
    m.scale(3.0F, 3.0F, 3.0F, dest);
    m.invert(dest);
    m.transpose(dest);
    m.rotate(0.3F, 0.0F, 0.6F, 0.8F, dest);
    m.lookAt(1.0F, 2.0F, 3.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, dest);
    m.perspective(0.5F, 1.0F, 0.1F, 10.0F, false, dest);
    m.ortho(-1.0F, 1.0F, -1.0F, 1.0F, 0.1F, 10.0F, false, dest);
    EXPECT_EQ(before, m);
}

TEST(Matrix4f, OperationsIntoThemselvesAsIntoAnotherMatrix)
{
    // JOML reads each value before writing its own: the result in place is the result into a copy.
    Matrix4f m;
    m.translate(1.0F, 2.0F, 3.0F).rotateY(0.5F).scale(2.0F, 3.0F, 4.0F);
    Matrix4f other;
    other.rotateX(0.3F).translate(-1.0F, 0.5F, 2.0F);
    Matrix4f expected;
    m.mul(other, expected);
    Matrix4f inPlace = m;
    inPlace.mul(other);
    EXPECT_EQ(expected, inPlace);
    m.mul(m, expected);
    inPlace = m;
    inPlace.mul(inPlace);
    EXPECT_EQ(expected, inPlace);
    m.lookAt(4.0F, 5.0F, 6.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, expected);
    inPlace = m;
    inPlace.lookAt(Vector3f(4.0F, 5.0F, 6.0F), Vector3f(0.0F, 1.0F, 0.0F),
                   Vector3f(0.0F, 1.0F, 0.0F));
    EXPECT_EQ(expected, inPlace);
}

TEST(Matrix4f, RotateAboutACoordinateAxisIsRotateXYZ)
{
    Matrix4f affine;
    affine.translate(1.0F, 2.0F, 3.0F).scale(2.0F, 3.0F, 4.0F);
    Matrix4f viaAxis = affine;
    Matrix4f direct  = affine;
    EXPECT_EQ(direct.rotateZ(0.9F), viaAxis.rotate(0.9F, 0.0F, 0.0F, 1.0F));
    viaAxis = affine;
    direct  = affine;
    EXPECT_EQ(direct.rotateX(-0.9F), viaAxis.rotate(0.9F, -1.0F, 0.0F, 0.0F));
}

TEST(Matrix4f, TransformsPointsAndDirections)
{
    Matrix4f m;
    m.translate(10.0F, 0.0F, 0.0F).scale(2.0F);
    Vector3f point(1.0F, 2.0F, 3.0F);
    EXPECT_EQ(Vector3f(12.0F, 4.0F, 6.0F), m.transformPosition(point));
    Vector3f direction(1.0F, 2.0F, 3.0F);
    EXPECT_EQ(Vector3f(2.0F, 4.0F, 6.0F), m.transformDirection(direction));
    Vector3f       dest;
    const Vector3f source(1.0F, 0.0F, 0.0F);
    EXPECT_EQ(Vector3f(12.0F, 0.0F, 0.0F), m.transformPosition(source, dest));
    EXPECT_EQ(Vector3f(12.0F, 0.0F, 0.0F), m.transformProject(source, dest));
    EXPECT_EQ(Vector3f(2.0F, 0.0F, 0.0F), m.transformDirection(source, dest));
    Vector4f homogeneous(1.0F, 0.0F, 0.0F, 1.0F);
    EXPECT_EQ(Vector4f(12.0F, 0.0F, 0.0F, 1.0F), m.transform(homogeneous));
}

TEST(Matrix4f, ProjectedNearAndFarPlanes)
{
    // An OpenGL projection maps -zNear to NDC -1 and -zFar to +1 (0 and 1 with zZeroToOne).
    Matrix4f projection;
    projection.perspective(0.5F, 1.0F, 1.0F, 100.0F);
    Vector3f nearPoint(0.0F, 0.0F, -1.0F);
    Vector3f farPoint(0.0F, 0.0F, -100.0F);
    EXPECT_NEAR(-1.0, static_cast<double>(projection.transformProject(nearPoint).z), 1e-6);
    EXPECT_NEAR(1.0, static_cast<double>(projection.transformProject(farPoint).z), 1e-5);
    Matrix4f zeroToOne;
    zeroToOne.perspective(0.5F, 1.0F, 1.0F, 100.0F, true);
    Vector3f nearZeroToOne(0.0F, 0.0F, -1.0F);
    EXPECT_NEAR(0.0, static_cast<double>(zeroToOne.transformProject(nearZeroToOne).z), 1e-6);
}

TEST(Matrix4f, ViewMatrixAxes)
{
    // The view of an eye on +z looking at the origin: right is +x, up +y.
    Matrix4f view;
    view.lookAt(Vector3f(0.0F, 0.0F, 10.0F), Vector3f(0.0F, 0.0F, 0.0F),
                Vector3f(0.0F, 1.0F, 0.0F));
    Vector3f axis;
    EXPECT_EQ(Vector3f(1.0F, 0.0F, 0.0F), view.positiveX(axis));
    EXPECT_EQ(Vector3f(0.0F, 1.0F, 0.0F), view.positiveY(axis));
    EXPECT_EQ(Vector3f(0.0F, 0.0F, 1.0F), view.positiveZ(axis));
    Vector3f eye(0.0F, 0.0F, 10.0F);
    EXPECT_EQ(Vector3f(0.0F, 0.0F, 0.0F), view.transformPosition(eye));
}

TEST(Matrix4f, NormalMatrix)
{
    // Orthonormal: the upper 3x3 itself. Scaled: the transposed inverse, (1/2, 1/4, 1/8) on the
    // diagonal.
    Matrix4f rotation;
    rotation.rotationZ(0.3F);
    Matrix3f normal;
    rotation.normal(normal);
    EXPECT_EQ(rotation.m00(), normal.m00());
    EXPECT_EQ(rotation.m01(), normal.m01());
    EXPECT_EQ(rotation.m10(), normal.m10());
    Matrix4f scale;
    scale.translate(5.0F, 0.0F, 0.0F).scale(2.0F, 4.0F, 8.0F);
    scale.normal(normal);
    EXPECT_EQ((std::array<float, 9>{0.5F, 0, 0, 0, 0.25F, 0, 0, 0, 0.125F}), normal.data());
}

TEST(Matrix4f, TransposeOfAnIdentityStaysOne)
{
    Matrix4f m;
    m.transpose();
    EXPECT_EQ(Matrix4f(), m);
    Matrix4f general;
    general.set({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    general.transpose();
    EXPECT_EQ((std::array<float, 16>{1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15, 4, 8, 12, 16}),
              general.data());
    EXPECT_EQ(0, general.properties());
}

TEST(Matrix4f, ScaleByOnesKeepsOrthonormal)
{
    Matrix4f m;
    m.rotationY(0.4F).scale(1.0F, -1.0F, 1.0F);
    EXPECT_EQ(kRotation, m.properties());
    Matrix4f scaling;
    scaling.scale(-1.0F, 1.0F, -1.0F);
    EXPECT_EQ(kRotation, scaling.properties());
    scaling.scale(2.0F);
    EXPECT_EQ(Matrix4f::kPropertyAffine, scaling.properties());
}

TEST(Matrix4f, RotationTowardsTurnsZTowardsTheDirection)
{
    Matrix4f m;
    m.rotationTowards(Vector3f(0.0F, 0.0F, -3.0F), Vector3f(0.0F, 1.0F, 0.0F));
    Vector3f z(0.0F, 0.0F, 1.0F);
    EXPECT_EQ(Vector3f(0.0F, 0.0F, -1.0F), m.transformDirection(z));
    EXPECT_EQ(kRotation, m.properties());
}

TEST(Matrix4f, Ortho)
{
    Matrix4f m;
    m.ortho(-2.0F, 2.0F, -1.0F, 1.0F, 1.0F, 3.0F);
    EXPECT_EQ(Matrix4f::kPropertyAffine, m.properties());
    Vector3f corner(2.0F, 1.0F, -3.0F);
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 1.0F), m.transformPosition(corner));
}

}  // namespace
}  // namespace QtRocket
