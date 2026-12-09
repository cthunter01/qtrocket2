// The CPU part of the shadow map (ShadowPassState, OpenRocket's ShadowPass without GL): the map's
// size by the frame's size, the quality and the largest map; shadows on and off; prepare()'s
// decision (no light, no caster, a map kept while nothing it depends on changed, drawn again when
// something did); and the light-space matrix of a hand-made scene, computed by hand here (the
// light straight down, a cube of side 2): ShadowPass.buildLightSpaceMatrix()'s box, padding,
// planes and texel snapping. OpenRocket has no JUnit test of ShadowPass; the GL half is
// ShadowPassOpenGlTests.cpp's (gui.opengl).

#include "QtRocket/figure3d/ShadowPassState.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

using Step = ShadowPassState::Step;

/// The tolerance of a matrix value computed in float against one computed by hand.
constexpr float kMatrixTolerance = 1.0e-6F;

/// A cube of side 2 about the origin (its bounds (-1, -1, -1) to (1, 1, 1)).
[[nodiscard]] std::shared_ptr<const Mesh> cubeMesh()
{
    std::vector<MeshVertex> vertices;
    for (const float x : {-1.0F, 1.0F})
    {
        for (const float y : {-1.0F, 1.0F})
        {
            for (const float z : {-1.0F, 1.0F})
            {
                MeshVertex vertex;
                vertex.position = Vector3f(x, y, z);
                vertices.push_back(vertex);
            }
        }
    }
    return std::make_shared<const Mesh>(std::move(vertices), std::vector<std::uint32_t>{0, 1, 2});
}

/// A scene of shadow casters and other objects, its plan and its light.
class ShadowScene
{
public:
    /// A cube of the body tube's, its model matrix @p model.
    void addCube(const Matrix4f& model)
    {
        m_objects.push_back(SceneObject::componentPart(m_tube, ComponentAppearanceRole::PRIMARY,
                                                       m_cube, model,
                                                       Material3DFactory::createFrom(m_tube)));
    }

    /// A cube on top (a light visualizer's part: casts no shadow).
    void addCubeOnTop()
    {
        const Material3D material(Vector3f{1.0F, 1.0F, 0.0F});
        m_objects.push_back(SceneObject::lightVisualizer(m_cube, Vector3f{}, material, true));
    }

    [[nodiscard]] std::vector<SceneObject>& objects() noexcept { return m_objects; }
    [[nodiscard]] RenderingConfiguration&   config() noexcept { return m_config; }

    /// The frame's plan, shadows on.
    [[nodiscard]] FramePlan plan()
    {
        m_config.getQuality().setShadowsEnabled(true);
        return FramePlan::create(m_objects, m_selection, m_config, FramePlan::Frame{},
                                 m_preferences, m_cache);
    }

private:
    BodyTube                    m_tube;
    std::shared_ptr<const Mesh> m_cube = cubeMesh();
    std::vector<SceneObject>    m_objects;
    RenderingConfiguration      m_config;
    SceneSelection              m_selection;
    InMemoryPreferences         m_preferences;
    UnfinishedMaterialCache     m_cache;
};

/// The design view's light, alone.
[[nodiscard]] std::vector<Light> designViewLights()
{
    return {Light::directional(-0.5F, -1.0F, -0.5F)};
}

/// The point @p p through @p matrix (w = 1), divided by w.
[[nodiscard]] Vector3f clipOf(const Matrix4f& matrix, const Vector3f& p)
{
    Vector3f result = p;
    matrix.transformProject(result);
    return result;
}

