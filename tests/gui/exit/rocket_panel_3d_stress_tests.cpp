// The structural tests of OpenRocket's RocketPanel3DStressTest
// (swing/src/test/java/info/openrocket/swing/gui/scalefigure/RocketPanel3DStressTest.java; plan
// section 13.6, the critic's section 7: two of its five methods; Milestone 6 run 4, part E2) on the
// tests' headless 3D backend (HeadlessView3DBackend: no OpenGL; its surface records each frame the
// application's renderer would draw, with the scene's objects it was given), so that what they
// check of the scene's objects and materials runs in every preset: Java's harness, a RocketPanel of
// TestRockets' Alpha III as a window of its own, 900 x 600, switched to "3D Figure" through its
// view type, each step awaiting a fresh frame of the 3D view (awaitFresh3DFrame(): here the
// surface's next recorded frame, at the next turn of the event loop), the scene's objects read in
// the last frame (Java reads the orchestrator's scene on its GL thread) and the 3D view's image
// captured (RocketFigure3d.captureImage(): View3DImage::capture(), the frame with the overlay). The
// gl suite RocketPanel3DStressOpenGl (OpenDesigns3DExitOpenGlTests.cpp) runs the same two on the
// application's OpenGL surface, where their frames and captures are drawn.
//
// Not ported (Milestone 6 run 3's R notes and the critic's section 7): repeatedThreeDSwitches-
// ProduceFreshFramesAfterWindowResizeAndMove and splitPaneDividerMovesProduceFreshFrames (manual
// live-OpenGL stress tests of macOS's AWTGLCanvas in Java, tagged requires-live-opengl and
// stress; the gl suite GlSceneWidgetOpenGl follows a resize of its window, and
// OpenDesigns3DExitOpenGl switches a window between 2D and 3D) and
// themeChangeDoesNotOverlayVisibleThreeDCanvas (FlatLaf's lightweight animation layer over a
// heavyweight canvas: no Qt counterpart).

