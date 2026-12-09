// The design view's 3D views (OpenRocket's RocketPanel with its RocketFigure3d, Milestone 6 run 4,
// part V1): the view combo box's 3D entries after a separator, the figure holder that shows the 2D
// figure or the window's 3D view (go3D, go2D), what persists across the switches, the ribbon in
// 3D (the rotation control, the calipers off and back, the rulers), the pan mode's toggle with its
// tooltips, hint and Escape, the zoom controls on the 3D view's zoom both ways (the port of
// RocketFigure3dTest.deliversZoomChangeNotificationsOnTheEventDispatchThread), the focus for the
// 3D view's keys, the failure panel in the holder, and the 3D background colour handed to the view
// (OpenRocket bug 121's design view half), over the tests' headless 3D backend: no OpenGL. Part V2:
// the 3D view's overlay (View3DOverlay, OpenRocket bug 118) with the 3D text colour, "Show
// warnings" (the port of HUDPanelTest.changingWarningVisibilityInvalidatesHud), the pan mode's
// hint, the overlay above a new surface; the carets and "Show CG/CP" (the overlay half of
// RocketFigure3dTest.hidingCaretsKeepsHudTextVisibleForImageCapture); the highlight outlined.
// Part V3: the capture and the preview of a save in 3D (the frame with its overlay: View3DImage,
// whose own tests port the capture half of hidingCaretsKeepsHudTextVisibleForImageCapture), none
// for a 3D view that does not show or cannot show.

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QApplication>
#include <QByteArray>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QImage>
#include <QLabel>
#include <QModelIndex>
#include <QObject>
#include <QPainter>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QRegion>
#include <QShortcut>
#include <QSize>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QString>
#include <QTest>
#include <QThread>
#include <QToolButton>
#include <QWidget>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "HeadlessView3DSurface.h"
#include "ImageReadback.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/CaliperRibbonPanel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/DesignViewZoomModel.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/RulerUnitSelector.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure/ScaleSelector.h"
#include "QtRocket/gui/figure/ScopedRocketInfoView.h"
#include "QtRocket/gui/figure/View3DOverlay.h"
#include "QtRocket/gui/figure/ViewRotationControl.h"
#include "QtRocket/gui/figure/ZoomModel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/figure3d/View3DFailurePanel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "RecordingGuardHook.h"
#include "ScopedApplicationPalette.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "figure/PaintedRegionRecorder.h"
#include "figure/RecordingPaintDevice.h"
#include "figure/RocketPanel3DTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ExampleDesign;
using Gui::Test::HeadlessView3DSurface;
using Gui::Test::RecordedPaint;
using Gui::Test::TestGuiServices;

/// The panel's size in the tests (the 3D view's frames are recorded plans: cheap).
constexpr QSize kPanelSize{900, 500};

/// The tooltips of the pan mode's toggle (RocketPanel.btn.panView.*).
const char* const kPanInactiveTip = "Pan mode is inactive. Click to keep it active.";
const char* const kPanActiveTip   = "Pan mode is active. Click again or press Escape to exit.";
const char* const kPan2DTip =
    "<html>Pan mode is disabled in 2D view.<br>Middle- or "
    "right-drag to pan, or lock view rotation and click-drag."
    "</html>";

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

/// The headless surface the 3D view of @p panel shows, or null.
[[nodiscard]] const HeadlessView3DSurface* headlessSurfaceOf(const RocketPanel& panel)
{
    const View3D* const view = panel.view3D();
    return view != nullptr ? dynamic_cast<const HeadlessView3DSurface*>(view->surface()) : nullptr;
}

/// The plan of the last frame the 3D view of @p panel recorded (a test failure, and nullopt,
/// without one).
[[nodiscard]] std::optional<FramePlan> lastPlanOf(const RocketPanel& panel)
{
    const HeadlessView3DSurface* const surface = headlessSurfaceOf(panel);
    if (surface == nullptr || surface->lastFrame() == nullptr)
    {
        ADD_FAILURE() << "no frame recorded";
        return std::nullopt;
    }
    return surface->lastFrame()->plan;
}

/// The display mode of the last frame of @p panel's 3D view (XRAY, a test failure, without one).
[[nodiscard]] RenderMode lastModeOf(const RocketPanel& panel)
{
    const std::optional<FramePlan> plan = lastPlanOf(panel);
    return plan.has_value() ? plan->mode() : RenderMode::XRAY;
}

/// The background of the last frame of @p panel's 3D view (0 0 0 0, a test failure, without one).
[[nodiscard]] Vector4f lastBackgroundOf(const RocketPanel& panel)
{
    const std::optional<FramePlan> plan = lastPlanOf(panel);
    return plan.has_value() ? plan->frame().background : Vector4f(0.0F, 0.0F, 0.0F, 0.0F);
}

/// The 3D view's clear colour that DesignViewColors gives @p panel's design over the
/// application's palette.
[[nodiscard]] Vector4f expectedBackgroundOf(const RocketPanel& panel)
{
    return DesignViewColors::linearBackground3D(panel.document().getDocumentPreferences(),
                                                panel.preferences(), QGuiApplication::palette());
}

/// The last frame the 3D view of @p panel recorded (a test failure, and null, without one).
[[nodiscard]] const HeadlessView3DSurface::RecordedFrame* lastFrameOf(const RocketPanel& panel)
{
    const HeadlessView3DSurface* const surface = headlessSurfaceOf(panel);
    if (surface == nullptr || surface->lastFrame() == nullptr)
    {
        ADD_FAILURE() << "no frame recorded";
        return nullptr;
    }
    return surface->lastFrame();
}

/// The components the last frame of @p panel's 3D view outlines (none, a test failure, without
/// a frame).
[[nodiscard]] std::vector<Uuid> outlinedOf(const RocketPanel& panel)
{
    const HeadlessView3DSurface::RecordedFrame* const frame = lastFrameOf(panel);
    return frame != nullptr ? Gui::Test::outlinedComponentsOf(*frame) : std::vector<Uuid>{};
}

/// Whether the last frame of @p panel's 3D view has the carets of @p physics (its CG, CP and
/// length) and draws them as @p drawn says (the frame's flag and the CARETS pass).
[[nodiscard]] bool framesCaretsAre(const RocketPanel& panel, const DesignPhysics::Physics& physics,
                                   bool drawn)
{
    const HeadlessView3DSurface::RecordedFrame* const frame = lastFrameOf(panel);
    return frame != nullptr && frame->carets.cg == physics.cg && frame->carets.cp == physics.cp &&
           frame->carets.length == physics.length && frame->drawCarets == drawn &&
           frame->plan.runs(FramePlan::PassKind::CARETS) == drawn;
}

