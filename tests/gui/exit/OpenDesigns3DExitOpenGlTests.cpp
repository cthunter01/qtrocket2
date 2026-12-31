// The gl exit of Milestone 6's 3D view (gui.opengl; plan section 13.6's exit E3 with the critic's
// G7; Milestone 6 run 4, part E2): design windows of the application whose 3D views draw with
// OpenGL, on the application's 3D backend (DesktopView3DBackend with its real probe: the views'
// surfaces are GlSceneWidgets, each with the renderer of its own context), where Qt shows a
// QOpenGLWidget (xcb, cocoa). The suites skip, with the reason, on the offscreen and the minimal
// platform (a QOpenGLWidget warns when it is made there: dev, tidy, asan and tsan run gui.opengl
// offscreen, ci-gcc and ci-clang on xcb) and where a QOpenGLWidget gets no context (cocoa: macOS
// is an experiment, U-M6-5); on xcb, which gives one, a window's surface without a context fails
// the test. Every window is kept off the screen (Qt::WA_DontShowOnScreen, set as its native window
// is made: OffTheScreen), and its surface is reached after the event loop ran only through a
// QPointer, while it is still its view's surface (a surface that failed is given up and deleted).
// What a test checks of a frame is U-M6-4's alone (FrameCoverage.h): the frame is not uniformly its
// background, and its drawn box lies within +-2 pixels of the CPU's projection of the scene.
//
// OpenDesigns3DExitOpenGl: windows of OpenRocket's examples (exit/OpenDesigns.h), each opened
// through File > Open of a New design's window (exit/OpenDesignWindows.h) as a user opens it, in
// the environment of the exits (DesignFileEnvironment with the six presets of the examples over the
// bundled motors, OpenRocket's materials, the tests' doubles of the other services: the scripted
// questions, an executor that runs nothing, the design view's estimate off), at the level of detail
// LOW (the application's default quality: no multisampling, ExampleRendersOpenGl draws MEDIUM's),
// the figure holder sized as a user sizes the window and its divider (a frame 240 pixels high and
// 640 wide, or as narrow as the window lets it be where its style makes that wider, as macOS's
// does, times the screen's device pixel ratio; every check takes the frame's size as it is), the
// view combo box chosen as a user chooses it:
// - OpenDesigns3DExitOpenGlEach (three examples: the simplest, one with the design's own decal
//   images and boosters, one with pods): in "3D Figure", "3D Unfinished" and "3D Finished" the 3D
//   view shows, live and rendering, its surface draws frames of the mode with one renderer, without
//   a failure or an OpenGL error; the frame captured (View3DSurface::captureFrame(), as "Capture"
//   and a save's preview take it, before the overlay is composited) on the design's 3D background
//   black, then white (its document preference RocketPanel.3DBackgroundColor: a design's black and
//   white paints), of the framebuffer's size, not uniformly the background, the union of the drawn
//   boxes within +-2 pixels of the CPU's projection of the scene's objects at the scene target's
//   samples (RendererTestSupport.h's projectedCoveredPixels(), sampleOffsetsOf()), the selection
//   (the first body tube, which a click on the 3D view selected first: the first stage File > Open
//   selects has no 3D objects) 5 pixels wider (the outline), and the carets where they are drawn
//   (projectedCaretPixels()); "Capture" in "3D Finished", saved to a file (DesignViewCapture: the
//   frame with the overlay, the figure holder's size, a PNG file Qt reads); then the side view and
//   "3D Finished" again: frames come again from the same renderer;
// - ASaveMadeInThreeDHoldsAPreviewOfThatView: with FilePreviewViewType "Figure3D", File > Save as
//   while "3D Figure" shows: the archive's second entry preview.png, a PNG of 1000 x 600..800
//   (SavedPreviewChecks.h), the size Java's scaleForPreview() gives the frame
//   (DesignViewImage::previewLayout()); the surface captured it, and draws on without an error;
// - AWindowClosedWithALiveThreeDViewReleasesItsRenderer (the critic's G7): two windows live in 3D
//   at once (two contexts, two renderers and their caches), the first closed with File > Close:
//   every object of its renderer (its passes' framebuffers, textures, programs and renderbuffer,
//   the optional passes' among them, which it has whether they draw or not: the shadow map, ambient
//   occlusion's output and the rotation pivot marker; the vertex arrays of its meshes with their
//   vertex and index buffers, the textures of the design's decal images) is gone from its context
//   before the context goes (released with the context current, GlSceneWidget's destructor), which
//   reports no OpenGL error then, nothing is reported or warned; the second window draws and
//   captures on.
// RocketPanel3DStressOpenGl: the two structural tests of OpenRocket's RocketPanel3DStressTest
// (rocket_panel_3d_stress_tests.cpp ports them on the headless backend, where their scene runs in
// every preset) on OpenGL: Java's harness, a design view of TestRockets' Alpha III as a window of
// its own, whose 3D view's frames (awaitFresh3DFrame(): the surface's frames rendered) and capture
// (RocketFigure3d.captureImage(): View3DImage::capture()) are drawn by the surface's renderer, of
// the scene the test reads (the renderer's last plan names the scene's objects).
//
// Its cost (one process, gui.opengl): each window's renderer compiles its programs once (llvmpipe:
// most of a test's time), its frames are small; see the run's notes for the measurements.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QComboBox>
#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QGuiApplication>
#include <QImage>
#include <QMessageLogContext>
#include <QObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLWidget>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QWindow>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "ImageReadback.h"
#include "ManualSimulationExecutor.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/View3DImage.h"
#include "QtRocket/gui/figure3d/AmbientOcclusionPass.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/CaretsPass.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"
#include "QtRocket/gui/figure3d/FxaaPass.h"
#include "QtRocket/gui/figure3d/GeometryPass.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/GlSceneWidget.h"
#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/figure3d/OutlinePass.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/gui/figure3d/QtMessageHold.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/figure3d/ShadowPass.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/figure3d/View3DFailurePanel.h"
#include "QtRocket/gui/figure3d/WeightedBlendedTransparency.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "exit/ScenarioInput.h"
#include "figure/FigureMouse.h"
#include "figure/RocketPanel3DTestSupport.h"
#include "figure3d/RendererTestSupport.h"
#include "file/DesignFileEnvironment.h"
#include "motor/TestMotorDatabase.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::figureSizeOf;
using Gui::Test::OpenDesign;
using Gui::Test::sizeFigureHolder;
using Gui::Test::ScenarioInput::click;
using Gui::Test::ScenarioInput::settle;
using Gui::Test::ScenarioInput::settleAndDelete;
using Gui::Test::ScenarioInput::triggerAction;

/// The figure holder of a design window: a frame of a few hundred pixels (llvmpipe), 640 x 240, or
/// as narrow as the window lets it be where that is wider (sized(): the narrowest holder depends on
/// the style, about 605 pixels with Fusion, more with macOS's wider buttons).
constexpr QSize kHolderSize{640, 240};
/// The tolerance of a drawn box (FrameCoverage: the rasteriser, FXAA).
constexpr int kTolerance = 2;
/// The outline's width (OutlinePass::kSelectionOutlineWidth framebuffer pixels).
constexpr int kOutlineWidth = static_cast<int>(OutlinePass::kSelectionOutlineWidth);
/// Java's harness's panel (setPreferredSize(new Dimension(900, 600))), in a frame of a few hundred
/// pixels: RocketPanel's own preferred size.
constexpr QSize kStressPanelSize = RocketPanel::kPreferredSize;
/// The inner tube's offsets' tolerance (assertEquals(..., 1.0e-5)).
constexpr double kOffsetTolerance = 1.0e-5;
/// How many times the inner tube's offset changes.
constexpr int kOffsetIterations = 6;

/// A 3D background a frame is captured on: opaque black or opaque white, exact in every encoding.
struct Background
{
    std::string_view name;
    /// The design's 3D background colour (sRGB).
    Color color;
    /// The pixel it gives.
    QRgb pixel{0};
};
/// The two backgrounds of every checked frame (a design's black and white paints).
constexpr std::array kBackgrounds{
    Background{.name = "black", .color = Color(0, 0, 0), .pixel = qRgba(0, 0, 0, 255)},
    Background{.name = "white", .color = Color(255, 255, 255), .pixel = qRgba(255, 255, 255, 255)}};

/// A 3D view of the view combo box and its mode.
struct ThreeDView
{
    DesignViewType type;
    RenderMode     mode;
};
/// The 3D views in the combo box's order.
constexpr std::array kThreeDViews{
    ThreeDView{.type = DesignViewType::FIGURE_3D, .mode = RenderMode::XRAY},
    ThreeDView{.type = DesignViewType::UNFINISHED, .mode = RenderMode::UNFINISHED},
    ThreeDView{.type = DesignViewType::FINISHED, .mode = RenderMode::FINISHED}};

/// The examples whose windows OpenDesigns3DExitOpenGlEach opens: the simplest, one with the
/// design's own decal images and boosters, one with pods.
constexpr std::array<std::string_view, 3> kExamples{"example_a_simple_model_rocket",
                                                    "example_parallel_booster_staging",
                                                    "example_pods_airframes_and_winglets"};
/// The design of the second window of the closing test.
constexpr std::string_view kSecondExample = "example_clustered_motors";

/// The name of @p type in a failure ("3D Finished").
[[nodiscard]] std::string viewName(DesignViewType type)
{
    return QtStrings::toUtf8(RocketPanel::viewTypeText(type));
}

/// The example named @p name (an example of exit/OpenDesigns.h), or null after a test failure.
[[nodiscard]] const OpenDesign* exampleNamed(std::string_view name)
{
    const OpenDesign* const design = Gui::Test::findOpenDesign(name);
    if (design == nullptr || design->source != Gui::Test::OpenDesignSource::EXAMPLE)
    {
        ADD_FAILURE() << "no example " << name;
        return nullptr;
    }
    return design;
}

/// The examples of kExamples, for the parametrized suite.
[[nodiscard]] std::vector<OpenDesign> threeDExitExamples()
{
    std::vector<OpenDesign> examples;
    for (const std::string_view name : kExamples)
    {
        if (const OpenDesign* const design = Gui::Test::findOpenDesign(name); design != nullptr)
        {
            examples.push_back(*design);
        }
    }
    return examples;
}

