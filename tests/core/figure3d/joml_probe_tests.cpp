// figure3d's float math (the JOML subset) against JOML 1.10.9 itself: every operation of the probe
// tools/openrocket-probes/joml-math (JomlMathProbe), computed here by the same calls on the same
// inputs and compared with what the probe printed (JomlProbeTranscript.h, pinned by hand from its
// expected.txt).
//
// A value of kind 'E' comes from float + - * / and sqrt alone, which QtRocket rounds as Java does
// (-ffp-contract=off): it must be within 1 ulp (in practice it is identical). A value of kind 'T'
// depends on sin, cos or tan, whose last bits are libm's: it must be within 1e-6 of the probe's
// relative to the largest magnitude of the line (at least 1), so a component that is zero but for
// rounding is compared absolutely. A Matrix4f's properties must be the same: they pick JOML's
// formulas.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/JomlMath.h"
#include "QtRocket/figure3d/Matrix3f.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/MathUtil.h"
#include "figure3d/JomlProbeTranscript.h"

namespace QtRocket
{
namespace
{

using Test::JomlProbeLine;
using Test::kJomlProbeTranscript;

/// One value the test computed, as the probe prints it.
struct JomlRecord
{
    std::string        label;
    char               kind{'E'};
    int                properties{-1};
    std::vector<float> values;
};

/// Collects the values the test computes, in the probe's order and with its labels.
class JomlRecorder
{
public:
    void scalar(std::string label, char kind, float value)
    {
        m_records.push_back(
            {.label = std::move(label), .kind = kind, .properties = -1, .values = {value}});
    }

    void boolean(std::string label, bool value)
    {
        m_records.push_back({.label      = std::move(label),
                             .kind       = 'B',
                             .properties = -1,
                             .values     = {value ? 1.0F : 0.0F}});
    }

    void vector(std::string label, char kind, const Vector3f& v)
    {
        m_records.push_back(
            {.label = std::move(label), .kind = kind, .properties = -1, .values = {v.x, v.y, v.z}});
    }

    void vector4(std::string label, char kind, const Vector4f& v)
    {
        m_records.push_back({.label      = std::move(label),
                             .kind       = kind,
                             .properties = -1,
                             .values     = {v.x, v.y, v.z, v.w}});
    }

    void matrix(std::string label, char kind, const Matrix4f& m)
    {
        m_records.push_back({.label      = std::move(label),
                             .kind       = kind,
                             .properties = m.properties(),
                             .values     = {m.data().begin(), m.data().end()}});
    }

    void matrix3(std::string label, char kind, const Matrix3f& m)
    {
        m_records.push_back({.label      = std::move(label),
                             .kind       = kind,
                             .properties = -1,
                             .values     = {m.data().begin(), m.data().end()}});
    }

