// The image of a design window's 3D view (View3DImage, Milestone 6 run 4, part V3: OpenRocket's
// RocketFigure3d.captureImage() with compositeHudOverlay() and paintHudIntoImage()) over the
// tests' headless 3D backend, whose surface captures an image of its frame's size in the frame's
// background without OpenGL: the capture's size and validity, the overlay composited over the
// frame (what is painted, RecordingPaintDevice: no pixels), scaled from the surface's logical size
// to the frame's, the capture half of
// RocketFigure3dTest.hidingCaretsKeepsHudTextVisibleForImageCapture and the views that cannot be
// captured. The OpenGL surface's own capture: figure3d/GlSceneWidgetOpenGlTests.cpp; the design
// view's capture and preview in 3D: rocket_panel_3d_views_tests.cpp.

#include "QtRocket/gui/figure/View3DImage.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QTransform>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/View3DOverlay.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "figure/RecordingPaintDevice.h"
#include "figure/RocketPanel3DTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::HeadlessView3DSurface;
using Gui::Test::RecordedPaint;

/// The panel's size (the 3D view's frames are recorded plans: cheap).
constexpr QSize kPanelSize{700, 400};

/// Delivers the posted events: the layouts, the surface's frames and failures, the deletions.
void settle()
{
    constexpr int kPasses = 3;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// What View3DImage::composite() paints of @p frame and @p overlay laid out in @p logicalSize, on
/// a RecordingPaintDevice of the frame's size, the text runs joined.
[[nodiscard]] std::vector<RecordedPaint> compositeOf(const QImage& frame, View3DOverlay* overlay,
                                                     QSize logicalSize)
{
    Gui::Test::RecordingPaintDevice device(frame.size());
    View3DImage::composite(device, frame, overlay, logicalSize);
    return Gui::Test::joinTextRuns(device.records());
}

/// Whether @p records begin with the frame drawn over the whole device of @p size (one IMAGE
/// record of that rectangle, untransformed).
[[nodiscard]] ::testing::AssertionResult beginsWithTheFrame(
    const std::vector<RecordedPaint>& records, QSize size)
{
    if (records.empty() || records.front().kind != RecordedPaint::Kind::IMAGE)
    {
        return ::testing::AssertionFailure() << "the frame is not painted first";
    }
    const QRectF drawn = records.front().devicePath().boundingRect();
    if (drawn != QRectF(0.0, 0.0, size.width(), size.height()))
    {
        return ::testing::AssertionFailure()
               << "the frame is painted at " << drawn.x() << ", " << drawn.y() << " "
               << drawn.width() << " x " << drawn.height();
    }
    return ::testing::AssertionSuccess();
}

/// Whether every TEXT record of @p records is painted through @p scale (a transform scaling x and
/// y by it, nothing else).
[[nodiscard]] ::testing::AssertionResult textsScaledBy(const std::vector<RecordedPaint>& records,
                                                       double                            scale)
{
    const QTransform expected = QTransform::fromScale(scale, scale);
    const auto other = std::ranges::find_if(records, [&expected](const RecordedPaint& record) {
        return record.kind == RecordedPaint::Kind::TEXT && record.transform != expected;
    });
    if (other != records.end())
    {
        return ::testing::AssertionFailure() << "a text painted through " << other->transform.m11()
                                             << " x " << other->transform.m22();
    }
    return ::testing::AssertionSuccess();
}

/// The display mode of the frame of @p surface's last capture (XRAY, and a test failure, without
/// one).
[[nodiscard]] RenderMode capturedModeOf(const HeadlessView3DSurface& surface)
{
    const HeadlessView3DSurface::RecordedFrame* const captured = surface.lastCapture();
    if (captured == nullptr)
    {
        ADD_FAILURE() << "no capture recorded";
        return RenderMode::XRAY;
    }
    return captured->plan.mode();
}

/// Whether the frame of @p surface's last capture draws the carets (its flag or its CARETS pass;
/// true, and a test failure, without one).
[[nodiscard]] bool capturedWithCarets(const HeadlessView3DSurface& surface)
{
    const HeadlessView3DSurface::RecordedFrame* const captured = surface.lastCapture();
    if (captured == nullptr)
    {
        ADD_FAILURE() << "no capture recorded";
        return true;
    }
    return captured->drawCarets || captured->plan.runs(FramePlan::PassKind::CARETS);
}

/// An image of @p size, black (a frame of that size, as the capture composites one).
[[nodiscard]] QImage blackFrame(QSize size)
{
    QImage frame(size, QImage::Format_ARGB32);
    frame.fill(Qt::black);
    return frame;
}

/// "A simple model rocket" in a design view of its own over the tests' services (the 3D views
/// offered, the headless backend), shown as a window.
class View3DImageTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_design = std::make_unique<Gui::Test::ExampleDesign>(
            Gui::Test::ExampleDesign::kSimpleModelRocket);
        m_panel =
            std::make_unique<RocketPanel>(m_design->document(), m_services.preferences(), nullptr);
        m_panel->setView3DServices(m_services.services());
        m_panel->resize(kPanelSize);
        m_panel->show();
        settle();
    }

    void TearDown() override
    {
        m_panel.reset();
        m_design.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] RocketPanel&                panel() const { return *m_panel; }
    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }

    /// Chooses @p type in the view combo box as the user does, then settles.
    void choose(DesignViewType type) const
    {
        const int index = panel().viewSelector().findText(RocketPanel::viewTypeText(type));
        ASSERT_GE(index, 0);
        Gui::Test::chooseItem(panel().viewSelector(), index);
        settle();
    }

    /// The window's 3D view (a BugError without one).
    [[nodiscard]] View3D& view() const
    {
        View3D* const view = panel().view3D();
        QTROCKET_ASSERT(view != nullptr);
        return *view;
    }

    /// The 3D view's headless surface (a BugError without one).
    [[nodiscard]] HeadlessView3DSurface& surface() const
    {
        auto* const surface = dynamic_cast<HeadlessView3DSurface*>(view().surface());
        QTROCKET_ASSERT(surface != nullptr);
        return *surface;
    }

    /// The 3D view's overlay (a BugError without one).
    [[nodiscard]] View3DOverlay& overlay() const
    {
        View3DOverlay* const overlay = panel().view3DOverlay();
        QTROCKET_ASSERT(overlay != nullptr);
        return *overlay;
    }