/// The design view of @p window (every design window has one).
[[nodiscard]] RocketPanel& rocketPanelOf(const MainWindow& window)
{
    RocketPanel* const panel = window.componentRocketPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// The width of the narrowest figure holder of @p window's design view @p panel: the holder's with
/// the window as narrow as it may be (its minimum width, that of the widest page of its tabs: the
/// button rows of the Motors & Configuration and Flight simulations tabs, as wide as the style
/// makes their buttons).
[[nodiscard]] int narrowestFigureHolderWidth(MainWindow& window, const RocketPanel& panel)
{
    window.resize(window.minimumSizeHint().width(), window.height());
    Gui::Test::settleWindows();
    return figureSizeOf(panel).width();
}

/// Chooses @p type in the view combo box of @p panel as a user does, then settles.
void chooseView(const RocketPanel& panel, DesignViewType type)
{
    const int index = panel.viewSelector().findText(RocketPanel::viewTypeText(type));
    ASSERT_GE(index, 0) << viewName(type);
    Gui::Test::chooseItem(panel.viewSelector(), index);
    settle();
}

/// The size of @p widget's framebuffer, of its frames: its size times its device pixel ratio.
[[nodiscard]] QSize framebufferSizeOf(const QWidget& widget)
{
    return widget.size() * widget.devicePixelRatio();
}

/// The errors OpenGL reports in @p widget's context now (cleared), made current for it.
[[nodiscard]] std::vector<GLenum> widgetErrors(GlSceneWidget& widget)
{
    widget.makeCurrent();
    const Result<GlFunctions> gl = GlFunctions::current();
    std::vector<GLenum>       errors;
    if (gl.has_value())
    {
        errors = GlErrors::drainErrors(*gl);
    }
    else
    {
        ADD_FAILURE() << gl.error().message;
    }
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

/// Where the samples of @p widget's renderer's scene target lie in a pixel (its centre without a
/// renderer or multisampling), read in the widget's context.
[[nodiscard]] std::vector<QPointF> sampleOffsetsOfWidget(GlSceneWidget& widget)
{
    std::vector<QPointF> samples{Gui::Test::kPixelCentre.begin(), Gui::Test::kPixelCentre.end()};
    const RealisticRenderer* const renderer = widget.renderer();
    if (renderer == nullptr)
    {
        return samples;
    }
    widget.makeCurrent();
    if (const Result<GlFunctions> gl = GlFunctions::current(); gl.has_value())
    {
        samples = Gui::Test::sampleOffsetsOf(*gl, renderer->sceneTarget().multisampleFramebuffer(),
                                             renderer->sceneSampleCount());
    }
    widget.doneCurrent();
    return samples;
}

/// Why a QOpenGLWidget gets no OpenGL context on this platform (GlSceneWidgetOpenGl's probe): one
/// of the test's own, never shown, grabbed with Qt's warnings held, which go into the reason when
/// it got none and back to the log (where they fail the test) when it got one; nothing when it got
/// one.
[[nodiscard]] std::optional<std::string> openGlWidgetContextMissing()
{
    std::vector<QString> messages;
    bool                 valid = false;
    {
        QtMessageHold hold;
        {
            QOpenGLWidget probe;
            probe.resize(kHolderSize);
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

/// Java's Vector3f.equals(Object): the three components' Float.floatToIntBits alike.
[[nodiscard]] bool javaEquals(const Vector3f& a, const Vector3f& b) noexcept
{
    return std::bit_cast<std::uint32_t>(a.x) == std::bit_cast<std::uint32_t>(b.x) &&
           std::bit_cast<std::uint32_t>(a.y) == std::bit_cast<std::uint32_t>(b.y) &&
           std::bit_cast<std::uint32_t>(a.z) == std::bit_cast<std::uint32_t>(b.z);
}

/// The first component of @p rocket (pre-order, the rocket left out: getAllChildren()) of the
/// class @p Component, or null.
template <class Component>
[[nodiscard]] Component* firstOfClass(Rocket& rocket)
{
    for (RocketComponent& component : rocket.subtree(false))
    {
        if (auto* const found = dynamic_cast<Component*>(&component); found != nullptr)
        {
            return found;
        }
    }
    return nullptr;
}

/// Keeps the windows a test shows off the screen: Qt::WA_DontShowOnScreen on every top-level
/// widget as its native window is made (QEvent::WinIdChange, which QWidget::create() sends before
/// the window is shown), as the gl suites show their windows (the window is visible to Qt, laid
/// out and painted, its native window never shown: under xcb and on cocoa alike). Installed on the
/// application while it lives.
class OffTheScreen final : public QObject
{
public:
    OffTheScreen() { QCoreApplication::instance()->installEventFilter(this); }
    ~OffTheScreen() override { QCoreApplication::instance()->removeEventFilter(this); }
    OffTheScreen(const OffTheScreen&)            = delete;
    OffTheScreen& operator=(const OffTheScreen&) = delete;
    OffTheScreen(OffTheScreen&&)                 = delete;
    OffTheScreen& operator=(OffTheScreen&&)      = delete;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::WinIdChange)
        {
            if (auto* const widget = qobject_cast<QWidget*>(watched);
                widget != nullptr && widget->isWindow())
            {
                widget->setAttribute(Qt::WA_DontShowOnScreen);
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

/// The OpenGL surface of @p view, while it is the view's surface (alive, not given up), else null.
[[nodiscard]] GlSceneWidget* liveSurfaceOf(const View3D& view)
{
    return dynamic_cast<GlSceneWidget*>(view.surface());
}

/// Whether @p window was kept off the screen: Qt shows it, its native window is not shown.
[[nodiscard]] ::testing::AssertionResult keptOffTheScreen(const QWidget& window)
{
    if (!window.isVisible() || !window.testAttribute(Qt::WA_DontShowOnScreen) ||
        (window.windowHandle() != nullptr && window.windowHandle()->isVisible()))
    {
        return ::testing::AssertionFailure() << "a window is on the screen, or not shown";
    }
    return ::testing::AssertionSuccess();
}

/// The kinds of OpenGL objects a renderer holds.
enum class GlObjectKind : std::uint8_t
{
    FRAMEBUFFER,
    TEXTURE,
    PROGRAM,
    RENDERBUFFER,
    VERTEX_ARRAY,
    BUFFER,
};
/// The kinds in their order, with their names in a failure.
constexpr std::array kGlObjectKinds{GlObjectKind::FRAMEBUFFER,  GlObjectKind::TEXTURE,
                                    GlObjectKind::PROGRAM,      GlObjectKind::RENDERBUFFER,
                                    GlObjectKind::VERTEX_ARRAY, GlObjectKind::BUFFER};
constexpr std::array<std::string_view, kGlObjectKinds.size()> kGlObjectKindNames{
    "framebuffers", "textures", "programs", "renderbuffers", "vertex arrays", "buffers"};

/// How many names a search of a context's vertex arrays looks at (1 to this): OpenGL gives out the
/// lowest unused names, and a renderer holds a few dozen.
constexpr GLuint kVertexArrayNames = 4096;

/// Whether @p name is an object of @p kind in the current context of @p functions.
[[nodiscard]] bool isGlObject(QOpenGLFunctions_3_2_Core& functions, GlObjectKind kind, GLuint name)
{
    switch (kind)
    {
        case GlObjectKind::FRAMEBUFFER:
            return functions.glIsFramebuffer(name) == GL_TRUE;
        case GlObjectKind::TEXTURE:
            return functions.glIsTexture(name) == GL_TRUE;
        case GlObjectKind::PROGRAM:
            return functions.glIsProgram(name) == GL_TRUE;
        case GlObjectKind::RENDERBUFFER:
            return functions.glIsRenderbuffer(name) == GL_TRUE;
        case GlObjectKind::VERTEX_ARRAY:
            return functions.glIsVertexArray(name) == GL_TRUE;
        case GlObjectKind::BUFFER:
            return functions.glIsBuffer(name) == GL_TRUE;
    }
    QTROCKET_UNREACHABLE();
}

/// The OpenGL names of a renderer's objects, by kind (0 and repeats left out).
class GlObjectNames
{
public:
    /// Adds @p name, an object of @p kind, unless it is 0 or known.
    void add(GlObjectKind kind, GLuint name)
    {
        std::vector<GLuint>& names = m_names.at(static_cast<std::size_t>(kind));
        if (name != 0 && std::ranges::find(names, name) == names.end())
        {
            names.push_back(name);
        }
    }

    /// The names of @p kind.
    [[nodiscard]] const std::vector<GLuint>& of(GlObjectKind kind) const
    {
        return m_names.at(static_cast<std::size_t>(kind));
    }

    /// How many of the names of @p kind are still objects in the current context of @p functions.
    [[nodiscard]] std::size_t objectsLeft(QOpenGLFunctions_3_2_Core& functions,
                                          GlObjectKind               kind) const
    {
        return static_cast<std::size_t>(std::ranges::count_if(
            of(kind),
            [&functions, kind](GLuint name) { return isGlObject(functions, kind, name); }));
    }

private:
    std::array<std::vector<GLuint>, kGlObjectKinds.size()> m_names;
};

/// Adds the objects of @p renderer's optional passes to @p names, which the renderer makes with
/// itself whether they draw or not (shadows and ambient occlusion are off by default, the pivot
/// marker hidden): the shadow map's framebuffer and depth texture and the shadow pass's depth
/// program; ambient occlusion's output target and program; the rotation pivot marker's program
/// and mesh.
void addOptionalPassObjectNames(GlObjectNames& names, const RealisticRenderer& renderer)
{
    const ShadowPass&                shadows   = renderer.shadowPass();
    const AmbientOcclusionPass&      occlusion = renderer.ambientOcclusionPass();
    const CameraPointOfInterestPass& pivot     = renderer.pointOfInterestPass();
    names.add(GlObjectKind::FRAMEBUFFER, shadows.framebuffer());
    names.add(GlObjectKind::FRAMEBUFFER, occlusion.output().framebuffer());
    names.add(GlObjectKind::TEXTURE, shadows.depthTexture());
    names.add(GlObjectKind::TEXTURE, occlusion.output().colorTexture());
    names.add(GlObjectKind::PROGRAM, shadows.program().programId());
    names.add(GlObjectKind::PROGRAM, occlusion.program().programId());
    names.add(GlObjectKind::PROGRAM, pivot.program().programId());
    names.add(GlObjectKind::VERTEX_ARRAY, pivot.gpuMesh().vertexArray());
}

/// Whether @p renderer has every object of its optional passes (addOptionalPassObjectNames()).
[[nodiscard]] bool hasOptionalPassObjects(const RealisticRenderer& renderer)
{
    const ShadowPass&                shadows   = renderer.shadowPass();
    const AmbientOcclusionPass&      occlusion = renderer.ambientOcclusionPass();
    const CameraPointOfInterestPass& pivot     = renderer.pointOfInterestPass();
    return shadows.framebuffer() != 0 && shadows.depthTexture() != 0 &&
           shadows.program().programId() != 0 && occlusion.output().framebuffer() != 0 &&
           occlusion.output().colorTexture() != 0 && occlusion.program().programId() != 0 &&
           pivot.program().programId() != 0 && pivot.gpuMesh().vertexArray() != 0;
}

/// The objects of @p renderer its passes and targets tell: the scene target's framebuffers and
/// textures, the resolved framebuffer, the main program; the outline's program, mask framebuffer,
/// mask texture, depth renderbuffer and output target; FXAA's program and output target; the
/// carets' program and meshes; the transparency's framebuffer, textures and composite program
/// (made at its first frame); the optional passes' (addOptionalPassObjectNames()).
[[nodiscard]] GlObjectNames passObjectNamesOf(const RealisticRenderer& renderer)
{
    GlObjectNames                      names;
    const RenderTarget&                target       = renderer.sceneTarget();
    const OutlinePass&                 outline      = renderer.outlinePass();
    const FxaaPass&                    fxaa         = renderer.fxaaPass();
    const CaretsPass&                  carets       = renderer.caretsPass();
    const WeightedBlendedTransparency& transparency = renderer.geometryPass().transparency();
    for (const GLuint framebuffer :
         {target.framebuffer(), target.multisampleFramebuffer(), renderer.resolvedFramebuffer(),
          outline.maskFramebuffer(), outline.output().framebuffer(), fxaa.output().framebuffer(),
          transparency.framebuffer()})
    {
        names.add(GlObjectKind::FRAMEBUFFER, framebuffer);
    }
    for (const GLuint texture :
         {target.colorTexture(), target.depthTexture(), outline.maskTexture(),
          outline.output().colorTexture(), fxaa.output().colorTexture(),
          transparency.accumulationTexture(), transparency.revealageTexture()})
    {
        names.add(GlObjectKind::TEXTURE, texture);
    }
    for (const GLuint program : {renderer.mainProgram().programId(), outline.program().programId(),
                                 fxaa.program().programId(), carets.program().programId(),
                                 transparency.compositeProgram().programId()})
    {
        names.add(GlObjectKind::PROGRAM, program);
    }
    names.add(GlObjectKind::RENDERBUFFER, outline.maskDepthRenderbuffer());
    names.add(GlObjectKind::VERTEX_ARRAY, carets.cgMesh().vertexArray());
    names.add(GlObjectKind::VERTEX_ARRAY, carets.cpMesh().vertexArray());
    addOptionalPassObjectNames(names, renderer);
    return names;
}

/// The textures @p renderer holds of the decal images of @p objects' materials.
[[nodiscard]] std::vector<GLuint> decalTexturesOf(const RealisticRenderer&     renderer,
                                                  std::span<const SceneObject> objects)
{
    std::vector<GLuint> textures;
    for (const SceneObject& object : objects)
    {
        const std::optional<TextureSource>& source = object.getMaterial().getTextureSource();
        const TextureObject* const          texture =
            source.has_value() ? renderer.decalTextures().cachedTextureFor(*source) : nullptr;
        if (texture != nullptr && texture->id() != 0 &&
            std::ranges::find(textures, texture->id()) == textures.end())
        {
            textures.push_back(texture->id());
        }
    }
    return textures;
}

/// The vertex arrays of the current context of @p functions among the names 1 to
/// kVertexArrayNames: every one of a GlSceneWidget's context is its renderer's (its meshes', the
/// carets', the quad's), as a vertex array is never shared between contexts and Qt makes none in
/// a QOpenGLWidget's.
[[nodiscard]] std::vector<GLuint> vertexArraysOf(QOpenGLFunctions_3_2_Core& functions)
{
    std::vector<GLuint> arrays;
    for (GLuint name = 1; name <= kVertexArrayNames; ++name)
    {
        if (functions.glIsVertexArray(name) == GL_TRUE)
        {
            arrays.push_back(name);
        }
    }
    return arrays;
}

/// The buffers of the vertex array @p array in the current context of @p functions: its index
/// buffer and the vertex buffer of its attribute 0 (GlMesh::kPositionLocation, the fullscreen
/// quad's position too), 0 for none; the vertex array bound before is bound again. The renderer
/// makes buffers only for its vertex arrays (GlMesh, FullscreenQuad), and buffers, unlike vertex
/// arrays, are shared between contexts (Qt's context of the window shares the widget's), so the
/// renderer's are found through its vertex arrays.
[[nodiscard]] std::array<GLuint, 2> buffersOf(QOpenGLFunctions_3_2_Core& functions, GLuint array)
{
    GLint bound = 0;
    functions.glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &bound);
    functions.glBindVertexArray(array);
    GLint indices = 0;
    functions.glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &indices);
    GLint vertices = 0;
    functions.glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &vertices);
    functions.glBindVertexArray(static_cast<GLuint>(bound));
    return {static_cast<GLuint>(indices), static_cast<GLuint>(vertices)};
}

/// What a closed window's context still held of its renderer when it went (the critic's G7): every
/// object of the renderer, recorded while it lives (passObjectNamesOf(), its optional passes'
/// too: the shadow map, ambient occlusion and the pivot marker, which it has whether they draw or
/// not; the decal textures of the scene's materials, decalTexturesOf(), and the vertex arrays of
/// its context, vertexArraysOf(): of its meshes, whose cache tells no name, with their buffers,
/// buffersOf()); when the widget's context is about to be destroyed (QOpenGLWidget's destructor,
/// after GlSceneWidget's released the renderer), the context is made current again through the
/// widget's QOpenGLWidget part (as Qt lets a slot of aboutToBeDestroyed() do) and asked which of
/// them are still objects, and what errors it reports.
class ContextReleaseWatch
{
public:
    /// A watch of the context of @p watched, which is alive and has a renderer (a BugError
    /// otherwise: the tests check it first), that drew @p objects (the scene's): made current for
    /// it, then no context current.
    ContextReleaseWatch(const QPointer<GlSceneWidget>& watched,
                        std::span<const SceneObject>   objects)
      : m_widget(watched.data())
    {
        GlSceneWidget* const widget = watched.data();
        QTROCKET_ASSERT(widget != nullptr && widget->renderer() != nullptr);
        const RealisticRenderer& renderer = *widget->renderer();
        m_names                           = passObjectNamesOf(renderer);
        m_optionalPasses                  = hasOptionalPassObjects(renderer);
        m_meshes                          = renderer.meshes().size();
        const std::vector<GLuint> decals  = decalTexturesOf(renderer, objects);
        m_decalTextures                   = decals.size();
        for (const GLuint texture : decals)
        {
            m_names.add(GlObjectKind::TEXTURE, texture);
        }
        widget->makeCurrent();
        if (const Result<GlFunctions> gl = GlFunctions::current(); gl.has_value())
        {
            for (const GLuint array : vertexArraysOf(gl->functions()))
            {
                m_names.add(GlObjectKind::VERTEX_ARRAY, array);
                for (const GLuint buffer : buffersOf(gl->functions(), array))
                {
                    m_names.add(GlObjectKind::BUFFER, buffer);
                }
            }
        }
        widget->doneCurrent();
        m_context = widget->context();
        QObject::connect(m_context, &QOpenGLContext::aboutToBeDestroyed, &m_receiver,
                         [this] { record(); });
    }

    /// Whether the watched context is another than that of @p other (alive).
    [[nodiscard]] bool watchesAnotherContextThan(const QPointer<GlSceneWidget>& other) const
    {
        const GlSceneWidget* const widget = other.data();
        return widget != nullptr && widget->context() != m_context;
    }

    /// Whether it watches every kind of the renderer's objects: its passes', the optional ones'
    /// among them (every object of the shadow map, ambient occlusion and the pivot marker), at
    /// least as many vertex arrays as the renderer's meshes, the carets' two and the pivot
    /// marker's, with a vertex and an index buffer each, and the textures of the design's decal
    /// images (a design with decals, in "3D Finished").
    [[nodiscard]] ::testing::AssertionResult watchesTheRenderersObjects() const
    {
        const std::size_t meshArrays = m_meshes + 3;
        if (m_names.of(GlObjectKind::FRAMEBUFFER).empty() ||
            m_names.of(GlObjectKind::PROGRAM).empty() ||
            m_names.of(GlObjectKind::RENDERBUFFER).empty() || !m_optionalPasses || m_meshes == 0 ||
            m_names.of(GlObjectKind::VERTEX_ARRAY).size() < meshArrays ||
            m_names.of(GlObjectKind::BUFFER).size() < (2 * meshArrays) || m_decalTextures == 0)
        {
            return ::testing::AssertionFailure()
                   << "not the renderer's objects to watch: " << m_meshes << " meshes, "
                   << m_names.of(GlObjectKind::VERTEX_ARRAY).size() << " vertex arrays, "
                   << m_names.of(GlObjectKind::BUFFER).size() << " buffers, " << m_decalTextures
                   << " decal textures, the optional passes' objects "
                   << (m_optionalPasses ? "made" : "missing");
        }
        return ::testing::AssertionSuccess();
    }

    /// Whether the context went once, holding none of the renderer's objects any more, without an
    /// OpenGL error.
    [[nodiscard]] ::testing::AssertionResult releasedBeforeTheContextWent() const
    {
        if (m_calls != 1 || !m_current)
        {
            return ::testing::AssertionFailure()
                   << m_calls << " destructions of the context, made current: " << m_current;
        }
        std::size_t left = 0;
        std::string kinds;
        for (std::size_t index = 0; index < kGlObjectKinds.size(); ++index)
        {
            left += m_left.at(index);
            kinds += std::string(index == 0 ? "" : ", ") +
                     std::string(kGlObjectKindNames.at(index)) + " " +
                     std::to_string(m_left.at(index));
        }
        if (left != 0)
        {
            return ::testing::AssertionFailure()
                   << left << " objects of the renderer left in its context (" << kinds << ")";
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
        m_widget->makeCurrent();
        const Result<GlFunctions> gl = GlFunctions::current();
        m_current                    = gl.has_value();
        if (gl.has_value())
        {
            for (std::size_t index = 0; index < kGlObjectKinds.size(); ++index)
            {
                m_left.at(index) = m_names.objectsLeft(gl->functions(), kGlObjectKinds.at(index));
            }
            m_errors = GlErrors::drainErrors(*gl);
        }
        m_widget->doneCurrent();
    }

    /// The widget's QOpenGLWidget part, which outlives GlSceneWidget's while the context goes.
    QOpenGLWidget* m_widget;
    /// The context watched (compared, never used: it goes first).
    const QOpenGLContext* m_context{nullptr};
    GlObjectNames         m_names;
    /// Whether the renderer had every object of its optional passes (hasOptionalPassObjects()).
    bool m_optionalPasses{false};
    /// The renderer's meshes and the textures of the design's decal images it held.
    std::size_t m_meshes{0};
    std::size_t m_decalTextures{0};
    QObject     m_receiver;
    int         m_calls{0};
    bool        m_current{false};
    /// The objects of each kind left when the context went.
    std::array<std::size_t, kGlObjectKinds.size()> m_left{};
    std::vector<GLenum>                            m_errors;
};

/// The fixture of the suites: the gl suites' own (a context of their own, current between the
/// steps), skipped where Qt shows no QOpenGLWidget or one gets no context, every window kept off
/// the screen, the 3D views at the level of detail LOW.
class GlWindowsTest : public Gui::Test::OpenGlTest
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
        // On xcb a widget gets a context; elsewhere (cocoa) it may not, which skips the suite.
        if (platform != QStringLiteral("xcb"))
        {
            const std::optional<std::string> missing = openGlWidgetContextMissing();
            restoreFixtureContext();
            if (missing.has_value())
            {
                GTEST_SKIP() << *missing;
            }
        }
        m_offTheScreen = std::make_unique<OffTheScreen>();
    }

    void TearDown() override
    {
        m_offTheScreen.reset();
        if (!IsSkipped())
        {
            restoreFixtureContext();
        }
        OpenGlTest::TearDown();
    }

    /// The fixture's context current again (a widget makes its own current).
    void restoreFixtureContext() const { EXPECT_TRUE(context().makeCurrent(&surface())); }

    /// Why a test cannot go on with @p view's surface: it is no GlSceneWidget with a context (a
    /// failure on xcb, which gives one; the view's failure's reason); nothing when it is one.
    [[nodiscard]] std::optional<std::string> missingContext(const View3D& view) const
    {
        const GlSceneWidget* const widget = liveSurfaceOf(view);
        if (widget != nullptr && widget->isValid())
        {
            return std::nullopt;
        }
        std::string reason = "the 3D view's surface got no OpenGL context on " +
                             QGuiApplication::platformName().toStdString();
        if (view.failurePanel() != nullptr)
        {
            reason += ": " + QtStrings::toUtf8(view.failurePanel()->reason());
        }
        if (QGuiApplication::platformName() == QStringLiteral("xcb"))
        {
            ADD_FAILURE() << reason;
        }
        restoreFixtureContext();
        return reason;
    }

private:
    std::unique_ptr<OffTheScreen> m_offTheScreen;
};

// ================================================================== the design windows

/// The services of the design windows (the head of the file): a DesignFileEnvironment's loads,
/// OpenRocket's materials as the application's, the bundled motors, the six presets of the
/// examples, TestGuiServices' doubles of the other services (its executor runs nothing), and the
/// application's 3D backend over the environment's preferences ("Enable 3D Graphics" unset: the
/// 3D views offered), its quality LOW.
class GlDesignServices
{
public:
    GlDesignServices()
      : m_backend(m_environment.preferences()),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_doubles.prompts())
    {
        addBuiltinMaterials(m_materials);
        // No window runs a simulation on its own and no new component asks for a preset
        // (GuiTestSupport.h).
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kAutoOpenPartsLibrary, false);
        View3DPreferences::setDefaultRenderQuality(m_environment.preferences(), RenderQuality::LOW);
        m_doubles.executor().setMode(Gui::Test::ManualSimulationExecutor::Mode::NEVER);
        m_services.setStartupData(m_doubles.startupData());
        m_services.setSimulationExecutor(&m_doubles.executor());
        m_services.setPlotDefaults(&m_doubles.plotDefaults());
        m_services.setSimulationDialogs(&m_doubles.simulationDialogs());
        m_services.setExternalLauncher(&m_doubles.externalLauncher());
        m_services.setDecalFileWatcher(&m_doubles.decalFileWatcher());
        m_services.setThemeController(&m_doubles.themeController());
        m_services.setPreferencesOpener(&m_doubles.preferencesOpener());
        m_services.setTemporaryFiles(&m_doubles.temporaryFiles());
        m_services.setView3DBackend(&m_backend);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_doubles.prompts(); }
    [[nodiscard]] Preferences& preferences() noexcept { return m_environment.preferences(); }

private:
    QtRocket::Test::DesignFileEnvironment m_environment;
    MaterialStorage                       m_materials;
    Gui::Test::TestGuiServices            m_doubles;
    DesktopView3DBackend                  m_backend;
    GuiServices                           m_services;
};

/// The pixels a captured frame of @p view (drawn by @p widget's renderer, @p frameSize large) may
/// cover: the CPU's projection of the scene's objects at the scene target's samples, the selected
/// ones kOutlineWidth pixels wider (the outline), and the carets when the frame drew them.
[[nodiscard]] QRect expectedPixelsOf(const View3D& view, GlSceneWidget& widget, QSize frameSize)
{
    const Scene3DOrchestrator* const scene    = view.orchestrator();
    const RealisticRenderer* const   renderer = widget.renderer();
    QTROCKET_ASSERT(scene != nullptr && renderer != nullptr);
    std::vector<SceneObject> selected;
    std::ranges::copy_if(
        scene->getObjects(), std::back_inserter(selected),
        [&view](const SceneObject& object) { return view.selection().isSelected(object); });
    QRect expected = Gui::Test::projectedCoveredPixels(scene->getObjects(), scene->getCamera(),
                                                       frameSize, sampleOffsetsOfWidget(widget));
    if (const QRect outlined =
            Gui::Test::projectedCoveredPixels(selected, scene->getCamera(), frameSize);
        !outlined.isNull())
    {
        expected = expected.united(Gui::Test::grownBy(outlined, kOutlineWidth));
    }
    const RenderingConfiguration* const configuration = view.renderingConfiguration();
    if (renderer->caretsPass().lastDrawCount() > 0 && configuration != nullptr)
    {
        expected = expected.united(Gui::Test::projectedCaretPixels(
            renderer->caretsState(), configuration->getVisualEffects(), scene->getRocketRotation(),
            scene->getCamera(), frameSize));
    }
    return expected;
}

/// Whether @p widget's renderer's last frame was of @p view's scene in @p mode: a plan of the
/// mode, of the scene's objects, by id.
[[nodiscard]] ::testing::AssertionResult planOfTheScene(const GlSceneWidget& widget,
                                                        const View3D& view, RenderMode mode)
{
    const RealisticRenderer* const   renderer = widget.renderer();
    const Scene3DOrchestrator* const scene    = view.orchestrator();
    if (renderer == nullptr || scene == nullptr || !renderer->lastPlan().has_value())
    {
        return ::testing::AssertionFailure() << "no renderer, no scene or no plan";
    }
    const FramePlan& plan = *renderer->lastPlan();
    if (plan.mode() != mode)
    {
        return ::testing::AssertionFailure() << "a plan in another mode";
    }
    const std::span<const SceneObject> objects = scene->getObjects();
    if (objects.empty() || plan.objects().size() != objects.size())
    {
        return ::testing::AssertionFailure() << "the plan has " << plan.objects().size()
                                             << " objects, the scene " << objects.size();
    }
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        if (plan.objects()[index].sceneObjectId != objects[index].getId())
        {
            return ::testing::AssertionFailure()
                   << "the plan's object " << index << " is not the scene's";
        }
    }
    return ::testing::AssertionSuccess();
}

