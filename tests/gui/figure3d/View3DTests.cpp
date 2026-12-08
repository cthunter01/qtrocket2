#include "QtRocket/gui/figure3d/View3D.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QColor>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QLabel>
#include <QPalette>
#include <QPoint>
#include <QPointer>
#include <QResizeEvent>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/gui/figure3d/View3DFailurePanel.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"
#include "ScopedApplicationPalette.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "View3DMouse.h"

// The 3D view's host (View3D: OpenRocket's RocketFigure3d with GLScenePanel's GL-free half) on the
// tests' headless backend, which touches no OpenGL: its life (nothing before the first switch to
// 3D, the scene made then, stop and start keeping it), the frames its surface records, its API
// (the modes, the highlight, the carets, the zoom and its signal, the colours with OpenRocket bug
// 121, the drag sensitivity, the pan mode's cursor, the configuration), the preferences it follows
// (OpenRocket bugs 117 and 123), and its failure rules (RocketFigure3dFailureTest, adapted).

namespace QtRocket::Gui
{

namespace
{

using View3DTest = Gui::Test::GuiTest;
using Gui::Test::ExampleDesign;
using Gui::Test::HeadlessView3DSurface;
using Gui::Test::TestGuiServices;

/// The view's size in the tests (a few hundred pixels: the recorder's plans are cheap).
constexpr QSize kViewSize{400, 200};

/// Delivers the posted events: the surface's frames and failures, the deletions.
void settle()
{
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The headless surface of @p services' backend that the view shows, or null.
[[nodiscard]] HeadlessView3DSurface* headlessSurfaceOf(const View3D& view)
{
    return dynamic_cast<HeadlessView3DSurface*>(view.surface());
}

/// The last frame the view's surface recorded (a test failure, and null, without one).
[[nodiscard]] const HeadlessView3DSurface::RecordedFrame* lastFrameOf(const View3D& view)
{
    const HeadlessView3DSurface* const surface = headlessSurfaceOf(view);
    if (surface == nullptr || surface->lastFrame() == nullptr)
    {
        ADD_FAILURE() << "no frame recorded";
        return nullptr;
    }
    return surface->lastFrame();
}

/// The number of frames the view's surface recorded (0 without a surface).
[[nodiscard]] int framesOf(const View3D& view)
{
    const HeadlessView3DSurface* const surface = headlessSurfaceOf(view);
    return surface != nullptr ? surface->frameCount() : 0;
}

/// The widget of the view's surface (a test failure, a BugError, without one).
[[nodiscard]] QWidget& surfaceWidgetOf(const View3D& view)
{
    View3DSurface* const surface = view.surface();
    QTROCKET_ASSERT(surface != nullptr);
    return surface->widget();
}

/// The view's headless surface fails at its next frame with @p reason (a test failure without
/// one).
void failSurfaceOf(const View3D& view, const QString& reason)
{
    HeadlessView3DSurface* const surface = headlessSurfaceOf(view);
    if (surface == nullptr)
    {
        ADD_FAILURE() << "no surface";
        return;
    }
    surface->failAtNextFrame(reason);
}

/// The camera's centre of interest and view offset of the view's scene (a pan moves them).
[[nodiscard]] std::pair<Vector3f, Vector3f> panOf(const View3D& view)
{
    const Scene3DOrchestrator* const scene = view.orchestrator();
    QTROCKET_ASSERT(scene != nullptr);
    return {scene->getCamera().getCenterOfInterest(), scene->getCamera().getViewOffset()};
}

/// @p color as the frame's background: ColorUtils.srgbToLinear() of its channels / 255f.
[[nodiscard]] Vector4f linearOf(const QColor& color)
{
    return ColorSpace::srgbToLinear(Vector4f(
        static_cast<float>(color.red()) / 255.0F, static_cast<float>(color.green()) / 255.0F,
        static_cast<float>(color.blue()) / 255.0F, static_cast<float>(color.alpha()) / 255.0F));
}

/// The indices of the objects of @p objects whose component is @p componentId.
[[nodiscard]] std::vector<std::size_t> objectsOf(std::span<const SceneObject> objects,
                                                 const Uuid&                  componentId)
{
    std::vector<std::size_t> indices;
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        if (objects[index].getComponentId() == componentId)
        {
            indices.push_back(index);
        }
    }
    return indices;
}

/// The indices of the objects the plan @p plan marks selected.
[[nodiscard]] std::vector<std::size_t> selectedOf(const FramePlan& plan)
{
    std::vector<std::size_t> indices;
    for (std::size_t index = 0; index < plan.objects().size(); ++index)
    {
        if (plan.object(index).selected)
        {
            indices.push_back(index);
        }
    }
    return indices;
}

/// The objects the plan @p plan's outline draws, in order.
[[nodiscard]] std::vector<std::size_t> outlinedOf(const FramePlan& plan)
{
    std::vector<std::size_t> indices;
    for (const FramePlan::Draw& draw : plan.pass(FramePlan::PassKind::OUTLINE).draws)
    {
        indices.push_back(draw.object);
    }
    return indices;
}

/// The ids of @p objects.
[[nodiscard]] std::vector<Uuid> idsOf(std::span<const SceneObject> objects)
{
    std::vector<Uuid> ids;
    ids.reserve(objects.size());
    for (const SceneObject& object : objects)
    {
        ids.push_back(object.getId());
    }
    return ids;
}

/// Expects every object of @p objects to belong to a component of @p rocket (or a motor's mount).
void expectObjectsOfTheRocket(std::span<const SceneObject> objects, const Rocket& rocket)
{
    for (const SceneObject& object : objects)
    {
        const std::optional<Uuid>& component = object.getComponentId();
        EXPECT_TRUE(component.has_value() && rocket.findComponent(*component) != nullptr);
    }
}

/// Expects the bindings of @p plan to be "3D Figure"'s when @p xray: the see-through shells (the
/// body tubes and the transitions but the nose cone: TransparencyPolicy's
/// isFigureTransparentComponent()) bound in x-ray mode, at least one of them; when not @p xray,
/// none.
void expectXrayBindings(const FramePlan& plan, bool xray)
{
    bool anyXray = false;
    for (const FramePlan::Object& object : plan.objects())
    {
        EXPECT_EQ(object.binding.xrayMode, xray && object.figureTransparent);
        anyXray = anyXray || object.binding.xrayMode;
    }
    EXPECT_EQ(anyXray, xray);
}

/// Counts the notifications of a view's configuration (RenderingConfiguration::notifyListeners())
/// for as long as it lives.
class NotificationCounter
{
public:
    explicit NotificationCounter(RenderingConfiguration& configuration)
      : m_connection(configuration.changed().connect(
            [this](const RenderingConfiguration& /*configuration*/) { ++m_count; }))
    {
    }
    ~NotificationCounter()                                     = default;
    NotificationCounter(const NotificationCounter&)            = delete;
    NotificationCounter& operator=(const NotificationCounter&) = delete;
    NotificationCounter(NotificationCounter&&)                 = delete;
    NotificationCounter& operator=(NotificationCounter&&)      = delete;