/// The number of TEXT records of @p records painted in @p colour.
[[nodiscard]] std::ptrdiff_t textsPaintedIn(const std::vector<RecordedPaint>& records,
                                            const QColor&                     colour)
{
    return std::ranges::count_if(records, [&colour](const RecordedPaint& record) {
        return record.kind == RecordedPaint::Kind::TEXT && record.pen.color() == colour;
    });
}

/// The first TEXT record of @p records painting @p text (a test failure, and an empty record,
/// without one).
[[nodiscard]] RecordedPaint textRecordOf(const std::vector<RecordedPaint>& records,
                                         const QString&                    text)
{
    const auto found = std::ranges::find_if(records, [&text](const RecordedPaint& record) {
        return record.kind == RecordedPaint::Kind::TEXT && record.text == text;
    });
    if (found == records.end())
    {
        ADD_FAILURE() << "no text " << QtStrings::toUtf8(text);
        return {};
    }
    return *found;
}

/// The pan mode's hint box of @p records: the first PATH filled in black of alpha 170 (a test
/// failure, and an empty record, without one).
[[nodiscard]] RecordedPaint hintBoxRecordOf(const std::vector<RecordedPaint>& records)
{
    const auto found = std::ranges::find_if(records, [](const RecordedPaint& record) {
        return record.kind == RecordedPaint::Kind::PATH &&
               record.brush.color() == QColor(0, 0, 0, View3DOverlay::kHintAlpha);
    });
    if (found == records.end())
    {
        ADD_FAILURE() << "no hint box";
        return {};
    }
    return *found;
}

/// The texts @p info paints in @p area of a device of @p size with @p font as over the 2D figure
/// (the 2D overlay's).
[[nodiscard]] std::vector<QString> twoDimensionalTextsOf(RocketInfo& info, QSize size,
                                                         const QFont& font, const QRect& area)
{
    Gui::Test::RecordingPaintDevice device(size);
    {
        const ScopedRocketInfoView twoD(info, false);
        QPainter                   painter(&device);
        painter.setFont(font);
        info.paint(painter, 1.0, area);
    }
    return Gui::Test::paintedTextsOf(Gui::Test::joinTextRuns(device.records()));
}

/// The size of the PNG @p png, after checking that Qt reads it as one; an invalid size (and a
/// failure) without one.
[[nodiscard]] QSize pngSizeOf(const std::optional<std::vector<std::byte>>& png)
{
    if (!png.has_value())
    {
        ADD_FAILURE() << "no PNG";
        return {};
    }
    const Gui::Test::ImageReadback readback = Gui::Test::readImageBytes(*png);
    EXPECT_TRUE(readback.valid) << readback.error.toStdString();
    EXPECT_EQ(readback.format, QByteArray("png"));
    return readback.size;
}

/// "A simple model rocket" in a design view of its own over the tests' services (which offer
/// the 3D views: "Enable 3D Graphics" on, O-M6-22), shown as a window.
class RocketPanel3DTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_design = std::make_unique<ExampleDesign>(ExampleDesign::kSimpleModelRocket);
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

    [[nodiscard]] RocketPanel&     panel() const { return *m_panel; }
    [[nodiscard]] TestGuiServices& services() noexcept { return m_services; }

    /// Chooses @p type in the view combo box as the user does, then settles.
    void choose(DesignViewType type) const
    {
        const int index = panel().viewSelector().findText(RocketPanel::viewTypeText(type));
        ASSERT_GE(index, 0);
        Gui::Test::chooseItem(panel().viewSelector(), index);
        settle();
    }

    /// The window's 3D view (a test failure, a BugError, without one).
    [[nodiscard]] View3D& view() const
    {
        View3D* const view = panel().view3D();
        QTROCKET_ASSERT(view != nullptr);
        return *view;
    }

    /// The widget of the 3D view's surface (a test failure, a BugError, without one).
    [[nodiscard]] QWidget& surfaceWidget() const
    {
        View3DSurface* const surface = view().surface();
        QTROCKET_ASSERT(surface != nullptr);
        return surface->widget();
    }

private:
    TestGuiServices                m_services;
    std::unique_ptr<ExampleDesign> m_design;
    std::unique_ptr<RocketPanel>   m_panel;
};

// ============================================================================= the view combo

TEST_F(RocketPanel3DTest, TheViewComboOffersTheThreeDViewsAfterASeparator)
{
    // VIEW_TYPE.getAvailableViewTypes(true): Top, Side and Back view, the separator, "3D Figure",
    // "3D Unfinished", "3D Finished"; the side view at first, as a 2D view.
    const QComboBox& views = panel().viewSelector();
    ASSERT_EQ(views.count(), 7);
    EXPECT_EQ(views.itemText(0), QStringLiteral("Top view"));
    EXPECT_EQ(views.itemText(1), QStringLiteral("Side view"));
    EXPECT_EQ(views.itemText(2), QStringLiteral("Back view"));
    EXPECT_EQ(views.itemData(3, Qt::AccessibleDescriptionRole).toString(),
              QStringLiteral("separator"));
    EXPECT_EQ(views.itemText(4), QStringLiteral("3D Figure"));
    EXPECT_EQ(views.itemText(5), QStringLiteral("3D Unfinished"));
    EXPECT_EQ(views.itemText(6), QStringLiteral("3D Finished"));
    EXPECT_EQ(views.currentIndex(), 1);
    EXPECT_EQ(panel().designViewType(), DesignViewType::SIDE_VIEW);
    EXPECT_FALSE(panel().is3D());
    // The separator cannot be chosen (its item is disabled; the model's setSelectedItem() ignores
    // SEPARATOR): the view shown stays chosen.
    const auto* const model = dynamic_cast<const QStandardItemModel*>(views.model());
    ASSERT_NE(model, nullptr);
    EXPECT_FALSE(model->item(3)->isEnabled());
    panel().viewSelector().setCurrentIndex(3);
    EXPECT_EQ(views.currentIndex(), 1);
    EXPECT_EQ(panel().designViewType(), DesignViewType::SIDE_VIEW);
    EXPECT_EQ(panel().view3D(), nullptr);

    // A window made while "Enable 3D Graphics" is off: the 2D views alone (read once per window);
    // a 3D view asked for is the side view (setViewType() with enable3d false).
    services().preferences().putBoolean(PreferenceKeys::kOpenglEnabled, false);
    RocketPanel plain(panel().document(), services().preferences(), nullptr);
    plain.setView3DServices(services().services());
    EXPECT_EQ(plain.viewSelector().count(), 3);
    plain.setViewType(FigureView::BACK);
    plain.setDesignViewType(DesignViewType::FIGURE_3D);
    EXPECT_EQ(plain.designViewType(), DesignViewType::SIDE_VIEW);
    EXPECT_EQ(plain.viewSelector().currentIndex(), 1);
    EXPECT_FALSE(plain.is3D());
    EXPECT_EQ(plain.view3D(), nullptr);
}