/// The 3D view of @p panel, which a switch to 3D made (a BugError without one: the tests check
/// view3D() first).
[[nodiscard]] View3D& view3DOf(const RocketPanel& panel)
{
    View3D* const view = panel.view3D();
    QTROCKET_ASSERT(view != nullptr);
    return *view;
}

/// @p watched while it is still the surface of @p panel's 3D view (alive, not given up after a
/// failure), else null.
[[nodiscard]] GlSceneWidget* surfaceOf(const RocketPanel&             panel,
                                       const QPointer<GlSceneWidget>& watched)
{
    GlSceneWidget* const widget = watched.data();
    const View3D* const  view   = panel.view3D();
    if (widget == nullptr || view == nullptr || view->surface() != widget)
    {
        return nullptr;
    }
    return widget;
}

/// How many frames @p watched rendered (-1 when it is gone).
[[nodiscard]] int framesRenderedBy(const QPointer<GlSceneWidget>& watched)
{
    const GlSceneWidget* const widget = watched.data();
    return widget != nullptr ? widget->framesRendered() : -1;
}

/// How many frames @p watched captured (-1 when it is gone).
[[nodiscard]] int framesCapturedBy(const QPointer<GlSceneWidget>& watched)
{
    const GlSceneWidget* const widget = watched.data();
    return widget != nullptr ? widget->framesCaptured() : -1;
}

