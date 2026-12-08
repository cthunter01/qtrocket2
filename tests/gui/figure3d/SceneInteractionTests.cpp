#include "QtRocket/gui/figure3d/SceneInteraction.h"

#include <array>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QSignalSpy>
#include <QSize>
#include <QTimer>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/figure3d/View3DClick.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"
#include "SceneSynchronizerTestSupport.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "View3DMouse.h"
#include "figure/FigureMouse.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DSceneSupport.h"

// The 3D view's interaction (SceneInteraction: GLScenePanel's mouse, wheel and keys) through the
// surface of the tests' headless backend, as a platform delivers the events: each drag mode
// against the core's SceneInput driven by hand on a second scene of the design (the rules are
// SceneInput's, not the test's), the 5 pixel threshold, the wheel, F (KeyboardHandlerTest, adapted
// to Qt's auto-repeat), the pan mode, the clicks with what they pick, their counts and buttons,
// and the interaction mode the frames carry.

namespace QtRocket::Gui
{

namespace
{

using SceneInteractionTest = Gui::Test::GuiTest;
using DragMode             = SceneInput::DragMode;
using Gui::Test::clickAt;
using Gui::Test::dragAlong;
using Gui::Test::ExampleDesign;
using Gui::Test::HeadlessView3DSurface;
using Gui::Test::secondClickAt;
using Gui::Test::sendKey;
using Gui::Test::sendMouse;
using Gui::Test::sendWheel;
using Gui::Test::sendWheelAngle;
using Gui::Test::settleSceneEvents;
using Gui::Test::TestGuiServices;

/// The view's size in the tests (a few hundred pixels: the recorder's plans are cheap).
constexpr QSize kViewSize{400, 200};
/// The view's centre, over the rocket.
constexpr QPoint kCentre{200, 100};
/// A corner of the view, over nothing.
constexpr QPoint kCorner{3, 3};

/// Appends a line to @p text: @p name, then each of @p values (exactly: the shortest text that
/// reads back as the same float).
void appendLine(std::string& text, std::string_view name, std::span<const float> values)
{
    text += name;
    for (const float value : values)
    {
        text += std::format(" {}", value);
    }
    text += '\n';
}

/// What the user's input changes of @p scene, as text: the camera (its angles, distance, planes,
/// zoom limits, centre, offset, look-at target, eye and matrices), the controller's zoom, the
/// rocket's rotation (yaw, roll, transform, pivot), the marker, the main light, and the model
/// matrix of each object.
[[nodiscard]] std::string stateOf(const Scene3DOrchestrator& scene)
{
    const QtRocket::Test::SceneCameraValues values = QtRocket::Test::sceneCameraValuesOf(scene);
    std::string                             text;
    appendLine(text, "camera",
               std::array{values.angleX, values.angleY, values.distance, values.fov, values.aspect,
                          values.nearPlane, values.farPlane, values.minZoom, values.maxZoom});
    appendLine(text, "centre", values.centerOfInterest);
    appendLine(text, "offset", values.viewOffset);
    appendLine(text, "look-at", values.lookAt);
    appendLine(text, "eye", values.position);
    appendLine(text, "view", values.view);
    appendLine(text, "projection", values.projection);
    appendLine(text, "zoom",
               std::array{values.zoomScale, values.focusedDistance, values.fitting ? 1.0F : 0.0F});
    appendLine(text, "rocket", std::array{values.rocketYaw, values.rocketRoll});
    appendLine(text, "rocket transform", values.rocketTransform);
    appendLine(text, "pivot", values.pivot);
    appendLine(text, "marker", values.marker);
    appendLine(text, "light", values.light);
    for (const SceneObject& object : scene.getObjects())
    {
        appendLine(text, "object", object.getModelMatrix().data());
    }
    return text;
}

/// @p click as text (a failure message).
[[nodiscard]] std::string clickText(const View3DClick& click)
{
    return std::format(
        "button {} count {} modifiers {:#x} at {},{} global {},{} component {} "
        "object {}",
        static_cast<int>(click.button), click.clickCount, click.modifiers.toInt(),
        click.windowPosition.x(), click.windowPosition.y(), click.globalPosition.x(),
        click.globalPosition.y(), click.componentId ? click.componentId->toString() : "none",
        click.objectId ? click.objectId->toString() : "none");
}

/// The texts of @p clicks.
[[nodiscard]] std::vector<std::string> clickTexts(std::span<const View3DClick> clicks)
{
    std::vector<std::string> texts;
    for (const View3DClick& click : clicks)
    {
        texts.push_back(clickText(click));
    }
    return texts;
}

/// A live 3D view of "A simple model rocket" on the headless backend (rendering, its first frame
/// drawn), the clicks it hands on, and the reference: a second scene of the design made as the
/// view made its own (View3D::createScene(): an orchestrator of the same window and framebuffer
/// sizes, the view's objects as they were made, the fit, a frame's update()), which a test drives
/// through the core's SceneInput by hand. The view's interaction must leave the view's scene as
/// SceneInput leaves the reference.
class LiveView
{
public:
    LiveView()
      : m_design(ExampleDesign::kSimpleModelRocket),
        m_view(m_design.document(), m_services.services(), nullptr)
    {
        m_view.resize(kViewSize);
        m_view.startRendering();
        settleSceneEvents();
        const Scene3DOrchestrator* const scene = m_view.orchestrator();
        QTROCKET_ASSERT(scene != nullptr && m_view.surface() != nullptr);
        const ViewportDimensions&          viewport = scene->getViewport();
        const std::span<const SceneObject> objects  = scene->getObjects();
        m_reference                                 = std::make_unique<Scene3DOrchestrator>(
            m_design.document().getRocket(), m_services.preferences(), viewport.getWindowWidth(),
            viewport.getWindowHeight(), viewport.getFramebufferWidth(),
            viewport.getFramebufferHeight());
        m_reference->replaceRocketObjects(std::vector<SceneObject>(objects.begin(), objects.end()));
        m_reference->focusOnRocket();
        m_reference->update();
        QObject::connect(&m_view, &View3D::sceneClicked, &m_context,
                         [this](const View3DClick& click) { m_clicks.push_back(click); });
    }
    ~LiveView()                          = default;
    LiveView(const LiveView&)            = delete;
    LiveView& operator=(const LiveView&) = delete;
    LiveView(LiveView&&)                 = delete;
    LiveView& operator=(LiveView&&)      = delete;