TEST_F(RocketPanel3DTest, TheThreeDViewsShareOneSceneAcrossTheirModesAndVisitsToTwoD)
{
    // applyViewTypeSelection(): figure3d.setType(), go3D(): the 3D view in the holder, rendering
    // the design in the chosen mode; a switch between the 3D views changes only the mode; go2D()
    // shows the 2D figure again and stops the 3D view, which keeps its scene and camera.
    choose(DesignViewType::FIGURE_3D);
    EXPECT_TRUE(panel().is3D());
    EXPECT_EQ(panel().designViewType(), DesignViewType::FIGURE_3D);
    EXPECT_EQ(panel().viewSelector().currentIndex(), 4);
    ASSERT_NE(panel().view3D(), nullptr);
    EXPECT_EQ(panel().figureHolder().currentWidget(), panel().view3D());
    EXPECT_EQ(view().parentWidget(), &panel().figureHolder());
    EXPECT_TRUE(view().isVisible());
    EXPECT_FALSE(panel().scrollArea().isVisible());
    EXPECT_TRUE(view().isRendering());
    EXPECT_EQ(view().size(), panel().figureHolder().size());
    EXPECT_EQ(surfaceWidget().size(), panel().figureHolder().size());
    EXPECT_EQ(view().renderMode(), RenderMode::XRAY);
    EXPECT_EQ(lastModeOf(panel()), RenderMode::XRAY);
    Scene3DOrchestrator* const scene = view().orchestrator();
    ASSERT_NE(scene, nullptr);
    view().setZoomScale(2.0);
    // The camera panned, the rocket turned (a left drag: "Rotate rocket when dragging" is on by
    // default) and a component highlighted: each persists with the scene.
    const Vector3f fitted = scene->getCamera().getCenterOfInterest();
    scene->getInput().drag(25.0F, 0.0F, SceneInput::DragMode::PAN, true);
    scene->getInput().drag(40.0F, 15.0F, SceneInput::DragMode::ROTATE, true);
    const Vector3f centre = scene->getCamera().getCenterOfInterest();
    const float    yaw    = scene->getRocketRotation().getYaw();
    const float    roll   = scene->getRocketRotation().getRoll();
    EXPECT_NE(centre, fitted);
    EXPECT_NE(yaw, 0.0F);
    const std::vector<RocketComponent*> nose{
        &Gui::Test::componentNamed(panel().document(), "Nose cone")};
    const Uuid noseId = Gui::Test::componentNamed(panel().document(), "Nose cone").getId();
    panel().setHighlightedComponents(nose);
    settle();
    EXPECT_EQ(outlinedOf(panel()), (std::vector<Uuid>{noseId}));

    choose(DesignViewType::UNFINISHED);
    EXPECT_EQ(lastModeOf(panel()), RenderMode::UNFINISHED);
    EXPECT_EQ(panel().designViewType(), DesignViewType::UNFINISHED);
    EXPECT_EQ(view().orchestrator(), scene);
    EXPECT_NEAR(view().zoomScale(), 2.0, 1e-5);

    // To the back view and back: the 2D figure in the back view, then the same scene and zoom.
    choose(DesignViewType::BACK_VIEW);
    EXPECT_FALSE(panel().is3D());
    EXPECT_EQ(panel().viewType(), FigureView::BACK);
    EXPECT_EQ(panel().figureHolder().currentWidget(), &panel().scrollArea());
    EXPECT_TRUE(panel().scrollArea().isVisible());
    EXPECT_FALSE(view().isVisible());
    EXPECT_FALSE(view().isRendering());
    EXPECT_TRUE(view().isLive());
    choose(DesignViewType::FINISHED);
    EXPECT_EQ(lastModeOf(panel()), RenderMode::FINISHED);
    EXPECT_EQ(view().orchestrator(), scene);
    EXPECT_NEAR(view().zoomScale(), 2.0, 1e-5);
    EXPECT_EQ(scene->getCamera().getCenterOfInterest(), centre);
    EXPECT_EQ(scene->getRocketRotation().getYaw(), yaw);
    EXPECT_EQ(scene->getRocketRotation().getRoll(), roll);
    EXPECT_EQ(outlinedOf(panel()), (std::vector<Uuid>{noseId}));
    EXPECT_EQ(services().view3DBackend().surfacesMade(), 1);
    EXPECT_EQ(services().view3DBackend().availabilityCalls(), 1);
    // The 2D figure keeps its view while the 3D view shows.
    EXPECT_EQ(panel().viewType(), FigureView::BACK);
}

// ============================================================================== the ribbon

TEST_F(RocketPanel3DTest, InThreeDTheRotationTheCalipersAndTheRulersStepAside)
{
    // go3D(): the rotation control disabled, the calipers' toggle disabled, the rulers and their
    // unit selector hidden with the scroll pane; the zoom, Show CG/CP and the stages stay.
    choose(DesignViewType::FIGURE_3D);
    EXPECT_FALSE(panel().rotationControl().isEnabled());
    EXPECT_FALSE(panel().showCalipersButton().isEnabled());
    EXPECT_FALSE(panel().rulerUnitSelector().isVisible());
    EXPECT_TRUE(panel().scaleSelector().scaleCombo()->isEnabled());
    EXPECT_TRUE(panel().showCgCpCheckBox().isEnabled());
    EXPECT_TRUE(panel().panViewButton().isEnabled());
    EXPECT_TRUE(panel().configureDisplayButton().isEnabled());

    // go2D(): all back.
    choose(DesignViewType::SIDE_VIEW);
    EXPECT_TRUE(panel().rotationControl().isEnabled());
    EXPECT_TRUE(panel().showCalipersButton().isEnabled());
    EXPECT_TRUE(panel().rulerUnitSelector().isVisible());
    EXPECT_FALSE(panel().panViewButton().isEnabled());
}