/// The size of @p watched's frames (an invalid size when it is gone).
[[nodiscard]] QSize frameSizeOf(const QPointer<GlSceneWidget>& watched)
{
    const GlSceneWidget* const widget = watched.data();
    return widget != nullptr ? framebufferSizeOf(*widget) : QSize();
}

/// Whether @p panel shows its 3D view in @p mode, live and rendering in the figure holder, on the
/// surface @p watched, which drew frames since @p framesBefore with its first renderer, without a
/// failure or an OpenGL error, the last of the scene in the mode.
[[nodiscard]] ::testing::AssertionResult drawsTheView(const RocketPanel&             panel,
                                                      const QPointer<GlSceneWidget>& watched,
                                                      RenderMode mode, int framesBefore)
{
    const View3D* const  view   = panel.view3D();
    GlSceneWidget* const widget = surfaceOf(panel, watched);
    if (!panel.is3D() || view == nullptr || panel.figureHolder().currentWidget() != view ||
        widget == nullptr)
    {
        return ::testing::AssertionFailure() << "the 3D view is not shown on the surface";
    }
    if (!view->isLive() || !view->isRendering() || view->renderMode() != mode ||
        view->failurePanel() != nullptr)
    {
        return ::testing::AssertionFailure() << "the 3D view is not live, rendering in its mode";
    }
    if (widget->hasFailed() || widget->framesRendered() <= framesBefore ||
        widget->renderersMade() != 1)
    {
        return ::testing::AssertionFailure()
               << "no new frame (" << widget->framesRendered() << " after " << framesBefore << "), "
               << widget->renderersMade()
               << " renderers, failed: " << widget->failureReason().toStdString();
    }
    if (const ::testing::AssertionResult plan = planOfTheScene(*widget, *view, mode); !plan)
    {
        return ::testing::AssertionFailure() << plan.message();
    }
    return withoutErrors(*widget);
}

