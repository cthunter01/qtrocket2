// The gl suite of GlSceneWidget (gui.opengl): the 3D view's OpenGL surface made through a host (the
// GUI area figure3d's View3D, on the example "A simple model rocket") by a backend, the
// application's (DesktopView3DBackend, with its real probe) or the test's (a renderer factory of
// its own): the context's state after initializeGL(), a frame grabbed without showing the widget
// (QOpenGLWidget::grabFramebuffer(): the frame's two checks of U-M6-4, FrameCoverage), a resize of
// its window, the release of its renderer when its context goes (a new top-level window) and the
// renderer made again, a renderer that cannot be made and a paint that throws reaching the host's
// failure panel from a zero-time timer; a widget resized while hidden and grabbed (the sizes told
// at the paint); its capture (captureFrame(), Milestone 6 run 4). A QOpenGLWidget can only be made
// where Qt shows one: on xcb and cocoa; the suite skips on the offscreen and the minimal platform
// (where one warns when it is made: dev, tidy, asan and tsan run gui.opengl offscreen, ci-gcc and
// ci-clang on xcb). On a platform other than xcb (cocoa: macOS is an experiment, U-M6-5) the
// fixture first grabs a QOpenGLWidget of its own with Qt's warnings held, and skips when it gets no
// context (the warnings dropped into the reason; else given back to the log, where they fail the
// test); on xcb, which gives one, a widget without a context fails the test. A widget is used after
// the event loop ran only through a QPointer, and only while it is still its view's surface (a
// widget that failed is given up and deleted then). The frames' sizes are the widget's
// framebuffer's (its size times its device pixel ratio).

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QGuiApplication>
#include <QImage>
#include <QLayout>
#include <QMessageLogContext>
#include <QObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLWidget>
#include <QPointF>
#include <QPointer>
#include <QRgb>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneWidget.h"
#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/QtMessageHold.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/figure3d/View3DFailurePanel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Error.h"
#include "RecordingGuardHook.h"
#include "RendererTestSupport.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The view's size: small (llvmpipe), not square.
constexpr QSize kViewSize(200, 120);
/// The view's size after the resize.
constexpr QSize kResizedViewSize(160, 140);
/// The background, opaque black: exact in every encoding (FrameCoverage).
constexpr QRgb kBackground = qRgba(0, 0, 0, 255);
/// The tolerance of a drawn box (FrameCoverage).
constexpr int kTolerance = 2;

/// A GPU's memory profile, injected (O-M6-19): llvmpipe's own is constrained or not by chance.
[[nodiscard]] GpuMemoryProfile unconstrainedProfile()
{
    return {false, QStringLiteral("test"), QStringLiteral("test"), QStringLiteral("test"),
            QStringLiteral("test")};
}

/// The renderers of the tests: RealisticRenderer::create() with an unconstrained GPU.
[[nodiscard]] Result<std::unique_ptr<RealisticRenderer>> testRenderer(
    const GlFunctions& gl, DecalTextureLookup& textureLookup,
    const RenderingConfiguration& configuration, int width, int height)
{
    return RealisticRenderer::create(gl, textureLookup, configuration, width, height,
                                     unconstrainedProfile());
}

/// The failure of a renderer that cannot be made (a driver that refuses the main program).
[[nodiscard]] QString injectedFailure()
{
    return QStringLiteral("injected: the main program does not link");
}

/// A renderer that cannot be made: injectedFailure().
[[nodiscard]] Result<std::unique_ptr<RealisticRenderer>> failingRenderer(
    const GlFunctions& /*gl*/, DecalTextureLookup& /*textureLookup*/,
    const RenderingConfiguration& /*configuration*/, int /*width*/, int /*height*/)
{
    return QtRocket::fail(ErrorCode::IO, injectedFailure().toStdString());
}

/// A renderer released before its first frame, whose render() throws a BugError.
[[nodiscard]] Result<std::unique_ptr<RealisticRenderer>> releasedRenderer(
    const GlFunctions& gl, DecalTextureLookup& textureLookup,
    const RenderingConfiguration& configuration, int width, int height)
{
    Result<std::unique_ptr<RealisticRenderer>> renderer =
        testRenderer(gl, textureLookup, configuration, width, height);
    if (renderer.has_value())
    {
        (*renderer)->release();
    }
    return renderer;
}