/// Whether @p matrix holds the eight corners of a cube of side 2 at @p centre inside its clip box.
[[nodiscard]] ::testing::AssertionResult holdsTheCube(const Matrix4f& matrix,
                                                      const Vector3f& centre)
{
    for (const float x : {-1.0F, 1.0F})
    {
        for (const float y : {-1.0F, 1.0F})
        {
            for (const float z : {-1.0F, 1.0F})
            {
                const Vector3f corner(centre.x + x, centre.y + y, centre.z + z);
                const Vector3f clip = clipOf(matrix, corner);
                if (std::abs(clip.x) >= 1.0F || std::abs(clip.y) >= 1.0F ||
                    std::abs(clip.z) >= 1.0F)
                {
                    return ::testing::AssertionFailure()
                           << "the corner (" << corner.x << ", " << corner.y << ", " << corner.z
                           << ") is at (" << clip.x << ", " << clip.y << ", " << clip.z << ")";
                }
            }
        }
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p actual's sixteen values are @p expected's (column by column), within
/// kMatrixTolerance.
[[nodiscard]] ::testing::AssertionResult matrixNear(const Matrix4f&              actual,
                                                    const std::array<float, 16>& expected)
{
    for (std::size_t index = 0; index < expected.size(); ++index)
    {
        if (std::abs(actual.data().at(index) - expected.at(index)) > kMatrixTolerance)
        {
            return ::testing::AssertionFailure()
                   << "value " << index << " is " << actual.data().at(index) << ", not "
                   << expected.at(index);
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(ShadowPassState, TheMapIsTheFramesLargerSideScaledAndClamped)
{
    // updateShadowMapSize(): at least 1024 pixels.
    EXPECT_EQ(ShadowPassState::shadowMapSizeFor(320, 160, 0.6F, 4096), 1024);
    EXPECT_EQ(ShadowPassState::shadowMapSizeFor(10, 1500, 1.4F, 4096), 2100);
    // At most the largest map: a GPU that shares the system's memory has 2048.
    EXPECT_EQ(ShadowPassState::shadowMapSizeFor(1500, 10, 1.4F, 2048), 2048);
    EXPECT_EQ(ShadowPassState::shadowMapSizeFor(5000, 100, 1.0F, 4096), 4096);
    // (int) narrows toward zero: 1708 * 0.6f is 1024.8 (rounded, 1025).
    EXPECT_EQ(ShadowPassState::shadowMapSizeFor(1708, 1, 0.6F, 4096), 1024);
    EXPECT_EQ(ShadowPassState::shadowMapSizeFor(1709, 1, 0.6F, 4096), 1025);
}

TEST(ShadowPassState, TheQualitysResolutionScale)
{
    EXPECT_EQ(ShadowPassState::resolutionScaleOf(RenderQuality::LOW), 0.6F);
    EXPECT_EQ(ShadowPassState::resolutionScaleOf(RenderQuality::MEDIUM), 1.0F);
    EXPECT_EQ(ShadowPassState::resolutionScaleOf(RenderQuality::HIGH), 1.4F);
    EXPECT_THROW(
        static_cast<void>(ShadowPassState::resolutionScaleOf(static_cast<RenderQuality>(3))),
        BugError);
}

TEST(ShadowPassState, ANewStateHasNoMapAtTheScaleOne)
{
    const ShadowPassState state(2000, 1000, 4096);
    EXPECT_EQ(state.maxShadowMapSize(), 4096);
    EXPECT_EQ(state.shadowMapSize(), 2000);
    EXPECT_FALSE(state.quality().has_value());
    EXPECT_EQ(state.resolutionScale(), 1.0F);
    EXPECT_TRUE(state.isEnabled());
    EXPECT_FALSE(state.hasShadowMap());
    EXPECT_EQ(state.castingLightIndex(), SceneLightingUniforms::kNoShadowLight);
    EXPECT_EQ(state.activeLightDirection(), Vector3f());
    EXPECT_EQ(state.lightSpaceMatrix(), Matrix4f());
    EXPECT_TRUE(state.isShadowMapDirty());
    EXPECT_FALSE(state.shadowMap().has_value());
}

TEST(ShadowPassState, TheQualityAndTheFramesSizeSayWhenTheMapIsMadeAgain)
{
    ShadowPassState state(2000, 1000, 4096);
    // LOW: 1200 pixels, a new map.
    EXPECT_TRUE(state.setQuality(RenderQuality::LOW));
    EXPECT_EQ(state.quality(), RenderQuality::LOW);
    EXPECT_EQ(state.resolutionScale(), 0.6F);
    EXPECT_EQ(state.shadowMapSize(), 1200);
    // The same quality again: nothing.
    EXPECT_FALSE(state.setQuality(RenderQuality::LOW));
    // HIGH: 2800.
    EXPECT_TRUE(state.setQuality(RenderQuality::HIGH));
    EXPECT_EQ(state.shadowMapSize(), 2800);
    // A frame of the same size, then a smaller one, then one whose map is the same size.
    EXPECT_FALSE(state.resize(2000, 1000));
    EXPECT_TRUE(state.resize(1000, 800));
    EXPECT_EQ(state.shadowMapSize(), 1400);
    EXPECT_FALSE(state.resize(800, 1000));
    EXPECT_EQ(state.shadowMapSize(), 1400);

    // A constrained GPU's map stays at 2048.
    ShadowPassState constrained(2000, 1000, 2048);
    EXPECT_EQ(constrained.shadowMapSize(), 2000);
    EXPECT_TRUE(constrained.setQuality(RenderQuality::HIGH));
    EXPECT_EQ(constrained.shadowMapSize(), 2048);
    // MEDIUM makes the map dirty though its size did not change.
    ShadowPassState medium(1000, 500, 4096);
    medium.markDrawn();
    EXPECT_FALSE(medium.isShadowMapDirty());
    EXPECT_FALSE(medium.setQuality(RenderQuality::MEDIUM));
    EXPECT_TRUE(medium.isShadowMapDirty());
}

TEST(ShadowPassState, NoShadowWhenOffWithoutADirectionalLightOrWithoutACaster)
{
    ShadowScene scene;
    scene.addCube(Matrix4f{});
    const FramePlan          plan   = scene.plan();
    const std::vector<Light> lights = designViewLights();

    ShadowPassState state(320, 160, 4096);
    state.setEnabled(false);
    EXPECT_FALSE(state.isEnabled());
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::NONE);
    EXPECT_FALSE(state.hasShadowMap());

    // On, a point light alone.
    state.setEnabled(true);
    const std::vector<Light> pointLight{Light::point(Vector3f(0.0F, 10.0F, 0.0F), Vector3f(1.0F))};
    EXPECT_EQ(state.prepare(plan, scene.objects(), pointLight), Step::NONE);
    EXPECT_EQ(state.castingLightIndex(), SceneLightingUniforms::kNoShadowLight);

    // The point light first: the directional light second casts.
    const std::vector<Light> both{pointLight.front(), lights.front()};
    EXPECT_EQ(state.prepare(plan, scene.objects(), both), Step::DRAW);
    EXPECT_EQ(state.castingLightIndex(), 1);
    EXPECT_EQ(state.activeLightDirection(), lights.front().getDirection());

    // Objects on top cast no shadow.
    ShadowScene onTop;
    onTop.addCubeOnTop();
    const FramePlan onTopPlan = onTop.plan();
    ASSERT_FALSE(onTopPlan.objects().front().shadowCaster);
    EXPECT_EQ(state.prepare(onTopPlan, onTop.objects(), lights), Step::NONE);
    EXPECT_FALSE(state.hasShadowMap());
    EXPECT_EQ(state.lightSpaceMatrix(), Matrix4f());
    EXPECT_TRUE(state.isShadowMapDirty());
}

TEST(ShadowPassState, KeepsTheMapWhileNothingItDependsOnChanges)
{
    ShadowScene scene;
    scene.addCube(Matrix4f{});
    scene.addCubeOnTop();
    const std::vector<Light> lights = designViewLights();
    ShadowPassState          state(320, 160, 4096);
    ASSERT_FALSE(state.setQuality(RenderQuality::LOW));

    FramePlan plan = scene.plan();
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::DRAW);
    EXPECT_TRUE(state.hasShadowMap());
    // Not drawn yet (a draw that failed): drawn again.
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::DRAW);
    state.markDrawn();
    EXPECT_FALSE(state.isShadowMapDirty());
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::KEEP);
    EXPECT_TRUE(state.hasShadowMap());

    // The caster turned: drawn again, then kept.
    scene.objects().front().getModelMatrix().rotateX(0.5F);
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::DRAW);
    state.markDrawn();
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::KEEP);

    // An object on top moved: not a caster, but its model matrix is not in the signature.
    scene.objects().back().getModelMatrix().translate(1.0F, 0.0F, 0.0F);
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::KEEP);
    // Its opacity is.
    scene.objects().back().getMaterial().setOpacity(0.5F);
    EXPECT_EQ(state.prepare(plan, scene.objects(), lights), Step::DRAW);
    state.markDrawn();

    // The light turned.
    std::vector<Light> turned = lights;
    turned.front().setDirection(-1.0F, -1.0F, 0.0F);
    EXPECT_EQ(state.prepare(plan, scene.objects(), turned), Step::DRAW);
    state.markDrawn();
    EXPECT_EQ(state.prepare(plan, scene.objects(), turned), Step::KEEP);

    // A new quality marks it dirty; so do shadows turned off and on.
    EXPECT_FALSE(state.setQuality(RenderQuality::HIGH));
    EXPECT_TRUE(state.isShadowMapDirty());
    EXPECT_EQ(state.prepare(plan, scene.objects(), turned), Step::DRAW);
    state.markDrawn();
    state.setEnabled(false);
    state.setEnabled(true);
    EXPECT_EQ(state.prepare(plan, scene.objects(), turned), Step::DRAW);
    state.markDrawn();

    // The scene built again (new objects, new ids).
    ShadowScene rebuilt;
    rebuilt.addCube(Matrix4f{}.rotateX(0.5F));
    rebuilt.addCubeOnTop();
    plan = rebuilt.plan();
    EXPECT_EQ(state.prepare(plan, rebuilt.objects(), turned), Step::DRAW);
}