/// Whether a left click on @p panel's 3D view where it picks the component @p componentId
/// (RocketPanel3DTestSupport.h's scenePointOf(): the view's own pick), as a user selects a
/// component there, selected it alone in @p design's tree (RocketPanel's click rules), and the next
/// frame of the view's surface @p watched outlined it.
[[nodiscard]] ::testing::AssertionResult selectedByAClick(const RocketPanel&             panel,
                                                          const QPointer<GlSceneWidget>& watched,
                                                          const DesignPanel&             design,
                                                          const Uuid& componentId)
{
    GlSceneWidget* const widget = surfaceOf(panel, watched);
    if (widget == nullptr)
    {
        return ::testing::AssertionFailure() << "no surface";
    }
    const std::optional<QPoint> point = Gui::Test::scenePointOf(view3DOf(panel), componentId);
    if (!point.has_value())
    {
        return ::testing::AssertionFailure() << "no point of the view picks the component";
    }
    const int framesBefore = widget->framesRendered();
    Gui::Test::clickAt(*widget, *point);
    settle();
    const std::vector<RocketComponent*> selected = design.selection().selectedComponents();
    if (selected.size() != 1 || selected.front()->getId() != componentId)
    {
        return ::testing::AssertionFailure() << "the tree does not select the component alone";
    }
    const GlSceneWidget* const after = surfaceOf(panel, watched);
    if (after == nullptr || after->framesRendered() <= framesBefore ||
        after->renderer() == nullptr || !after->renderer()->outlinePass().hasSelection())
    {
        return ::testing::AssertionFailure() << "the next frame outlines nothing";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p watched, the surface of @p panel's 3D view, captures a frame of its framebuffer's
/// size now, without an OpenGL error afterwards.
[[nodiscard]] ::testing::AssertionResult capturesAFrame(const RocketPanel&             panel,
                                                        const QPointer<GlSceneWidget>& watched)
{
    GlSceneWidget* const widget = surfaceOf(panel, watched);
    if (widget == nullptr)
    {
        return ::testing::AssertionFailure() << "no surface";
    }
    const Result<QImage> captured = widget->captureFrame();
    if (!captured.has_value())
    {
        return ::testing::AssertionFailure() << "no capture: " << captured.error().message;
    }
    if (captured->size() != framebufferSizeOf(*widget))
    {
        return ::testing::AssertionFailure()
               << "a capture of " << captured->width() << " x " << captured->height();
    }
    return withoutErrors(*widget);
}

/// Whether the archive @p file, a save of the GUI, holds its preview as its second entry, a PNG
/// image of 1000 x 600..800 (savedPreviewDifference()), of the size Java's scaleForPreview() gives
/// a frame of @p frameSize (DesignViewImage::previewLayout()).
[[nodiscard]] ::testing::AssertionResult holdsThePreviewOf(const std::filesystem::path& file,
                                                           QSize                        frameSize)
{
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(file);
    if (!archive.has_value())
    {
        return ::testing::AssertionFailure() << archive.error().message;
    }
    if (const std::string difference = Gui::Test::savedPreviewDifference(*archive);
        !difference.empty())
    {
        return ::testing::AssertionFailure() << difference;
    }
    const std::vector<std::byte>* const preview =
        archive->find(DocumentFileOperations::kPreviewEntryName);
    const std::optional<DesignViewImage::PreviewLayout> layout = DesignViewImage::previewLayout(
        frameSize, DesignViewImage::kPreviewWidth, DesignViewImage::kPreviewMinHeight,
        DesignViewImage::kPreviewMaxHeight);
    if (preview == nullptr || !layout.has_value())
    {
        return ::testing::AssertionFailure() << "no preview, or no layout of the frame";
    }
    const Gui::Test::ImageReadback image = Gui::Test::readImageBytes(*preview);
    if (!image.valid || image.size != layout->canvas)
    {
        return ::testing::AssertionFailure()
               << "a preview of " << image.size.width() << " x " << image.size.height() << ": "
               << image.error.toStdString();
    }
    return ::testing::AssertionSuccess();
}

/// The design windows of the application on the application's 3D backend (the head of the file).
class OpenDesigns3DExitOpenGl : public GlWindowsTest
{
protected:
    void TearDown() override
    {
        m_windows = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GlWindowsTest::TearDown();
    }

    /// The window of the example @p name opened through File > Open of a New design's window, its
    /// figure holder kHolderSize large; null after a test failure.
    [[nodiscard]] MainWindow* open(std::string_view name)
    {
        const OpenDesign* const design = exampleNamed(name);
        if (design == nullptr)
        {
            return nullptr;
        }
        m_windows = std::make_unique<Gui::Test::OpenDesignWindows>(m_services.services());
        return sized(m_windows->openThroughFileOpen(design->file, prompts()));
    }

    /// A second window, of the example @p name opened through File > Open of @p window (which
    /// holds a design: the example opens in a window of its own), its figure holder kHolderSize
    /// large; null after a test failure.
    [[nodiscard]] MainWindow* openAnother(const MainWindow& window, std::string_view name)
    {
        const OpenDesign* const design = exampleNamed(name);
        if (design == nullptr || m_windows == nullptr)
        {
            return nullptr;
        }
        prompts().answerOpenFiles(UserPrompts::OpenFileAnswer{
            .files = {design->file}, .directory = design->file.parent_path()});
        if (const std::string problem = triggerAction(window.menus().openAction(), "File > Open");
            !problem.empty())
        {
            ADD_FAILURE() << problem;
            return nullptr;
        }
        settle();
        for (MainWindow* const opened : m_windows->windows().windows())
        {
            if (opened != &window)
            {
                return sized(opened);
            }
        }
        ADD_FAILURE() << "File > Open opened no second window";
        return nullptr;
    }

    /// File > Save as of @p window into @p file: what went wrong, or "".
    [[nodiscard]] std::string saveAs(const MainWindow& window, const std::filesystem::path& file)
    {
        if (m_services.preferences().isShowSaveRocketInfo())
        {
            prompts().answerDesignInformation();
        }
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = file.parent_path(), .saveSimulationData = std::nullopt});
        std::string problem = triggerAction(window.menus().saveAsAction(), "File > Save as");
        settleAndDelete();
        return problem;
    }

    /// "Capture" of @p panel saved to @p file (DesignViewCapture: "Save to file", the file chosen):
    /// what went wrong, or "".
    [[nodiscard]] std::string captureToFile(RocketPanel& panel, const std::filesystem::path& file)
    {
        prompts().answerCaptureDestination(UserPrompts::CaptureDestination::SAVE_TO_FILE);
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = file.parent_path(), .saveSimulationData = std::nullopt});
        std::string problem = click(panel.screenshotButton(), "Capture");
        settleAndDelete();
        return problem;
    }

    /// Chooses @p view in @p panel's combo box: the 3D view's surface (made at the first switch),
    /// drawing in the view's mode (drawsTheView()); null after a failure, or with @p skipped the
    /// reason why the platform's widget got no context.
    [[nodiscard]] QPointer<GlSceneWidget> show(const RocketPanel& panel, const ThreeDView& view,
                                               std::optional<std::string>& skipped) const
    {
        const GlSceneWidget* const previous =
            panel.view3D() != nullptr ? liveSurfaceOf(*panel.view3D()) : nullptr;
        const int framesBefore = previous != nullptr ? previous->framesRendered() : 0;
        chooseView(panel, view.type);
        if (panel.view3D() == nullptr)
        {
            ADD_FAILURE() << "no 3D view in " << viewName(view.type);
            return {};
        }
        skipped = missingContext(view3DOf(panel));
        if (skipped.has_value())
        {
            return {};
        }
        QPointer<GlSceneWidget> watched(liveSurfaceOf(view3DOf(panel)));
        EXPECT_TRUE(drawsTheView(panel, watched, view.mode, framesBefore)) << viewName(view.type);
        restoreFixtureContext();
        return watched;
    }

    /// The frames the surface @p watched of @p window's 3D view captures on each of kBackgrounds
    /// (the design's 3D background colour set in its document preferences, which the design view
    /// hands the 3D view), each of the framebuffer's size: what FrameCoverage says of each; nullopt
    /// after a failure when the surface went (surfaceOf(), after each turn of the event loop).
    [[nodiscard]] std::optional<std::array<Gui::Test::FrameCoverage, 2>> captureOnBothBackgrounds(
        const MainWindow& window, const QPointer<GlSceneWidget>& watched,
        const std::string& when) const
    {
        const RocketPanel&                      panel = rocketPanelOf(window);
        std::array<Gui::Test::FrameCoverage, 2> coverages;
        for (std::size_t index = 0; index < kBackgrounds.size(); ++index)
        {
            const Background& background = kBackgrounds.at(index);
            window.document().getDocumentPreferences().putColor(
                DesignViewColors::documentKey(DesignViewColors::Item::BACKGROUND_3D),
                background.color);
            settle();
            GlSceneWidget* const widget = surfaceOf(panel, watched);
            if (widget == nullptr)
            {
                ADD_FAILURE() << when << ", on " << background.name << ": the surface went";
                return std::nullopt;
            }
            const Result<QImage> captured = widget->captureFrame();
            restoreFixtureContext();
            if (!captured.has_value())
            {
                ADD_FAILURE() << when << ", on " << background.name << ": "
                              << captured.error().message;
                continue;
            }
            EXPECT_EQ(captured->size(), framebufferSizeOf(*widget))
                << when << ", on " << background.name;
            coverages.at(index) = Gui::Test::frameCoverage(*captured, background.pixel);
        }
        return coverages;
    }

    /// The frames of the 3D view of @p window's design view captured by its surface @p watched on
    /// both backgrounds lie, together, within kTolerance of the CPU's projection
    /// (expectedPixelsOf()), neither uniformly its background; the captures left no OpenGL error.
    void expectCapturedWithinProjection(const MainWindow&              window,
                                        const QPointer<GlSceneWidget>& watched,
                                        const std::string&             when) const
    {
        const RocketPanel&                                           panel = rocketPanelOf(window);
        const std::optional<std::array<Gui::Test::FrameCoverage, 2>> coverages =
            captureOnBothBackgrounds(window, watched, when);
        if (!coverages.has_value())
        {
            return;
        }
        // The surface again, after the event loop ran.
        GlSceneWidget* const widget = surfaceOf(panel, watched);
        if (widget == nullptr)
        {
            ADD_FAILURE() << when << ": the surface went";
            return;
        }
        QRect drawn;
        for (std::size_t index = 0; index < coverages->size(); ++index)
        {
            const Gui::Test::FrameCoverage& coverage = coverages->at(index);
            EXPECT_TRUE(coverage.valid && !coverage.uniform)
                << when << ", on " << kBackgrounds.at(index).name << ": nothing drawn";
            drawn = drawn.united(coverage.drawnBounds);
        }
        EXPECT_TRUE(Gui::Test::boundsWithin(
            drawn, expectedPixelsOf(view3DOf(panel), *widget, framebufferSizeOf(*widget)),
            kTolerance))
            << when;
        EXPECT_TRUE(withoutErrors(*widget)) << when << ": after the captures";
        restoreFixtureContext();
    }

    /// "3D Unfinished" and "3D Finished" chosen in turn in the design view of @p window after
    /// "3D Figure": each on the same surface @p watched (show()), its frames captured within the
    /// CPU's projection (expectCapturedWithinProjection()); @p design names the design in failures.
    void expectTheOtherViews(const MainWindow& window, const QPointer<GlSceneWidget>& watched,
                             const std::string& design) const
    {
        const RocketPanel& panel = rocketPanelOf(window);
        for (const ThreeDView& view : std::span(kThreeDViews).subspan(1))
        {
            std::optional<std::string> skipped;
            EXPECT_EQ(show(panel, view, skipped), watched) << viewName(view.type);
            if (skipped.has_value())
            {
                ADD_FAILURE() << *skipped;
                return;
            }
            expectCapturedWithinProjection(window, watched, design + ", " + viewName(view.type));
        }
    }

    /// Whether "Capture" of @p panel, saved to a file (captureToFile()), wrote a PNG file of the
    /// figure holder's size (the frame of the surface @p watched scaled by
    /// DesignViewImage::scaleForPreview() to the holder's width and height, Java's
    /// captureViewScreenshot()) from one capture of the surface.
    [[nodiscard]] ::testing::AssertionResult capturedToAFile(RocketPanel&                   panel,
                                                             const QPointer<GlSceneWidget>& watched)
    {
        const int                   captured = framesCapturedBy(watched);
        const std::filesystem::path file     = directory().resolve("capture.png");
        if (const std::string problem = captureToFile(panel, file); !problem.empty())
        {
            return ::testing::AssertionFailure() << problem;
        }
        const std::optional<DesignViewImage::PreviewLayout> layout = DesignViewImage::previewLayout(
            frameSizeOf(watched), panel.figureHolder().width(), panel.figureHolder().height(),
            panel.figureHolder().height());
        const Gui::Test::ImageReadback image = Gui::Test::readImageFile(file);
        if (!image.valid || image.format != QByteArray("png"))
        {
            return ::testing::AssertionFailure() << "no PNG file: " << image.error.toStdString();
        }
        if (!layout.has_value() || image.size != layout->canvas)
        {
            return ::testing::AssertionFailure()
                   << "a capture of " << image.size.width() << " x " << image.size.height();
        }
        if (framesCapturedBy(watched) != captured + 1)
        {
            return ::testing::AssertionFailure() << "not one capture of the surface";
        }
        return ::testing::AssertionSuccess();
    }

    /// OpenDesigns3DExitOpenGlEach's test of @p design (the head of the file): "3D Figure" shown, a
    /// click on its first body tube (its outline in the frames), the frames captured in the three
    /// 3D views, "Capture" saved to a file, then the side view and "3D Finished" again; what went
    /// wrong, or success with @p skipped the reason why the platform's widget got no context.
    [[nodiscard]] ::testing::AssertionResult drawsAndCapturesEachView(
        const OpenDesign& design, std::optional<std::string>& skipped)
    {
        const MainWindow* const window = open(design.name);
        if (window == nullptr)
        {
            return ::testing::AssertionFailure() << "no window of " << design.name;
        }
        RocketPanel&                  panel   = rocketPanelOf(*window);
        const QPointer<GlSceneWidget> watched = show(panel, kThreeDViews.front(), skipped);
        if (skipped.has_value())
        {
            return ::testing::AssertionSuccess();
        }
        const auto* const        tube = firstOfClass<BodyTube>(window->document().getRocket());
        const DesignPanel* const designPanel = window->componentDesignPanel();
        if (surfaceOf(panel, watched) == nullptr || tube == nullptr || designPanel == nullptr)
        {
            return ::testing::AssertionFailure() << "no surface, no body tube or no design panel";
        }
        if (const ::testing::AssertionResult selected =
                selectedByAClick(panel, watched, *designPanel, tube->getId());
            !selected)
        {
            return ::testing::AssertionFailure() << selected.message();
        }
        expectCapturedWithinProjection(*window, watched,
                                       design.name + ", " + viewName(kThreeDViews.front().type));
        // The other two views: the same surface.
        expectTheOtherViews(*window, watched, design.name);
        // "Capture" in "3D Finished": the frame with the overlay, the figure holder's size (the
        // frame scaled as Java's captureViewScreenshot() scales it), saved as a PNG file.
        if (const ::testing::AssertionResult saved = capturedToAFile(panel, watched); !saved)
        {
            return ::testing::AssertionFailure() << saved.message();
        }
        // To the side view and back: the same surface and renderer draw again.
        chooseView(panel, DesignViewType::SIDE_VIEW);
        if (panel.is3D() || show(panel, kThreeDViews.back(), skipped) != watched ||
            skipped.has_value())
        {
            return ::testing::AssertionFailure()
                   << "3D Finished is not drawn on the same surface after the side view";
        }
        return ::testing::AssertionSuccess();
    }

    /// ASaveMadeInThreeDHoldsAPreviewOfThatView's steps (the head of the file), with
    /// FilePreviewViewType "Figure3D" set: "A simple model rocket" in "3D Figure", File > Save as,
    /// the preview of the save; what went wrong, or success with @p skipped the reason why the
    /// platform's widget got no context.
    [[nodiscard]] ::testing::AssertionResult savesThePreviewOfThreeDFigure(
        std::optional<std::string>& skipped)
    {
        const MainWindow* const window = open("example_a_simple_model_rocket");
        if (window == nullptr)
        {
            return ::testing::AssertionFailure() << "no window";
        }
        const RocketPanel&            panel   = rocketPanelOf(*window);
        const QPointer<GlSceneWidget> watched = show(panel, kThreeDViews.front(), skipped);
        if (skipped.has_value())
        {
            return ::testing::AssertionSuccess();
        }
        const QSize                 frameSize = frameSizeOf(watched);
        const std::filesystem::path file      = directory().resolve("saved in 3D.ork");
        if (const std::string problem = saveAs(*window, file); !problem.empty())
        {
            return ::testing::AssertionFailure() << problem;
        }
        // The surface captured the preview once.
        if (!window->document().isSaved() || framesCapturedBy(watched) != 1)
        {
            return ::testing::AssertionFailure()
                   << "not saved, or " << framesCapturedBy(watched) << " captures";
        }
        if (const ::testing::AssertionResult preview = holdsThePreviewOf(file, frameSize); !preview)
        {
            return ::testing::AssertionFailure() << preview.message();
        }
        // The view draws on after the save, without an error.
        const int framesBefore = framesRenderedBy(watched);
        view3DOf(panel).updateFigure();
        settle();
        return drawsTheView(panel, watched, RenderMode::XRAY, framesBefore);
    }

    /// AWindowClosedWithALiveThreeDViewReleasesItsRenderer's steps (the head of the file): what
    /// went wrong, or success with @p skipped the reason why the platform's widget got no context.
    [[nodiscard]] ::testing::AssertionResult closesALiveWindow(std::optional<std::string>& skipped)
    {
        const MainWindow* const first = open("example_a_simple_model_rocket");
        if (first == nullptr)
        {
            return ::testing::AssertionFailure() << "no first window";
        }
        const QPointer<GlSceneWidget> closing =
            show(rocketPanelOf(*first), kThreeDViews.back(), skipped);
        if (skipped.has_value())
        {
            return ::testing::AssertionSuccess();
        }
        const MainWindow* const second = openAnother(*first, kSecondExample);
        if (second == nullptr)
        {
            return ::testing::AssertionFailure() << "no second window";
        }
        const RocketPanel&            panel   = rocketPanelOf(*second);
        const QPointer<GlSceneWidget> staying = show(panel, kThreeDViews.back(), skipped);
        if (skipped.has_value() || surfaceOf(panel, staying) == nullptr ||
            surfaceOf(rocketPanelOf(*first), closing) == nullptr)
        {
            return ::testing::AssertionFailure() << "the two windows are not live in 3D";
        }
        const Scene3DOrchestrator* const scene = view3DOf(rocketPanelOf(*first)).orchestrator();
        if (scene == nullptr)
        {
            return ::testing::AssertionFailure() << "the first window has no scene";
        }
        const ContextReleaseWatch watch(closing, scene->getObjects());
        restoreFixtureContext();
        if (!watch.watchesAnotherContextThan(staying))
        {
            return ::testing::AssertionFailure() << "the two windows share a context";
        }
        if (const ::testing::AssertionResult watched = watch.watchesTheRenderersObjects(); !watched)
        {
            return ::testing::AssertionFailure() << watched.message();
        }
        if (const std::string problem = triggerAction(first->menus().closeAction(), "File > Close");
            !problem.empty())
        {
            return ::testing::AssertionFailure() << problem;
        }
        settleAndDelete();
        if (windows().windowCount() != 1U || !closing.isNull())
        {
            return ::testing::AssertionFailure() << "the first window is not closed";
        }
        if (const ::testing::AssertionResult released = watch.releasedBeforeTheContextWent();
            !released)
        {
            return ::testing::AssertionFailure() << released.message();
        }
        // The second window draws and captures on.
        const int framesBefore = framesRenderedBy(staying);
        view3DOf(panel).updateFigure();
        settle();
        if (const ::testing::AssertionResult drawn =
                drawsTheView(panel, staying, RenderMode::FINISHED, framesBefore);
            !drawn)
        {
            return ::testing::AssertionFailure() << "the second window: " << drawn.message();
        }
        return capturesAFrame(panel, staying);
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] Preferences&   preferences() noexcept { return m_services.preferences(); }
    [[nodiscard]] WindowManager& windows() const { return m_windows->windows(); }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    /// @p window (null after a failure) with its figure holder kHolderSize large, or as narrow as
    /// the window lets it be where that is wider (narrowestFigureHolderWidth(): the style's), and
    /// kept off the screen, or null after a test failure.
    [[nodiscard]] static MainWindow* sized(MainWindow* window)
    {
        if (window == nullptr)
        {
            return nullptr;
        }
        EXPECT_TRUE(keptOffTheScreen(*window));
        const RocketPanel& panel = rocketPanelOf(*window);
        if (!panel.views3DOffered())
        {
            ADD_FAILURE() << "no 3D views";
            return nullptr;
        }
        const QSize size(std::max(kHolderSize.width(), narrowestFigureHolderWidth(*window, panel)),
                         kHolderSize.height());
        if (!sizeFigureHolder(*window, panel, size))
        {
            ADD_FAILURE() << "a figure holder of " << figureSizeOf(panel).width() << " x "
                          << figureSizeOf(panel).height() << ", not " << size.width() << " x "
                          << size.height();
            return nullptr;
        }
        return window;
    }

    QtRocket::Test::TempDir                       m_directory;
    GlDesignServices                              m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
};

