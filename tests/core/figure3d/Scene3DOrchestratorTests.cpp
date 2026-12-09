#include "QtRocket/figure3d/Scene3DOrchestrator.h"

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

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/LightVisualizer.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

// Scene3DOrchestrator: the CPU half of OpenRocket's Scene3DOrchestrator, the design view's camera,
// settings, lights, rotation, controller, input and objects made and tied together as create()
// and its constructor make them, with its fit, resize and frame rules, and a click's pick.

namespace QtRocket
{
namespace
{

constexpr Uuid kPart{0, 1};
constexpr Uuid kMount{0, 2};

/// What a pick picked: the object's index and the component it selects (both nothing for no pick).
using Picked = std::pair<std::optional<std::size_t>, std::optional<Uuid>>;

/// pickedOf(@p pick).
[[nodiscard]] Picked pickedOf(const std::optional<ScenePicker::Pick>& pick)
{
    if (!pick.has_value())
    {
        return {};
    }
    return {pick->objectIndex, pick->componentId};
}

/// A vertex at (@p x, @p y, 0).
[[nodiscard]] MeshVertex vertexAt(float x, float y) noexcept
{
    MeshVertex vertex;
    vertex.position = Vector3f(x, y, 0.0F);
    return vertex;
}

/// A square of 2 x 2 world units in the plane z = 0, centred on (0, 0, 0).
[[nodiscard]] std::shared_ptr<const Mesh> squareMesh()
{
    return std::make_shared<const Mesh>(
        std::vector<MeshVertex>{vertexAt(-1.0F, -1.0F), vertexAt(1.0F, -1.0F), vertexAt(1.0F, 1.0F),
                                vertexAt(-1.0F, 1.0F)},
        std::vector<std::uint32_t>{0, 1, 2, 0, 2, 3});
}

/// A component's part of the square at (@p x, 0, 0), as the snapshot makes one (unrotated).
[[nodiscard]] SceneObject squareAt(const Uuid& component, float x)
{
    Matrix4f model;
    model.translate(x, 0.0F, 0.0F);
    return SceneObject::componentPart(component, ComponentAppearanceRole::PRIMARY, squareMesh(),
                                      model, Material3D{}, MaterialSubject{});
}

/// The motor of the mount @p mount, the square at (@p x, 0, 0).
[[nodiscard]] SceneObject motorAt(const Uuid& mount, float x)
{
    Matrix4f model;
    model.translate(x, 0.0F, 0.0F);
    return SceneObject::motorInstance(mount, Test::motorA8(), squareMesh(), model, Material3D{},
                                      MaterialSubject{});
}

/// The Alpha III of TestRockets in a document of its own.
class AlphaDocument
{
public:
    AlphaDocument() : m_document{std::move(Test::TestEstesAlphaIII().rocket)} { }

    [[nodiscard]] OpenRocketDocument& document() noexcept { return m_document; }
    [[nodiscard]] Rocket&             rocket() noexcept { return m_document.getRocket(); }

private:
    OpenRocketDocument m_document;
};

// create(): the viewport, the design view's camera (FOV 10 degrees, the framebuffer's aspect,
// clipping 0.1 to 100, a free centre of interest) in the side view, its centre half way along the
// rocket (initialize()), one directional light, no rotation, no object.
TEST(Scene3DOrchestrator, MakesTheDesignViewsCamera)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 1000, 500);

    EXPECT_EQ(view.getViewport(), ViewportDimensions(800, 400, 1000, 500));
    const Camera& camera = view.getCamera();
    EXPECT_EQ(camera.getFieldOfView(), static_cast<float>(MathUtil::javaToRadians(10.0)));
    EXPECT_EQ(camera.getAspectRatio(), 2.0F);
    EXPECT_EQ(camera.getAngleX(), 0.0F);
    EXPECT_EQ(camera.getAngleY(), 0.0F);
    EXPECT_EQ(camera.getCenterOfInterest(),
              Vector3f(static_cast<float>(alpha.rocket().getLength() / 2.0 * 20.0), 0.0F, 0.0F));
    EXPECT_EQ(view.getLightModel().getLights().size(), 1U);
    EXPECT_EQ(view.getLightModel().getLight(0), LightModel::designViewLight());
    EXPECT_EQ(view.getRocketRotation().getYaw(), 0.0F);
    EXPECT_TRUE(view.getObjects().empty());
    EXPECT_TRUE(view.getCameraController().isZoomFitting());