#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QSize>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/View3DImage.h"
#include "QtRocket/gui/figure3d/View3D.h"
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
#include "TestGuiServices.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui
{

namespace
{

using RecordedFrame = Gui::Test::HeadlessView3DSurface::RecordedFrame;

/// Java's harness's panel: setPreferredSize(new Dimension(900, 600)), then pack().
constexpr QSize kPanelSize{900, 600};
/// The inner tube's offsets' tolerance (assertEquals(..., 1.0e-5)).
constexpr double kOffsetTolerance = 1.0e-5;
/// How many times the offset changes (the test's loop).
constexpr int kOffsetIterations = 6;

/// Delivers the posted events: the queued rebuilds, the recorded frames, the deletions.
void settle()
{
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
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

/// The primary and secondary colours of a component's objects in a frame
/// (RenderedSurfaceColors).
struct RenderedSurfaceColors
{
    std::optional<Vector3f> primary;
    std::optional<Vector3f> secondary;
};

/// findRenderedSurfaceColors(): the colours of the objects of @p frame whose appearance follows
/// the component @p componentId, the last of each role (PRIMARY, SECONDARY) in the scene's order.
[[nodiscard]] RenderedSurfaceColors renderedSurfaceColorsOf(const RecordedFrame& frame,
                                                            const Uuid&          componentId)
{
    RenderedSurfaceColors colors;
    for (const SceneObject& object : frame.objects)
    {
        if (object.getAppearanceSourceId() != componentId)
        {
            continue;
        }
        if (object.getAppearanceRole() == ComponentAppearanceRole::SECONDARY)
        {
            colors.secondary = object.getMaterial().getColor();
        }
        else if (object.getAppearanceRole() == ComponentAppearanceRole::PRIMARY)
        {
            colors.primary = object.getMaterial().getColor();
        }
    }
    return colors;
}

/// Whether @p colors are @p primary and @p secondary (Vector3f.equals()).
[[nodiscard]] ::testing::AssertionResult colorsAre(const RenderedSurfaceColors& colors,
                                                   const Vector3f&              primary,
                                                   const Vector3f&              secondary)
{
    if (!colors.primary.has_value() || !colors.secondary.has_value())
    {
        return ::testing::AssertionFailure() << "no primary/secondary scene objects";
    }
    if (!javaEquals(*colors.primary, primary))
    {
        return ::testing::AssertionFailure()
               << "the primary colour (" << colors.primary->x << ", " << colors.primary->y << ", "
               << colors.primary->z << ")";
    }
    if (!javaEquals(*colors.secondary, secondary))
    {
        return ::testing::AssertionFailure()
               << "the secondary colour (" << colors.secondary->x << ", " << colors.secondary->y
               << ", " << colors.secondary->z << ")";
    }
    return ::testing::AssertionSuccess();
}

/// findComponentModelMatrix(): the model matrix of the first object of @p frame whose appearance
/// follows the component @p componentId, or nullopt.
[[nodiscard]] std::optional<Matrix4f> modelMatrixOf(const RecordedFrame& frame,
                                                    const Uuid&          componentId)
{
    for (const SceneObject& object : frame.objects)
    {
        if (object.getAppearanceSourceId() == componentId)
        {
            return object.getModelMatrix();
        }
    }
    return std::nullopt;
}

/// Whether @p matrix places the inner tube at the radial offset (@p y, @p z) of the iteration
/// @p iteration: its translation y the offset's y times the world scale, its translation z minus
/// the offset's z times it (the scene's z is the rocket's negated), within kOffsetTolerance.
[[nodiscard]] ::testing::AssertionResult placedAtOffset(const std::optional<Matrix4f>& matrix,
                                                        double y, double z, int iteration)
{
    if (!matrix.has_value())
    {
        return ::testing::AssertionFailure()
               << "no 3D scene object of the inner tube, iteration " << iteration;
    }
    // In double, as Java's expectedY * RenderingConstants.WORLD_SCALE (a float widened) and its
    // assertEquals(double, double, double) of the float translation.
    const auto   worldScale = static_cast<double>(RenderingConstants::kWorldScale);
    const double expectedY  = y * worldScale;
    const double expectedZ  = -z * worldScale;
    const auto   actualY    = static_cast<double>(matrix->m31());
    const auto   actualZ    = static_cast<double>(matrix->m32());
    if (std::abs(expectedY - actualY) > kOffsetTolerance)
    {
        return ::testing::AssertionFailure()
               << "3D scene should use the latest inner-tube Y offset: " << actualY << ", not "
               << expectedY << ", iteration " << iteration;
    }
    if (std::abs(expectedZ - actualZ) > kOffsetTolerance)
    {
        return ::testing::AssertionFailure()
               << "3D scene should use the latest inner-tube Z offset: " << actualZ << ", not "
               << expectedZ << ", iteration " << iteration;
    }
    return ::testing::AssertionSuccess();
}

/// Java's harness (createStandaloneHarness(document)): the design view of a document of its own as
/// a window, over the tests' services (whose 3D backend is headless and offers the 3D views).
class RocketPanel3DStressTest : public Gui::Test::GuiTest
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
        GuiTest::TearDown();
    }

    /// The panel of a document of @p rocket (OpenRocketDocumentFactory.
    /// createDocumentFromRocket()), kPanelSize large, shown.
    RocketPanel& showPanelOf(std::unique_ptr<Rocket> rocket)
    {
        m_document = OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket));
        m_panel    = std::make_unique<RocketPanel>(*m_document, m_services.preferences(), nullptr);
        m_panel->setView3DServices(m_services.services());
        m_panel->resize(kPanelSize);
        m_panel->show();
        settle();
        return *m_panel;
    }

    /// The headless surface of the panel's 3D view, or null.
    [[nodiscard]] const Gui::Test::HeadlessView3DSurface* surface() const
    {
        const View3D* const view = m_panel != nullptr ? m_panel->view3D() : nullptr;
        return view != nullptr
                   ? dynamic_cast<const Gui::Test::HeadlessView3DSurface*>(view->surface())
                   : nullptr;
    }

    /// How many frames the 3D view's surface recorded (0 without one).
    [[nodiscard]] int frameCount() const
    {
        const Gui::Test::HeadlessView3DSurface* const recorder = surface();
        return recorder != nullptr ? recorder->frameCount() : 0;
    }

    /// The last frame the 3D view's surface recorded, or null.
    [[nodiscard]] const RecordedFrame* lastFrame() const
    {
        const Gui::Test::HeadlessView3DSurface* const recorder = surface();
        return recorder != nullptr ? recorder->lastFrame() : nullptr;
    }

    /// Shows the view @p type, as the user's choice is made (setViewType()), then settles: a fresh
    /// frame when it is a 3D view.
    void show(DesignViewType type) const
    {
        m_panel->setDesignViewType(type);
        settle();
    }

    /// The image of the 3D view: Java's figure3d.captureImage() (the frame with the overlay).
    [[nodiscard]] Result<QImage> captureImage() const
    {
        View3D* const view = m_panel->view3D();
        QTROCKET_ASSERT(view != nullptr);
        return View3DImage::capture(*view, m_panel->view3DOverlay());
    }

    /// One iteration of the test's loop (the iteration @p iteration): two radial offsets of
    /// @p innerTube, then the side view before the rebuild they queued runs; whether the 3D view,
    /// shown again, drew a fresh frame (awaitFresh3DFrame()) whose inner tube is at the last
    /// offset.
    [[nodiscard]] ::testing::AssertionResult showsTheLastOffsetBackInThreeD(InnerTube& innerTube,
                                                                            int iteration) const
    {
        const double expectedY = 0.002 + (iteration * 0.0007);
        const double expectedZ = -0.003 - (iteration * 0.0005);
        innerTube.setRadialShift(-expectedY, -expectedZ);
        innerTube.setRadialShift(expectedY, expectedZ);
        show(DesignViewType::SIDE_VIEW);

        const int before = frameCount();
        show(DesignViewType::FIGURE_3D);
        const RecordedFrame* const frame = lastFrame();
        if (frameCount() <= before || frame == nullptr)
        {
            return ::testing::AssertionFailure() << "radial-offset switch iteration " << iteration
                                                 << " did not produce a fresh visible 3D frame";
        }
        return placedAtOffset(modelMatrixOf(*frame, innerTube.getId()), expectedY, expectedZ,
                              iteration);
    }

    /// The test's loop: showsTheLastOffsetBackInThreeD() for each of kOffsetIterations
    /// iterations, until one fails.
    [[nodiscard]] ::testing::AssertionResult showsTheLastOffsetEveryTime(InnerTube& innerTube) const
    {
        for (int iteration = 0; iteration < kOffsetIterations; ++iteration)
        {
            if (const ::testing::AssertionResult shown =
                    showsTheLastOffsetBackInThreeD(innerTube, iteration);
                !shown)
            {
                return ::testing::AssertionFailure() << shown.message();
            }
        }
        return ::testing::AssertionSuccess();
    }