    /// How many notifications came.
    [[nodiscard]] int count() const noexcept { return m_count; }

private:
    int                                                     m_count{0};
    Signal<const RenderingConfiguration&>::ScopedConnection m_connection;
};

// ================================================================================= the life

TEST_F(View3DTest, MakesNothingOf3DBeforeItsFirstSwitchTo3D)
{
    // RocketFigure3d makes its canvas at the first startRendering() only; what the API is given
    // before waits for the scene.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.setRenderMode(RenderMode::XRAY);
    view.setDrawCarets(false);
    view.setZoomScale(2.0);
    view.setDragRotationSensitivity(3.0F);
    view.setPanModeEnabled(true);
    view.updateFigure();
    view.refreshFromPreferences();
    settle();
    EXPECT_EQ(view.surface(), nullptr);
    EXPECT_EQ(view.orchestrator(), nullptr);
    EXPECT_EQ(view.renderingConfiguration(), nullptr);
    EXPECT_EQ(view.failurePanel(), nullptr);
    EXPECT_FALSE(view.isLive());
    EXPECT_FALSE(view.isRendering());
    EXPECT_FALSE(view.isUnavailable());
    EXPECT_EQ(view.renderMode(), RenderMode::XRAY);
    EXPECT_FALSE(view.caretsDrawn());
    EXPECT_TRUE(view.isPanModeEnabled());
    // The zoom as the view last saw the camera: none yet.
    EXPECT_EQ(view.zoomScale(), 1.0);
    EXPECT_TRUE(view.isZoomFitting());
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 0);
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), 0);
}

TEST_F(View3DTest, ALiveViewRecordsThePlanOfItsDesignsScene)
{
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 1);
    EXPECT_EQ(services.view3DBackend().surfacesMade(), 1);
    EXPECT_EQ(view.surfacesMade(), 1);
    ASSERT_NE(headlessSurfaceOf(view), nullptr);
    EXPECT_EQ(view.surface()->widget().parentWidget(), &view);
    EXPECT_TRUE(view.isLive());
    EXPECT_TRUE(view.isRendering());
    ASSERT_NE(view.orchestrator(), nullptr);
    EXPECT_EQ(view.renderingConfiguration(), &view.orchestrator()->getRenderingConfiguration());

    // The scene of the surface's sizes: the view's, the framebuffer's times the device pixels.
    const ViewportDimensions& viewport = view.orchestrator()->getViewport();
    const QSize               expected = kViewSize * view.surface()->widget().devicePixelRatio();
    EXPECT_EQ(viewport.getWindowWidth(), kViewSize.width());
    EXPECT_EQ(viewport.getWindowHeight(), kViewSize.height());
    EXPECT_EQ(viewport.getFramebufferWidth(), expected.width());
    EXPECT_EQ(viewport.getFramebufferHeight(), expected.height());
    // Fitted (focusOnRocket()).
    EXPECT_TRUE(view.isZoomFitting());
    EXPECT_EQ(view.zoomScale(), 1.0);

    // The first frame, at the next turn of the event loop.
    EXPECT_EQ(framesOf(view), 0);
    settle();
    EXPECT_EQ(framesOf(view), 1);
    const HeadlessView3DSurface::RecordedFrame* const frame = lastFrameOf(view);
    ASSERT_NE(frame, nullptr);
    const std::span<const SceneObject> objects = view.orchestrator()->getObjects();
    ASSERT_FALSE(objects.empty());
    EXPECT_EQ(idsOf(frame->objects), idsOf(objects));
    expectObjectsOfTheRocket(objects, design.document().getRocket());
    EXPECT_EQ(frame->plan.mode(), RenderMode::FINISHED);
    expectXrayBindings(frame->plan, false);
    EXPECT_EQ(frame->plan.frame().framebufferWidth, expected.width());
    EXPECT_EQ(frame->plan.frame().framebufferHeight, expected.height());
    EXPECT_TRUE(frame->plan.frame().renderBackground);
    EXPECT_FALSE(frame->plan.frame().interactionMode);
    EXPECT_EQ(frame->plan.frame().background, view.linearBackground());
    EXPECT_EQ(frame->displayScale, view.orchestrator()->getDisplayScale());
    EXPECT_TRUE(frame->plan.runs(FramePlan::PassKind::CARETS));
    // Nothing is selected yet: the outline draws nothing.
    EXPECT_TRUE(selectedOf(frame->plan).empty());
}