    [[nodiscard]] TestGuiServices&     services() noexcept { return m_services; }
    [[nodiscard]] OpenRocketDocument&  document() const noexcept { return m_design.document(); }
    [[nodiscard]] View3D&              view() noexcept { return m_view; }
    [[nodiscard]] Scene3DOrchestrator& scene() noexcept { return *m_view.orchestrator(); }
    [[nodiscard]] QWidget&             surface() noexcept { return m_view.surface()->widget(); }
    [[nodiscard]] Scene3DOrchestrator& reference() noexcept { return *m_reference; }
    [[nodiscard]] SceneInput&          referenceInput() noexcept { return m_reference->getInput(); }
    [[nodiscard]] const SceneInteraction& interaction() const noexcept
    {
        return m_view.sceneInteraction();
    }
    /// The clicks the view handed on (View3D::sceneClicked()), in order.
    [[nodiscard]] const std::vector<View3DClick>& clicks() const noexcept { return m_clicks; }

    /// The view's scene and the reference's as text.
    [[nodiscard]] std::string viewState() { return stateOf(scene()); }
    [[nodiscard]] std::string referenceState() const { return stateOf(*m_reference); }

    /// The headless surface's last recorded frame, or null.
    [[nodiscard]] const HeadlessView3DSurface::RecordedFrame* lastFrame()
    {
        const auto* const surface = dynamic_cast<const HeadlessView3DSurface*>(m_view.surface());
        return surface != nullptr ? surface->lastFrame() : nullptr;
    }
    /// How many frames the headless surface recorded (0 without one).
    [[nodiscard]] int frameCount()
    {
        const auto* const surface = dynamic_cast<const HeadlessView3DSurface*>(m_view.surface());
        return surface != nullptr ? surface->frameCount() : 0;
    }
    /// Whether the last recorded frame carries the interaction mode (false without a frame, which
    /// fails the test).
    [[nodiscard]] bool lastFrameInteracts()
    {
        const HeadlessView3DSurface::RecordedFrame* const frame = lastFrame();
        if (frame == nullptr)
        {
            ADD_FAILURE() << "no frame recorded";
            return false;
        }
        return frame->plan.frame().interactionMode;
    }
    /// Whether the last recorded frame's plan drops the effects of an interaction (false without
    /// a frame, which fails the test).
    [[nodiscard]] bool lastFrameReducesEffects()
    {
        const HeadlessView3DSurface::RecordedFrame* const frame = lastFrame();
        if (frame == nullptr)
        {
            ADD_FAILURE() << "no frame recorded";
            return false;
        }
        return frame->plan.reducesInteractionEffects();
    }