    // A free centre of interest: setCenterOfInterest() moves it.
    view.getCamera().setCenterOfInterest(Vector3f(1.0F, 2.0F, 3.0F));
    EXPECT_EQ(view.getCamera().getCenterOfInterest(), Vector3f(1.0F, 2.0F, 3.0F));
}

// The design's 3D settings over the application's (Figure3DPreferences.applyDefaults()): the
// document's "Rotate rocket when dragging" and light visualizers win.
TEST(Scene3DOrchestrator, TakesTheDesignsSettingsOverTheApplications)
{
    AlphaDocument alpha;
    alpha.document().getDocumentPreferences().putBoolean(
        DocumentPreferences::kPref3DRotateRocketOnDrag, false);
    alpha.document().getDocumentPreferences().putBoolean(
        DocumentPreferences::kPref3DLightVisualizersVisible, true);
    InMemoryPreferences preferences;
    preferences.putBoolean(PreferenceKeys::kOpenglRotateRocketOnDrag, true);

    const Scene3DOrchestrator view(alpha.rocket(), preferences, 800, 400, 800, 400);
    EXPECT_FALSE(view.getRenderingConfiguration().getVisualEffects().isRotateRocketOnDrag());
    EXPECT_TRUE(view.getRenderingConfiguration().getVisualEffects().areLightVisualizersVisible());
    // The scene's light manager reads the setting at its creation.
    EXPECT_TRUE(view.getLightModel().areVisualizersVisible());
    EXPECT_TRUE(view.getLightModel().hasVisualizer(0));
}

// A rocket of no document takes the application's settings alone (Java throws there).
TEST(Scene3DOrchestrator, ARocketOfNoDocumentTakesTheApplicationsSettings)
{
    QtRocket::Test::TestEstesAlphaIII alpha;
    ASSERT_EQ(alpha.rocket->getDocument(), nullptr);
    InMemoryPreferences preferences;
    preferences.putBoolean(PreferenceKeys::kOpenglRotateRocketOnDrag, false);

    const Scene3DOrchestrator view(*alpha.rocket, preferences, 800, 400, 800, 400);
    EXPECT_FALSE(view.getRenderingConfiguration().getVisualEffects().isRotateRocketOnDrag());
}

// resize(): the viewport and the camera's aspect, and a fit again only while the camera fits: a
// zoom of the user's survives a resize.
TEST(Scene3DOrchestrator, AResizeFitsAgainOnlyWhileFitting)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    view.focusOnRocket();
    view.update();
    const float wide = view.getCamera().getDistance();

    view.resize(400, 400, 400, 400);
    EXPECT_EQ(view.getViewport(), ViewportDimensions(400, 400, 400, 400));
    EXPECT_EQ(view.getCamera().getAspectRatio(), 1.0F);
    const float square = view.getCamera().getDistance();
    EXPECT_GT(square, wide);
    EXPECT_EQ(view.getCameraController().getFocusedDistance(), square);

    view.getCameraController().setZoomScale(1.5);
    const float zoomed = view.getCamera().getDistance();
    view.resize(800, 400, 800, 400);
    EXPECT_EQ(view.getCamera().getAspectRatio(), 2.0F);
    EXPECT_EQ(view.getCamera().getDistance(), zoomed);
    EXPECT_FALSE(view.getCameraController().isZoomFitting());
}

// getDisplayScale(): framebuffer pixels per window pixel, 1 for a window of no height.
TEST(Scene3DOrchestrator, TheDisplayScaleIsTheFramebufferOverTheWindow)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 1000, 500);
    EXPECT_EQ(view.getDisplayScale(), 1.25F);
    view.resize(800, 0, 1000, 0);
    EXPECT_EQ(view.getDisplayScale(), 1.0F);
}