TEST_F(View3DTest, StopAndStartKeepTheSceneTheCameraAndTheSelection)
{
    // stopRendering() only stops the frames (Java's unregister); the next startRendering() goes
    // on where the view was.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    Scene3DOrchestrator* const scene     = view.orchestrator();
    const View3DSurface* const surface   = view.surface();
    const std::vector<Uuid>    objectIds = idsOf(scene->getObjects());
    const Uuid component = scene->getObjects().front().getComponentId().value_or(Uuid());
    const std::vector<Uuid> highlighted{component};
    view.setHighlightedComponents(highlighted);
    view.setZoomScale(3.0);
    const float distance = scene->getCamera().getDistance();
    settle();
    const int frames = framesOf(view);

    view.stopRendering();
    EXPECT_FALSE(view.isRendering());
    EXPECT_TRUE(view.isLive());
    view.setRenderMode(RenderMode::UNFINISHED);
    view.updateFigure();
    settle();
    EXPECT_EQ(framesOf(view), frames);

    view.startRendering();
    EXPECT_TRUE(view.isRendering());
    EXPECT_EQ(view.orchestrator(), scene);
    EXPECT_EQ(view.surface(), surface);
    EXPECT_EQ(idsOf(scene->getObjects()), objectIds);
    EXPECT_EQ(scene->getCamera().getDistance(), distance);
    EXPECT_NEAR(view.zoomScale(), 3.0, 1e-5);
    EXPECT_TRUE(view.selection().containsComponent(component));
    settle();
    EXPECT_EQ(framesOf(view), frames + 1);
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.mode(), RenderMode::UNFINISHED);
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 1);
    EXPECT_EQ(services.view3DBackend().surfacesMade(), 1);
}

TEST_F(View3DTest, ResizingTheViewResizesTheScene)
{
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    view.show();
    settle();
    view.resize(600, 300);
    settle();
    const ViewportDimensions& viewport = view.orchestrator()->getViewport();
    const QSize framebuffer = QSize(600, 300) * view.surface()->widget().devicePixelRatio();
    EXPECT_EQ(viewport.getWindowWidth(), 600);
    EXPECT_EQ(viewport.getWindowHeight(), 300);
    EXPECT_EQ(viewport.getFramebufferWidth(), framebuffer.width());
    EXPECT_EQ(viewport.getFramebufferHeight(), framebuffer.height());
    // Still fitted: the fit again (Scene3DOrchestrator::resize()).
    EXPECT_TRUE(view.isZoomFitting());
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.frame().framebufferWidth, framebuffer.width());
}

// ================================================================================== the API

TEST_F(View3DTest, TheModesChangeTheBindingsAndNothingElse)
{
    // setType(): the configuration's display mode alone; the camera stays.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.setRenderMode(RenderMode::UNFINISHED);
    view.startRendering();
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.mode(), RenderMode::UNFINISHED);
    EXPECT_EQ(view.renderingConfiguration()->getDisplay().getMode(), RenderMode::UNFINISHED);

    const Vector3f centre = view.orchestrator()->getCamera().getCenterOfInterest();
    view.setRenderMode(RenderMode::XRAY);
    settle();
    EXPECT_EQ(view.renderMode(), RenderMode::XRAY);
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.mode(), RenderMode::XRAY);
    expectXrayBindings(lastFrameOf(view)->plan, true);
    EXPECT_EQ(view.orchestrator()->getCamera().getCenterOfInterest(), centre);

    view.setRenderMode(RenderMode::FINISHED);
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.mode(), RenderMode::FINISHED);
    expectXrayBindings(lastFrameOf(view)->plan, false);
}