private:
    Gui::Test::TestGuiServices          m_services;
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<RocketPanel>        m_panel;
};

/// Whether the 3D view of @p panel shows (Java's figure3d.isShowing()).
[[nodiscard]] ::testing::AssertionResult view3DIsVisible(const RocketPanel& panel)
{
    const View3D* const view = panel.view3D();
    if (view == nullptr || !view->isVisible())
    {
        return ::testing::AssertionFailure() << "3D card should be visible after switching back "
                                                "from 2D";
    }
    return ::testing::AssertionSuccess();
}

/// Whether @p image is a frame with usable dimensions.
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

TEST_F(RocketPanel3DStressTest, InnerTubeRadialOffsetSurvivesSwitchBackToThreeD)
{
    // Port of RocketPanel3DStressTest.innerTubeRadialOffsetSurvivesSwitchBackToThreeD: two radial
    // offsets of the inner tube queue more than one rebuild of the scene, then the view goes to 2D
    // before the queued rebuild runs; the scene shown back in 3D holds the last offset, not the
    // first queued one; afterwards the 3D view still captures.
    QtRocket::Test::TestEstesAlphaIII alpha;
    InnerTube* const                  innerTube = alpha.inner;
    ASSERT_NE(innerTube, nullptr);
    // rocket.getChild(0).getChild(1).getChild(2).
    ASSERT_EQ(&alpha.rocket->getChild(0).getChild(1).getChild(2), innerTube);
    const RocketPanel& panel = showPanelOf(std::move(alpha.rocket));
    show(DesignViewType::FIGURE_3D);
    ASSERT_GT(frameCount(), 0) << "radial-offset regression startup";

    EXPECT_TRUE(showsTheLastOffsetEveryTime(*innerTube));

    EXPECT_TRUE(view3DIsVisible(panel)) << "3D card should be visible after switching back from 2D";
    EXPECT_TRUE(usableCapture(captureImage()))
        << "Visible 3D view should still support frame capture after offset rebuilds";
}

TEST_F(RocketPanel3DStressTest, SeparateTubeAndFinAppearancesReachTheRenderedScene)
{
    // Port of RocketPanel3DStressTest.separateTubeAndFinAppearancesReachTheRenderedScene: a body
    // tube and a fin set whose insides (a fin's right side) have appearances of their own; the
    // scene shown in "3D Figure" gives each side its own colour, and the view captures.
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

    static_cast<void>(showPanelOf(std::move(alpha.rocket)));
    show(DesignViewType::FIGURE_3D);
    ASSERT_GT(frameCount(), 0) << "separate surface appearance startup";
    const RecordedFrame* const frame = lastFrame();
    ASSERT_NE(frame, nullptr);

    EXPECT_TRUE(colorsAre(renderedSurfaceColorsOf(*frame, tube->getId()),
                          Vector3f(1.0F, 0.0F, 0.0F), Vector3f(0.0F, 0.0F, 1.0F)))
        << "Tube outside should retain its primary appearance, its inside use its independent "
           "appearance";
    EXPECT_TRUE(colorsAre(renderedSurfaceColorsOf(*frame, finSet->getId()),
                          Vector3f(0.0F, 1.0F, 0.0F), Vector3f(1.0F, 0.0F, 1.0F)))
        << "Fin left side should retain its primary appearance, its right side use its "
           "independent appearance";
    EXPECT_TRUE(usableCapture(captureImage()))
        << "Separate surface materials should still produce a capturable frame";
}

}  // namespace

}  // namespace QtRocket::Gui
