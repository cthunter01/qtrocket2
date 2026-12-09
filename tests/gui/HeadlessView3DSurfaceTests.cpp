#include "HeadlessView3DSurface.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "SimulationRunTestSupport.h"

// The tests' headless 3D surface against a host of the test's own: the frames it records (at the
// next turn of the event loop, only while the host renders, one for several requests), its
// capture, the sizes it reports, its failure on request (once), and its texture lookup (the
// figure3d-materials rule, memoized per image). The 3D view as its host: figure3d/View3DTests.cpp.

namespace QtRocket::Gui::Test
{

namespace
{

using HeadlessView3DSurfaceTest = GuiTest;

/// The window and framebuffer sizes of the host's scene.
constexpr int kWidth  = 400;
constexpr int kHeight = 200;

/// A host over a design's scene that records what its surface tells it.
class RecordingHost final : public View3DSurfaceHost
{
public:
    explicit RecordingHost(const OpenRocketDocument& document)
      : m_document(&document),
        m_orchestrator(document.getRocket(), m_preferences, kWidth, kHeight, kWidth, kHeight)
    {
    }

    /// The scene's objects of the design, made with @p surface's texture lookup.
    void buildScene(const View3DSurface& surface)
    {
        const RenderingConfiguration& config = m_orchestrator.getRenderingConfiguration();
        m_orchestrator.replaceRocketObjects(RocketMeshBuilder::prepareSnapshot(
            RocketMeshBuilder::buildSnapshot(m_document->getRocket(), config), config,
            surface.textureLoadCheck()));
    }

    [[nodiscard]] std::optional<View3DFrame> frame(const View3DSurface& /*surface*/) override
    {
        ++m_frameCalls;
        if (!m_rendering)
        {
            return std::nullopt;
        }
        return View3DFrame{
            .objects       = m_orchestrator.getObjects(),
            .selection     = &m_selection,
            .configuration = &m_orchestrator.getRenderingConfiguration(),
            .frame         = {.framebufferWidth  = kWidth,
                              .framebufferHeight = kHeight,
                              .background        = m_background,
                              .renderBackground  = true,
                              .interactionMode   = false},
            .preferences   = &m_preferences,
            .camera        = &m_orchestrator.getCamera(),
            .rotation      = &m_orchestrator.getRocketRotation(),
            .lights        = &m_orchestrator.getLightModel(),
            .carets        = {},
            .drawCarets    = true,
            .displayScale  = 1.0F,
            .document      = m_document,
        };
    }

    [[nodiscard]] const OpenRocketDocument& document() const noexcept override
    {
        return *m_document;
    }

    void surfaceResized(const View3DSurface& /*surface*/, QSize windowSize,
                        QSize framebufferSize) override
    {
        m_resizes.emplace_back(windowSize, framebufferSize);
    }

    void surfaceFailed(const View3DSurface& /*surface*/, const QString& reason) override
    {
        m_failures.push_back(reason);
    }