    /// What the scene picks at @p point of the window (the orchestrator's pick()), as a click
    /// there would carry it: the component and the object.
    [[nodiscard]] std::pair<std::optional<Uuid>, std::optional<Uuid>> pickAt(QPoint point)
    {
        const std::optional<ScenePicker::Pick> pick = scene().pick(point.x(), point.y());
        if (!pick.has_value())
        {
            return {std::nullopt, std::nullopt};
        }
        return {pick->componentId, scene().getObjects()[pick->objectIndex].getId()};
    }

    /// "Rotate rocket when dragging" of the view's configuration and the reference's.
    void setRotateRocketOnDrag(bool rotate)
    {
        RenderingConfiguration* const config = m_view.renderingConfiguration();
        QTROCKET_ASSERT(config != nullptr);
        config->getVisualEffects().setRotateRocketOnDrag(rotate);
        config->notifyListeners();
        m_reference->getRenderingConfiguration().getVisualEffects().setRotateRocketOnDrag(rotate);
    }

private:
    TestGuiServices                      m_services;
    ExampleDesign                        m_design;
    View3D                               m_view;
    std::unique_ptr<Scene3DOrchestrator> m_reference;
    std::vector<View3DClick>             m_clicks;
    /// The clicks' connection's context, destroyed first.
    QObject m_context;
};

/// Expects the view's scene to be the reference's, and different from @p before (the input did
/// something).
void expectSameAsTheReference(LiveView& live, const std::string& before)
{
    const std::string actual = live.viewState();
    EXPECT_EQ(actual, live.referenceState());
    EXPECT_NE(actual, before);
}

/// The interaction's host without a scene (SceneInteraction::Host's double): it counts the calls.
class SceneLessHost final : public SceneInteraction::Host
{
public:
    [[nodiscard]] Scene3DOrchestrator* interactionScene() noexcept override { return nullptr; }
    [[nodiscard]] bool interactionPanMode() const noexcept override { return false; }
    void               interactionMoved() override { ++m_calls; }
    void               interactionModeChanged() override { ++m_calls; }
    void               interactionClicked(const View3DClick& /*click*/) override { ++m_calls; }

    /// How many times the interaction called the host.
    [[nodiscard]] int calls() const noexcept { return m_calls; }

private:
    int m_calls{0};
};

// ==================================================================================== drags

TEST_F(SceneInteractionTest, ALeftDragPastTheThresholdTurnsTheRocketAsSceneInputDoes)
{
    // CanvasMouseHandler.mouseDragged(): the moves within 5 pixels of the press drop their
    // movement; the first one beyond is the drag's first (dragJustStarted), by its difference from
    // the last point; "Rotate rocket when dragging" is on by default.
    LiveView          live;
    QWidget&          surface = live.surface();
    const std::string before  = live.viewState();
    ASSERT_EQ(before, live.referenceState());
    ASSERT_TRUE(live.view().renderingConfiguration()->getVisualEffects().isRotateRocketOnDrag());

    sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::LeftButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(2, 1), Qt::NoButton, Qt::LeftButton);
    // A squared distance of 25: not beyond the threshold.
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(3, 4), Qt::NoButton, Qt::LeftButton);
    EXPECT_FALSE(live.interaction().isDragging());
    EXPECT_EQ(live.viewState(), before);

    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(6, 3), Qt::NoButton, Qt::LeftButton);
    EXPECT_TRUE(live.interaction().isDragging());
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(20, 8), Qt::NoButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(35, 4), Qt::NoButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseButtonRelease, kCentre + QPoint(35, 4), Qt::LeftButton,
              Qt::NoButton);
    live.referenceInput().drag(3.0F, -1.0F, DragMode::ROTATE, true);
    live.referenceInput().drag(14.0F, 5.0F, DragMode::ROTATE, false);
    live.referenceInput().drag(15.0F, -4.0F, DragMode::ROTATE, false);

    expectSameAsTheReference(live, before);
    EXPECT_NE(live.scene().getRocketRotation().getYaw(), 0.0F);
    // A drag is no click, and it is over.
    EXPECT_TRUE(live.clicks().empty());
    EXPECT_FALSE(live.interaction().isDragging());
    EXPECT_FALSE(live.interaction().isInteracting());
}