/// The suite of the examples of kExamples, one test each.
class OpenDesigns3DExitOpenGlEach : public OpenDesigns3DExitOpenGl,
                                    public ::testing::WithParamInterface<OpenDesign>
{ };

TEST_P(OpenDesigns3DExitOpenGlEach, DrawsAndCapturesEachThreeDViewAndComesBackFromTwoD)
{
    std::optional<std::string> skipped;
    EXPECT_TRUE(drawsAndCapturesEachView(GetParam(), skipped));
    if (skipped.has_value())
    {
        GTEST_SKIP() << *skipped;
    }
}

INSTANTIATE_TEST_SUITE_P(Examples, OpenDesigns3DExitOpenGlEach,
                         ::testing::ValuesIn(threeDExitExamples()), Gui::Test::openDesignTestName);

TEST_F(OpenDesigns3DExitOpenGl, TheExamplesAreFound)
{
    EXPECT_EQ(threeDExitExamples().size(), kExamples.size());
    EXPECT_NE(exampleNamed(kSecondExample), nullptr);
}

TEST_F(OpenDesigns3DExitOpenGl, ASaveMadeInThreeDHoldsAPreviewOfThatView)
{
    // BasicFrame.generatePreviewImage() with FilePreviewViewType "Figure3D" while "3D Figure"
    // shows: the 3D view's frame with its overlay, scaled for the preview (create3DPreviewFigure(),
    // scaleForPreview()), the archive's entry preview.png after rocket.ork.
    preferences().putString(PreferenceKeys::kFilePreviewViewType, "Figure3D");
    std::optional<std::string> skipped;
    EXPECT_TRUE(savesThePreviewOfThreeDFigure(skipped));
    if (skipped.has_value())
    {
        GTEST_SKIP() << *skipped;
    }
}