private:
    Gui::Test::TestGuiServices                m_services;
    std::unique_ptr<Gui::Test::ExampleDesign> m_design;
    std::unique_ptr<RocketPanel>              m_panel;
};

TEST_F(View3DImageTest, CapturesTheSurfacesFrameWithTheOverlayComposited)
{
    // captureImage(): the surface's frame of the moment at its framebuffer size (the surface's
    // size times its device pixel ratio, 1 here), with the HUD painted into it.
    choose(DesignViewType::FINISHED);
    const QSize          frameSize = surface().widget().size() * surface().devicePixelRatio();
    const Result<QImage> image     = View3DImage::capture(view(), &overlay());
    ASSERT_TRUE(image.has_value()) << image.error().message;
    EXPECT_FALSE(image->isNull());
    EXPECT_EQ(image->size(), frameSize);
    EXPECT_EQ(image->format(), QImage::Format_ARGB32);
    EXPECT_EQ(image->devicePixelRatio(), 1.0);
    EXPECT_EQ(image->dotsPerMeterX(), QImage(1, 1, QImage::Format_ARGB32).dotsPerMeterX());
    EXPECT_EQ(surface().captureRequests(), 1);
    EXPECT_EQ(capturedModeOf(surface()), view().renderMode());

    // paintHudIntoImage(): the frame first, then the overlay's own paint, at a scale of 1.
    const Result<QImage> frame = surface().captureFrame();
    ASSERT_TRUE(frame.has_value()) << frame.error().message;
    const std::vector<RecordedPaint> composite =
        compositeOf(*frame, &overlay(), surface().widget().size());
    EXPECT_TRUE(beginsWithTheFrame(composite, frameSize));
    const std::vector<QString> texts = Gui::Test::paintedTextsOf(composite);
    ASSERT_FALSE(texts.empty());
    EXPECT_EQ(texts, Gui::Test::paintedTextsOf(Gui::Test::overlayPaintOf(overlay())));
    EXPECT_EQ(texts.front(), QStringLiteral("A simple model rocket"));
    EXPECT_TRUE(textsScaledBy(composite, 1.0));
}