TEST_F(SceneInteractionTest, ARotationDragTakesThePivotFromTheCameraAtItsFirstMove)
{
    // The drag's first move past the threshold is its newDrag (dragJustStarted): the unturned
    // rocket's pivot moves to the camera's centre, which the wheel moved toward the cursor without
    // the pivot.
    LiveView          live;
    const std::string before = live.viewState();
    sendWheel(live.surface(), QPoint(60, 100), 240);
    live.referenceInput().scroll(2.0F, 60, 100);
    const RocketRotation& rotation = live.scene().getRocketRotation();
    const Camera&         camera   = live.scene().getCamera();
    ASSERT_NE(rotation.getRocketRotationPivot().x, camera.getCenterOfInterest().x);

    const std::array<QPoint, 3> turn{kCentre, kCentre + QPoint(10, 0), kCentre + QPoint(30, 8)};
    dragAlong(live.surface(), turn, Qt::LeftButton);
    live.referenceInput().drag(10.0F, 0.0F, DragMode::ROTATE, true);
    live.referenceInput().drag(20.0F, 8.0F, DragMode::ROTATE, false);
    expectSameAsTheReference(live, before);
    EXPECT_EQ(rotation.getRocketRotationPivot().x, camera.getCenterOfInterest().x);
}

TEST_F(SceneInteractionTest, WithRotateRocketOffALeftDragOrbitsTheCamera)
{
    LiveView live;
    live.setRotateRocketOnDrag(false);
    const std::string           before = live.viewState();
    const std::array<QPoint, 3> path{kCentre, kCentre + QPoint(10, 0), kCentre + QPoint(25, -12)};
    dragAlong(live.surface(), path, Qt::LeftButton);
    live.referenceInput().drag(10.0F, 0.0F, DragMode::ROTATE, true);
    live.referenceInput().drag(15.0F, -12.0F, DragMode::ROTATE, false);

    expectSameAsTheReference(live, before);
    EXPECT_EQ(live.scene().getRocketRotation().getYaw(), 0.0F);
    EXPECT_NE(live.scene().getCamera().getAngleX(), 0.0F);
}

TEST_F(SceneInteractionTest, TheMiddleButtonControlAndThePanModePan)
{
    // updateDragMode(): the middle button, Control or the pan mode pan.
    LiveView                    live;
    const std::string           before = live.viewState();
    const std::array<QPoint, 3> middle{kCentre, kCentre + QPoint(10, 0), kCentre + QPoint(30, 20)};
    dragAlong(live.surface(), middle, Qt::MiddleButton);
    live.referenceInput().drag(10.0F, 0.0F, DragMode::PAN, true);
    live.referenceInput().drag(20.0F, 20.0F, DragMode::PAN, false);
    expectSameAsTheReference(live, before);

    const std::string           panned = live.viewState();
    const std::array<QPoint, 3> control{kCentre, kCentre + QPoint(0, 10),
                                        kCentre + QPoint(-15, 25)};
    dragAlong(live.surface(), control, Qt::LeftButton, Qt::ControlModifier);
    live.referenceInput().drag(0.0F, 10.0F, DragMode::PAN, true);
    live.referenceInput().drag(-15.0F, 15.0F, DragMode::PAN, false);
    expectSameAsTheReference(live, panned);

    const std::string pannedAgain = live.viewState();
    live.view().setPanModeEnabled(true);
    const std::array<QPoint, 3> panMode{kCentre, kCentre + QPoint(12, 0), kCentre + QPoint(12, -9)};
    dragAlong(live.surface(), panMode, Qt::LeftButton);
    live.referenceInput().drag(12.0F, 0.0F, DragMode::PAN, true);
    live.referenceInput().drag(0.0F, -9.0F, DragMode::PAN, false);
    expectSameAsTheReference(live, pannedAgain);

    // The rocket never turned, and a pan keeps the zoom.
    EXPECT_EQ(live.scene().getRocketRotation().getYaw(), 0.0F);
    EXPECT_EQ(live.scene().getRocketRotation().getRoll(), 0.0F);
    EXPECT_TRUE(live.view().isZoomFitting());
    EXPECT_TRUE(live.clicks().empty());
}

TEST_F(SceneInteractionTest, TheRightButtonAndAltTurnTheLightAlsoInPanMode)
{
    // updateDragMode(): the right button or Alt turn the light, before the pan.
    LiveView                    live;
    const std::string           before = live.viewState();
    const std::array<QPoint, 3> right{kCentre, kCentre + QPoint(8, 0), kCentre + QPoint(20, 6)};
    dragAlong(live.surface(), right, Qt::RightButton);
    live.referenceInput().drag(8.0F, 0.0F, DragMode::LIGHT, true);
    live.referenceInput().drag(12.0F, 6.0F, DragMode::LIGHT, false);
    expectSameAsTheReference(live, before);

    const std::string           turned = live.viewState();
    const std::array<QPoint, 2> alt{kCentre, kCentre + QPoint(-7, 9)};
    dragAlong(live.surface(), alt, Qt::LeftButton, Qt::AltModifier);
    live.referenceInput().drag(-7.0F, 9.0F, DragMode::LIGHT, true);
    expectSameAsTheReference(live, turned);

    const std::string turnedAgain = live.viewState();
    live.view().setPanModeEnabled(true);
    dragAlong(live.surface(), right, Qt::RightButton);
    const std::array<QPoint, 2> middleAlt{kCentre, kCentre + QPoint(0, -11)};
    dragAlong(live.surface(), middleAlt, Qt::MiddleButton, Qt::AltModifier);
    live.referenceInput().drag(8.0F, 0.0F, DragMode::LIGHT, true);
    live.referenceInput().drag(12.0F, 6.0F, DragMode::LIGHT, false);
    live.referenceInput().drag(0.0F, -11.0F, DragMode::LIGHT, true);
    expectSameAsTheReference(live, turnedAgain);

    // A right drag is no click.
    EXPECT_TRUE(live.clicks().empty());
}