// update() is a frame: a pan moves the camera's centre at once, its view matrix only then.
TEST(Scene3DOrchestrator, AFrameUpdatesTheCamerasView)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    view.focusOnRocket();
    view.update();
    const Matrix4f before = view.getCamera().getViewMatrix();
    view.getCameraController().handlePan(40.0F, 0.0F, 800, 400);
    EXPECT_EQ(view.getCamera().getViewMatrix(), before);
    view.update();
    EXPECT_NE(view.getCamera().getViewMatrix(), before);
    const Matrix4f after = view.getCamera().getViewMatrix();
    view.update();
    EXPECT_EQ(view.getCamera().getViewMatrix(), after);
}

/// The rocket transform of @p view's rotation premultiplied into @p model (Java's
/// applyRocketRotationToRocketObjects() of one object).
[[nodiscard]] Matrix4f rotated(const Scene3DOrchestrator& view, const Matrix4f& model)
{
    Matrix4f result = model;
    view.getRocketRotation().applyRocketTransformTo(result);
    return result;
}

// replaceRocketObjects(): the rocket objects and origin axes go, the visualizer parts stay, the
// new objects come after them, turned by the rocket's rotation.
TEST(Scene3DOrchestrator, ReplacingTheRocketObjectsKeepsTheVisualizersAndTurnsTheNewObjects)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    view.focusOnRocket();
    view.update();
    view.addObject(
        SceneObject::lightVisualizer(squareMesh(), Vector3f(1.0F, 2.0F, 3.0F), Material3D{}, true));
    view.replaceRocketObjects({squareAt(kPart, 1.0F), motorAt(kMount, 2.0F),
                               SceneObject::originAxis(squareMesh(), Material3D{}, true)});
    ASSERT_EQ(view.getObjects().size(), 4U);
    EXPECT_FALSE(view.getObjects()[0].isRocketObject());

    view.getInput().drag(
        30.0F, 10.0F, SceneInput::dragModeOf(SceneInput::Button::LEFT, false, false, false), true);
    ASSERT_NE(view.getRocketRotation().getYaw(), 0.0F);
    const SceneObject fresh = squareAt(kPart, 3.0F);
    view.replaceRocketObjects({fresh});
    ASSERT_EQ(view.getObjects().size(), 2U);
    EXPECT_FALSE(view.getObjects()[0].isRocketObject());
    EXPECT_EQ(view.getObjects()[1].getComponentId(), kPart);
    EXPECT_EQ(view.getObjects()[1].getModelMatrix(), rotated(view, fresh.getModelMatrix()));
    // The visualizer part does not turn with the rocket.
    EXPECT_EQ(view.getObjects()[0].getModelMatrix().m30(), 1.0F);
}

/// The largest difference between the entries of @p a and @p b.
[[nodiscard]] float largestDifference(const Matrix4f& a, const Matrix4f& b) noexcept
{
    float largest = 0.0F;
    for (std::size_t i = 0; i < a.data().size(); ++i)
    {
        largest = std::max(largest, std::abs(a.data().at(i) - b.data().at(i)));
    }
    return largest;
}

// Zoom to fit: the rotation reset with the objects turned back, the side view, the fit.
TEST(Scene3DOrchestrator, ZoomToFitTurnsTheRocketBack)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    const SceneObject         part = squareAt(kPart, 4.0F);
    view.replaceRocketObjects({part});
    view.focusOnRocket();
    view.update();
    view.getInput().drag(
        60.0F, 20.0F, SceneInput::dragModeOf(SceneInput::Button::LEFT, false, false, false), true);
    view.getCameraController().handleOrbit(20.0F, 10.0F);
    ASSERT_GT(largestDifference(view.getObjects()[0].getModelMatrix(), part.getModelMatrix()),
              0.1F);

    view.resetViewAndFocusOnRocket();
    EXPECT_EQ(view.getRocketRotation().getYaw(), 0.0F);
    EXPECT_EQ(view.getRocketRotation().getRoll(), 0.0F);
    EXPECT_EQ(view.getCamera().getAngleX(), 0.0F);
    EXPECT_EQ(view.getCamera().getAngleY(), 0.0F);
    EXPECT_TRUE(view.getCameraController().isZoomFitting());
    EXPECT_LT(largestDifference(view.getObjects()[0].getModelMatrix(), part.getModelMatrix()),
              1e-5F);
}