TEST_F(RocketPanel3DTest, TheCalipersAreTurnedOffInThreeDAndBackOnInTwoD)
{
    // CaliperManager.onSwitchTo3D() and onSwitchTo2D(), updateCaliperUiState(): on in 2D, off in
    // 3D (the toggle disabled and up, the controls hidden), on again in 2D with their positions.
    CaliperManager& calipers = panel().calipers();
    panel().showCalipersButton().click();
    settle();
    ASSERT_TRUE(calipers.isEnabled());
    calipers.setCaliperPosition(1, 0.05);
    const double position = calipers.caliperPosition(2);

    choose(DesignViewType::FINISHED);
    EXPECT_FALSE(calipers.isEnabled());
    EXPECT_TRUE(calipers.wasEnabledBefore3D());
    EXPECT_FALSE(panel().showCalipersButton().isChecked());
    EXPECT_FALSE(panel().showCalipersButton().isEnabled());
    EXPECT_TRUE(panel().caliperRibbonPanel().isHidden());
    // A switch between the 3D views changes nothing of them.
    choose(DesignViewType::FIGURE_3D);
    EXPECT_FALSE(calipers.isEnabled());
    EXPECT_TRUE(calipers.wasEnabledBefore3D());

    choose(DesignViewType::SIDE_VIEW);
    EXPECT_TRUE(calipers.isEnabled());
    EXPECT_FALSE(calipers.wasEnabledBefore3D());
    EXPECT_TRUE(panel().showCalipersButton().isChecked());
    EXPECT_TRUE(panel().showCalipersButton().isEnabled());
    EXPECT_FALSE(panel().caliperRibbonPanel().isHidden());
    EXPECT_EQ(calipers.caliperPosition(1), 0.05);
    EXPECT_EQ(calipers.caliperPosition(2), position);

    // Off before 3D: off after it.
    panel().showCalipersButton().click();
    choose(DesignViewType::UNFINISHED);
    choose(DesignViewType::TOP_VIEW);
    EXPECT_FALSE(calipers.isEnabled());
    EXPECT_FALSE(panel().showCalipersButton().isChecked());
    EXPECT_TRUE(panel().caliperRibbonPanel().isHidden());
}

// ========================================================================== the pan mode

TEST_F(RocketPanel3DTest, ThePanModesToggleTooltipsHintAndEscape)
{
    // The pan button: always shown, enabled in 3D only, its three tooltips; on, the 3D view pans
    // with a left drag, the hint is the pan mode's and Escape anywhere in the window turns it off.
    QToolButton& pan = panel().panViewButton();
    EXPECT_EQ(pan.objectName(), QStringLiteral("panViewButton"));
    EXPECT_TRUE(pan.isCheckable());
    EXPECT_FALSE(pan.icon().isNull());
    EXPECT_TRUE(pan.isVisible());
    EXPECT_FALSE(pan.isEnabled());
    EXPECT_EQ(pan.toolTip(), QString::fromUtf8(kPan2DTip));
    const QString defaultHint = panel().infoMessage().text();

    choose(DesignViewType::FIGURE_3D);
    EXPECT_TRUE(pan.isEnabled());
    EXPECT_EQ(pan.toolTip(), QString::fromUtf8(kPanInactiveTip));
    EXPECT_FALSE(panel().snapModeEscape().isEnabled());
    pan.click();
    EXPECT_TRUE(panel().isPanViewModeActive());
    EXPECT_TRUE(view().isPanModeEnabled());
    EXPECT_EQ(pan.toolTip(), QString::fromUtf8(kPanActiveTip));
    EXPECT_EQ(pan.accessibleDescription(), QString::fromUtf8(kPanActiveTip));
    EXPECT_EQ(panel().infoMessage().text(),
              QStringLiteral("<html>Pan mode active &nbsp;&nbsp; Click+drag to pan &nbsp;&nbsp; "
                             "Click the hand button again or press Escape to exit"));
    EXPECT_TRUE(panel().snapModeEscape().isEnabled());
    EXPECT_EQ(surfaceWidget().cursor().shape(), Qt::SizeAllCursor);

    // Escape from another widget of the window.
    panel().activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&panel()));
    panel().viewSelector().setFocus();
    QTest::keyClick(&panel().viewSelector(), Qt::Key_Escape);
    EXPECT_FALSE(panel().isPanViewModeActive());
    EXPECT_FALSE(pan.isChecked());
    EXPECT_FALSE(view().isPanModeEnabled());
    EXPECT_EQ(pan.toolTip(), QString::fromUtf8(kPanInactiveTip));
    EXPECT_EQ(panel().infoMessage().text(), defaultHint);
    EXPECT_FALSE(panel().snapModeEscape().isEnabled());

    // Escape from the 3D view itself, to which the pan mode gives the focus (its interaction
    // takes no Escape).
    pan.click();
    ASSERT_EQ(QApplication::focusWidget(), &surfaceWidget());
    QTest::keyClick(&surfaceWidget(), Qt::Key_Escape);
    EXPECT_FALSE(panel().isPanViewModeActive());
    EXPECT_FALSE(pan.isChecked());
    EXPECT_FALSE(view().isPanModeEnabled());

    // Clicked again, then back to 2D: off, disabled.
    pan.click();
    EXPECT_TRUE(view().isPanModeEnabled());
    choose(DesignViewType::SIDE_VIEW);
    EXPECT_FALSE(pan.isChecked());
    EXPECT_FALSE(pan.isEnabled());
    EXPECT_FALSE(view().isPanModeEnabled());
    EXPECT_EQ(pan.toolTip(), QString::fromUtf8(kPan2DTip));
    EXPECT_EQ(panel().infoMessage().text(), defaultHint);
    EXPECT_FALSE(panel().snapModeEscape().isEnabled());
}

// ============================================================================== the zoom