TEST_F(SceneInteractionTest, AModifierPressedDuringADragChangesItsMode)
{
    // updateDragMode() at every move: the gesture's button with the move's modifiers.
    LiveView          live;
    QWidget&          surface = live.surface();
    const std::string before  = live.viewState();
    sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::LeftButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(10, 0), Qt::NoButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(20, 5), Qt::NoButton, Qt::LeftButton,
              Qt::ControlModifier);
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(30, 5), Qt::NoButton, Qt::LeftButton,
              Qt::AltModifier);
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(40, -5), Qt::NoButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseButtonRelease, kCentre + QPoint(40, -5), Qt::LeftButton,
              Qt::NoButton);
    live.referenceInput().drag(10.0F, 0.0F, DragMode::ROTATE, true);
    live.referenceInput().drag(10.0F, 5.0F, DragMode::PAN, false);
    live.referenceInput().drag(10.0F, 0.0F, DragMode::LIGHT, false);
    live.referenceInput().drag(10.0F, -10.0F, DragMode::ROTATE, false);
    expectSameAsTheReference(live, before);
}

// =================================================================================== clicks

TEST_F(SceneInteractionTest, AReleaseWithinTheThresholdIsAClickAtThePress)
{
    // mouseReleased(): no drag, so a click at the press's point (clickPoint = pressPoint), with
    // the release's modifiers and position.
    LiveView          live;
    QWidget&          surface = live.surface();
    const std::string before  = live.viewState();
    const QPoint      release = kCentre + QPoint(3, 4);
    sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::LeftButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseMove, release, Qt::NoButton, Qt::LeftButton);
    sendMouse(surface, QEvent::MouseButtonRelease, release, Qt::LeftButton, Qt::NoButton,
              Qt::ShiftModifier);
    EXPECT_EQ(live.viewState(), before);

    const auto [component, object] = live.pickAt(kCentre);
    const std::array expected{View3DClick{.button         = Qt::LeftButton,
                                          .clickCount     = 1,
                                          .modifiers      = Qt::ShiftModifier,
                                          .windowPosition = kCentre,
                                          .globalPosition = surface.mapToGlobal(release),
                                          .componentId    = component,
                                          .objectId       = object}};
    EXPECT_EQ(clickTexts(live.clicks()), clickTexts(expected));
}

TEST_F(SceneInteractionTest, AClickPicksTheComponentUnderTheMouseOrNothingAndSelectsNothing)
{
    // processClickInput(): the nearest selectable object under the press; the view hands the
    // click on and changes no selection (Milestone 6 run 4's click rules do: OpenRocket bugs 119
    // and 120).
    LiveView live;
    clickAt(live.surface(), kCentre);
    clickAt(live.surface(), kCorner, Qt::LeftButton);
    ASSERT_EQ(live.clicks().size(), 2U);

    const View3DClick& hit = live.clicks().front();
    ASSERT_TRUE(hit.componentId.has_value());
    const RocketComponent* const component =
        live.document().getRocket().findComponent(hit.componentId.value_or(Uuid()));
    ASSERT_NE(component, nullptr);
    EXPECT_EQ(component->getName(), "Body tube");
    EXPECT_EQ(std::pair(hit.componentId, hit.objectId), live.pickAt(kCentre));
    EXPECT_TRUE(hit.objectId.has_value());

    const View3DClick& miss = live.clicks().back();
    EXPECT_FALSE(miss.componentId.has_value());
    EXPECT_FALSE(miss.objectId.has_value());
    EXPECT_EQ(miss.windowPosition, kCorner);

    EXPECT_TRUE(live.view().selection().isEmpty());
    EXPECT_TRUE(live.view().highlightedComponents().empty());
}