// pick(): the nearest selectable object under the window point, through the framebuffer, and the
// component it selects (a motor's mount).
TEST(Scene3DOrchestrator, AClickPicksTheNearestObjectAndItsComponent)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 1000, 500);
    view.focusOnRocket();
    view.update();
    const float centre = view.getCamera().getCenterOfInterest().x;
    SceneObject motor  = motorAt(kMount, centre);
    motor.getModelMatrix().translate(0.0F, 0.0F, 0.5F);
    view.replaceRocketObjects({squareAt(kPart, centre), motor});

    const std::optional<ScenePicker::Pick> pick = view.pick(400, 200);
    EXPECT_EQ(pickedOf(pick), (Picked{1U, kMount}));
    const ScenePicker picker(view.getObjects());
    EXPECT_EQ(pick, picker.pick(view.rayAt(400, 200)));
    EXPECT_EQ(view.pick(5, 5), std::nullopt);
}

// The camera's changes place the light's visualizer again while the visualizers show (the
// constructor's camera listener), and never while they are hidden.
TEST(Scene3DOrchestrator, CameraChangesPlaceTheVisualizersWhileTheyShow)
{
    std::size_t               moved = 0;
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    static_cast<void>(view.getLightModel().visualizerMoved().connect(
        [&moved](std::size_t /*index*/) { ++moved; }));
    view.focusOnRocket();
    EXPECT_EQ(moved, 0U);

    view.getLightModel().setVisualizersVisible(true);
    moved = 0;
    view.focusOnRocket();
    EXPECT_EQ(moved, 1U);
    view.getCameraController().handleOrbit(5.0F, 0.0F);
    EXPECT_EQ(moved, 2U);
}

// ---- the lights' visualizers (Milestone 6 run 4, O2)

/// The ids of @p objects, in their order.
[[nodiscard]] std::vector<Uuid> idsOf(std::span<const SceneObject> objects)
{
    std::vector<Uuid> ids;
    for (const SceneObject& object : objects)
    {
        ids.push_back(object.getId());
    }
    return ids;
}

/// The model matrices of the objects of @p view whose ids are @p ids, in that order (none for an
/// id the view does not have).
[[nodiscard]] std::vector<std::array<float, 16>> matricesOf(const Scene3DOrchestrator& view,
                                                            const std::vector<Uuid>&   ids)
{
    std::vector<std::array<float, 16>> matrices;
    for (const Uuid& id : ids)
    {
        for (const SceneObject& object : view.getObjects())
        {
            if (object.getId() == id)
            {
                matrices.push_back(object.getModelMatrix().data());
            }
        }
    }
    return matrices;
}

/// Where a new visualizer of @p view's light @p index would place its parts now: from the light
/// anchor of @p rocket's bounds turned with the rocket and the camera's eye.
[[nodiscard]] std::vector<std::array<float, 16>> placedNow(const Scene3DOrchestrator& view,
                                                           const Rocket& rocket, std::size_t index)
{
    std::vector<std::array<float, 16>> matrices;
    for (const SceneObject& part : LightVisualizer::createVisualsForLight(
             view.getLightModel().getLight(index),
             LightVisualizer::lightAnchorOf(rocket.getBoundingBox(), view.getRocketRotation()),
             view.getCamera().getPosition()))
    {
        matrices.push_back(part.getModelMatrix().data());
    }
    return matrices;
}