TEST(ShadowPassState, TellsTheLightingOfTheMap)
{
    ShadowScene scene;
    scene.addCube(Matrix4f{});
    const FramePlan          plan   = scene.plan();
    const std::vector<Light> lights = designViewLights();
    ShadowPassState          state(320, 160, 4096);
    ASSERT_EQ(state.prepare(plan, scene.objects(), lights), Step::DRAW);
    const std::optional<SceneLightingUniforms::ShadowMap> map = state.shadowMap();
    ASSERT_TRUE(map.has_value());
    EXPECT_EQ(map.value_or(SceneLightingUniforms::ShadowMap{}),
              (SceneLightingUniforms::ShadowMap{.castingLightIndex = 0, .strength = 0.68F}));
    state.setEnabled(false);
    EXPECT_FALSE(state.shadowMap().has_value());
}

TEST(ShadowPassState, PrepareRefusesAPlanOfOtherObjects)
{
    ShadowScene scene;
    scene.addCube(Matrix4f{});
    const FramePlan plan = scene.plan();
    ShadowScene     other;
    other.addCube(Matrix4f{});
    ShadowPassState state(320, 160, 4096);
    EXPECT_THROW(static_cast<void>(state.prepare(plan, other.objects(), designViewLights())),
                 BugError);
}