TEST_F(SceneInteractionTest, ADoubleClickCountsTwoTheRightButtonClicksTheMiddleOneDoesNot)
{
    // O-M6-20: Qt's double click, as the 2D figure counts it; mouseReleased(): only the left and
    // the right button click.
    LiveView live;
    QWidget& surface = live.surface();
    clickAt(surface, kCentre);
    secondClickAt(surface, kCentre);
    clickAt(surface, kCentre, Qt::RightButton);
    secondClickAt(surface, kCentre, Qt::RightButton);
    clickAt(surface, kCentre, Qt::MiddleButton);
    secondClickAt(surface, kCentre, Qt::MiddleButton);
    clickAt(surface, kCentre, Qt::LeftButton, Qt::ControlModifier);

    const auto [component, object] = live.pickAt(kCentre);
    const QPoint      global       = surface.mapToGlobal(kCentre);
    const View3DClick left{.button         = Qt::LeftButton,
                           .clickCount     = 1,
                           .modifiers      = Qt::NoModifier,
                           .windowPosition = kCentre,
                           .globalPosition = global,
                           .componentId    = component,
                           .objectId       = object};
    View3DClick       leftDouble = left;
    leftDouble.clickCount        = 2;
    View3DClick right            = left;
    right.button                 = Qt::RightButton;
    View3DClick rightDouble      = right;
    rightDouble.clickCount       = 2;
    View3DClick control          = left;
    control.modifiers            = Qt::ControlModifier;
    const std::array expected{left, leftDouble, right, rightDouble, control};
    EXPECT_EQ(clickTexts(live.clicks()), clickTexts(expected));
}

TEST_F(SceneInteractionTest, TheContextMenuAndTheMouseGoNoFurther)
{
    // The surface's mouse and its context menu (the platform's right click) are the
    // interaction's: the popup comes from the click rules.
    LiveView          live;
    QWidget&          surface = live.surface();
    QContextMenuEvent menu(QContextMenuEvent::Mouse, kCentre, surface.mapToGlobal(kCentre));
    menu.ignore();
    QCoreApplication::sendEvent(&surface, &menu);
    EXPECT_TRUE(menu.isAccepted());
    EXPECT_TRUE(
        sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::LeftButton, Qt::LeftButton));
    EXPECT_TRUE(
        sendMouse(surface, QEvent::MouseButtonRelease, kCentre, Qt::LeftButton, Qt::NoButton));
    // A button Java does not track goes on.
    EXPECT_FALSE(
        sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::BackButton, Qt::BackButton));
    EXPECT_FALSE(
        sendMouse(surface, QEvent::MouseButtonRelease, kCentre, Qt::BackButton, Qt::NoButton));
    EXPECT_EQ(live.clicks().size(), 1U);
}

// ======================================================================= the wheel and keys

TEST_F(SceneInteractionTest, TheWheelMovesTowardTheCursorAsSceneInputDoes)
{
    // mouseWheelMoved(): -getWheelRotation() notches at the event's point; Qt's angle delta / 120,
    // fractional notches accepted (U-M6-2).
    LiveView          live;
    const QSignalSpy  zoomChanges(&live.view(), &View3D::zoomChanged);
    const std::string before = live.viewState();
    EXPECT_TRUE(sendWheel(live.surface(), QPoint(100, 60), 120));
    EXPECT_TRUE(sendWheel(live.surface(), QPoint(300, 150), -60));
    live.referenceInput().scroll(1.0F, 100, 60);
    live.referenceInput().scroll(-0.5F, 300, 150);
    expectSameAsTheReference(live, before);

    // The zoom model hears of it.
    EXPECT_EQ(zoomChanges.count(), 2);
    EXPECT_FALSE(live.view().isZoomFitting());
    EXPECT_EQ(live.view().zoomScale(), live.reference().getCameraController().getZoomScale());
    EXPECT_TRUE(live.clicks().empty());
}