// With "Show light visualizers" on, the design view's light has its visualizer from the start
// (Scene's constructor): its 13 parts are the scene's first objects, placed with the camera as the
// builder made it.
TEST(Scene3DOrchestrator, MakesTheLightsVisualizerWhenTheSettingsShowIt)
{
    AlphaDocument             alpha;
    const InMemoryPreferences hidden;
    const Scene3DOrchestrator plain(alpha.rocket(), hidden, 800, 400, 800, 400);
    EXPECT_TRUE(plain.getObjects().empty());
    EXPECT_TRUE(plain.lightVisualizerParts(0).empty());

    InMemoryPreferences preferences;
    View3DPreferences::setLightVisualizersVisible(preferences, true);
    const Scene3DOrchestrator view(alpha.rocket(), preferences, 800, 400, 800, 400);
    ASSERT_EQ(view.getObjects().size(), LightVisualizer::kDirectionalParts);
    const std::vector<Uuid> parts = view.lightVisualizerParts(0);
    EXPECT_EQ(parts, idsOf(view.getObjects()));
    EXPECT_TRUE(view.getObjects()[LightVisualizer::kSunPart].isSelectable());
    EXPECT_EQ(view.lightVisualizerParts(1), std::vector<Uuid>{});
}

// The parts follow the camera (the constructor's camera listener) and the light drag in place:
// their ids stay, their matrices are a new visualizer's of the moment. A rocket drag does not
// move them (Java refreshes them on the camera's and the light's changes only).
TEST(Scene3DOrchestrator, TheVisualizersPartsFollowTheCameraAndTheLightWithTheirIds)
{
    AlphaDocument       alpha;
    InMemoryPreferences preferences;
    View3DPreferences::setLightVisualizersVisible(preferences, true);
    Scene3DOrchestrator     view(alpha.rocket(), preferences, 800, 400, 800, 400);
    const std::vector<Uuid> parts = view.lightVisualizerParts(0);
    ASSERT_EQ(parts.size(), LightVisualizer::kDirectionalParts);

    // The fit tells the listener before the camera's next update(): the eye of the last update,
    // as in Java.
    view.focusOnRocket();
    EXPECT_EQ(view.lightVisualizerParts(0), parts);
    EXPECT_EQ(matricesOf(view, parts), placedNow(view, alpha.rocket(), 0));
    view.update();

    // The right button's drag turns the light.
    const std::vector<std::array<float, 16>> before = matricesOf(view, parts);
    view.getInput().drag(40.0F, -25.0F,
                         SceneInput::dragModeOf(SceneInput::Button::RIGHT, false, false, false),
                         true);
    EXPECT_EQ(view.lightVisualizerParts(0), parts);
    EXPECT_NE(matricesOf(view, parts), before);
    EXPECT_EQ(matricesOf(view, parts), placedNow(view, alpha.rocket(), 0));

    // A rocket drag: the parts stay where they are, until the camera changes.
    const std::vector<std::array<float, 16>> placed = matricesOf(view, parts);
    view.getInput().drag(
        30.0F, 10.0F, SceneInput::dragModeOf(SceneInput::Button::LEFT, false, false, false), true);
    ASSERT_NE(view.getRocketRotation().getYaw(), 0.0F);
    EXPECT_EQ(matricesOf(view, parts), placed);
    view.getCameraController().handleOrbit(5.0F, 0.0F);
    EXPECT_EQ(matricesOf(view, parts), placedNow(view, alpha.rocket(), 0));
    EXPECT_NE(matricesOf(view, parts), placed);
}