TEST_F(View3DTest, TheHighlightOutlinesItsComponentsObjects)
{
    // setSelection(components): the tree's selection, kept before the scene exists; the outline
    // draws the selected components' objects.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    const Uuid              first = design.document().getRocket().getChild(0).getChild(0).getId();
    const std::vector<Uuid> highlighted{first};
    view.setHighlightedComponents(highlighted);
    EXPECT_EQ(view.highlightedComponents(), highlighted);
    view.startRendering();
    settle();
    EXPECT_TRUE(view.selection().containsComponent(first));
    const std::span<const SceneObject> objects  = view.orchestrator()->getObjects();
    const std::vector<std::size_t>     expected = objectsOf(objects, first);
    ASSERT_FALSE(expected.empty());
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(selectedOf(lastFrameOf(view)->plan), expected);
    EXPECT_EQ(outlinedOf(lastFrameOf(view)->plan), expected);

    // Another component, then none.
    const Uuid              last = objects.back().getComponentId().value_or(Uuid());
    const std::vector<Uuid> other{last};
    view.setHighlightedComponents(other);
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(outlinedOf(lastFrameOf(view)->plan), objectsOf(objects, last));
    EXPECT_FALSE(view.selection().containsComponent(first));
    view.setHighlightedComponents({});
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_TRUE(outlinedOf(lastFrameOf(view)->plan).empty());
    EXPECT_TRUE(view.selection().isEmpty());
}

TEST_F(View3DTest, TheCaretsAreTheDesignViewsAndShowCgCpShowsThem)
{
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    EXPECT_TRUE(std::isnan(view.caretPositions().length));
    EXPECT_TRUE(view.caretPositions().cg.isNaN());
    const Coordinate cg(0.2, 0.0, 0.0, 0.05);
    const Coordinate cp(0.25, 0.0, 0.0, 1.5);
    view.setCaretPositions(cg, cp, 0.5);
    view.setDrawCarets(false);
    view.startRendering();
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    const HeadlessView3DSurface::RecordedFrame& hidden = *lastFrameOf(view);
    EXPECT_EQ(hidden.carets.cg, cg);
    EXPECT_EQ(hidden.carets.cp, cp);
    EXPECT_EQ(hidden.carets.length, 0.5);
    EXPECT_FALSE(hidden.drawCarets);
    EXPECT_FALSE(hidden.plan.runs(FramePlan::PassKind::CARETS));
    EXPECT_FALSE(view.renderingConfiguration()->getVisualEffects().areCaretsVisible());

    // Show CG/CP, then new positions.
    const NotificationCounter notified(*view.renderingConfiguration());
    view.setDrawCarets(true);
    EXPECT_EQ(notified.count(), 1);
    const Coordinate cg2(0.3, 0.0, 0.0, 0.05);
    view.setCaretPositions(cg2, cp, 0.6);
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_TRUE(lastFrameOf(view)->drawCarets);
    EXPECT_TRUE(lastFrameOf(view)->plan.runs(FramePlan::PassKind::CARETS));
    EXPECT_EQ(lastFrameOf(view)->carets.cg, cg2);
    EXPECT_EQ(lastFrameOf(view)->carets.length, 0.6);
}

TEST_F(View3DTest, TheZoomFollowsItsSetterAndTellsOfItsChanges)
{
    // getZoomScale(), setZoomScale(), isZoomFitting(), zoomToFit() and the change listeners
    // (updateZoomState(): a change above 0.001 or of the fitting flag).
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    const QSignalSpy changes(&view, &View3D::zoomChanged);
    view.setZoomScale(2.0);
    // Kept for the scene: nothing seen yet.
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(view.zoomScale(), 1.0);
    view.startRendering();
    EXPECT_EQ(changes.count(), 1);
    EXPECT_NEAR(view.zoomScale(), 2.0, 1e-5);
    EXPECT_FALSE(view.isZoomFitting());

    // Not a change within 0.001; not one for a scale that is not finite and above 0.
    view.setZoomScale(2.0004);
    view.setZoomScale(0.0);
    view.setZoomScale(-1.0);
    view.setZoomScale(std::numeric_limits<double>::quiet_NaN());
    view.setZoomScale(std::numeric_limits<double>::infinity());
    EXPECT_EQ(changes.count(), 1);
    EXPECT_NEAR(view.zoomScale(), 2.0, 1e-5);

    view.setZoomScale(3.0);
    EXPECT_EQ(changes.count(), 2);
    EXPECT_NEAR(view.zoomScale(), 3.0, 1e-5);
    // The camera's limits: 2000 % at most.
    view.setZoomScale(100.0);
    EXPECT_EQ(changes.count(), 3);
    EXPECT_NEAR(view.zoomScale(), 20.0, 1e-4);

    view.zoomToFit();
    EXPECT_EQ(changes.count(), 4);
    EXPECT_EQ(view.zoomScale(), 1.0);
    EXPECT_TRUE(view.isZoomFitting());
}