TEST_F(SceneInteractionTest, AnAltWheelMovesAsTheWheelAndASidewaysScrollDoesNothing)
{
    // Java's getWheelRotation() is the wheel's whatever the modifiers; Qt's xcb and Windows
    // platforms report a vertical wheel turned with Alt held in angleDelta().x(). A sideways
    // scroll without Alt (or an event of no delta) is taken and changes nothing, nor starts the
    // interaction mode.
    LiveView          live;
    QWidget&          surface = live.surface();
    const QSignalSpy  zoomChanges(&live.view(), &View3D::zoomChanged);
    const std::string before = live.viewState();
    EXPECT_TRUE(sendWheelAngle(surface, QPoint(100, 60), QPoint(120, 0)));
    EXPECT_TRUE(sendWheelAngle(surface, QPoint(100, 60), QPoint(0, 0), Qt::AltModifier));
    EXPECT_EQ(live.viewState(), before);
    EXPECT_FALSE(live.interaction().isInteracting());
    EXPECT_FALSE(live.interaction().wheelInteractionEndTimer().isActive());
    EXPECT_EQ(zoomChanges.count(), 0);

    EXPECT_TRUE(sendWheelAngle(surface, QPoint(100, 60), QPoint(120, 0), Qt::AltModifier));
    EXPECT_TRUE(sendWheelAngle(surface, QPoint(300, 150), QPoint(-60, 0), Qt::AltModifier));
    live.referenceInput().scroll(1.0F, 100, 60);
    live.referenceInput().scroll(-0.5F, 300, 150);
    expectSameAsTheReference(live, before);
    EXPECT_TRUE(live.interaction().isWheelInteractionActive());
    EXPECT_EQ(zoomChanges.count(), 2);

    // With Alt held, a vertical delta is still the wheel's.
    const std::string altWheeled = live.viewState();
    EXPECT_TRUE(sendWheelAngle(surface, QPoint(200, 100), QPoint(0, 120), Qt::AltModifier));
    live.referenceInput().scroll(1.0F, 200, 100);
    expectSameAsTheReference(live, altWheeled);
}

TEST_F(SceneInteractionTest, FFitsTheCameraOncePerPressNeverOnAnAutoRepeat)
{
    // Port of KeyboardHandlerTest.autoRepeatDoesNotRearmSinglePressAction (OpenRocket's
    // swing/src/test/java/info/openrocket/swing/gui/figure3d/input/KeyboardHandlerTest.java),
    // adapted: Java's handler runs F's single-press action (focusOnRocket()) once per press, and a
    // repeated press (AWT's auto-repeat) does not re-arm it, only a release does; Qt marks a
    // held key's repeated events (X11 repeats a press and a release) as auto-repeat
    // (QKeyEvent::isAutoRepeat()), which the interaction ignores. Each invocation shows as the
    // camera fitted again after the wheel moved it away.
    LiveView live;
    QWidget& surface = live.surface();
    sendWheel(surface, kCentre, 240);
    live.referenceInput().scroll(2.0F, kCentre.x(), kCentre.y());
    ASSERT_FALSE(live.view().isZoomFitting());

    // The first press: one invocation.
    EXPECT_TRUE(sendKey(surface, QEvent::KeyPress, Qt::Key_F));
    live.referenceInput().focusOnRocket();
    EXPECT_TRUE(live.view().isZoomFitting());
    EXPECT_EQ(live.viewState(), live.referenceState());

    // The key held: its repeats are no new press.
    sendWheel(surface, kCentre, 240);
    live.referenceInput().scroll(2.0F, kCentre.x(), kCentre.y());
    sendKey(surface, QEvent::KeyPress, Qt::Key_F, true);
    sendKey(surface, QEvent::KeyRelease, Qt::Key_F, true);
    sendKey(surface, QEvent::KeyPress, Qt::Key_F, true);
    EXPECT_FALSE(live.view().isZoomFitting());
    EXPECT_EQ(live.viewState(), live.referenceState());

    // Released, pressed again: the second invocation.
    sendKey(surface, QEvent::KeyRelease, Qt::Key_F);
    EXPECT_FALSE(live.view().isZoomFitting());
    sendKey(surface, QEvent::KeyPress, Qt::Key_F, false, Qt::ShiftModifier);
    live.referenceInput().focusOnRocket();
    EXPECT_TRUE(live.view().isZoomFitting());
    EXPECT_EQ(live.viewState(), live.referenceState());

    // E and Shift+E are not ported (U-M6-2), and another key goes on.
    const std::string fitted = live.viewState();
    EXPECT_FALSE(sendKey(surface, QEvent::KeyPress, Qt::Key_E));
    EXPECT_FALSE(sendKey(surface, QEvent::KeyPress, Qt::Key_E, false, Qt::ShiftModifier));
    EXPECT_EQ(live.viewState(), fitted);
}

// ==================================================================== the interaction mode