TEST_F(OpenDesigns3DExitOpenGl, AWindowClosedWithALiveThreeDViewReleasesItsRenderer)
{
    // The critic's G7: two windows live in 3D (two contexts, two renderers and their caches), the
    // first closed: its renderer released with its context current before the context goes,
    // without an OpenGL error, a report or a warning; the second draws and captures on.
    std::optional<std::string> skipped;
    EXPECT_TRUE(closesALiveWindow(skipped));
    if (skipped.has_value())
    {
        GTEST_SKIP() << *skipped;
    }
}

// ======================================================= RocketPanel3DStressTest on OpenGL

/// Whether the objects of @p objects whose appearance follows the component @p componentId have,
/// the last of each role, @p primary and @p secondary as their colours (findRenderedSurfaceColors()
/// and Vector3f.equals()).
[[nodiscard]] ::testing::AssertionResult surfaceColorsAre(std::span<const SceneObject> objects,
                                                          const Uuid&                  componentId,
                                                          const Vector3f&              primary,
                                                          const Vector3f&              secondary)
{
    std::optional<Vector3f> primaryColor;
    std::optional<Vector3f> secondaryColor;
    for (const SceneObject& object : objects)
    {
        if (object.getAppearanceSourceId() != componentId)
        {
            continue;
        }
        if (object.getAppearanceRole() == ComponentAppearanceRole::SECONDARY)
        {
            secondaryColor = object.getMaterial().getColor();
        }
        else if (object.getAppearanceRole() == ComponentAppearanceRole::PRIMARY)
        {
            primaryColor = object.getMaterial().getColor();
        }
    }
    if (!primaryColor.has_value() || !secondaryColor.has_value())
    {
        return ::testing::AssertionFailure() << "no primary/secondary scene objects";
    }
    if (!javaEquals(*primaryColor, primary) || !javaEquals(*secondaryColor, secondary))
    {
        return ::testing::AssertionFailure() << "other colours";
    }
    return ::testing::AssertionSuccess();
}