    void setRendering(bool rendering) noexcept { m_rendering = rendering; }
    /// The frames' background (linear light; 0, 0, 0, 0 at first).
    void setBackground(const Vector4f& background) noexcept { m_background = background; }
    [[nodiscard]] int frameCalls() const noexcept { return m_frameCalls; }
    [[nodiscard]] const std::vector<std::pair<QSize, QSize>>& resizes() const noexcept
    {
        return m_resizes;
    }
    [[nodiscard]] const std::vector<QString>& failures() const noexcept { return m_failures; }
    [[nodiscard]] Scene3DOrchestrator&        orchestrator() noexcept { return m_orchestrator; }

private:
    const OpenRocketDocument*            m_document;
    InMemoryPreferences                  m_preferences;
    Scene3DOrchestrator                  m_orchestrator;
    SceneSelection                       m_selection;
    bool                                 m_rendering{true};
    Vector4f                             m_background{};
    int                                  m_frameCalls{0};
    std::vector<std::pair<QSize, QSize>> m_resizes;
    std::vector<QString>                 m_failures;
};

/// Expects @p recorded to be of @p objects: a copy of them, and a plan whose entries are theirs.
void expectRecordedOf(const HeadlessView3DSurface::RecordedFrame& recorded,
                      std::span<const SceneObject>                objects)
{
    ASSERT_FALSE(objects.empty());
    ASSERT_EQ(recorded.objects.size(), objects.size());
    ASSERT_EQ(recorded.plan.objects().size(), objects.size());
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        EXPECT_EQ(recorded.objects[index].getId(), objects[index].getId());
        EXPECT_EQ(recorded.plan.object(index).sceneObjectId, objects[index].getId());
    }
}

TEST_F(HeadlessView3DSurfaceTest, RecordsAFrameAtTheNextTurnOfTheEventLoopWhileItsHostRenders)
{
    const ExampleDesign   design(ExampleDesign::kSimpleModelRocket);
    RecordingHost         host(design.document());
    HeadlessView3DSurface surface(host, nullptr);
    host.buildScene(surface);
    EXPECT_EQ(surface.focusPolicy(), Qt::StrongFocus);
    EXPECT_EQ(&surface.widget(), &surface);

    // Several requests, one frame, at the next turn of the event loop; never at once. The widget
    // is not shown: the recorder does not wait for a paint.
    surface.requestFrame();
    surface.requestFrame();
    surface.requestFrame();
    EXPECT_EQ(surface.frameCount(), 0);
    EXPECT_EQ(surface.lastFrame(), nullptr);
    QCoreApplication::processEvents();
    EXPECT_EQ(surface.frameRequests(), 3);
    EXPECT_EQ(surface.frameCount(), 1);
    EXPECT_EQ(host.frameCalls(), 1);
    const HeadlessView3DSurface::RecordedFrame* const recorded = surface.lastFrame();
    ASSERT_NE(recorded, nullptr);

    // The plan of the host's frame, with the objects it was made from (paired by id).
    expectRecordedOf(*recorded, host.orchestrator().getObjects());
    EXPECT_EQ(recorded->plan.frame().framebufferWidth, kWidth);
    EXPECT_EQ(recorded->plan.frame().framebufferHeight, kHeight);

    // While the host does not render, a request records nothing.
    host.setRendering(false);
    surface.requestFrame();
    QCoreApplication::processEvents();
    EXPECT_EQ(host.frameCalls(), 2);
    EXPECT_EQ(surface.frameCount(), 1);
    host.setRendering(true);
    surface.requestFrame();
    QCoreApplication::processEvents();
    EXPECT_EQ(surface.frameCount(), 2);
}

TEST_F(HeadlessView3DSurfaceTest, CapturesTheHostsFrameAsAnImageOfItsBackground)
{
    // The capture (Milestone 6 run 4, part V3): at once, the host's frame recorded apart from the
    // paints' frames, an image of its framebuffer size in its background as the view shows it
    // (sRGB): white stays white.
    const ExampleDesign   design(ExampleDesign::kSimpleModelRocket);
    RecordingHost         host(design.document());
    HeadlessView3DSurface surface(host, nullptr);
    host.buildScene(surface);
    host.setBackground(Vector4f(1.0F, 1.0F, 1.0F, 1.0F));
    const Result<QImage> image = surface.captureFrame();
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_EQ(image->size(), QSize(kWidth, kHeight));
    EXPECT_EQ(image->format(), QImage::Format_ARGB32);
    EXPECT_EQ(image->devicePixelRatio(), 1.0);
    EXPECT_EQ(image->pixelColor(0, 0), QColor(255, 255, 255, 255));
    EXPECT_EQ(image->pixelColor(kWidth - 1, kHeight - 1), QColor(255, 255, 255, 255));
    EXPECT_EQ(surface.captureRequests(), 1);
    EXPECT_EQ(host.frameCalls(), 1);
    ASSERT_NE(surface.lastCapture(), nullptr);
    expectRecordedOf(*surface.lastCapture(), host.orchestrator().getObjects());
    EXPECT_EQ(surface.frameCount(), 0);
    EXPECT_EQ(surface.lastFrame(), nullptr);

    // No frame while the host does not render; none on request; none once the surface failed.
    host.setRendering(false);
    EXPECT_FALSE(surface.captureFrame().has_value());
    host.setRendering(true);
    surface.failCaptures(QStringLiteral("no capture framebuffer"));
    const Result<QImage> refused = surface.captureFrame();
    ASSERT_FALSE(refused.has_value());
    EXPECT_EQ(refused.error().message, "no capture framebuffer");
    surface.failCaptures(std::nullopt);
    EXPECT_TRUE(surface.captureFrame().has_value());
    surface.failAtNextFrame(QStringLiteral("the shader did not link"));
    QCoreApplication::processEvents();
    ASSERT_TRUE(surface.hasFailed());
    EXPECT_FALSE(surface.captureFrame().has_value());
    EXPECT_EQ(surface.captureRequests(), 5);
}

TEST_F(HeadlessView3DSurfaceTest, FailsOnceOnRequestAndDrawsNothingMore)
{
    const ExampleDesign   design(ExampleDesign::kSimpleModelRocket);
    RecordingHost         host(design.document());
    HeadlessView3DSurface surface(host, nullptr);
    host.buildScene(surface);

    surface.failAtNextFrame(QStringLiteral("the shader did not link"));
    // From the zero-time timer, never at once.
    EXPECT_TRUE(host.failures().empty());
    EXPECT_FALSE(surface.hasFailed());
    QCoreApplication::processEvents();
    ASSERT_EQ(host.failures().size(), 1U);
    EXPECT_EQ(host.failures().front(), QStringLiteral("the shader did not link"));
    EXPECT_TRUE(surface.hasFailed());
    EXPECT_EQ(surface.frameCount(), 0);

    surface.requestFrame();
    surface.failAtNextFrame(QStringLiteral("again"));
    QCoreApplication::processEvents();
    EXPECT_EQ(host.failures().size(), 1U);
    EXPECT_EQ(surface.frameCount(), 0);
}

TEST_F(HeadlessView3DSurfaceTest, FailsOnlyWhileItsHostRenders)
{
    // An OpenGL surface fails when it initializes or paints, which it does only while shown in a
    // rendering view.
    const ExampleDesign   design(ExampleDesign::kSimpleModelRocket);
    RecordingHost         host(design.document());
    HeadlessView3DSurface surface(host, nullptr);
    host.setRendering(false);
    surface.failAtNextFrame(QStringLiteral("no context"));
    QCoreApplication::processEvents();
    EXPECT_TRUE(host.failures().empty());
    EXPECT_FALSE(surface.hasFailed());
    host.setRendering(true);
    surface.requestFrame();
    QCoreApplication::processEvents();
    ASSERT_EQ(host.failures().size(), 1U);
    EXPECT_EQ(host.failures().front(), QStringLiteral("no context"));
}

TEST_F(HeadlessView3DSurfaceTest, TellsItsHostItsWindowAndFramebufferSizes)
{
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    RecordingHost       host(design.document());
    QWidget             window;
    window.resize(kWidth, kHeight);
    const InMemoryPreferences preferences;
    HeadlessView3DBackend     backend(preferences);
    static_cast<void>(backend.makeSurface(window, host));
    HeadlessView3DSurface* const surface = backend.lastSurface();
    ASSERT_NE(surface, nullptr);
    surface->resize(320, 160);
    window.show();
    QCoreApplication::processEvents();
    ASSERT_FALSE(host.resizes().empty());
    const auto& [windowSize, framebufferSize] = host.resizes().back();
    EXPECT_EQ(windowSize, QSize(320, 160));
    EXPECT_EQ(framebufferSize, QSize(320, 160) * surface->devicePixelRatio());
    surface->resize(200, 100);
    EXPECT_EQ(host.resizes().back().first, QSize(200, 100));
}

TEST_F(HeadlessView3DSurfaceTest, TellsItsHostItsSizesWhenItsDevicePixelRatioChanges)
{
    // A change of the device pixel ratio alone (a window moved to a screen of another scale)
    // resizes no widget: the surface tells its host its sizes then too (View3DSurface's "Sizes",
    // as GLScenePanel.handlePendingResize() compares both sizes at every render). Offscreen the
    // ratio cannot change: the event is sent as Qt sends it.
    const ExampleDesign design(ExampleDesign::kSimpleModelRocket);
    RecordingHost       host(design.document());
    QWidget             window;
    window.resize(kWidth, kHeight);
    const InMemoryPreferences preferences;
    HeadlessView3DBackend     backend(preferences);
    static_cast<void>(backend.makeSurface(window, host));
    HeadlessView3DSurface* const surface = backend.lastSurface();
    ASSERT_NE(surface, nullptr);
    surface->resize(320, 160);
    const std::size_t reports = host.resizes().size();
    QEvent            change(QEvent::DevicePixelRatioChange);
    QCoreApplication::sendEvent(surface, &change);
    ASSERT_EQ(host.resizes().size(), reports + 1);
    EXPECT_EQ(host.resizes().back().first, QSize(320, 160));
    EXPECT_EQ(host.resizes().back().second, QSize(320, 160) * surface->devicePixelRatio());
}

TEST_F(HeadlessView3DSurfaceTest, ABrokenTextureLookupThrowsABugError)
{
    // breakTextureLookups(): the lookup throws instead of answering (the host's scene fails).
    const ExampleDesign   design(ExampleDesign::kSimpleModelRocket);
    RecordingHost         host(design.document());
    HeadlessView3DSurface surface(host, nullptr);
    const TextureSource   balsa{.kind = TextureSource::Kind::BUILT_IN,
                                .name = "/datafiles/textures/balsa.jpg"};
    EXPECT_TRUE(surface.textureLoadCheck()(balsa));
    surface.breakTextureLookups("broken");
    EXPECT_THROW(static_cast<void>(surface.textureLoadCheck()(balsa)), BugError);
}

TEST_F(HeadlessView3DSurfaceTest, ItsTextureLookupFollowsThePinsRuleAndReadsEachImageOnce)
{
    // The figure3d-materials rule (documentTextureLoadCheck()): a built-in image loads, a design
    // image loads when the design has it and its bytes read; memoized per image.
    const ExampleDesign                            design(ExampleDesign::kSimpleModelRocket);
    RecordingHost                                  host(design.document());
    const HeadlessView3DSurface                    surface(host, nullptr);
    const std::vector<std::shared_ptr<DecalImage>> decals = design.document().getDecalList();
    ASSERT_FALSE(decals.empty());
    const TextureSource designImage{.kind = TextureSource::Kind::DOCUMENT_IMAGE,
                                    .name = decals.front()->getName()};
    const Material3DFactory::TextureLoadCheck& loads = surface.textureLoadCheck();
    EXPECT_TRUE(loads(designImage));
    EXPECT_EQ(surface.textureReads(), 1);
    EXPECT_TRUE(loads(designImage));
    EXPECT_EQ(surface.textureReads(), 1);
    EXPECT_FALSE(loads({.kind = TextureSource::Kind::DOCUMENT_IMAGE, .name = "no such image"}));
    EXPECT_TRUE(
        loads({.kind = TextureSource::Kind::BUILT_IN, .name = "/datafiles/textures/balsa.jpg"}));
    EXPECT_EQ(surface.textureReads(), 1);

    // The scene's materials asked it at least once per textured role, and read each image once.
    host.buildScene(surface);
    EXPECT_LE(surface.textureReads(), static_cast<int>(decals.size()));
}

}  // namespace

}  // namespace QtRocket::Gui::Test