TEST_F(SceneInteractionTest, TheInteractionModeLastsFromThePressToTheReleaseAndWhileTheWheelTurns)
{
    // GLScenePanel's cameraIsMoving: a tracked button down (dragInteractionActive) or the wheel
    // until its end timer (wheelInteractionActive); the frames carry it, and "Disable shadows and
    // post-processing during 3D interaction" drops the effects while it lasts.
    LiveView live;
    QWidget& surface = live.surface();
    View3DPreferences::setReduceEffectsDuringInteraction(live.services().preferences(), true);
    settleSceneEvents();
    EXPECT_FALSE(live.interaction().isInteracting());
    EXPECT_FALSE(live.lastFrameInteracts());
    EXPECT_FALSE(live.lastFrameReducesEffects());

    // A press: the interaction mode, even before a drag; a frame shows it.
    sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::LeftButton, Qt::LeftButton);
    EXPECT_TRUE(live.interaction().isDragInteractionActive());
    settleSceneEvents();
    EXPECT_TRUE(live.lastFrameInteracts());
    EXPECT_TRUE(live.lastFrameReducesEffects());
    sendMouse(surface, QEvent::MouseMove, kCentre + QPoint(20, 0), Qt::NoButton, Qt::LeftButton);
    settleSceneEvents();
    EXPECT_TRUE(live.lastFrameInteracts());
    // The release: a frame at the full settings.
    sendMouse(surface, QEvent::MouseButtonRelease, kCentre + QPoint(20, 0), Qt::LeftButton,
              Qt::NoButton);
    EXPECT_FALSE(live.interaction().isInteracting());
    settleSceneEvents();
    EXPECT_FALSE(live.lastFrameInteracts());
    EXPECT_FALSE(live.lastFrameReducesEffects());

    // The wheel: until its end timer expires (150 ms after the last wheel event; the test makes it
    // expire without waiting).
    const QTimer& timer = live.interaction().wheelInteractionEndTimer();
    EXPECT_TRUE(timer.isSingleShot());
    EXPECT_EQ(timer.interval(), SceneInteraction::kWheelInteractionIdleMilliseconds);
    EXPECT_EQ(SceneInteraction::kWheelInteractionIdleMilliseconds, 150);
    EXPECT_FALSE(timer.isActive());
    sendWheel(surface, kCentre, 120);
    EXPECT_TRUE(live.interaction().isWheelInteractionActive());
    EXPECT_TRUE(timer.isActive());
    settleSceneEvents();
    EXPECT_TRUE(live.lastFrameInteracts());
    sendWheel(surface, kCentre, 120);
    EXPECT_TRUE(timer.isActive());
    const int frames = live.frameCount();
    live.view().sceneInteraction().endWheelInteraction();
    EXPECT_FALSE(timer.isActive());
    EXPECT_FALSE(live.interaction().isInteracting());
    settleSceneEvents();
    EXPECT_EQ(live.frameCount(), frames + 1);
    EXPECT_FALSE(live.lastFrameInteracts());

    // A press during the wheel's interaction keeps the mode until the release.
    sendWheel(surface, kCentre, 120);
    sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::RightButton, Qt::RightButton);
    live.view().sceneInteraction().endWheelInteraction();
    EXPECT_TRUE(live.interaction().isInteracting());
    sendMouse(surface, QEvent::MouseButtonRelease, kCentre, Qt::RightButton, Qt::NoButton);
    EXPECT_FALSE(live.interaction().isInteracting());
}

TEST_F(SceneInteractionTest, AReturnTo2DEndsAGestureAndTheInteractionMode)
{
    // stopRendering(): the surface hides and would get no release; the gesture and the mode end.
    LiveView live;
    QWidget& surface = live.surface();
    sendWheel(surface, kCentre, 120);
    sendMouse(surface, QEvent::MouseButtonPress, kCentre, Qt::LeftButton, Qt::LeftButton);
    ASSERT_TRUE(live.interaction().isInteracting());
    live.view().stopRendering();
    EXPECT_FALSE(live.interaction().isInteracting());
    EXPECT_FALSE(live.interaction().wheelInteractionEndTimer().isActive());
    // A release that comes anyway is no click.
    sendMouse(surface, QEvent::MouseButtonRelease, kCentre, Qt::LeftButton, Qt::NoButton);
    EXPECT_TRUE(live.clicks().empty());

    // Back in 3D: the frames show no interaction.
    live.view().startRendering();
    settleSceneEvents();
    EXPECT_FALSE(live.lastFrameInteracts());
}

TEST_F(SceneInteractionTest, NoEventIsTakenWithoutAScene)
{
    // CanvasMouseHandler gives up while the orchestrator has gone; the context menu is still the
    // click rules'.
    SceneLessHost    host;
    SceneInteraction interaction(host);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(kCentre), QPointF(kCentre), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    EXPECT_FALSE(interaction.handleEvent(press));
    QContextMenuEvent menu(QContextMenuEvent::Mouse, kCentre, kCentre);
    EXPECT_TRUE(interaction.handleEvent(menu));
    EXPECT_FALSE(interaction.isInteracting());
    EXPECT_EQ(host.calls(), 0);
    // The timer's expiry without a wheel interaction does nothing.
    interaction.endWheelInteraction();
    EXPECT_EQ(host.calls(), 0);
}

}  // namespace

}  // namespace QtRocket::Gui