TEST_F(View3DTest, ACustomBackgroundWinsOverTheThemeAlsoAfterAThemeChange)
{
    // RocketFigure3d.applyBackgroundColor(): the custom colour, else the theme's, in linear light.
    // OpenRocket bug 121: Java's theme listener applied the theme's background over the custom
    // one; here a theme change keeps the custom colour, and the theme's follows without one.
    const Gui::Test::ScopedApplicationPalette light(Gui::Test::ScopedApplicationPalette::light());
    QCoreApplication::sendPostedEvents();
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    const QColor lightTheme =
        ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::LIGHT);
    const QColor darkTheme =
        ThemeColors::themeColor(ThemeColors::Key::BACKGROUND, ThemeColors::Theme::DARK);
    EXPECT_FALSE(view.customBackgroundColor().isValid());
    EXPECT_EQ(view.backgroundColor(), lightTheme);
    EXPECT_EQ(view.linearBackground(), linearOf(lightTheme));
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.frame().background, linearOf(lightTheme));
    {
        const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
        settle();
        EXPECT_EQ(view.backgroundColor(), darkTheme);
        ASSERT_NE(lastFrameOf(view), nullptr);
        EXPECT_EQ(lastFrameOf(view)->plan.frame().background, linearOf(darkTheme));

        const QColor custom(10, 120, 230);
        view.setCustomBackgroundColor(custom);
        settle();
        EXPECT_EQ(view.customBackgroundColor(), custom);
        EXPECT_EQ(view.backgroundColor(), custom);
        ASSERT_NE(lastFrameOf(view), nullptr);
        EXPECT_EQ(lastFrameOf(view)->plan.frame().background, linearOf(custom));
    }
    // Back to the light theme: the custom colour stays (bug 121).
    settle();
    const int frames = framesOf(view);
    EXPECT_EQ(view.backgroundColor(), QColor(10, 120, 230));
    EXPECT_EQ(view.linearBackground(), linearOf(QColor(10, 120, 230)));
    view.setCustomBackgroundColor(QColor());
    settle();
    EXPECT_EQ(view.backgroundColor(), lightTheme);
    EXPECT_EQ(framesOf(view), frames + 1);
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.frame().background, linearOf(lightTheme));
}

TEST_F(View3DTest, ACustomTextColorIsKeptForTheOverlay)
{
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    EXPECT_FALSE(view.customTextColor().isValid());
    view.setCustomTextColor(QColor(1, 2, 3));
    EXPECT_EQ(view.customTextColor(), QColor(1, 2, 3));
    view.setCustomTextColor(QColor());
    EXPECT_FALSE(view.customTextColor().isValid());
}

TEST_F(View3DTest, TheDragSensitivityFollowsJavasRule)
{
    // setDragRotationSensitivity(): nothing before the scene exists (it reads the preference
    // then); max(0.05, value), no upper bound, notified.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    View3DPreferences::setDragRotationSensitivity(services.preferences(), 2.5F);
    view.setDragRotationSensitivity(4.0F);
    view.startRendering();
    RenderingConfiguration& config = *view.renderingConfiguration();
    EXPECT_EQ(config.getVisualEffects().getDragRotationSensitivity(), 2.5F);
    const NotificationCounter notified(config);
    view.setDragRotationSensitivity(0.01F);
    EXPECT_EQ(config.getVisualEffects().getDragRotationSensitivity(), 0.05F);
    view.setDragRotationSensitivity(9.0F);
    EXPECT_EQ(config.getVisualEffects().getDragRotationSensitivity(), 9.0F);
    EXPECT_EQ(notified.count(), 2);
}

TEST_F(View3DTest, TheSurfaceTakesTheFocusAndThePanModesCursor)
{
    // The surface's widget takes the focus (the view's keys); GLScenePanel.setPanModeEnabled():
    // the move cursor while the pan mode is on.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.setPanModeEnabled(true);
    view.startRendering();
    ASSERT_NE(view.surface(), nullptr);
    const QWidget& widget = view.surface()->widget();
    EXPECT_EQ(widget.focusPolicy(), Qt::StrongFocus);
    EXPECT_TRUE(widget.testAttribute(Qt::WA_SetCursor));
    EXPECT_EQ(widget.cursor().shape(), Qt::SizeAllCursor);
    view.setPanModeEnabled(false);
    EXPECT_FALSE(view.isPanModeEnabled());
    EXPECT_FALSE(widget.testAttribute(Qt::WA_SetCursor));
    view.setPanModeEnabled(true);
    EXPECT_EQ(widget.cursor().shape(), Qt::SizeAllCursor);
}

TEST_F(View3DTest, UpdateFigureMakesTheSceneAgainAtANewQuality)
{
    // View settings' "Level of detail": the configuration's quality, then updateFigure() (Java's
    // rebuildRocketScene(false)): new objects, the selection kept, no refit; nothing without a
    // new quality.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    Scene3DOrchestrator& scene     = *view.orchestrator();
    const Uuid           component = scene.getObjects().front().getComponentId().value_or(Uuid());
    const std::vector<Uuid> highlighted{component};
    view.setHighlightedComponents(highlighted);
    view.setZoomScale(2.0);
    const std::vector<Uuid> before = idsOf(scene.getObjects());
    view.updateFigure();
    EXPECT_EQ(idsOf(scene.getObjects()), before);

    RenderingConfiguration& config = *view.renderingConfiguration();
    ASSERT_EQ(config.getQuality().getQuality(), RenderQuality::HIGH);
    config.getQuality().setQuality(RenderQuality::LOW);
    config.notifyListeners();
    view.updateFigure();
    EXPECT_NE(idsOf(scene.getObjects()), before);
    EXPECT_EQ(scene.getObjects().size(), before.size());
    EXPECT_TRUE(view.selection().containsComponent(component));
    EXPECT_NEAR(view.zoomScale(), 2.0, 1e-5);
    settle();
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(lastFrameOf(view)->plan.quality(), RenderQuality::LOW);
    EXPECT_EQ(outlinedOf(lastFrameOf(view)->plan), objectsOf(scene.getObjects(), component));
}