TEST(ShadowPassState, FitsTheLightsBoxToTheCastersFromAbove)
{
    // The light straight down: its up vector is +z (the direction within 0.99 of +y), at 28 world
    // units above the cube's centre (its radius sqrt(3) + 18 is less). In the light's view a world
    // point p is (-p.x, p.z, p.y - 28): the box spans 2 in x and y (6 at least, padded by 1.5 on
    // each side: 9), 2 in z (padded by 6: the planes 21 and max(21 + 24, 35) = 45).
    ShadowScene scene;
    scene.addCube(Matrix4f{});
    const FramePlan               plan   = scene.plan();
    const std::optional<Matrix4f> matrix = ShadowPassState::fitLightSpaceMatrix(
        plan, scene.objects(), Vector3f(0.0F, -1.0F, 0.0F), 1024);
    ASSERT_TRUE(matrix.has_value());
    const Matrix4f lightSpace = matrix.value_or(Matrix4f{});
    // clip x = 2/9 * (-p.x), clip y = 2/9 * p.z, clip z = -1/12 * (p.y - 28) - 66/24.
    constexpr float kScale = 2.0F / 9.0F;
    EXPECT_TRUE(matrixNear(
        lightSpace, {-kScale, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, -1.0F / 12.0F, 0.0F, 0.0F, kScale, 0.0F,
                     0.0F, 0.0F, 0.0F, (28.0F / 12.0F) - (66.0F / 24.0F), 1.0F}));
    EXPECT_TRUE(holdsTheCube(lightSpace, Vector3f()));
}

/// The three cubes of the snapping test: their box in the light's view is not centred on the
/// light's target (the centre of their world box, (4, 2.5, 1.5)).
constexpr std::array<Vector3f, 3> kSnappedCubes{
    Vector3f(0.0F, 0.0F, 0.0F), Vector3f(8.0F, 2.0F, 0.0F), Vector3f(1.0F, 5.0F, 3.0F)};

/// The view of the design view's light looking at @p target from 28 world units away (the
/// casters' radius plus 18 is less), +y up: JOML's lookAt() as the core has it.
[[nodiscard]] Matrix4f designLightView(const Vector3f& target)
{
    Vector3f eye;
    eye.set(designViewLights().front().getDirection()).mul(-28.0F).add(target);
    Matrix4f view;
    view.identity().lookAt(eye, target, Vector3f(0.0F, 1.0F, 0.0F));
    return view;
}

/// The centre of the box of kSnappedCubes' corners in @p view's x (@p axis 0) or y (1).
[[nodiscard]] float viewBoxCentre(const Matrix4f& view, int axis)
{
    float low  = 1.0e9F;
    float high = -1.0e9F;
    for (const Vector3f& centre : kSnappedCubes)
    {
        for (const float x : {-1.0F, 1.0F})
        {
            for (const float y : {-1.0F, 1.0F})
            {
                for (const float z : {-1.0F, 1.0F})
                {
                    Vector3f corner(centre.x + x, centre.y + y, centre.z + z);
                    view.transformPosition(corner);
                    const float value = axis == 0 ? corner.x : corner.y;
                    low               = std::min(low, value);
                    high              = std::max(high, value);
                }
            }
        }
    }
    return (low + high) * 0.5F;
}