TEST_F(View3DImageTest, HidingCaretsKeepsHudTextVisibleForImageCapture)
{
    // Port of RocketFigure3dTest.hidingCaretsKeepsHudTextVisibleForImageCapture, its capture half
    // (the overlay half: rocket_panel_3d_views_tests.cpp): "The caret toggle must not hide the HUD
    // text composited into captured images". With "Show CG/CP" off the captured frame draws no
    // carets, and the overlay's texts are composited over it all the same.
    choose(DesignViewType::FIGURE_3D);
    panel().showCgCpCheckBox().setChecked(false);
    settle();
    EXPECT_FALSE(view().caretsDrawn());
    EXPECT_TRUE(overlay().isVisible());

    const Result<QImage> frame = surface().captureFrame();
    ASSERT_TRUE(frame.has_value()) << frame.error().message;
    EXPECT_FALSE(capturedWithCarets(surface()));

    const std::vector<RecordedPaint> composite =
        compositeOf(*frame, &overlay(), surface().widget().size());
    EXPECT_TRUE(beginsWithTheFrame(composite, frame->size()));
    const std::vector<QString> texts = Gui::Test::paintedTextsOf(composite);
    EXPECT_FALSE(texts.empty()) << "The caret toggle must not hide the HUD text composited into "
                                   "captured images";
    EXPECT_EQ(texts, Gui::Test::paintedTextsOf(Gui::Test::overlayPaintOf(overlay())));
    EXPECT_TRUE(View3DImage::capture(view(), &overlay()).has_value());
}

TEST_F(View3DImageTest, TheOverlayIsScaledFromTheSurfacesSizeToTheFrames)
{
    // paintHudIntoImage(): g2.scale(image width / logical width, image height / logical height),
    // the HUD laid out at the logical size (setBounds(0, 0, logicalWidth, logicalHeight)): a frame
    // of a device pixel ratio of 2 gets the overlay at twice its size, as it shows there.
    choose(DesignViewType::UNFINISHED);
    const QSize                      logical   = surface().widget().size();
    const QImage                     doubled   = blackFrame(logical * 2);
    const std::vector<RecordedPaint> composite = compositeOf(doubled, &overlay(), logical);
    EXPECT_TRUE(beginsWithTheFrame(composite, doubled.size()));
    EXPECT_FALSE(Gui::Test::paintedTextsOf(composite).empty());
    EXPECT_TRUE(textsScaledBy(composite, 2.0));
    EXPECT_EQ(Gui::Test::paintedTextsOf(composite),
              Gui::Test::paintedTextsOf(Gui::Test::overlayPaintOf(overlay())));

    // Without an overlay, or with a hidden one, the frame alone.
    EXPECT_EQ(compositeOf(doubled, nullptr, logical).size(), 1U);
    overlay().hide();
    EXPECT_EQ(compositeOf(doubled, &overlay(), logical).size(), 1U);
    overlay().show();
}

TEST_F(View3DImageTest, AViewThatIsNotLiveOrCannotCaptureGivesNoImage)
{
    // captureImage()'s null: a canvas missing (the view never shown in 3D) or failed, here an
    // error with the reason; a surface whose capture fails gives its error.
    View3D& made = panel().makeView3D();
    EXPECT_FALSE(View3DImage::capture(made, panel().view3DOverlay()).has_value());

    choose(DesignViewType::FINISHED);
    surface().failCaptures(QStringLiteral("no capture framebuffer"));
    const Result<QImage> refused = View3DImage::capture(view(), &overlay());
    ASSERT_FALSE(refused.has_value());
    EXPECT_EQ(refused.error().message, "no capture framebuffer");
    surface().failCaptures(std::nullopt);

    // The surface fails: the view shows its failure panel and is not live.
    surface().failAtNextFrame(QStringLiteral("a test failure"));
    settle();
    ASSERT_FALSE(view().isLive());
    EXPECT_FALSE(View3DImage::capture(view(), panel().view3DOverlay()).has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