TEST_F(RocketPanel3DTest, TheZoomControlsDriveTheThreeDViewsZoomAndFollowIt)
{
    // The ZoomModel: is3d ? figure3d.getZoomScale() : scrollPane.getRelativeScale(), and the
    // setters likewise, both ways; each view keeps its own zoom.
    const ScaleSelector&       zoom   = panel().scaleSelector();
    QComboBox&                 combo  = *zoom.scaleCombo();
    ScaleScrollArea&           area   = panel().scrollArea();
    const DesignViewZoomModel& model  = panel().zoomModel();
    const double               scale2 = area.relativeScale();
    choose(DesignViewType::FIGURE_3D);
    EXPECT_TRUE(model.shows3D());
    EXPECT_EQ(model.view3D(), &view());
    EXPECT_EQ(combo.currentText(), QStringLiteral("100%(fit)"));

    // The selector to the 3D view: 200 % (the levels' last), zoom in, zoom to fit.
    Gui::Test::chooseItem(combo, 6);
    EXPECT_NEAR(view().zoomScale(), 2.0, 1e-5);
    EXPECT_FALSE(view().isZoomFitting());
    EXPECT_EQ(combo.currentText(), QStringLiteral("200%"));
    EXPECT_TRUE(area.isFitting());
    EXPECT_EQ(area.relativeScale(), scale2);
    zoom.zoomInButton()->click();
    EXPECT_NEAR(view().zoomScale(), 3.0, 1e-5);
    zoom.zoomFitButton()->click();
    EXPECT_TRUE(view().isZoomFitting());
    EXPECT_EQ(combo.currentText(), QStringLiteral("100%(fit)"));

    // The 3D view to the selector.
    view().setZoomScale(0.5);
    EXPECT_EQ(combo.currentText(), QStringLiteral("50%"));

    // 2D: the 2D figure's zoom, which the 3D view's zoom left alone, and the other way round.
    choose(DesignViewType::SIDE_VIEW);
    EXPECT_FALSE(model.shows3D());
    EXPECT_EQ(combo.currentText(), QStringLiteral("100%(fit)"));
    Gui::Test::chooseItem(combo, 5);
    EXPECT_NEAR(area.relativeScale(), 1.5, 1e-9);
    EXPECT_NEAR(view().zoomScale(), 0.5, 1e-5);
    choose(DesignViewType::UNFINISHED);
    EXPECT_EQ(combo.currentText(), QStringLiteral("50%"));
}

TEST_F(RocketPanel3DTest, DeliversZoomChangeNotificationsOnTheGuiThread)
{
    // Port of RocketFigure3dTest.deliversZoomChangeNotificationsOnTheEventDispatchThread, adapted:
    // Java's figure3d fires its change event (fireChangeEvent()) from its render thread and the
    // test asserts that the listeners hear it on the event dispatch thread, where they update
    // Swing components. QtRocket has no render thread: a zoom change of the 3D view reaches the
    // design view's zoom model, which the zoom selector listens to, once per change, on the GUI
    // thread, and the selector shows it.
    choose(DesignViewType::FINISHED);
    int           notifications = 0;
    bool          onGuiThread   = false;
    const QObject listener;
    QObject::connect(
        &panel().zoomModel(), &ZoomModel::changed, &listener, [&notifications, &onGuiThread] {
            ++notifications;
            onGuiThread = QThread::currentThread() == QCoreApplication::instance()->thread();
        });
    view().setZoomScale(1.5);
    EXPECT_EQ(notifications, 1);
    EXPECT_TRUE(onGuiThread);
    EXPECT_EQ(panel().scaleSelector().scaleCombo()->currentText(), QStringLiteral("150%"));
}

TEST_F(RocketPanel3DTest, GoingToThreeDGivesTheSurfaceTheFocusSoThatFRefits)
{
    // go3D(): figure3d.requestFocusInWindow(), so that the 3D view takes the window's keys: F
    // fits the camera again.
    panel().activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&panel()));
    panel().viewSelector().setFocus();
    choose(DesignViewType::FIGURE_3D);
    EXPECT_EQ(QApplication::focusWidget(), &surfaceWidget());
    view().setZoomScale(2.0);
    ASSERT_FALSE(view().isZoomFitting());
    QWidget* const focused = QApplication::focusWidget();
    ASSERT_NE(focused, nullptr);
    QTest::keyClick(focused, Qt::Key_F);
    EXPECT_TRUE(view().isZoomFitting());
    EXPECT_EQ(panel().scaleSelector().scaleCombo()->currentText(), QStringLiteral("100%(fit)"));
    // The pan mode turned on gives the 3D view the focus too.
    panel().viewSelector().setFocus();
    panel().panViewButton().click();
    EXPECT_EQ(QApplication::focusWidget(), &surfaceWidget());
}

// ===================================================================== when 3D cannot show

TEST_F(RocketPanel3DTest, AThreeDViewThatCannotShowShowsItsFailurePanelInTheHolder)
{
    // No OpenGL (the backend unavailable): the 3D view's failure panel in the holder, the combo
    // box on the 3D view, the 3D state of the ribbon; nothing is reported.
    const Gui::Test::RecordingGuardHook reports;
    services().view3DBackend().setUnavailable(QStringLiteral("no OpenGL here"));
    choose(DesignViewType::FIGURE_3D);
    EXPECT_TRUE(panel().is3D());
    EXPECT_EQ(panel().viewSelector().currentIndex(), 4);
    EXPECT_EQ(panel().figureHolder().currentWidget(), panel().view3D());
    EXPECT_TRUE(view().isUnavailable());
    ASSERT_NE(view().failurePanel(), nullptr);
    EXPECT_TRUE(view().failurePanel()->isVisible());
    EXPECT_TRUE(view().failurePanel()->reason().contains(QStringLiteral("no OpenGL here")));
    EXPECT_FALSE(panel().rotationControl().isEnabled());
    EXPECT_TRUE(panel().panViewButton().isEnabled());
    EXPECT_TRUE(reports.failures().empty());
    // The 2D views still work.
    choose(DesignViewType::SIDE_VIEW);
    EXPECT_EQ(panel().figureHolder().currentWidget(), &panel().scrollArea());
}