// ======================================================================== the preferences

TEST_F(View3DTest, MsaaAndTheInteractionFlagFollowThePreferencesAndEveryChangeDrawsAFrame)
{
    // GLScenePanel's graphics preferences listener: MSAA and "Disable shadows and
    // post-processing during 3D interaction" follow live, notified when one changed; and a frame
    // after every change of the preferences ("3D Figure" reads the class default colours from
    // them at each bind: OpenRocket bug 117).
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    RenderingConfiguration& config = *view.renderingConfiguration();
    ASSERT_TRUE(config.getQuality().isMsaaEnabled());
    ASSERT_FALSE(config.getQuality().shouldReduceEffectsDuringInteraction());
    const NotificationCounter notified(config);
    const int                 frames = framesOf(view);

    View3DPreferences::setMsaaEnabled(services.preferences(), false);
    EXPECT_FALSE(config.getQuality().isMsaaEnabled());
    EXPECT_EQ(notified.count(), 1);
    settle();
    EXPECT_EQ(framesOf(view), frames + 1);
    View3DPreferences::setReduceEffectsDuringInteraction(services.preferences(), true);
    EXPECT_TRUE(config.getQuality().shouldReduceEffectsDuringInteraction());
    EXPECT_EQ(notified.count(), 2);
    settle();
    EXPECT_EQ(framesOf(view), frames + 2);

    // A change of another preference: a frame, nothing notified.
    services.preferences().setDefaultMach(0.5);
    EXPECT_EQ(notified.count(), 2);
    settle();
    EXPECT_EQ(framesOf(view), frames + 3);
    // The drag sensitivity is the Graphics page's to push (setDragRotationSensitivity()).
    services.preferences().putDouble(PreferenceKeys::kOpenglDragRotationSensitivity, 3.0);
    services.preferences().setDefaultMach(0.6);
    EXPECT_EQ(config.getVisualEffects().getDragRotationSensitivity(), 1.0F);
}

TEST_F(View3DTest, RefreshFromPreferencesReadsTheStoredValuesAgain)
{
    // OpenRocket bug 123: Preferences' Cancel and "Reset all" restore the values without a change
    // event; the Graphics page then asks every open view to read them again.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    RenderingConfiguration&   config = *view.renderingConfiguration();
    const NotificationCounter notified(config);
    services.preferences().putBoolean(PreferenceKeys::kOpenglEnableMsaa, false);
    services.preferences().putBoolean(PreferenceKeys::kOpenglReduceEffectsDuringInteraction, true);
    services.preferences().putDouble(PreferenceKeys::kOpenglDragRotationSensitivity, 0.01);
    EXPECT_TRUE(config.getQuality().isMsaaEnabled());
    const int frames = framesOf(view);

    view.refreshFromPreferences();
    EXPECT_FALSE(config.getQuality().isMsaaEnabled());
    EXPECT_TRUE(config.getQuality().shouldReduceEffectsDuringInteraction());
    EXPECT_EQ(config.getVisualEffects().getDragRotationSensitivity(), 0.05F);
    EXPECT_EQ(notified.count(), 1);
    settle();
    EXPECT_EQ(framesOf(view), frames + 1);
    // Nothing new: a frame, no notification.
    view.refreshFromPreferences();
    EXPECT_EQ(notified.count(), 1);
    settle();
    EXPECT_EQ(framesOf(view), frames + 2);
}

// ========================================================== failures (RocketFigure3dFailureTest)

TEST_F(View3DTest, AnUnavailableBackendShowsTheFailurePanelForTheWindow)
{
    // Port of RocketFigure3dFailureTest.replacesTheBlankDesignViewWithAnOpenGLFailureMessage,
    // adapted: the headless backend says unavailable (Java calls showGLInitFailureUI(null)); the
    // view shows the failure panel alone, with OpenRocket's title and the first sentence of its
    // detail followed by the reason (U-M6-7), and keeps it for the window (Java's glUnavailable,
    // "3d-unavailable").
    TestGuiServices services;
    services.view3DBackend().setUnavailable(QStringLiteral("no OpenGL 3.2 core context"));
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    EXPECT_TRUE(view.isUnavailable());
    EXPECT_FALSE(view.isLive());
    EXPECT_FALSE(view.isRendering());
    EXPECT_EQ(view.orchestrator(), nullptr);
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), 0);
    const View3DFailurePanel* const panel = view.failurePanel();
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(view.findChildren<QWidget*>(Qt::FindDirectChildrenOnly).size(), 1);
    EXPECT_FALSE(panel->isHidden());
    EXPECT_EQ(panel->titleLabel().text(), QStringLiteral("3D view unavailable"));
    EXPECT_EQ(panel->detailLabel().text(),
              QStringLiteral("The OpenGL context could not be initialized. no OpenGL 3.2 core "
                             "context"));
    // On the view's background.
    EXPECT_TRUE(panel->autoFillBackground());
    EXPECT_EQ(panel->palette().color(QPalette::Window), view.backgroundColor());
    view.setCustomBackgroundColor(QColor(5, 6, 7));
    EXPECT_EQ(panel->palette().color(QPalette::Window), QColor(5, 6, 7));

    // For the window: a return to 3D asks nothing again.
    view.stopRendering();
    view.startRendering();
    settle();
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 1);
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), 0);
    EXPECT_FALSE(view.isRendering());
    EXPECT_EQ(view.failurePanel(), panel);
}