/// Whether the first object of @p objects whose appearance follows the component @p componentId
/// is at the radial offset (@p y, @p z) (findComponentModelMatrix(): its translation y the
/// offset's y times the world scale, its translation z minus the offset's z times it, in double
/// within kOffsetTolerance).
[[nodiscard]] ::testing::AssertionResult placedAtOffset(std::span<const SceneObject> objects,
                                                        const Uuid& componentId, double y, double z)
{
    const auto object = std::ranges::find_if(objects, [&componentId](const SceneObject& candidate) {
        return candidate.getAppearanceSourceId() == componentId;
    });
    if (object == objects.end())
    {
        return ::testing::AssertionFailure() << "No 3D scene object found for inner tube";
    }
    const Matrix4f& matrix     = object->getModelMatrix();
    const auto      worldScale = static_cast<double>(RenderingConstants::kWorldScale);
    if (std::abs((y * worldScale) - static_cast<double>(matrix.m31())) > kOffsetTolerance ||
        std::abs((-z * worldScale) - static_cast<double>(matrix.m32())) > kOffsetTolerance)
    {
        return ::testing::AssertionFailure()
               << "3D scene should use the latest inner-tube offset: (" << matrix.m31() << ", "
               << matrix.m32() << ")";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p image is a capture with usable dimensions.
[[nodiscard]] ::testing::AssertionResult usableCapture(const Result<QImage>& image)
{
    if (!image.has_value())
    {
        return ::testing::AssertionFailure() << "no capture: " << image.error().message;
    }
    if (image->isNull() || image->width() <= 0 || image->height() <= 0)
    {
        return ::testing::AssertionFailure() << "Captured 3D frame should have usable dimensions";
    }
    return ::testing::AssertionSuccess();
}

/// Java's harness (createStandaloneHarness(document)) on the application's 3D backend: the design
/// view of a document of its own as a window, kept off the screen, over the tests' services with
/// DesktopView3DBackend (its real probe) and the level of detail LOW.
class RocketPanel3DStressOpenGl : public GlWindowsTest
{
protected:
    void TearDown() override
    {
        // disposeHarness(): the side view, then the window goes.
        if (m_panel != nullptr)
        {
            m_panel->setDesignViewType(DesignViewType::SIDE_VIEW);
        }
        m_panel.reset();
        m_document.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GlWindowsTest::TearDown();
    }

    /// The panel of a document of @p rocket, shown, in "3D Figure" (awaiting its first frame); null
    /// with @p skipped the reason when the platform's widget got no context, or after a failure.
    [[nodiscard]] RocketPanel* showIn3D(std::unique_ptr<Rocket>     rocket,
                                        std::optional<std::string>& skipped)
    {
        View3DPreferences::setDefaultRenderQuality(m_services.preferences(), RenderQuality::LOW);
        GuiServices services = m_services.services();
        services.setView3DBackend(&m_backend);
        m_document = OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket));
        m_panel    = std::make_unique<RocketPanel>(*m_document, m_services.preferences(), nullptr);
        m_panel->setView3DServices(services);
        m_panel->resize(kStressPanelSize);
        m_panel->setAttribute(Qt::WA_DontShowOnScreen);
        m_panel->show();
        settle();
        m_panel->setDesignViewType(DesignViewType::FIGURE_3D);
        settle();
        if (m_panel->view3D() == nullptr)
        {
            ADD_FAILURE() << "no 3D view";
            return nullptr;
        }
        skipped = missingContext(*m_panel->view3D());
        return skipped.has_value() ? nullptr : m_panel.get();
    }

    /// The panel's 3D view's OpenGL surface, or null.
    [[nodiscard]] GlSceneWidget* sceneSurface() const
    {
        return m_panel != nullptr && m_panel->view3D() != nullptr
                   ? liveSurfaceOf(*m_panel->view3D())
                   : nullptr;
    }

    /// How many frames the surface rendered (0 without one).
    [[nodiscard]] int framesRendered() const
    {
        const GlSceneWidget* const widget = sceneSurface();
        return widget != nullptr ? widget->framesRendered() : 0;
    }

    /// Whether the surface drew a frame since @p framesBefore (awaitFresh3DFrame()), of the scene
    /// in "3D Figure", without an OpenGL error.
    [[nodiscard]] ::testing::AssertionResult freshFrameSince(int framesBefore) const
    {
        return drawsTheView(*m_panel, QPointer<GlSceneWidget>(sceneSurface()), RenderMode::XRAY,
                            framesBefore);
    }

    /// The scene's objects the surface's renderer was handed (its last plan names them).
    [[nodiscard]] std::span<const SceneObject> sceneObjects() const
    {
        const Scene3DOrchestrator* const scene = view3DOf(*m_panel).orchestrator();
        QTROCKET_ASSERT(scene != nullptr);
        return scene->getObjects();
    }

    /// The 3D view's image (RocketFigure3d.captureImage(): its frame with its overlay).
    [[nodiscard]] Result<QImage> captureImage() const
    {
        return View3DImage::capture(view3DOf(*m_panel), m_panel->view3DOverlay());
    }

    /// Shows @p type (setViewType()), then settles.
    void showView(DesignViewType type) const
    {
        m_panel->setDesignViewType(type);
        settle();
    }

    /// One iteration of the test's loop (the iteration @p iteration): two radial offsets of
    /// @p innerTube, then the side view before the rebuild they queued runs; whether the 3D view,
    /// shown again, drew a fresh frame (freshFrameSince()) of a scene whose inner tube is at the
    /// last offset.
    [[nodiscard]] ::testing::AssertionResult showsTheLastOffsetBackInThreeD(InnerTube& innerTube,
                                                                            int iteration) const
    {
        const double expectedY = 0.002 + (iteration * 0.0007);
        const double expectedZ = -0.003 - (iteration * 0.0005);
        innerTube.setRadialShift(-expectedY, -expectedZ);
        innerTube.setRadialShift(expectedY, expectedZ);
        showView(DesignViewType::SIDE_VIEW);
        const int before = framesRendered();
        showView(DesignViewType::FIGURE_3D);
        if (const ::testing::AssertionResult fresh = freshFrameSince(before); !fresh)
        {
            return ::testing::AssertionFailure()
                   << fresh.message() << ", radial-offset switch iteration " << iteration;
        }
        return placedAtOffset(sceneObjects(), innerTube.getId(), expectedY, expectedZ)
               << ", iteration " << iteration;
    }

    /// innerTubeRadialOffsetSurvivesSwitchBackToThreeD's steps for the Alpha III @p rocket and its
    /// inner tube @p innerTube: "3D Figure" with a fresh frame, the test's loop
    /// (showsTheLastOffsetBackInThreeD()), the 3D view visible and captured; what went wrong, or
    /// success with @p skipped the reason why the platform's widget got no context.
    [[nodiscard]] ::testing::AssertionResult keepsTheLastOffset(std::unique_ptr<Rocket> rocket,
                                                                InnerTube&              innerTube,
                                                                std::optional<std::string>& skipped)
    {
        const RocketPanel* const panel = showIn3D(std::move(rocket), skipped);
        if (skipped.has_value())
        {
            return ::testing::AssertionSuccess();
        }
        if (panel == nullptr)
        {
            return ::testing::AssertionFailure() << "no design view";
        }
        if (const ::testing::AssertionResult fresh = freshFrameSince(0); !fresh)
        {
            return ::testing::AssertionFailure()
                   << "radial-offset regression startup: " << fresh.message();
        }
        for (int iteration = 0; iteration < kOffsetIterations; ++iteration)
        {
            if (const ::testing::AssertionResult shown =
                    showsTheLastOffsetBackInThreeD(innerTube, iteration);
                !shown)
            {
                return ::testing::AssertionFailure() << shown.message();
            }
        }
        if (!view3DOf(*panel).isVisible())
        {
            return ::testing::AssertionFailure()
                   << "3D card should be visible after switching back from 2D";
        }
        if (const ::testing::AssertionResult captured = usableCapture(captureImage()); !captured)
        {
            return ::testing::AssertionFailure()
                   << "Visible 3D view should still support frame capture after offset rebuilds: "
                   << captured.message();
        }
        return ::testing::AssertionSuccess();
    }

    /// separateTubeAndFinAppearancesReachTheRenderedScene's steps for the Alpha III @p rocket whose
    /// body tube @p tube and fin set @p finSet have separate inside appearances: "3D Figure" with a
    /// fresh frame, each side's colour in the scene, the 3D view captured; what went wrong, or
    /// success with @p skipped the reason why the platform's widget got no context.
    [[nodiscard]] ::testing::AssertionResult showsTheSeparateAppearances(
        std::unique_ptr<Rocket> rocket, const Uuid& tube, const Uuid& finSet,
        std::optional<std::string>& skipped)
    {
        const RocketPanel* const panel = showIn3D(std::move(rocket), skipped);
        if (skipped.has_value())
        {
            return ::testing::AssertionSuccess();
        }
        if (panel == nullptr)
        {
            return ::testing::AssertionFailure() << "no design view";
        }
        if (const ::testing::AssertionResult fresh = freshFrameSince(0); !fresh)
        {
            return ::testing::AssertionFailure()
                   << "separate surface appearance startup: " << fresh.message();
        }
        if (const ::testing::AssertionResult colors = surfaceColorsAre(
                sceneObjects(), tube, Vector3f(1.0F, 0.0F, 0.0F), Vector3f(0.0F, 0.0F, 1.0F));
            !colors)
        {
            return ::testing::AssertionFailure()
                   << "the tube's outside and inside: " << colors.message();
        }
        if (const ::testing::AssertionResult colors = surfaceColorsAre(
                sceneObjects(), finSet, Vector3f(0.0F, 1.0F, 0.0F), Vector3f(1.0F, 0.0F, 1.0F));
            !colors)
        {
            return ::testing::AssertionFailure()
                   << "the fins' left and right sides: " << colors.message();
        }
        if (const ::testing::AssertionResult captured = usableCapture(captureImage()); !captured)
        {
            return ::testing::AssertionFailure()
                   << "Separate surface materials should still produce a capturable frame: "
                   << captured.message();
        }
        return ::testing::AssertionSuccess();
    }

private:
    Gui::Test::TestGuiServices          m_services;
    DesktopView3DBackend                m_backend{m_services.preferences()};
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<RocketPanel>        m_panel;
};

TEST_F(RocketPanel3DStressOpenGl, InnerTubeRadialOffsetSurvivesSwitchBackToThreeD)
{
    // Port of RocketPanel3DStressTest.innerTubeRadialOffsetSurvivesSwitchBackToThreeD, its frames
    // and its capture drawn with OpenGL (rocket_panel_3d_stress_tests.cpp: the headless port).
    QtRocket::Test::TestEstesAlphaIII alpha;
    InnerTube* const                  innerTube = alpha.inner;
    ASSERT_NE(innerTube, nullptr);
    std::optional<std::string> skipped;
    EXPECT_TRUE(keepsTheLastOffset(std::move(alpha.rocket), *innerTube, skipped));
    if (skipped.has_value())
    {
        GTEST_SKIP() << *skipped;
    }
}

TEST_F(RocketPanel3DStressOpenGl, SeparateTubeAndFinAppearancesReachTheRenderedScene)
{
    // Port of RocketPanel3DStressTest.separateTubeAndFinAppearancesReachTheRenderedScene, its frame
    // and its capture drawn with OpenGL (rocket_panel_3d_stress_tests.cpp: the headless port).
    QtRocket::Test::TestEstesAlphaIII alpha;
    auto* const                       tube   = firstOfClass<BodyTube>(*alpha.rocket);
    auto* const                       finSet = firstOfClass<FinSet>(*alpha.rocket);
    ASSERT_NE(tube, nullptr);
    ASSERT_NE(finSet, nullptr);
    tube->setAppearance(Appearance(Color(255, 0, 0), 0.3));
    tube->getInsideColorComponentHandler().setInsideAppearance(Appearance(Color(0, 0, 255), 0.3));
    tube->getInsideColorComponentHandler().setSeparateInsideOutside(true);
    finSet->setAppearance(Appearance(Color(0, 255, 0), 0.3));
    finSet->getInsideColorComponentHandler().setInsideAppearance(
        Appearance(Color(255, 0, 255), 0.3));
    finSet->getInsideColorComponentHandler().setSeparateInsideOutside(true);

    std::optional<std::string> skipped;
    EXPECT_TRUE(showsTheSeparateAppearances(std::move(alpha.rocket), tube->getId(), finSet->getId(),
                                            skipped));
    if (skipped.has_value())
    {
        GTEST_SKIP() << *skipped;
    }
}

}  // namespace

}  // namespace QtRocket::Gui