/// Delivers the posted events: the frames, the widget's failure, the deletions.
void settle()
{
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// Shows @p window without a window on the screen (Qt sends it and its children their resize and
/// show events), and delivers the events.
void showOffTheScreen(QWidget& window)
{
    window.setAttribute(Qt::WA_DontShowOnScreen);
    window.show();
    settle();
}

/// The number of objects of @p renderer's last plan (0 before its first frame).
[[nodiscard]] std::size_t plannedObjects(const RealisticRenderer& renderer)
{
    const std::optional<FramePlan>& plan = renderer.lastPlan();
    return plan.has_value() ? plan->objects().size() : 0U;
}

/// The errors OpenGL reports in @p widget's context now (cleared), made current for it.
[[nodiscard]] std::vector<GLenum> widgetErrors(GlSceneWidget& widget)
{
    widget.makeCurrent();
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        ADD_FAILURE() << gl.error().message;
        return {};
    }
    std::vector<GLenum> errors = GlErrors::drainErrors(*gl);
    widget.doneCurrent();
    return errors;
}

/// Whether @p widget's context reports no OpenGL error.
[[nodiscard]] ::testing::AssertionResult withoutErrors(GlSceneWidget& widget)
{
    const std::vector<GLenum> errors = widgetErrors(widget);
    if (!errors.empty())
    {
        return ::testing::AssertionFailure() << "OpenGL errors: " << GlErrors::errorStrings(errors);
    }
    return ::testing::AssertionSuccess();
}

/// Leaves GL_INVALID_ENUM in @p widget's context (glEnable() of a capability OpenGL does not
/// know), as an error left between two frames.
void leaveInvalidEnum(GlSceneWidget& widget)
{
    constexpr GLenum kUnknownCapability = 0xBEEF;
    widget.makeCurrent();
    const Result<GlFunctions> gl = GlFunctions::current();
    if (gl.has_value())
    {
        (*gl)->glEnable(kUnknownCapability);
    }
    else
    {
        ADD_FAILURE() << gl.error().message;
    }
    widget.doneCurrent();
}