TEST_F(View3DTest, ABackendThatMakesNoSurfaceShowsTheFailurePanel)
{
    // The application's backend before part R4: available, no surface.
    TestGuiServices services;
    services.view3DBackend().setMakesSurfaces(false);
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.startRendering();
    EXPECT_TRUE(view.isUnavailable());
    ASSERT_NE(view.failurePanel(), nullptr);
    EXPECT_FALSE(view.failurePanel()->reason().isEmpty());
    EXPECT_EQ(view.failurePanel()->detailLabel().text(),
              View3DFailurePanel::detailText(view.failurePanel()->reason()));
    view.startRendering();
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), 1);
    EXPECT_EQ(view.surfacesMade(), 0);
}

TEST_F(View3DTest, SwitchingBackTo3DReplacesASurfaceThatFailedWhileRendering)
{
    // Port of
    // RocketFigure3dFailureTest.switchingBackToThreeDReplacesACanvasThatFailedWhileRendering,
    // adapted: the surface fails at a frame (Java's fatalRenderFailure); the view shows the
    // failure panel (Java shows none for it), and the next switch to 3D replaces the surface with a
    // new one that starts clean, keeping the scene and the camera.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    view.setZoomScale(2.0);
    const Scene3DOrchestrator* const      scene = view.orchestrator();
    const QPointer<HeadlessView3DSurface> failed(headlessSurfaceOf(view));
    ASSERT_FALSE(failed.isNull());
    failed->failAtNextFrame(QStringLiteral("the frame's framebuffer is incomplete"));
    settle();
    EXPECT_TRUE(failed.isNull());
    EXPECT_EQ(view.surface(), nullptr);
    EXPECT_FALSE(view.isLive());
    EXPECT_FALSE(view.isRendering());
    EXPECT_FALSE(view.isUnavailable());
    ASSERT_NE(view.failurePanel(), nullptr);
    EXPECT_FALSE(view.failurePanel()->isHidden());
    EXPECT_EQ(view.failurePanel()->reason(),
              QStringLiteral("the frame's framebuffer is incomplete"));

    view.stopRendering();
    view.startRendering();
    HeadlessView3DSurface* const replacement = headlessSurfaceOf(view);
    ASSERT_NE(replacement, nullptr);
    EXPECT_FALSE(replacement->hasFailed());
    EXPECT_EQ(services.view3DBackend().surfacesMade(), 2);
    EXPECT_EQ(view.surfacesMade(), 2);
    EXPECT_TRUE(view.isLive());
    EXPECT_TRUE(view.isRendering());
    EXPECT_TRUE(view.failurePanel()->isHidden());
    EXPECT_FALSE(replacement->isHidden());
    EXPECT_EQ(view.orchestrator(), scene);
    EXPECT_NEAR(view.zoomScale(), 2.0, 1e-5);
    settle();
    EXPECT_EQ(replacement->frameCount(), 1);
    // The availability was asked once, at the first switch.
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 1);
}

TEST_F(View3DTest, ASecondFailureKeepsTheFailurePanelForTheWindow)
{
    // An initialization failure is tried once more as well (Java makes it permanent at once:
    // deviation); a second failure keeps the panel for the window.
    TestGuiServices services;
    services.view3DBackend().setNewSurfacesFail(QStringLiteral("no context"));
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    EXPECT_FALSE(view.isLive());
    EXPECT_FALSE(view.isUnavailable());
    ASSERT_NE(view.failurePanel(), nullptr);
    EXPECT_EQ(view.failurePanel()->reason(), QStringLiteral("no context"));

    services.view3DBackend().setNewSurfacesFail(QStringLiteral("no context again"));
    view.startRendering();
    settle();
    EXPECT_TRUE(view.isUnavailable());
    EXPECT_EQ(view.failurePanel()->reason(), QStringLiteral("no context again"));
    EXPECT_FALSE(view.failurePanel()->isHidden());
    EXPECT_EQ(view.surfacesMade(), View3D::kSurfaceAttempts);

    services.view3DBackend().setNewSurfacesFail(std::nullopt);
    view.startRendering();
    settle();
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), View3D::kSurfaceAttempts);
    EXPECT_FALSE(view.isLive());
    EXPECT_EQ(view.findChildren<QWidget*>(Qt::FindDirectChildrenOnly).size(), 1);
}