/// Whether the box of @p lightSpace (the view @p view, then an orthographic box) has its centre
/// in @p axis (0: x, 1: y) on the texel grid of a map of @p size pixels, moved from the casters'
/// own centre by less than half a texel but moved.
[[nodiscard]] ::testing::AssertionResult snappedToTexels(const Matrix4f& lightSpace,
                                                         const Matrix4f& view, int axis, int size)
{
    Matrix4f inverseView;
    view.invert(inverseView);
    Matrix4f box;
    lightSpace.mul(inverseView, box);
    // clip = scale * v + translation, zero at the box's centre.
    const float scale       = axis == 0 ? box.m00() : box.m11();
    const float translation = axis == 0 ? box.m30() : box.m31();
    const float centre      = -translation / scale;
    const float texel       = 2.0F / scale / static_cast<float>(size);
    const float texels      = centre / texel;
    const float unsnapped   = viewBoxCentre(view, axis);
    if (std::abs(texels - std::round(texels)) > 1.0e-3F)
    {
        return ::testing::AssertionFailure() << "the centre is at " << texels << " texels";
    }
    if (std::abs(centre - unsnapped) > (0.5F * texel) + 1.0e-6F ||
        std::abs(centre - unsnapped) < 1.0e-4F)
    {
        return ::testing::AssertionFailure() << "the centre " << centre << " was snapped from "
                                             << unsnapped << " (a texel is " << texel << ")";
    }
    return ::testing::AssertionSuccess();
}

/// Whether the fit of @p plan (of @p objects, kSnappedCubes) for a map of @p size pixels snaps its
/// box's centre in x and y to the map's texels as seen through @p view, and holds every cube.
[[nodiscard]] ::testing::AssertionResult snappedFitOf(const FramePlan&             plan,
                                                      std::span<const SceneObject> objects,
                                                      const Matrix4f& view, int size)
{
    const std::optional<Matrix4f> matrix = ShadowPassState::fitLightSpaceMatrix(
        plan, objects, designViewLights().front().getDirection(), size);
    if (!matrix.has_value())
    {
        return ::testing::AssertionFailure() << "no fit";
    }
    for (const int axis : {0, 1})
    {
        if (::testing::AssertionResult snapped = snappedToTexels(*matrix, view, axis, size);
            !snapped)
        {
            return snapped << " (axis " << axis << ")";
        }
    }
    for (const Vector3f& centre : kSnappedCubes)
    {
        ::testing::AssertionResult holds = holdsTheCube(*matrix, centre);
        if (!holds)
        {
            return holds << " (a map of " << size << " pixels)";
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(ShadowPassState, SnapsTheBoxsCentreToTheMapsTexels)
{
    ShadowScene scene;
    for (const Vector3f& centre : kSnappedCubes)
    {
        scene.addCube(Matrix4f{}.translation(centre.x, centre.y, centre.z));
    }
    const FramePlan plan = scene.plan();
    const Matrix4f  view = designLightView(Vector3f(4.0F, 2.5F, 1.5F));
    EXPECT_TRUE(snappedFitOf(plan, scene.objects(), view, 1024));
    EXPECT_TRUE(snappedFitOf(plan, scene.objects(), view, 2048));
}

TEST(ShadowPassState, HoldsEveryCasterUnderTheDesignViewsLight)
{
    // Two cubes apart, the design view's oblique light: every corner of each inside the box.
    ShadowScene scene;
    scene.addCube(Matrix4f{});
    scene.addCube(Matrix4f{}.translation(12.0F, 3.0F, -4.0F));
    const FramePlan               plan   = scene.plan();
    const std::optional<Matrix4f> matrix = ShadowPassState::fitLightSpaceMatrix(
        plan, scene.objects(), designViewLights().front().getDirection(), 1024);
    ASSERT_TRUE(matrix.has_value());
    const Matrix4f lightSpace = matrix.value_or(Matrix4f{});
    EXPECT_TRUE(holdsTheCube(lightSpace, Vector3f()));
    EXPECT_TRUE(holdsTheCube(lightSpace, Vector3f(12.0F, 3.0F, -4.0F)));
    // Without a caster, no box.
    ShadowScene onTop;
    onTop.addCubeOnTop();
    const FramePlan onTopPlan = onTop.plan();
    EXPECT_FALSE(ShadowPassState::fitLightSpaceMatrix(
                     onTopPlan, onTop.objects(), designViewLights().front().getDirection(), 1024)
                     .has_value());
}

}  // namespace
}  // namespace QtRocket