/// Whether @p widget is as made: the focus the view's keys need, no context, no renderer.
[[nodiscard]] ::testing::AssertionResult madeWithoutAContext(const GlSceneWidget& widget)
{
    if (widget.focusPolicy() != Qt::StrongFocus)
    {
        return ::testing::AssertionFailure() << "not Qt::StrongFocus";
    }
    if (widget.isValid() || widget.renderer() != nullptr)
    {
        return ::testing::AssertionFailure() << "a context or a renderer before the first paint";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p widget's context is in the state initializeGL() leaves (the depth test, culling and
/// GL_FRAMEBUFFER_SRGB on), without a renderer, a frame or an OpenGL error.
[[nodiscard]] ::testing::AssertionResult initializedWithoutAFrame(GlSceneWidget& widget)
{
    if (widget.renderer() != nullptr || widget.framesRendered() != 0)
    {
        return ::testing::AssertionFailure() << "a renderer or a frame without a frame's input";
    }
    widget.makeCurrent();
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        return ::testing::AssertionFailure() << gl.error().message;
    }
    const bool configured = (*gl)->glIsEnabled(GL_DEPTH_TEST) == GL_TRUE &&
                            (*gl)->glIsEnabled(GL_CULL_FACE) == GL_TRUE &&
                            (*gl)->glIsEnabled(GL_FRAMEBUFFER_SRGB) == GL_TRUE;
    widget.doneCurrent();
    if (!configured)
    {
        return ::testing::AssertionFailure()
               << "not the depth test, culling and GL_FRAMEBUFFER_SRGB on";
    }
    return withoutErrors(widget);
}

/// The size of @p widget's framebuffer, of its frames: its size times its device pixel ratio (as
/// Qt sizes its framebuffer object, and GlSceneWidget tells its host).
[[nodiscard]] QSize framebufferSizeOf(const QWidget& widget)
{
    return widget.size() * widget.devicePixelRatio();
}

/// Whether @p widget drew with its @p renderers -th renderer, of frames of its framebuffer's size,
/// without a failure or an OpenGL error.
[[nodiscard]] ::testing::AssertionResult drewWithRenderer(GlSceneWidget& widget, int renderers)
{
    const QSize                    size     = framebufferSizeOf(widget);
    const RealisticRenderer* const renderer = widget.renderer();
    if (renderer == nullptr || widget.renderersMade() != renderers)
    {
        return ::testing::AssertionFailure()
               << "not the renderer " << renderers << " (" << widget.renderersMade() << " made)";
    }
    if (widget.hasFailed() || widget.framesRendered() < 1)
    {
        return ::testing::AssertionFailure()
               << "no frame: " << widget.failureReason().toStdString();
    }
    if (QSize(renderer->width(), renderer->height()) != size)
    {
        return ::testing::AssertionFailure()
               << "frames of " << renderer->width() << " x " << renderer->height();
    }
    return withoutErrors(widget);
}

/// Whether @p widget failed for @p reason, without a renderer.
[[nodiscard]] ::testing::AssertionResult failedWith(const GlSceneWidget& widget,
                                                    const QString&       reason)
{
    if (!widget.hasFailed() || widget.failureReason() != reason)
    {
        return ::testing::AssertionFailure()
               << "failed: " << widget.hasFailed() << ", " << widget.failureReason().toStdString();
    }
    if (widget.renderer() != nullptr || widget.framesRendered() != 0)
    {
        return ::testing::AssertionFailure() << "a renderer or a frame";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p view still shows its surface (live, no failure panel): it was not told of a
/// failure yet.
[[nodiscard]] ::testing::AssertionResult notToldYet(const View3D& view)
{
    if (!view.isLive() || view.failurePanel() != nullptr)
    {
        return ::testing::AssertionFailure() << "the view was told at once";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p view gave its surface up and shows its failure panel with @p reason.
[[nodiscard]] ::testing::AssertionResult showsFailure(const View3D& view, const QString& reason)
{
    if (view.isLive() || view.failurePanel() == nullptr)
    {
        return ::testing::AssertionFailure() << "no failure panel";
    }
    if (view.failurePanel()->reason() != reason)
    {
        return ::testing::AssertionFailure()
               << "the panel's reason: " << view.failurePanel()->reason().toStdString();
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p hook recorded one report, a BugError's.
[[nodiscard]] ::testing::AssertionResult reportedOneBug(const RecordingGuardHook& hook)
{
    if (hook.failures().size() != 1 || hook.failures().front().kind != Guard::Failure::Kind::BUG)
    {
        return ::testing::AssertionFailure()
               << hook.failures().size() << " reports, not one BugError's";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p image, the frame @p widget drew of @p view's scene, is the widget's framebuffer's
/// size, as the host's viewport, not uniformly the background, and its drawn bounding box within
/// kTolerance of the CPU's projection of the scene (the pixels whose @p samples its triangles
/// cover); and whether the widget's renderer planned the scene's objects.
[[nodiscard]] ::testing::AssertionResult isFrameOfTheScene(const QImage&            image,
                                                           const GlSceneWidget&     widget,
                                                           const View3D&            view,
                                                           std::span<const QPointF> samples)
{
    const Scene3DOrchestrator* const orchestrator = view.orchestrator();
    const RealisticRenderer* const   renderer     = widget.renderer();
    if (orchestrator == nullptr || renderer == nullptr)
    {
        return ::testing::AssertionFailure() << "no scene or no renderer";
    }
    if (plannedObjects(*renderer) != orchestrator->getObjects().size())
    {
        return ::testing::AssertionFailure() << "the plan is not of the scene's objects";
    }
    const QSize size = framebufferSizeOf(widget);
    if (image.size() != size)
    {
        return ::testing::AssertionFailure()
               << "a frame of " << image.width() << " x " << image.height() << ", not "
               << size.width() << " x " << size.height();
    }
    const ViewportDimensions& viewport = orchestrator->getViewport();
    if (QSize(viewport.getFramebufferWidth(), viewport.getFramebufferHeight()) != size)
    {
        return ::testing::AssertionFailure()
               << "the host's viewport is " << viewport.getFramebufferWidth() << " x "
               << viewport.getFramebufferHeight();
    }
    const FrameCoverage coverage = frameCoverage(image, kBackground);
    if (!coverage.valid || coverage.uniform)
    {
        return ::testing::AssertionFailure() << "nothing drawn";
    }
    return boundsWithin(coverage.drawnBounds,
                        projectedCoveredPixels(orchestrator->getObjects(),
                                               orchestrator->getCamera(), size, samples),
                        kTolerance);
}

/// Why a QOpenGLWidget gets no OpenGL context on this platform: one of the test's own (a window
/// of its own, never shown) grabbed with Qt's warnings held, which go into the reason when it got
/// none and back to the log (where they fail the test) when it got one; nothing when it got one.
/// The widget's context is current afterwards.
[[nodiscard]] std::optional<std::string> openGlWidgetContextMissing()
{
    std::vector<QString> messages;
    bool                 valid = false;
    {
        QtMessageHold hold;
        {
            QOpenGLWidget probe;
            probe.resize(kViewSize);
            static_cast<void>(probe.grabFramebuffer());
            valid = probe.isValid();
        }
        messages = hold.release();
    }
    if (valid)
    {
        for (const QString& message : messages)
        {
            qWarning().noquote() << message;
        }
        return std::nullopt;
    }
    std::string reason = "a QOpenGLWidget gets no OpenGL context on " +
                         QGuiApplication::platformName().toStdString();
    if (!messages.empty())
    {
        const QStringList list(messages.begin(), messages.end());
        reason += " (Qt: " + list.join(QStringLiteral("; ")).toStdString() + ")";
    }
    return reason;
}

/// @p watched while it is still @p view's surface (alive, not given up after a failure), else null.
[[nodiscard]] GlSceneWidget* liveSurface(const QPointer<GlSceneWidget>& watched, const View3D& view)
{
    GlSceneWidget* const widget = watched.data();
    if (widget == nullptr || view.surface() != widget)
    {
        return nullptr;
    }
    return widget;
}

/// What is left of a widget's renderer when its context goes, seen after the widget's own slot
/// (connected later: Qt calls the slots in the order of their connections).
class ContextDestructionWatch
{
public:
    explicit ContextDestructionWatch(GlSceneWidget& widget) : m_widget(&widget)
    {
        QObject::connect(widget.context(), &QOpenGLContext::aboutToBeDestroyed, &m_receiver,
                         [this] { record(); });
    }

    /// Whether the context went once, and the renderer was released before without an OpenGL
    /// error.
    [[nodiscard]] ::testing::AssertionResult releasedOnce() const
    {
        if (m_calls != 1 || !m_released || m_widget->renderer() != nullptr)
        {
            return ::testing::AssertionFailure()
                   << m_calls << " destructions, released: " << m_released;
        }
        if (!m_errors.empty())
        {
            return ::testing::AssertionFailure()
                   << "OpenGL errors: " << GlErrors::errorStrings(m_errors);
        }
        return ::testing::AssertionSuccess();
    }

private:
    void record()
    {
        ++m_calls;
        m_released = m_widget->renderer() == nullptr;
        m_errors   = widgetErrors(*m_widget);
    }

    GlSceneWidget*      m_widget;
    QObject             m_receiver;
    int                 m_calls{0};
    bool                m_released{false};
    std::vector<GLenum> m_errors;
};

/// A test's 3D backend: OpenGL available, and surfaces that are GlSceneWidgets whose renderers
/// the test's factory makes.
class GlSceneWidgetBackend final : public View3DBackend
{
public:
    explicit GlSceneWidgetBackend(GlSceneWidget::RendererFactory renderers)
      : m_renderers(std::move(renderers))
    {
    }

    [[nodiscard]] bool               viewsOffered() override { return true; }
    [[nodiscard]] View3DAvailability availability() override
    {
        return {.available = true,
                .renderer  = QStringLiteral("test"),
                .version   = QStringLiteral("test"),
                .reason    = {}};
    }
    [[nodiscard]] View3DSurface* makeSurface(QWidget& parent, View3DSurfaceHost& host) override
    {
        return makeChild<GlSceneWidget>(&parent, host,
                                        DesktopView3DBackend::kFallbackMaxTextureSize, m_renderers);
    }
    [[nodiscard]] QString graphicsDescription() const override { return QStringLiteral("test"); }

private:
    GlSceneWidget::RendererFactory m_renderers;
};

/// The fixture: the gl suites' own, with a design, the services of a backend and a 3D view.
class GlSceneWidgetOpenGl : public OpenGlTest
{
protected:
    void SetUp() override
    {
        OpenGlTest::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }
        const QString platform = QGuiApplication::platformName();
        if (!GlSupport::mayProbeOn(platform))
        {
            GTEST_SKIP() << "no QOpenGLWidget on the Qt platform " << platform.toStdString()
                         << " (it warns when it is made)";
        }
        if (const std::optional<std::string> refused = widgetsRefused(); refused.has_value())
        {
            GTEST_SKIP() << *refused;
        }
        // Before the test's widget can warn: on xcb a widget gets a context, elsewhere (cocoa) it
        // may not, which skips the suite.
        if (platform != QStringLiteral("xcb"))
        {
            const std::optional<std::string> missing = openGlWidgetContextMissing();
            restoreFixtureContext();
            if (missing.has_value())
            {
                GTEST_SKIP() << *missing;
            }
        }
        // Loaded only where the suite runs.
        m_design = std::make_unique<ExampleDesign>(ExampleDesign::kSimpleModelRocket);
    }

    /// A view of the design on @p backend, kViewSize large, its background opaque black,
    /// rendering.
    [[nodiscard]] std::unique_ptr<View3D> startedView(View3DBackend& backend) const
    {
        GuiServices services = m_services.services();
        services.setView3DBackend(&backend);
        auto view = std::make_unique<View3D>(m_design->document(), services, nullptr);
        view->resize(kViewSize);
        view->setCustomBackgroundColor(QColor(0, 0, 0));
        view->startRendering();
        return view;
    }

    /// The view's surface as the OpenGL widget it is, or null after a test failure (the view's
    /// failure's reason).
    [[nodiscard]] static GlSceneWidget* sceneWidgetOf(const View3D& view)
    {
        auto* const widget = dynamic_cast<GlSceneWidget*>(view.surface());
        if (widget == nullptr)
        {
            ADD_FAILURE() << "the view's surface is no GlSceneWidget: "
                          << (view.failurePanel() != nullptr
                                  ? view.failurePanel()->reason().toStdString()
                                  : std::string("no failure"));
        }
        return widget;
    }

    /// Why the test cannot go on when @p watched got no context or is no longer @p view's surface
    /// (a widget without one fails, and its view deletes it at the next turn of the event loop): a
    /// failure on xcb, which gives one; the fixture's context current again and @p window hidden.
    /// Nothing when the widget is @p view's surface and has its context.
    [[nodiscard]] std::optional<std::string> missingContext(const QPointer<GlSceneWidget>& watched,
                                                            const View3D&                  view,
                                                            QWidget& window) const
    {
        if (const GlSceneWidget* const widget = liveSurface(watched, view);
            widget != nullptr && widget->isValid())
        {
            return std::nullopt;
        }
        if (QGuiApplication::platformName() == QStringLiteral("xcb"))
        {
            ADD_FAILURE() << "the widget got no OpenGL context on xcb";
        }
        window.hide();
        EXPECT_TRUE(context().makeCurrent(&surface()));
        return "the widget got no OpenGL context on " +
               QGuiApplication::platformName().toStdString();
    }

    /// The fixture's context current again (the widget makes its own current).
    void restoreFixtureContext() const { EXPECT_TRUE(context().makeCurrent(&surface())); }

    /// Whether the largest texture of @p widget's lookup and of @p backend is this context's
    /// GL_MAX_TEXTURE_SIZE (the backend's probe's).
    [[nodiscard]] ::testing::AssertionResult texturesOfTheProbe(
        const GlSceneWidget& widget, const DesktopView3DBackend& backend) const
    {
        restoreFixtureContext();
        const int maxTextureSize = integerState(GL_MAX_TEXTURE_SIZE);
        if (widget.textureLookup().maxTextureSize() != maxTextureSize ||
            backend.maxTextureSize() != maxTextureSize)
        {
            return ::testing::AssertionFailure()
                   << "the lookup's " << widget.textureLookup().maxTextureSize()
                   << ", the backend's " << backend.maxTextureSize() << ", OpenGL's "
                   << maxTextureSize;
        }
        return ::testing::AssertionSuccess();
    }

    /// The drawn frame of @p view's surface @p widget (a grab, with its paint) against the CPU's
    /// projection of the view's scene (isFrameOfTheScene()).
    static void expectFrameOfTheScene(GlSceneWidget& widget, const View3D& view,
                                      const std::string& when)
    {
        const QImage image = widget.grabFramebuffer();
        EXPECT_TRUE(isFrameOfTheScene(image, widget, view, sampleOffsetsOfWidget(widget))) << when;
    }

    /// Where the samples of @p widget's renderer's scene target lie in a pixel (its centre without
    /// a renderer or multisampling), read in the widget's context.
    [[nodiscard]] static std::vector<QPointF> sampleOffsetsOfWidget(GlSceneWidget& widget)
    {
        const RealisticRenderer* const renderer = widget.renderer();
        if (renderer == nullptr)
        {
            return {kPixelCentre.begin(), kPixelCentre.end()};
        }
        widget.makeCurrent();
        const Result<GlFunctions> gl = GlFunctions::current();
        std::vector<QPointF>      samples{kPixelCentre.begin(), kPixelCentre.end()};
        if (gl.has_value())
        {
            samples = sampleOffsetsOf(*gl, renderer->sceneTarget().multisampleFramebuffer(),
                                      renderer->sceneSampleCount());
        }
        widget.doneCurrent();
        return samples;
    }

    /// The application's preferences of the tests' services.
    [[nodiscard]] Preferences& preferences() noexcept { return m_services.preferences(); }

private:
    TestGuiServices m_services;
    /// The design "A simple model rocket".
    std::unique_ptr<ExampleDesign> m_design;
};

TEST_F(GlSceneWidgetOpenGl, InitializesTheContextsStateBeforeItsFirstFrame)
{
    GlSceneWidgetBackend          backend(&testRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    GlSceneWidget* const          widget = watched.data();
    ASSERT_NE(widget, nullptr);
    EXPECT_TRUE(madeWithoutAContext(*widget));

    // A grab while the host draws nothing (stopped): initializeGL() alone, and an empty paint.
    view->stopRendering();
    static_cast<void>(widget->grabFramebuffer());
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    EXPECT_TRUE(initializedWithoutAFrame(*widget));

    // Rendering again: the renderer made at the first paint that has a frame.
    view->startRendering();
    expectFrameOfTheScene(*widget, *view, "the first frame");
    EXPECT_TRUE(drewWithRenderer(*widget, 1));
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, TheApplicationsBackendMakesItAndItDrawsTheHostsScene)
{
    // DesktopView3DBackend on this platform, with its real probe: its surface is the widget, whose
    // textures take the probe's largest texture.
    DesktopView3DBackend          backend(preferences());
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    GlSceneWidget* const          widget = watched.data();
    ASSERT_NE(widget, nullptr);
    EXPECT_TRUE(texturesOfTheProbe(*widget, backend));
    static_cast<void>(widget->grabFramebuffer());
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    expectFrameOfTheScene(*widget, *view, "the application's surface");
    EXPECT_TRUE(drewWithRenderer(*widget, 1));
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, FollowsAResizeOfItsWindow)
{
    GlSceneWidgetBackend          backend(&testRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    ASSERT_FALSE(watched.isNull());
    showOffTheScreen(*view);
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    GlSceneWidget* const widget = watched.data();
    ASSERT_NE(widget, nullptr);
    EXPECT_EQ(widget->size(), kViewSize);
    expectFrameOfTheScene(*widget, *view, "shown");

    // resizeGL(): the host's viewport, then the renderer's targets at the next frame.
    view->resize(kResizedViewSize);
    settle();
    GlSceneWidget* const resized = liveSurface(watched, *view);
    ASSERT_NE(resized, nullptr) << "the widget failed after the resize";
    EXPECT_EQ(resized->size(), kResizedViewSize);
    EXPECT_EQ(view->orchestrator()->getViewport().getFramebufferWidth(),
              framebufferSizeOf(*resized).width());
    expectFrameOfTheScene(*resized, *view, "resized");
    EXPECT_TRUE(drewWithRenderer(*resized, 1));
    view->hide();
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, TellsItsHostASizeItGotWhileHiddenAtItsFirstPaint)
{
    // A view never shown whose layout gives its surface a new size: the widget gets no resize
    // event (Qt keeps it pending), so no resizeGL(), and the host still has the size of its scene.
    GlSceneWidgetBackend          backend(&testRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    GlSceneWidget* const          widget = watched.data();
    ASSERT_NE(widget, nullptr);
    view->resize(kResizedViewSize);
    view->layout()->invalidate();
    view->layout()->activate();
    ASSERT_EQ(widget->size(), kResizedViewSize);
    ASSERT_EQ(view->orchestrator()->getViewport().getWindowWidth(), kViewSize.width());

    // A grab makes the context and the framebuffer object at the widget's size, without
    // resizeGL(): the widget tells the host before the frame (handlePendingResize()).
    static_cast<void>(widget->grabFramebuffer());
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    EXPECT_EQ(view->orchestrator()->getViewport().getWindowWidth(), kResizedViewSize.width());
    expectFrameOfTheScene(*widget, *view, "after a resize while hidden");
    EXPECT_TRUE(drewWithRenderer(*widget, 1));
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, ReleasesItsRendererWhenItsContextGoesAndMakesItAgain)
{
    // The window the view moves into (declared first: it outlives the view, its child then).
    QWidget otherWindow;
    otherWindow.resize(kViewSize);
    GlSceneWidgetBackend          backend(&testRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    ASSERT_FALSE(watched.isNull());
    showOffTheScreen(*view);
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    GlSceneWidget* const widget = watched.data();
    ASSERT_NE(widget, nullptr);
    EXPECT_TRUE(drewWithRenderer(*widget, 1));

    // Another top-level window: Qt destroys the widget's context, after the widget released its
    // renderer.
    const ContextDestructionWatch watch(*widget);
    view->setParent(&otherWindow);
    EXPECT_TRUE(watch.releasedOnce());

    // Shown there: a new context, a renderer made again in it.
    view->show();
    showOffTheScreen(otherWindow);
    if (const std::optional<std::string> missing = missingContext(watched, *view, otherWindow))
    {
        GTEST_SKIP() << *missing;
    }
    GlSceneWidget* const moved = watched.data();
    ASSERT_NE(moved, nullptr);
    expectFrameOfTheScene(*moved, *view, "in the other window");
    EXPECT_TRUE(drewWithRenderer(*moved, 2));
    otherWindow.hide();
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, ARendererThatCannotBeMadeReachesTheHostsFailurePanelLater)
{
    GlSceneWidgetBackend          backend(&failingRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    GlSceneWidget* const          widget = watched.data();
    ASSERT_NE(widget, nullptr);
    static_cast<void>(widget->grabFramebuffer());
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    EXPECT_TRUE(failedWith(*widget, injectedFailure()));
    // Not from inside initializeGL() or paintGL(): the host knows at the next turn.
    EXPECT_TRUE(notToldYet(*view));

    settle();
    EXPECT_TRUE(showsFailure(*view, injectedFailure()));
    EXPECT_TRUE(watched.isNull());
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, AnExceptionOutOfAPaintIsReportedAndFailsTheWidget)
{
    // A renderer released before its first frame: render() throws a BugError, which Guard reports
    // (a BugError out of paintGL() would end the program on macOS).
    GlSceneWidgetBackend          backend(&releasedRenderer);
    const RecordingGuardHook      hook;
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    GlSceneWidget* const          widget = watched.data();
    ASSERT_NE(widget, nullptr);
    static_cast<void>(widget->grabFramebuffer());
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    EXPECT_TRUE(reportedOneBug(hook));
    // Nothing more: a second grab draws nothing and reports nothing.
    static_cast<void>(widget->grabFramebuffer());
    EXPECT_TRUE(reportedOneBug(hook));

    settle();
    EXPECT_TRUE(showsFailure(*view, GlSceneWidget::internalErrorReason()));
    EXPECT_TRUE(watched.isNull());
    restoreFixtureContext();
}

TEST_F(GlSceneWidgetOpenGl, CapturesTheFrameItShowsAtItsFramebufferSize)
{
    // View3DSurface::captureFrame() (Milestone 6 run 4, part V3: GLScenePanel's image capture,
    // RocketFigure3d.captureImage()): the host's frame rendered and presented through the gamma
    // pass into a framebuffer object of the widget's own, read back at the framebuffer's size (the
    // widget's size times its device pixel ratio), the frame's two checks (U-M6-4), no OpenGL error
    // left, and the widget's own frames drawn as before. A widget without a context yet, or whose
    // host draws nothing, gives none.
    GlSceneWidgetBackend          backend(&testRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    GlSceneWidget* const          made = watched.data();
    ASSERT_NE(made, nullptr);
    const Result<QImage> early = made->captureFrame();
    ASSERT_FALSE(early.has_value());
    EXPECT_EQ(early.error().message, GlSceneWidget::noContextYetReason().toStdString());
    showOffTheScreen(*view);
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    GlSceneWidget* const widget = watched.data();
    ASSERT_NE(widget, nullptr);

    const Result<QImage> captured = widget->captureFrame();
    ASSERT_TRUE(captured.has_value()) << captured.error().message;
    EXPECT_EQ(captured->format(), QImage::Format_ARGB32);
    EXPECT_EQ(captured->devicePixelRatio(), 1.0);
    EXPECT_EQ(widget->framesCaptured(), 1);
    EXPECT_TRUE(isFrameOfTheScene(*captured, *widget, *view, sampleOffsetsOfWidget(*widget)));
    EXPECT_TRUE(withoutErrors(*widget));
    expectFrameOfTheScene(*widget, *view, "after a capture");
    EXPECT_TRUE(drewWithRenderer(*widget, 1));

    view->stopRendering();
    const Result<QImage> stopped = widget->captureFrame();
    ASSERT_FALSE(stopped.has_value());
    EXPECT_EQ(stopped.error().message, GlSceneWidget::noFrameReason().toStdString());
    EXPECT_EQ(widget->framesCaptured(), 1);
    EXPECT_FALSE(widget->hasFailed());
    EXPECT_TRUE(withoutErrors(*widget));
    view->hide();
    restoreFixtureContext();
}

/// The reason a capture gives, and fails its widget for, when it finds GL_INVALID_ENUM left
/// (leaveInvalidEnum()).
[[nodiscard]] QString pendingInvalidEnumReason()
{
    return QStringLiteral("OpenGL error during 'before 3D view capture': GL_INVALID_ENUM");
}

/// Whether a capture of @p widget fails for @p reason, captures nothing and fails the widget for
/// it, its @p view not told yet (a zero-time timer tells it).
[[nodiscard]] ::testing::AssertionResult captureFailsTheWidget(GlSceneWidget& widget,
                                                               const View3D&  view,
                                                               const QString& reason)
{
    const Result<QImage> captured = widget.captureFrame();
    if (captured.has_value())
    {
        return ::testing::AssertionFailure() << "a capture";
    }
    if (captured.error().message != reason.toStdString())
    {
        return ::testing::AssertionFailure() << "the capture's error: " << captured.error().message;
    }
    if (widget.framesCaptured() != 0 || !widget.hasFailed() || widget.failureReason() != reason)
    {
        return ::testing::AssertionFailure()
               << widget.framesCaptured() << " captured, failed: " << widget.hasFailed() << ", "
               << widget.failureReason().toStdString();
    }
    return notToldYet(view);
}

TEST_F(GlSceneWidgetOpenGl, AnOpenGlErrorLeftBeforeACaptureFailsTheWidgetAsAPaintWould)
{
    // An OpenGL error left between two frames fails the next frame ("before 3D view frame":
    // RealisticRenderer::render()). A capture in between drains it: it fails the widget for it as
    // that paint would, and the host shows its failure panel at the next turn of the event loop.
    GlSceneWidgetBackend          backend(&testRenderer);
    const std::unique_ptr<View3D> view = startedView(backend);
    const QPointer<GlSceneWidget> watched(sceneWidgetOf(*view));
    showOffTheScreen(*view);
    if (const std::optional<std::string> missing = missingContext(watched, *view, *view))
    {
        GTEST_SKIP() << *missing;
    }
    GlSceneWidget* const widget = watched.data();
    ASSERT_NE(widget, nullptr);
    static_cast<void>(widget->grabFramebuffer());
    EXPECT_TRUE(drewWithRenderer(*widget, 1));
    leaveInvalidEnum(*widget);
    EXPECT_TRUE(captureFailsTheWidget(*widget, *view, pendingInvalidEnumReason()));

    settle();
    EXPECT_TRUE(showsFailure(*view, pendingInvalidEnumReason()));
    EXPECT_TRUE(watched.isNull());
    view->hide();
    restoreFixtureContext();
}

}  // namespace

}  // namespace QtRocket::Gui::Test
