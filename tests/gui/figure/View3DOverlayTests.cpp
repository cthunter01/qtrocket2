// The 3D view's overlay (View3DOverlay, OpenRocket's HUDPanel; Milestone 6 run 4, part V2) over a
// 3D view on the tests' headless backend (no OpenGL): where the pan mode's hint goes, nothing
// painted and nothing shown without a live scene, the view's size and surface followed, and the
// mouse left to the surface.

#include "QtRocket/gui/figure/View3DOverlay.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QLayout>
#include <QObject>
#include <QRect>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "HeadlessView3DSurface.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/rocket/Rocket.h"
#include "TestGuiServices.h"
#include "figure/RecordingPaintDevice.h"
#include "figure/RocketPanel3DTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::TestGuiServices;

/// The view's size in the tests (the recorder's plans are cheap).
constexpr QSize kViewSize{400, 200};

/// Delivers the posted events: the surface's frames and failures, the deletions.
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

/// A new design's 3D view (an empty rocket: its scene has no object) with its overlay, the view
/// a window of the test's size, shown.
class View3DOverlayTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_document = OpenRocketDocumentFactory::createNewRocket();
        m_info     = std::make_unique<RocketInfo>(
            std::as_const(m_document->getRocket()).getSelectedConfiguration(),
            m_services.preferences());
        m_view = std::make_unique<View3D>(*m_document, m_services.services(), nullptr);
        m_view->resize(kViewSize);
        m_overlay = makeChild<View3DOverlay>(m_view.get(), *m_info);
        // Shown (offscreen), so that its resizes come as they are made; its layout activated
        // first (the offscreen platform cannot take a least size that changes at the show).
        m_view->layout()->activate();
        m_view->show();
        settle();
    }

    void TearDown() override
    {
        m_view.reset();
        m_info.reset();
        m_document.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] TestGuiServices& services() noexcept { return m_services; }
    [[nodiscard]] View3D&          view() const { return *m_view; }
    [[nodiscard]] View3DOverlay&   overlay() const { return *m_overlay; }

private:
    TestGuiServices                     m_services;
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<RocketInfo>         m_info;
    std::unique_ptr<View3D>             m_view;
    View3DOverlay*                      m_overlay{nullptr};
};

TEST_F(View3DOverlayTest, ThePanModesHintBoxIsHudPanels)
{
    // HUDPanel.paintPanModeHint(): stringWidth() + 2 * 10 by getHeight() + 2 * 6, centred in
    // integer arithmetic, 12 pixels from the top.
    const Gui::Test::RecordingPaintDevice device(kViewSize);
    const QFontMetrics                    metrics(QFont(), &device);
    const int width  = metrics.horizontalAdvance(View3DOverlay::panModeHintText()) + 20;
    const int height = metrics.lineSpacing() + 12;
    EXPECT_EQ(View3DOverlay::panModeHintBox(metrics, 400),
              QRect((400 - width) / 2, 12, width, height));
    EXPECT_EQ(View3DOverlay::panModeHintBox(metrics, 401),
              QRect((401 - width) / 2, 12, width, height));
    // Narrower than the box: Java's integer division truncates toward zero, as C++'s does.
    EXPECT_EQ(View3DOverlay::panModeHintBox(metrics, 3).x(), (3 - width) / 2);
}

TEST_F(View3DOverlayTest, WithoutALiveSceneItIsHiddenAndPaintsNothing)
{
    // HUDPanel.paintComponent() paints nothing without the scene; a view that never rendered, or
    // whose OpenGL is unavailable, has no surface and shows no overlay.
    EXPECT_EQ(overlay().parentWidget(), &view());
    EXPECT_EQ(overlay().objectName(), QStringLiteral("hudPanel"));
    EXPECT_FALSE(overlay().isVisibleTo(&view()));
    EXPECT_FALSE(overlay().showsScene());
    EXPECT_TRUE(overlay().needsRepaint());
    EXPECT_TRUE(overlay().testAttribute(Qt::WA_TransparentForMouseEvents));
    EXPECT_EQ(overlay().focusPolicy(), Qt::NoFocus);
    overlay().setPanModeEnabled(true);
    EXPECT_TRUE(Gui::Test::overlayPaintOf(overlay()).empty());

    services().view3DBackend().setUnavailable(QStringLiteral("no OpenGL here"));
    view().startRendering();
    settle();
    EXPECT_FALSE(overlay().isVisibleTo(&view()));
    EXPECT_TRUE(Gui::Test::overlayPaintOf(overlay()).empty());
}

TEST_F(View3DOverlayTest, ItFollowsTheViewsSurfaceAndSize)
{
    // Shown with the view's surface, above it, as large as the view; hidden when the surface
    // fails, the failure panel in its place.
    view().startRendering();
    settle();
    ASSERT_NE(view().surface(), nullptr);
    EXPECT_TRUE(overlay().isVisibleTo(&view()));
    EXPECT_TRUE(overlay().showsScene());
    EXPECT_EQ(overlay().geometry(), view().rect());
    EXPECT_GT(view().children().indexOf(&overlay()),
              view().children().indexOf(&view().surface()->widget()));
    // The surface below takes the mouse.
    EXPECT_EQ(view().childAt(view().rect().center()), &view().surface()->widget());
    overlay().setPanModeEnabled(true);
    const std::vector<QString> texts =
        Gui::Test::paintedTextsOf(Gui::Test::overlayPaintOf(overlay()));
    EXPECT_EQ(std::ranges::count(texts, View3DOverlay::panModeHintText()), 1);

    view().resize(kViewSize + QSize(50, 30));
    EXPECT_EQ(overlay().geometry(), view().rect());

    auto* const surface = dynamic_cast<Gui::Test::HeadlessView3DSurface*>(view().surface());
    ASSERT_NE(surface, nullptr);
    surface->failAtNextFrame(QStringLiteral("a test failure"));
    surface->requestFrame();
    settle();
    EXPECT_FALSE(view().isLive());
    EXPECT_FALSE(overlay().isVisibleTo(&view()));
    EXPECT_FALSE(overlay().showsScene());
}

}  // namespace

}  // namespace QtRocket::Gui