// Hidden: the parts leave the scene; shown again: new parts (new ids). A rebuild of the rocket's
// objects keeps them, their ids and their order.
TEST(Scene3DOrchestrator, TheVisualizersComeAndGoWithTheSettingAndSurviveRebuilds)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    view.replaceRocketObjects({squareAt(kPart, 1.0F)});
    view.getLightModel().setVisualizersVisible(true);
    const std::vector<Uuid> parts = view.lightVisualizerParts(0);
    ASSERT_EQ(parts.size(), LightVisualizer::kDirectionalParts);
    ASSERT_EQ(view.getObjects().size(), 1 + LightVisualizer::kDirectionalParts);
    // Appended after the objects there were (Scene.addObjects()).
    EXPECT_EQ(view.getObjects()[1].getId(), parts.front());

    view.replaceRocketObjects({squareAt(kPart, 2.0F), motorAt(kMount, 3.0F)});
    ASSERT_EQ(view.getObjects().size(), 2 + LightVisualizer::kDirectionalParts);
    EXPECT_EQ(view.lightVisualizerParts(0), parts);
    const std::vector<Uuid> ids = idsOf(view.getObjects());
    EXPECT_TRUE(std::equal(parts.begin(), parts.end(), ids.begin()));

    view.getLightModel().setVisualizersVisible(false);
    EXPECT_EQ(view.getObjects().size(), 2U);
    EXPECT_TRUE(view.lightVisualizerParts(0).empty());
    view.getLightModel().setVisualizersVisible(true);
    const std::vector<Uuid> again = view.lightVisualizerParts(0);
    ASSERT_EQ(again.size(), LightVisualizer::kDirectionalParts);
    EXPECT_NE(again.front(), parts.front());
    EXPECT_EQ(view.getObjects().size(), 2 + LightVisualizer::kDirectionalParts);
}

// A light replaced, added or removed takes its parts along: a point light's two at its position,
// a removed light's gone, the others' kept with their ids.
TEST(Scene3DOrchestrator, ReplacedAddedAndRemovedLightsTakeTheirPartsAlong)
{
    AlphaDocument       alpha;
    InMemoryPreferences preferences;
    View3DPreferences::setLightVisualizersVisible(preferences, true);
    Scene3DOrchestrator     view(alpha.rocket(), preferences, 800, 400, 800, 400);
    const std::vector<Uuid> sun = view.lightVisualizerParts(0);
    ASSERT_EQ(sun.size(), LightVisualizer::kDirectionalParts);

    LightModel& lights = view.getLightModel();
    ASSERT_TRUE(lights.addLight(Light::point(Vector3f(1.0F, 2.0F, 3.0F), Vector3f(1.0F)), true));
    const std::vector<Uuid> point = view.lightVisualizerParts(1);
    ASSERT_EQ(point.size(), LightVisualizer::kPointParts);
    EXPECT_EQ(view.lightVisualizerParts(0), sun);
    EXPECT_EQ(view.getObjects().size(), LightVisualizer::kDirectionalParts + 2);
    EXPECT_EQ(matricesOf(view, point), placedNow(view, alpha.rocket(), 1));

    // The point light replaced by one elsewhere: a new visualizer there.
    Light moved = lights.getLight(1);
    moved.setPosition(-1.0F, 0.0F, 4.0F);
    lights.setLight(moved, 1);
    const std::vector<Uuid> replaced = view.lightVisualizerParts(1);
    ASSERT_EQ(replaced.size(), LightVisualizer::kPointParts);
    EXPECT_NE(replaced, point);
    EXPECT_EQ(matricesOf(view, replaced), placedNow(view, alpha.rocket(), 1));
    EXPECT_EQ(matricesOf(view, point).size(), 0U);

    // The directional light removed: the point light's parts are light 0's now.
    ASSERT_TRUE(lights.removeLight(0));
    EXPECT_EQ(view.lightVisualizerParts(0), replaced);
    EXPECT_EQ(view.getObjects().size(), LightVisualizer::kPointParts);
    EXPECT_EQ(matricesOf(view, sun).size(), 0U);
}

// removeObject(): the object of an id taken out, the others in their order; false for an id the
// scene does not have.
TEST(Scene3DOrchestrator, RemoveObjectTakesOneObjectOut)
{
    AlphaDocument             alpha;
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       view(alpha.rocket(), preferences, 800, 400, 800, 400);
    view.replaceRocketObjects(
        {squareAt(kPart, 1.0F), motorAt(kMount, 2.0F), squareAt(kPart, 3.0F)});
    const std::vector<Uuid> ids = idsOf(view.getObjects());
    EXPECT_TRUE(view.removeObject(ids[1]));
    EXPECT_EQ(idsOf(view.getObjects()), (std::vector<Uuid>{ids[0], ids[2]}));
    EXPECT_FALSE(view.removeObject(ids[1]));
    EXPECT_EQ(view.getObjects().size(), 2U);
}

}  // namespace
}  // namespace QtRocket