TEST_F(RocketPanel3DTest, ASceneThatCannotBeMadeIsReportedAndShowsTheFailurePanel)
{
    // View3D::startRendering() throws after it showed the failure panel for the window (a
    // programming error of the scene): go3D() calls it inside Guard, reports it once and goes on.
    const Gui::Test::RecordingGuardHook reports;
    services().view3DBackend().setNewSurfacesBreakTextureLookups("the texture cache is broken");
    choose(DesignViewType::FINISHED);
    ASSERT_EQ(reports.failures().size(), 1U);
    EXPECT_EQ(reports.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_TRUE(panel().is3D());
    EXPECT_EQ(panel().viewSelector().currentIndex(), 6);
    EXPECT_TRUE(view().isUnavailable());
    ASSERT_NE(view().failurePanel(), nullptr);
    EXPECT_TRUE(view().failurePanel()->isVisible());
    EXPECT_FALSE(panel().rotationControl().isEnabled());
    EXPECT_TRUE(panel().zoomModel().shows3D());
}

// ======================================================================= the background

TEST_F(RocketPanel3DTest, TheThreeDBackgroundIsTheDesignsAlsoAfterAThemeChange)
{
    // updateBackgroundColors(): figure3d.setCustomBackgroundColor() of the design's 3D background,
    // else the saved default, else none (the theme's); with OpenRocket bug 121 fixed, a theme
    // change keeps the design's colour, and the theme's follows without one.
    const Gui::Test::ScopedApplicationPalette light(Gui::Test::ScopedApplicationPalette::light());
    settle();
    choose(DesignViewType::FINISHED);
    EXPECT_EQ(lastBackgroundOf(panel()), expectedBackgroundOf(panel()));
    EXPECT_FALSE(view().customBackgroundColor().isValid());

    // The design's colour, set while the view shows (View settings' "3D View Background").
    DocumentPreferences& document = panel().document().getDocumentPreferences();
    document.putColor(DocumentPreferences::kPref3DBackgroundColor, Color(40, 90, 160));
    settle();
    EXPECT_EQ(view().customBackgroundColor(), QColor(40, 90, 160));
    EXPECT_EQ(lastBackgroundOf(panel()), expectedBackgroundOf(panel()));

    // A theme change keeps it.
    {
        const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
        settle();
        EXPECT_EQ(view().customBackgroundColor(), QColor(40, 90, 160));
        EXPECT_EQ(lastBackgroundOf(panel()), expectedBackgroundOf(panel()));

        // Without the design's colour: the dark theme's.
        document.putColor(DocumentPreferences::kPref3DBackgroundColor, std::nullopt);
        settle();
        EXPECT_FALSE(view().customBackgroundColor().isValid());
        EXPECT_EQ(lastBackgroundOf(panel()), expectedBackgroundOf(panel()));
    }
    settle();
    EXPECT_EQ(lastBackgroundOf(panel()), expectedBackgroundOf(panel()));
}

TEST_F(RocketPanel3DTest, TheThreeDViewTakesTheBackgroundWhenItIsMade)
{
    // RocketPanel's constructor gives figure3d its background (updateBackgroundColors()): here the
    // 3D view takes the design's colour as it is made, before any switch to 3D.
    panel().document().getDocumentPreferences().putColor(
        DocumentPreferences::kPref3DBackgroundColor, Color(200, 30, 30));
    const View3D& made = panel().makeView3D();
    EXPECT_EQ(made.customBackgroundColor(), QColor(200, 30, 30));
    EXPECT_FALSE(made.isLive());
    EXPECT_EQ(panel().figureHolder().indexOf(panel().view3D()), -1);
}

// ================================================== the overlay, the carets, the highlight (V2)

TEST_F(RocketPanel3DTest, TheOverlayPaintsTheDesignViewsNumbersInTheThreeDTextColour)
{
    // O-M6-9 and OpenRocket bug 118: the 3D view's HUD is one child widget of the view, above its
    // surface, painting the design view's own RocketInfo (Java's RocketFigure3d paints one of its
    // own, "Calculating..." for good), as over the 3D view: the 2D overlay's texts in the 3D text
    // colour (updateTextColors(): setCustomTextColors(), set3DView(is3d)).
    DocumentPreferences& document = panel().document().getDocumentPreferences();
    document.putColor(DocumentPreferences::kPref2DTextColor, Color(20, 40, 200));
    document.putColor(DocumentPreferences::kPref3DTextColor, Color(210, 30, 40));
    settle();
    choose(DesignViewType::FINISHED);
    View3DOverlay* const overlay = panel().view3DOverlay();
    ASSERT_NE(overlay, nullptr);
    RocketInfo& info = panel().physics().info();
    EXPECT_EQ(&overlay->info(), &info);
    EXPECT_EQ(&overlay->view(), &view());
    EXPECT_EQ(overlay->parentWidget(), &view());
    EXPECT_EQ(overlay->objectName(), QStringLiteral("hudPanel"));
    EXPECT_TRUE(overlay->isVisible());
    EXPECT_TRUE(overlay->showsScene());
    EXPECT_EQ(overlay->geometry(), view().rect());
    EXPECT_TRUE(info.is3DView());
    EXPECT_EQ(info.customTextColor(), QColor(20, 40, 200));
    EXPECT_EQ(info.customTextColor3D(), QColor(210, 30, 40));
    EXPECT_EQ(view().customTextColor(), QColor(210, 30, 40));

    const std::vector<RecordedPaint> painted = Gui::Test::overlayPaintOf(*overlay);
    const std::vector<QString>       texts   = Gui::Test::paintedTextsOf(painted);
    ASSERT_FALSE(texts.empty());
    EXPECT_EQ(texts,
              twoDimensionalTextsOf(info, overlay->size(), overlay->font(), overlay->rect()));
    EXPECT_EQ(texts.front(), QStringLiteral("A simple model rocket"));
    EXPECT_EQ(textRecordOf(painted, texts.front()).pen.color(), QColor(210, 30, 40));
    EXPECT_EQ(textsPaintedIn(painted, QColor(20, 40, 200)), 0);
    // The overlay's paint leaves the RocketInfo as the design view shows.
    EXPECT_TRUE(info.is3DView());

    // The view's own size, followed.
    panel().resize(kPanelSize + QSize(60, 40));
    settle();
    EXPECT_EQ(overlay->geometry(), view().rect());

    // Back in 2D: the RocketInfo is the 2D figure's again; the overlay goes with the 3D view.
    choose(DesignViewType::SIDE_VIEW);
    EXPECT_FALSE(info.is3DView());
    EXPECT_FALSE(overlay->isVisible());
}

TEST_F(RocketPanel3DTest, ShowWarningsReachesTheOverlayAndRepaintsIt)
{
    // Port of HUDPanelTest.changingWarningVisibilityInvalidatesHud, adapted: "Show warnings" sets
    // the overlay's RocketInfo (rocketInfo.setShowWarnings(false), here the design view's own) and
    // the overlay is repainted (markHudForUpdate(), needsRepaint() until it is painted).
    choose(DesignViewType::FIGURE_3D);
    View3DOverlay* const overlay = panel().view3DOverlay();
    ASSERT_NE(overlay, nullptr);
    EXPECT_FALSE(overlay->needsRepaint());
    QRegion                                painted;
    const Gui::Test::PaintedRegionRecorder recorder(*overlay, painted);

    panel().showWarningsCheckBox().setChecked(false);
    EXPECT_FALSE(overlay->info().isShowWarnings());
    EXPECT_TRUE(overlay->needsRepaint());
    EXPECT_FALSE(panel().document().getDocumentPreferences().getBoolean(
        DocumentPreferences::kPrefShowWarnings, true));
    settle();
    EXPECT_FALSE(overlay->needsRepaint());
    EXPECT_FALSE(painted.isEmpty());
}

TEST_F(RocketPanel3DTest, TheCaretsFollowTheDesignAndShowCgCpHidesThemNotTheOverlay)
{
    // updateExtras()'s figure3d.setCaretPositions() at every computation of the numbers, and "Show
    // CG/CP" (figure3d.setDrawCarets()). Then a port of RocketFigure3dTest
    // .hidingCaretsKeepsHudTextVisibleForImageCapture, its overlay half (the capture's is part
    // V3's): "The caret toggle must not hide the HUD text composited into captured images".
    choose(DesignViewType::FINISHED);
    const DesignPhysics& physics = panel().physics();
    EXPECT_TRUE(framesCaretsAre(panel(), physics.physics(), true));
    EXPECT_TRUE(view().caretsDrawn());

    // A change of the design: the numbers again, the carets with them.
    auto* const nose = dynamic_cast<SymmetricComponent*>(
        &Gui::Test::componentNamed(panel().document(), "Nose cone"));
    ASSERT_NE(nose, nullptr);
    const double cgBefore = physics.physics().cg.x;
    nose->setLength(nose->getLength() * 2.0);
    settle();
    EXPECT_NE(physics.physics().cg.x, cgBefore);
    EXPECT_TRUE(framesCaretsAre(panel(), physics.physics(), true));

    panel().showCgCpCheckBox().setChecked(false);
    settle();
    EXPECT_FALSE(view().caretsDrawn());
    EXPECT_TRUE(framesCaretsAre(panel(), physics.physics(), false));
    View3DOverlay* const overlay = panel().view3DOverlay();
    ASSERT_NE(overlay, nullptr);
    EXPECT_TRUE(overlay->isVisible());
    EXPECT_FALSE(Gui::Test::paintedTextsOf(Gui::Test::overlayPaintOf(*overlay)).empty());
}

TEST_F(RocketPanel3DTest, TheThreeDViewIsMadeWithTheCaretsTheHighlightAndTheTextColour)
{
    // RocketPanel's constructor hands Java's figure3d what it shows before any switch to 3D: here
    // the 3D view takes them when it is made.
    panel().document().getDocumentPreferences().putColor(DocumentPreferences::kPref3DTextColor,
                                                         Color(10, 160, 60));
    panel().showCgCpCheckBox().setChecked(false);
    const std::vector<RocketComponent*> nose{
        &Gui::Test::componentNamed(panel().document(), "Nose cone")};
    const Uuid noseId = Gui::Test::componentNamed(panel().document(), "Nose cone").getId();
    panel().setHighlightedComponents(nose);
    const View3D& made = panel().makeView3D();
    EXPECT_EQ(made.highlightedComponents(), (std::vector<Uuid>{noseId}));
    EXPECT_FALSE(made.caretsDrawn());
    EXPECT_EQ(made.caretPositions().length, panel().physics().physics().length);
    EXPECT_EQ(made.customTextColor(), QColor(10, 160, 60));
    ASSERT_NE(panel().view3DOverlay(), nullptr);
    EXPECT_FALSE(panel().view3DOverlay()->isVisibleTo(&panel()));
    EXPECT_FALSE(panel().view3DOverlay()->showsScene());

    // In 3D the highlight is outlined, and follows.
    choose(DesignViewType::FIGURE_3D);
    EXPECT_EQ(outlinedOf(panel()), (std::vector<Uuid>{noseId}));
    const std::vector<RocketComponent*> tube{
        &Gui::Test::componentNamed(panel().document(), "Body tube")};
    const Uuid tubeId = Gui::Test::componentNamed(panel().document(), "Body tube").getId();
    panel().setHighlightedComponents(tube);
    settle();
    EXPECT_EQ(outlinedOf(panel()), (std::vector<Uuid>{tubeId}));
    panel().setHighlightedComponents({});
    settle();
    EXPECT_TRUE(outlinedOf(panel()).empty());
}

TEST_F(RocketPanel3DTest, ThePanModeShowsItsHintInTheOverlay)
{
    // HUDPanel.paintPanModeHint(): while the pan mode is on, "Click and drag to pan rocket" in
    // white in a black box of alpha 170 with rounded corners, centred at the top.
    choose(DesignViewType::FIGURE_3D);
    View3DOverlay* const overlay = panel().view3DOverlay();
    ASSERT_NE(overlay, nullptr);
    const QString hint = View3DOverlay::panModeHintText();
    EXPECT_EQ(hint, QStringLiteral("Click and drag to pan rocket"));
    EXPECT_FALSE(overlay->isPanModeEnabled());
    EXPECT_EQ(
        std::ranges::count(Gui::Test::paintedTextsOf(Gui::Test::overlayPaintOf(*overlay)), hint),
        0);

    panel().panViewButton().click();
    EXPECT_TRUE(overlay->isPanModeEnabled());
    EXPECT_TRUE(overlay->needsRepaint());
    const std::vector<RecordedPaint>      painted = Gui::Test::overlayPaintOf(*overlay);
    const Gui::Test::RecordingPaintDevice device(overlay->size());
    const QFontMetrics                    metrics(overlay->font(), &device);
    const QRect         box  = View3DOverlay::panModeHintBox(metrics, overlay->width());
    const RecordedPaint text = textRecordOf(painted, hint);
    EXPECT_EQ(text.pen.color(), QColor(Qt::white));
    EXPECT_EQ(text.position, QPointF(box.x() + View3DOverlay::kHintPaddingX,
                                     box.y() + View3DOverlay::kHintPaddingY + metrics.ascent()));
    const RecordedPaint boxRecord = hintBoxRecordOf(painted);
    EXPECT_EQ(boxRecord.devicePath().boundingRect(), QRectF(box));
    EXPECT_EQ(boxRecord.pen.style(), Qt::NoPen);

    panel().panViewButton().click();
    EXPECT_FALSE(overlay->isPanModeEnabled());
}

TEST_F(RocketPanel3DTest, TheOverlayStaysAboveANewSurfaceAndLetsTheMouseThrough)
{
    // After a failure the next switch to 3D makes a new surface, which the view's stack puts above
    // its other children: the overlay is raised above it again (View3D::surfaceChanged()); while
    // the failure panel shows, the overlay does not. The surface below takes the mouse.
    services().view3DBackend().setNewSurfacesFail(QStringLiteral("a test failure"));
    choose(DesignViewType::FINISHED);
    settle();
    EXPECT_FALSE(view().isLive());
    const View3DOverlay* const overlay = panel().view3DOverlay();
    ASSERT_NE(overlay, nullptr);
    EXPECT_FALSE(overlay->isVisible());
    EXPECT_FALSE(overlay->showsScene());

    services().view3DBackend().setNewSurfacesFail(std::nullopt);
    choose(DesignViewType::SIDE_VIEW);
    choose(DesignViewType::FINISHED);
    ASSERT_TRUE(view().isLive());
    EXPECT_EQ(view().surfacesMade(), 2);
    EXPECT_TRUE(overlay->isVisible());
    EXPECT_TRUE(overlay->showsScene());
    const QObjectList& children = view().children();
    EXPECT_GT(children.indexOf(overlay), children.indexOf(&surfaceWidget()));
    EXPECT_TRUE(overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
    EXPECT_EQ(overlay->focusPolicy(), Qt::NoFocus);
    EXPECT_EQ(view().childAt(view().rect().center()), &surfaceWidget());
}

// ============================================================ capture and the preview in 3D (V3)

TEST_F(RocketPanel3DTest, TheCaptureAndThePreviewOfAThreeDViewAreItsFrameWithTheOverlay)
{
    // captureViewScreenshot() in 3D: capturePreviewImage(currentViewType, the holder's width and
    // height) of the 3D view's frame with its overlay (create3DPreviewFigure():
    // figure3d.captureImage()), scaled for the preview: the holder's size.
    choose(DesignViewType::FINISHED);
    const HeadlessView3DSurface* const surface = headlessSurfaceOf(panel());
    ASSERT_NE(surface, nullptr);
    const QImage capture = panel().captureViewImage();
    ASSERT_FALSE(capture.isNull());
    EXPECT_EQ(capture.size(), panel().figureHolder().size());
    EXPECT_EQ(capture.devicePixelRatio(), 1.0);
    EXPECT_EQ(surface->captureRequests(), 1);

    // The preview of a save (generatePreviewImage()) of the 3D view the preference names, while
    // that view shows: the frame scaled for the preview (scaleForPreview(), 1000 x 600..800).
    const std::optional<DesignViewImage::PreviewLayout> layout = DesignViewImage::previewLayout(
        surface->size() * surface->devicePixelRatio(), DesignViewImage::kPreviewWidth,
        DesignViewImage::kPreviewMinHeight, DesignViewImage::kPreviewMaxHeight);
    ASSERT_TRUE(layout.has_value());
    const QSize canvas = layout.has_value() ? layout->canvas : QSize();
    services().preferences().putString(PreferenceKeys::kFilePreviewViewType, "finished");
    EXPECT_EQ(pngSizeOf(panel().createFilePreviewPng()), canvas);
    EXPECT_EQ(surface->captureRequests(), 2);
    EXPECT_TRUE(panel().attachPreviewToDocument(
        panel().document(), DesignViewType::FINISHED, DesignViewImage::kPreviewWidth,
        DesignViewImage::kPreviewMinHeight, DesignViewImage::kPreviewMaxHeight));
    EXPECT_TRUE(panel().document().getDefaultStorageOptions().getPreviewImage().has_value());

    // Another 3D view's name: none (Java's currentViewType != viewType), nor is it captured.
    services().preferences().putString(PreferenceKeys::kFilePreviewViewType, "Figure3D");
    EXPECT_FALSE(panel().createFilePreviewPng().has_value());
    EXPECT_TRUE(panel().capturePreviewImage(DesignViewType::UNFINISHED, 1000, 600, 800).isNull());
    EXPECT_FALSE(panel().attachPreviewToDocument(panel().document(), DesignViewType::FIGURE_3D,
                                                 1000, 600, 800));
    EXPECT_FALSE(panel().document().getDefaultStorageOptions().getPreviewImage().has_value());
    EXPECT_EQ(surface->captureRequests(), 3);

    // A 2D view's name: the 2D figure's preview, also while a 3D view shows.
    services().preferences().putString(PreferenceKeys::kFilePreviewViewType, "TopView");
    EXPECT_EQ(pngSizeOf(panel().createFilePreviewPng()).width(), DesignViewImage::kPreviewWidth);
    EXPECT_EQ(surface->captureRequests(), 3);

    // Back in 2D: a 3D view's name gives none; the capture is the 2D figure's.
    choose(DesignViewType::SIDE_VIEW);
    services().preferences().putString(PreferenceKeys::kFilePreviewViewType, "Finished");
    EXPECT_FALSE(panel().createFilePreviewPng().has_value());
    EXPECT_EQ(panel().captureViewImage().size(), panel().figureHolder().size());
    EXPECT_EQ(surface->captureRequests(), 3);
}

TEST_F(RocketPanel3DTest, AThreeDViewThatCannotShowGivesNoCaptureAndNoPreview)
{
    // create3DPreviewFigure() of a canvas that is unavailable: figure3d.captureImage() is null, so
    // the capture fails ("Failed to capture design view image.", DesignViewCaptureTests) and a save
    // holds no preview; a 2D view's preview is still made.
    services().view3DBackend().setUnavailable(QStringLiteral("no OpenGL here"));
    choose(DesignViewType::FINISHED);
    ASSERT_TRUE(view().isUnavailable());
    EXPECT_TRUE(panel().captureViewImage().isNull());
    services().preferences().putString(PreferenceKeys::kFilePreviewViewType, "Finished");
    EXPECT_FALSE(panel().createFilePreviewPng().has_value());
    EXPECT_FALSE(panel().createPreviewPng(DesignViewType::FINISHED, 1000, 600, 800).has_value());
    services().preferences().putString(PreferenceKeys::kFilePreviewViewType, "SideView");
    EXPECT_TRUE(panel().createFilePreviewPng().has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