    [[nodiscard]] const std::vector<JomlRecord>& records() const noexcept { return m_records; }

private:
    std::vector<JomlRecord> m_records;
};

/// The distance in ulps between two floats of the same sign or zeros (+0 and -0 are one apart),
/// through the ordered integer mapping of IEEE floats.
std::int64_t ulpDistance(float a, float b)
{
    const auto ordered = [](float value) {
        const auto bits = static_cast<std::int64_t>(std::bit_cast<std::uint32_t>(value));
        return (bits & 0x80000000) != 0 ? 0x80000000 - (bits & 0x7fffffff) - 1 : bits + 0x80000000;
    };
    const std::int64_t difference = ordered(a) - ordered(b);
    return difference < 0 ? -difference : difference;
}

/// The largest magnitude of a pinned line's values, at least 1: the scale of a 'T' line's
/// tolerance.
float lineScale(const JomlProbeLine& line)
{
    float scale = 1.0F;
    for (std::size_t i = 0; i < line.count; ++i)
    {
        const auto value = std::bit_cast<float>(line.bits.at(i));
        if (std::isfinite(value))
        {
            scale = std::max(scale, std::abs(value));
        }
    }
    return scale;
}

/// A boolean of the probe (bits[0] 1 for true) against the computed one (1 or 0).
void expectSameBoolean(const JomlProbeLine& line, std::size_t index, float actual)
{
    EXPECT_EQ(actual != 0.0F, line.bits.at(index) != 0U) << line.label;
}

/// Kind 'T': within 1e-6 of the line's scale.
void expectNearValue(const JomlProbeLine& line, std::size_t index, float actual, float expected,
                     float scale)
{
    EXPECT_LE(std::abs(actual - expected), 1.0e-6F * scale)
        << line.label << "[" << index << "]: " << actual << " against JOML's " << expected;
}

/// Kind 'E' (and an infinity of kind 'T'): within one ulp.
void expectUlpValue(const JomlProbeLine& line, std::size_t index, float actual, float expected)
{
    EXPECT_LE(ulpDistance(actual, expected), 1)
        << line.label << "[" << index << "]: " << actual << " against JOML's " << expected
        << " (bits " << std::bit_cast<std::uint32_t>(actual) << " against " << line.bits.at(index)
        << ")";
}

/// One computed value against the probe's.
void expectSameValue(const JomlProbeLine& line, std::size_t index, float actual, float scale)
{
    if (line.kind == 'B')
    {
        expectSameBoolean(line, index, actual);
        return;
    }
    const auto expected = std::bit_cast<float>(line.bits.at(index));
    if (std::isnan(expected) || std::isnan(actual))
    {
        EXPECT_TRUE(std::isnan(expected) && std::isnan(actual))
            << line.label << "[" << index << "]: " << actual << " against JOML's " << expected;
        return;
    }
    if (line.kind == 'T' && !std::isinf(expected))
    {
        expectNearValue(line, index, actual, expected, scale);
        return;
    }
    expectUlpValue(line, index, actual, expected);
}

/// One record against the probe's line of the same label.
void expectSameLine(const JomlRecord& record, const JomlProbeLine& line)
{
    EXPECT_EQ(record.label, line.label);
    EXPECT_EQ(record.kind, line.kind) << line.label;
    EXPECT_EQ(record.properties, line.properties) << line.label << ": the matrix's properties";
    ASSERT_EQ(record.values.size(), line.count) << line.label;
    const float scale = lineScale(line);
    for (std::size_t i = 0; i < line.count; ++i)
    {
        expectSameValue(line, i, record.values.at(i), scale);
    }
}

/// Every record against the probe's lines whose labels start with @p prefix, in order.
void expectSameAsProbe(const JomlRecorder& recorder, std::string_view prefix)
{
    std::vector<const JomlProbeLine*> lines;
    for (const JomlProbeLine& line : kJomlProbeTranscript)
    {
        if (line.label.starts_with(prefix))
        {
            lines.push_back(&line);
        }
    }
    ASSERT_EQ(recorder.records().size(), lines.size())
        << "lines of the probe starting with " << prefix;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        expectSameLine(recorder.records().at(i), *lines.at(i));
    }
}

// --- the probe's computations, in its order ---

/// The probe's ANGLES (JomlMath::kPiOver2, kPi and kPiTimes2 are its 1.5707964f, 3.1415927f and
/// 6.2831855f).
constexpr std::array<float, 17> kAngles{0.0F,          0.5F,
                                        1.0F,          JomlMath::kPiOver2,
                                        2.0F,          3.0F,
                                        JomlMath::kPi, 4.0F,
                                        5.5F,          JomlMath::kPiTimes2,
                                        7.0F,          10.0F,
                                        -0.5F,         -2.0F,
                                        -4.0F,         -7.0F,
                                        100.0F};

void recordMath(JomlRecorder& recorder)
{
    for (std::size_t i = 0; i < kAngles.size(); ++i)
    {
        const float       a   = kAngles.at(i);
        const float       sin = JomlMath::sin(a);
        const std::string n   = std::to_string(i);
        recorder.scalar("math.sin." + n, 'T', sin);
        recorder.scalar("math.cos." + n, 'T', JomlMath::cos(a));
        recorder.scalar("math.cosFromSin." + n, 'T', JomlMath::cosFromSin(sin, a));
        recorder.scalar("math.tan." + n, 'T', JomlMath::tan(a));
    }
    constexpr std::array<float, 5> kRoots{2.0F, 0.5F, 3.0F, 1.0e-3F, 12345.678F};
    for (std::size_t i = 0; i < kRoots.size(); ++i)
    {
        const std::string n = std::to_string(i);
        recorder.scalar("math.sqrt." + n, 'E', JomlMath::sqrt(kRoots.at(i)));
        recorder.scalar("math.invsqrt." + n, 'E', JomlMath::invsqrt(kRoots.at(i)));
    }
}

Vector3f vectorA()
{
    return {1.5F, -2.25F, 3.125F};
}

Vector3f vectorB()
{
    return {-0.75F, 4.0F, 0.3F};
}

void recordVectorArithmetic(JomlRecorder& recorder)
{
    recorder.vector("vec.normalize", 'E', vectorA().normalize());
    recorder.scalar("vec.length", 'E', vectorA().length());
    recorder.scalar("vec.lengthSquared", 'E', vectorA().lengthSquared());
    recorder.scalar("vec.dot", 'E', vectorA().dot(vectorB()));
    recorder.vector("vec.cross", 'E', vectorA().cross(vectorB()));
    recorder.vector("vec.crossXyz", 'E', vectorA().cross(0.0F, 1.0F, 0.0F));
    recorder.vector("vec.add", 'E', vectorA().add(vectorB()));
    recorder.vector("vec.addXyz", 'E', vectorA().add(0.1F, 0.2F, 0.3F));
    recorder.vector("vec.sub", 'E', vectorA().sub(vectorB()));
    recorder.vector("vec.mulScalar", 'E', vectorA().mul(0.3F));
    recorder.vector("vec.mulVector", 'E', vectorA().mul(vectorB()));
    recorder.vector("vec.div", 'E', vectorA().div(3.0F));
    recorder.vector("vec.negate", 'E', vectorA().negate());
    recorder.vector("vec.lerp", 'E', vectorA().lerp(vectorB(), 0.37F));
    recorder.vector("vec.fma", 'E', vectorA().fma(0.6F, vectorB()));
    recorder.vector("vec.min", 'E', vectorA().min(vectorB()));
    recorder.vector("vec.max", 'E', vectorA().max(vectorB()));
    recorder.vector("vec.normalizeZero", 'E', Vector3f().normalize());
}

void recordVectorRotations(JomlRecorder& recorder)
{
    recorder.vector("vec.rotateX", 'T', vectorA().rotateX(0.7F));
    recorder.vector("vec.rotateY", 'T', vectorA().rotateY(-1.2F));
    recorder.vector("vec.rotateZ", 'T', vectorA().rotateZ(2.5F));
    const Vector3f axis = Vector3f(0.1F, 0.2F, 0.7F).normalize();
    recorder.vector("vec.rotateAxis", 'T', vectorA().rotateAxis(0.9F, axis.x, axis.y, axis.z));
    recorder.vector("vec.rotateAxisX", 'T', vectorA().rotateAxis(0.9F, 1.0F, 0.0F, 0.0F));
    recorder.vector("vec.rotateAxisNegY", 'T', vectorA().rotateAxis(0.9F, 0.0F, -1.0F, 0.0F));
    recorder.vector("vec.rotateAxisZ", 'T', vectorA().rotateAxis(0.9F, 0.0F, 0.0F, 1.0F));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    recorder.boolean("vec.equalsWithin",
                     vectorA().equals(Vector3f(1.5F + 1.0e-7F, -2.25F, 3.125F), 1.0e-6F));
    recorder.boolean("vec.equalsOutside",
                     vectorA().equals(Vector3f(1.5F + 1.0e-5F, -2.25F, 3.125F), 1.0e-6F));
    recorder.boolean("vec.equalsSignedZero",
                     Vector3f(0.0F, 0.0F, 0.0F).equals(Vector3f(-0.0F, 0.0F, 0.0F), 0.0F));
    recorder.boolean("vec.equalsNaN",
                     Vector3f(nan, 0.0F, 0.0F).equals(Vector3f(nan, 0.0F, 0.0F), 0.0F));
    recorder.boolean("vec.equalsNaNDelta",
                     Vector3f(nan, 0.0F, 0.0F).equals(Vector3f(1.0F, 0.0F, 0.0F), 1.0e9F));

    // DefaultSceneInputProcessor.updateMainLightRadialAngle with dx 25, dy -35.
    Vector3f direction = Vector3f(0.3F, -0.8F, 0.5F).normalize();
    direction.rotateY(25.0F * 0.01F);
    const Vector3f rotationAxis = Vector3f(direction).cross(Vector3f(0.0F, 1.0F, 0.0F)).normalize();
    recorder.vector("vec.lightAxis", 'T', rotationAxis);
    direction.rotateAxis(-35.0F * 0.01F, rotationAxis.x, rotationAxis.y, rotationAxis.z);
    recorder.vector("vec.lightDirection", 'T', direction);

    Vector4f v4{1.5F, -2.25F, 3.125F, 0.75F};
    recorder.vector4("vec4.div", 'E', v4.div(0.3F));
}

/// RocketMeshBuilder.computeComponentModelMatrix's chain.
Matrix4f modelMatrix(float x, float y, float z, float ax, float ay, float az)
{
    Matrix4f rotation;
    rotation.rotateX(-ax).rotateY(-ay).rotateZ(-az);
    Matrix4f model;
    model.translate(Vector3f(x, y, z)).mul(rotation).scale(20.0F);
    return model;
}

/// Camera.updateViewMatrix's lookAt for an orbit.
Matrix4f viewMatrix()
{
    Matrix4f view;
    view.identity().lookAt(Vector3f(37.3F, 5.2F, 28.1F), Vector3f(7.46F, 0.1F, -0.2F),
                           Vector3f(0.0F, 1.0F, 0.0F));
    return view;
}

/// Camera.updateProjectionMatrix: 10 degrees, 2:1.
Matrix4f projectionMatrix()
{
    Matrix4f projection;
    projection.identity().perspective(0.17453292F, 2.0F, 0.59215F, 740.19F);
    return projection;
}

/// An affine matrix whose values come from + - * / alone.
Matrix4f affineMatrix()
{
    Matrix4f affine;
    affine.translate(1.0F, 2.0F, 3.0F).scale(2.0F, 3.0F, 4.0F);
    return affine;
}

Matrix4f translationMatrix()
{
    Matrix4f translation;
    translation.translation(1.5F, -2.0F, 0.25F);
    return translation;
}

/// A copy of @p m, as new Matrix4f(m).
Matrix4f copyOf(const Matrix4f& m)
{
    return m;
}

void recordMatrixBasics(JomlRecorder& recorder)
{
    recorder.matrix("mat.identity", 'E', Matrix4f());
    recorder.matrix("mat.model", 'T', modelMatrix(149.2F, 0.25F, -0.5F, 0.3F, 0.2F, 0.1F));
    recorder.matrix("mat.modelUnrotated", 'E', modelMatrix(7.46F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F));
    const Matrix4f view = viewMatrix();
    recorder.matrix("mat.view", 'E', view);
    recorder.matrix("mat.projection", 'T', projectionMatrix());
    recorder.matrix("mat.projectionZeroToOne", 'T',
                    Matrix4f().perspective(0.17453292F, 2.0F, 0.59215F, 740.19F, true));
    const float infinity = std::numeric_limits<float>::infinity();
    recorder.matrix("mat.projectionFarInfinite", 'T',
                    Matrix4f().perspective(0.17453292F, 2.0F, 0.59215F, infinity));
    recorder.matrix("mat.projectionNearInfinite", 'T',
                    Matrix4f().perspective(0.17453292F, 2.0F, infinity, 0.59215F));
    recorder.matrix("mat.perspectiveGeneric", 'T',
                    copyOf(view).perspective(0.6F, 1.5F, 0.1F, 100.0F));
    recorder.matrix("mat.affine", 'E', affineMatrix());
    recorder.matrix("mat.translation", 'E', translationMatrix());
}

void recordProducts(JomlRecorder& recorder)
{
    const Matrix4f view           = viewMatrix();
    const Matrix4f projection     = projectionMatrix();
    const Matrix4f affine         = affineMatrix();
    const Matrix4f translation    = translationMatrix();
    const Matrix4f viewProjection = copyOf(projection).mul(view);
    recorder.matrix("mat.mulPerspectiveAffine", 'T', viewProjection);
    const Matrix4f inverseViewProjection = copyOf(viewProjection).invert();
    recorder.matrix("mat.invertGeneric", 'T', inverseViewProjection);
    recorder.matrix("mat.mulGeneric", 'T', copyOf(inverseViewProjection).mul(projection));
    recorder.matrix("mat.mulAffineR", 'T', copyOf(inverseViewProjection).mul(affine));
    recorder.matrix("mat.mulAffine", 'E', copyOf(affine).mul(view));
    recorder.matrix("mat.mulTranslationAffine", 'E', copyOf(translation).mul(affine));
    recorder.matrix("mat.mulIdentityLeft", 'E', Matrix4f().mul(affine));
    recorder.matrix("mat.mulIdentityRight", 'E', copyOf(affine).mul(Matrix4f()));
    Matrix4f self = affine;
    recorder.matrix("mat.mulSelf", 'E', self.mul(self));
    Matrix4f destination = view;
    recorder.matrix("mat.mulIntoRight", 'E', copyOf(affine).mul(destination, destination));
}

void recordInverses(JomlRecorder& recorder)
{
    const Matrix4f view                  = viewMatrix();
    const Matrix4f projection            = projectionMatrix();
    const Matrix4f affine                = affineMatrix();
    const Matrix4f model                 = modelMatrix(149.2F, 0.25F, -0.5F, 0.3F, 0.2F, 0.1F);
    const Matrix4f inverseViewProjection = copyOf(projection).mul(view).invert();
    Matrix4f       destination;
    recorder.matrix("mat.invertIdentity", 'E', Matrix4f().invert());
    recorder.matrix("mat.invertTranslation", 'E', translationMatrix().invert());
    recorder.matrix("mat.invertOrthonormal", 'E', view.invert(destination));
    recorder.matrix("mat.invertAffine", 'E', copyOf(affine).invert());
    recorder.matrix("mat.invertAffineModel", 'T', copyOf(model).invert());
    recorder.matrix("mat.invertPerspective", 'T', projection.invert(destination));
    recorder.matrix("mat.invertAffineExplicit", 'E', copyOf(view).invertAffine());
    recorder.matrix("mat.transposeGeneric", 'T', copyOf(inverseViewProjection).transpose());
    recorder.matrix("mat.transposeIdentity", 'E', Matrix4f().transpose());
    recorder.matrix("mat.transposeInto", 'E', affine.transpose(destination));
}

void recordSceneAndTexture(JomlRecorder& recorder)
{
    // Scene.applyRocketRotation and getRocketTransformMatrix.
    Matrix4f previous;
    previous.rotateY(0.3F).rotateX(-0.1F);
    Matrix4f rotation;
    rotation.identity().rotateY(0.8F).rotateX(-0.4F);
    recorder.matrix("mat.rocketRotation", 'T', rotation);
    const Matrix4f inversePrevious = Matrix4f().set(previous).invert();
    recorder.matrix("mat.rocketInversePrevious", 'T', inversePrevious);
    const Matrix4f incremental = Matrix4f().set(rotation).mul(inversePrevious);
    recorder.matrix("mat.rocketIncremental", 'T', incremental);
    const Vector3f pivot(7.46F, 0.0F, 0.0F);
    Matrix4f       rocketTransform;
    rocketTransform.identity()
        .translate(pivot)
        .mul(incremental)
        .translate(-pivot.x, -pivot.y, -pivot.z);
    recorder.matrix("mat.rocketTransform", 'T', rocketTransform);
    recorder.matrix(
        "mat.rocketModel", 'T',
        Matrix4f().set(rocketTransform).mul(modelMatrix(149.2F, 0.25F, -0.5F, 0.3F, 0.2F, 0.1F)));

    // TextureTransform.getTransformMatrix: centre (0.5, 0.5), rotation 0.6, scale (2, 0.5), offset
    // (0.1, -0.2).
    Matrix4f legacy;
    legacy.identity()
        .translate(-0.5F, -0.5F, 0.0F)
        .rotate(0.6F, 0.0F, 0.0F, 1.0F)
        .translate(0.5F, 0.5F, 0.0F)
        .scale(2.0F, 0.5F, 1.0F)
        .translate(0.1F, -0.2F, 0.0F);
    recorder.matrix("mat.textureLegacy", 'T', legacy);
    Matrix4f flip;
    flip.identity().translate(1.0F, 1.0F, 0.0F).scale(-1.0F, -1.0F, 1.0F);
    recorder.matrix("mat.textureFlip", 'E', flip);
    Matrix4f texture;
    texture.set(flip).mul(legacy).mul(flip);
    recorder.matrix("mat.texture", 'T', texture);
    Matrix4f halfTurn;
    halfTurn.identity()
        .translate(0.5F, 0.5F, 0.0F)
        .rotate(JomlMath::kPi, 0.0F, 0.0F, 1.0F)
        .translate(-0.5F, -0.5F, 0.0F);
    recorder.matrix("mat.textureHalfTurn", 'T', halfTurn);
    recorder.matrix("mat.textureFromBottom", 'T', texture.mul(halfTurn));
}

void recordRotations(JomlRecorder& recorder)
{
    const Matrix4f projection  = projectionMatrix();
    const Matrix4f affine      = affineMatrix();
    const Matrix4f translation = translationMatrix();
    const Vector3f axis        = Vector3f(0.1F, 0.2F, 0.7F).normalize();
    const auto     rightAngle  = static_cast<float>(MathUtil::javaToRadians(90.0));
    const auto     minusRight  = static_cast<float>(MathUtil::javaToRadians(-90.0));
    recorder.matrix("mat.rotation", 'T', Matrix4f().rotate(0.9F, axis.x, axis.y, axis.z));
    recorder.matrix("mat.rotationX", 'T', Matrix4f().rotate(0.9F, -1.0F, 0.0F, 0.0F));
    recorder.matrix("mat.rotationY", 'T', Matrix4f().rotate(0.9F, 0.0F, 1.0F, 0.0F));
    recorder.matrix("mat.rotationZ", 'T', Matrix4f().rotate(0.9F, 0.0F, 0.0F, -1.0F));
    recorder.matrix("mat.rotateTranslation", 'T',
                    copyOf(translation).rotate(0.9F, axis.x, axis.y, axis.z));
    recorder.matrix("mat.rotateTranslationZ", 'T',
                    copyOf(translation).rotate(0.9F, 0.0F, 0.0F, 1.0F));
    recorder.matrix("mat.rotateAffine", 'T', copyOf(affine).rotate(0.9F, axis.x, axis.y, axis.z));
    recorder.matrix("mat.rotateAffineZ", 'T', copyOf(affine).rotate(rightAngle, 0.0F, 0.0F, 1.0F));
    recorder.matrix("mat.rotateAffineY", 'T', copyOf(affine).rotate(rightAngle, 0.0F, 1.0F, 0.0F));
    recorder.matrix("mat.rotateAffineX", 'T', copyOf(affine).rotate(minusRight, 1.0F, 0.0F, 0.0F));
    recorder.matrix("mat.rotateGeneric", 'T',
                    copyOf(projection).rotate(0.9F, axis.x, axis.y, axis.z));
    recorder.matrix("mat.rotateGenericZ", 'T', copyOf(projection).rotate(0.9F, 0.0F, 0.0F, 1.0F));
    recorder.matrix("mat.rotateXGeneric", 'T', copyOf(projection).rotateX(0.4F));
    recorder.matrix("mat.rotateYGeneric", 'T', copyOf(projection).rotateY(0.4F));
    recorder.matrix("mat.rotateZGeneric", 'T', copyOf(projection).rotateZ(0.4F));
    recorder.matrix("mat.rotateXTranslation", 'T', copyOf(translation).rotateX(0.4F));
    recorder.matrix("mat.rotateYTranslation", 'T', copyOf(translation).rotateY(0.4F));
    recorder.matrix("mat.rotateZTranslation", 'T', copyOf(translation).rotateZ(0.4F));
    Matrix4f destination;
    recorder.matrix("mat.rotateXInto", 'T', affine.rotateX(0.4F, destination));
    recorder.matrix(
        "mat.rotationTowards", 'E',
        Matrix4f().rotationTowards(Vector3f(0.3F, -0.4F, 0.8F), Vector3f(0.0F, 1.0F, 0.0F)));
    recorder.matrix(
        "mat.rotationTowardsGeneral", 'E',
        copyOf(affine).rotationTowards(Vector3f(-0.2F, 0.9F, 0.1F), Vector3f(0.0F, 0.0F, 1.0F)));
}

void recordScalesAndProjections(JomlRecorder& recorder)
{
    const Matrix4f view       = viewMatrix();
    const Matrix4f projection = projectionMatrix();
    const Matrix4f affine     = affineMatrix();
    recorder.matrix("mat.scaling", 'E', Matrix4f().scale(2.0F, 3.0F, 4.0F));
    recorder.matrix("mat.scalingOnes", 'E', Matrix4f().scale(-1.0F, 1.0F, -1.0F));
    recorder.matrix("mat.scaleUniform", 'E', copyOf(view).scale(20.0F));
    recorder.matrix("mat.scaleOnes", 'E', copyOf(view).scale(1.0F, -1.0F, 1.0F));
    recorder.matrix("mat.scaleGeneric", 'T', copyOf(projection).scale(0.5F, 2.0F, 3.0F));
    recorder.matrix("mat.translateGeneric", 'E', copyOf(view).translate(-7.46F, 0.25F, 3.0F));
    Matrix4f destination;
    recorder.matrix("mat.translateInto", 'E', view.translate(1.0F, 2.0F, 3.0F, destination));
    recorder.matrix("mat.translatePerspective", 'T',
                    copyOf(projection).translate(0.5F, -1.0F, 2.0F));
    recorder.matrix("mat.setTranslation", 'E',
                    copyOf(view).setTranslation(Vector3f(1.0F, 2.0F, 3.0F)));

    const Vector3f eye(-3.0F, 4.5F, 12.0F);
    const Vector3f center(1.0F, 0.5F, -2.0F);
    const Vector3f up(0.0F, 1.0F, 0.0F);
    recorder.matrix("mat.lookAtGeneric", 'E', copyOf(affine).lookAt(eye, center, up));
    recorder.matrix("mat.lookAtPerspective", 'T', copyOf(projection).lookAt(eye, center, up));
    recorder.matrix("mat.ortho", 'E', Matrix4f().ortho(-3.5F, 4.25F, -2.0F, 2.5F, 0.1F, 300.0F));
    recorder.matrix("mat.orthoZeroToOne", 'E',
                    Matrix4f().ortho(-3.5F, 4.25F, -2.0F, 2.5F, 0.1F, 300.0F, true));
    recorder.matrix("mat.orthoGeneric", 'E',
                    copyOf(affine).ortho(-3.5F, 4.25F, -2.0F, 2.5F, 0.1F, 300.0F));
    recorder.matrix("mat.orthoGenericZeroToOne", 'E',
                    copyOf(affine).ortho(-3.5F, 4.25F, -2.0F, 2.5F, 0.1F, 300.0F, true));

    recorder.matrix("mat.setIdentity", 'E',
                    Matrix4f().set({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}));
    recorder.matrix("mat.setTranslationShape", 'E',
                    Matrix4f().set({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1}));
    recorder.matrix("mat.setAffineShape", 'E',
                    Matrix4f().set({2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1}));
    recorder.matrix("mat.setPerspectiveShape", 'E',
                    Matrix4f().set({2, 0, 0, 0, 0, 3, 0, 0, 0, 0, -1.5F, -1, 0, 0, -0.2F, 0}));
    recorder.matrix("mat.setGeneral", 'E',
                    Matrix4f().set({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}));
}

void recordVectorTransforms(JomlRecorder& recorder)
{
    const Matrix4f identity;
    const Matrix4f model          = modelMatrix(149.2F, 0.25F, -0.5F, 0.3F, 0.2F, 0.1F);
    const Matrix4f view           = viewMatrix();
    const Matrix4f projection     = projectionMatrix();
    const Matrix4f affine         = affineMatrix();
    const Matrix4f translation    = translationMatrix();
    const Matrix4f viewProjection = copyOf(projection).mul(view);
    const Vector3f p(0.37F, -1.25F, 2.5F);
    Vector3f       v;
    recorder.vector("mat.transformPositionModel", 'T', model.transformPosition(v.set(p)));
    recorder.vector("mat.transformPositionAffine", 'E', affine.transformPosition(v.set(p)));
    recorder.vector("mat.transformPositionTranslation", 'E',
                    translation.transformPosition(v.set(p)));
    recorder.vector("mat.transformPositionIdentity", 'E', identity.transformPosition(v.set(p)));
    Vector3f destination;
    recorder.vector("mat.transformPositionInto", 'E', affine.transformPosition(p, destination));
    recorder.vector("mat.transformDirectionModel", 'T', model.transformDirection(v.set(p)));
    recorder.vector("mat.transformDirectionAffine", 'E', affine.transformDirection(v.set(p)));
    recorder.vector("mat.transformProjectGeneric", 'T', viewProjection.transformProject(v.set(p)));
    recorder.vector("mat.transformProjectAffine", 'E', affine.transformProject(v.set(p)));
    recorder.vector("mat.transformProjectTranslation", 'E', translation.transformProject(v.set(p)));
    recorder.vector("mat.transformProjectIdentity", 'E', identity.transformProject(v.set(p)));
}

void recordPicking(JomlRecorder& recorder)
{
    const Matrix4f identity;
    const Matrix4f view                  = viewMatrix();
    const Matrix4f projection            = projectionMatrix();
    const Matrix4f affine                = affineMatrix();
    const Matrix4f translation           = translationMatrix();
    const Matrix4f inverseViewProjection = copyOf(projection).mul(view).invert();
    // CameraController.unprojectToCoIPlane at (300, 140) in 800 x 400.
    const float ndcX  = (2.0F * 300.0F / 800.0F) - 1.0F;
    const float ndcY  = 1.0F - (2.0F * 140.0F / 400.0F);
    Vector4f    nearH = Vector4f(ndcX, ndcY, -1.0F, 1.0F);
    inverseViewProjection.transform(nearH);
    recorder.vector4("mat.transformNear", 'T', nearH);
    recorder.vector4("mat.transformNearDivided", 'T', nearH.div(nearH.w));
    Vector4f v4;
    recorder.vector4("mat.transformAffine", 'E',
                     affine.transform(v4.set(0.37F, -1.25F, 2.5F, 0.5F)));
    recorder.vector4("mat.transformTranslation", 'E',
                     translation.transform(v4.set(0.37F, -1.25F, 2.5F, 0.5F)));
    recorder.vector4("mat.transformIdentity", 'E',
                     identity.transform(v4.set(0.37F, -1.25F, 2.5F, 0.5F)));
    Vector4f destination;
    recorder.vector4("mat.transformInto", 'E',
                     affine.transform(Vector4f(0.37F, -1.25F, 2.5F, 0.5F), destination));
    // DefaultRaycaster.update at (300, 140) in 800 x 400.
    Matrix4f inverseProjection;
    projection.invert(inverseProjection);
    Vector4f eyeCoords(ndcX, ndcY, -1.0F, 1.0F);
    inverseProjection.transform(eyeCoords);
    eyeCoords.z = -1.0F;
    eyeCoords.w = 0.0F;
    Matrix4f inverseView;
    view.invert(inverseView);
    Vector4f worldCoords = eyeCoords;
    inverseView.transform(worldCoords);
    recorder.vector4("mat.rayWorld", 'T', worldCoords);
}

void recordAxesAndNormals(JomlRecorder& recorder)
{
    const Matrix4f model  = modelMatrix(149.2F, 0.25F, -0.5F, 0.3F, 0.2F, 0.1F);
    const Matrix4f view   = viewMatrix();
    const Matrix4f affine = affineMatrix();
    Vector3f       v;
    recorder.vector("mat.positiveXOrthonormal", 'E', view.positiveX(v));
    recorder.vector("mat.positiveYOrthonormal", 'E', view.positiveY(v));
    recorder.vector("mat.positiveZOrthonormal", 'E', view.positiveZ(v));
    recorder.vector("mat.positiveXGeneric", 'E', affine.positiveX(v));
    recorder.vector("mat.positiveYGeneric", 'E', affine.positiveY(v));
    recorder.vector("mat.positiveZGeneric", 'E', affine.positiveZ(v));
    recorder.vector("mat.positiveXModel", 'T', model.positiveX(v));
    Matrix3f normal;
    recorder.matrix3("mat.normalOrthonormal", 'E', view.normal(normal));
    recorder.matrix3("mat.normalAffine", 'E', affine.normal(normal));
    recorder.matrix3("mat.normalModel", 'T', model.normal(normal));
}

}  // namespace

TEST(JomlProbe, MathAsJoml)
{
    JomlRecorder recorder;
    recordMath(recorder);
    expectSameAsProbe(recorder, "math.");
}

TEST(JomlProbe, VectorsAsJoml)
{
    JomlRecorder recorder;
    recordVectorArithmetic(recorder);
    recordVectorRotations(recorder);
    expectSameAsProbe(recorder, "vec");
}

TEST(JomlProbe, MatricesAsJoml)
{
    JomlRecorder recorder;
    recordMatrixBasics(recorder);
    recordProducts(recorder);
    recordInverses(recorder);
    recordSceneAndTexture(recorder);
    recordRotations(recorder);
    recordScalesAndProjections(recorder);
    recordVectorTransforms(recorder);
    recordPicking(recorder);
    recordAxesAndNormals(recorder);
    expectSameAsProbe(recorder, "mat.");
}

}  // namespace QtRocket