TEST_F(View3DTest, ANewSurfaceAndAResizeOfTheSameSizesKeepAPan)
{
    // GLScenePanel.handlePendingResize() resizes the scene only for new sizes (a resize fits a
    // fitting camera again, and a pan keeps the camera fitting), and RocketFigure3d's
    // rebuildCanvas() puts the camera back on the canvas it makes after a failure: a pan survives
    // a report of the sizes the scene has (a resize event, a device pixel ratio change) and the
    // next surface, which shows at the view's size from the start.
    TestGuiServices     services;
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    view.show();
    settle();
    const std::pair<Vector3f, Vector3f> fitted = panOf(view);
    const std::array<QPoint, 3>         pan{QPoint(200, 100), QPoint(210, 100), QPoint(230, 120)};
    Gui::Test::dragAlong(surfaceWidgetOf(view), pan, Qt::MiddleButton);
    const std::pair<Vector3f, Vector3f> panned = panOf(view);
    ASSERT_NE(panned, fitted);
    ASSERT_TRUE(view.isZoomFitting());

    QWidget&     surface = surfaceWidgetOf(view);
    QResizeEvent sameSize(surface.size(), surface.size());
    QCoreApplication::sendEvent(&surface, &sameSize);
    QEvent sameRatio(QEvent::DevicePixelRatioChange);
    QCoreApplication::sendEvent(&surface, &sameRatio);
    EXPECT_EQ(panOf(view), panned);

    failSurfaceOf(view, QStringLiteral("the frame's framebuffer is incomplete"));
    settle();
    ASSERT_EQ(view.surface(), nullptr);
    view.stopRendering();
    view.startRendering();
    settle();
    ASSERT_NE(view.surface(), nullptr);
    EXPECT_EQ(surfaceWidgetOf(view).size(), kViewSize);
    EXPECT_EQ(panOf(view), panned);
    EXPECT_TRUE(view.isZoomFitting());
    EXPECT_EQ(view.orchestrator()->getViewport().getWindowWidth(), kViewSize.width());
}

TEST_F(View3DTest, ASceneThatCannotBeMadeLeavesNothingAndShowsTheFailurePanel)
{
    // GLScenePanel.createScene() failing inside initializeGL() (glInitFailed): RocketFigure3d
    // shows its failure panel for good (showGLInitFailureUI()). The view keeps nothing of the
    // half-made scene (no orchestrator, no synchronizer listening to the rocket, no selection),
    // gives its surface up and throws the error on to its report.
    TestGuiServices services;
    services.view3DBackend().setNewSurfacesBreakTextureLookups("the texture cache is broken");
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    const std::array highlighted{Gui::Test::componentNamed(design.document(), "Nose cone").getId()};
    view.setHighlightedComponents(highlighted);
    const std::size_t listeners = design.document().getRocket().getListenerCount();
    EXPECT_THROW(view.startRendering(), BugError);
    const QPointer<HeadlessView3DSurface> surface(services.view3DBackend().lastSurface());
    EXPECT_EQ(view.surface(), nullptr);
    EXPECT_EQ(view.orchestrator(), nullptr);
    EXPECT_EQ(view.sceneSynchronizer(), nullptr);
    EXPECT_EQ(view.renderingConfiguration(), nullptr);
    EXPECT_TRUE(view.selection().isEmpty());
    EXPECT_EQ(design.document().getRocket().getListenerCount(), listeners);
    EXPECT_FALSE(view.isLive());
    EXPECT_FALSE(view.isRendering());
    EXPECT_TRUE(view.isUnavailable());
    ASSERT_NE(view.failurePanel(), nullptr);
    EXPECT_FALSE(view.failurePanel()->isHidden());
    EXPECT_TRUE(
        view.failurePanel()->reason().contains(QStringLiteral("the texture cache is broken")))
        << view.failurePanel()->reason().toStdString();
    settle();
    EXPECT_TRUE(surface.isNull());

    // For the window: a switch to 3D again makes nothing.
    services.view3DBackend().setNewSurfacesBreakTextureLookups(std::nullopt);
    view.startRendering();
    settle();
    EXPECT_EQ(services.view3DBackend().makeSurfaceCalls(), 1);
    EXPECT_EQ(view.surface(), nullptr);
    EXPECT_EQ(view.orchestrator(), nullptr);
    EXPECT_FALSE(view.failurePanel()->isHidden());
}

TEST_F(View3DTest, AnInitializationFailureFollowedByAWorkingSurfaceRenders)
{
    TestGuiServices services;
    services.view3DBackend().setNewSurfacesFail(QStringLiteral("no context"));
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    View3D              view(design.document(), services.services(), nullptr);
    view.resize(kViewSize);
    view.startRendering();
    settle();
    ASSERT_NE(view.failurePanel(), nullptr);
    services.view3DBackend().setNewSurfacesFail(std::nullopt);
    view.startRendering();
    settle();
    EXPECT_TRUE(view.isLive());
    EXPECT_EQ(framesOf(view), 1);
    ASSERT_NE(lastFrameOf(view), nullptr);
    EXPECT_EQ(idsOf(lastFrameOf(view)->objects), idsOf(view.orchestrator()->getObjects()));
}

}  // namespace

}  // namespace QtRocket::Gui
