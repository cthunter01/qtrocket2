// The design view's calipers in the design view itself (RocketPanel over "A simple model rocket",
// 1000 x 600 pixels, shown offscreen), with the mouse sent to its figure as a platform sends it
// (FigureMouse): the routing of OpenRocket's RocketPanel (its scroll pane's mouse listeners,
// RocketPanel.java:336-470), against the calipers' pins (the gui-pins family "calipers": a drag
// of a line to each target of the side view snaps it to that target's position), the hover and
// the cursor, snap mode from the ribbon's popup, Escape in the window, an out-of-view indicator's
// click, a short drag of a line (no click), another button during a drag and in snap mode, and
// OpenRocket bug 89. The manager alone is CaliperManagerTests' and
// caliper_manager_golden_tests.cpp's.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QRadioButton>
#include <QRect>
#include <QRectF>
#include <QRegion>
#include <QScrollBar>
#include <QShortcut>
#include <QString>
#include <QTest>
#include <QToolButton>
#include <QTransform>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/CaliperRibbonPanel.h"
#include "QtRocket/gui/figure/HorizontalCaliperLine.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure/ViewRotationControl.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/CaliperColors.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "figure/CaliperSnapPins.h"
#include "figure/DesignPinSupport.h"
#include "figure/FigureElementTestSupport.h"
#include "figure/FigureMouse.h"
#include "figure/RecordingPaintDevice.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using RocketPanelCaliperTest = Gui::Test::GuiTest;
using QtRocket::Test::CaliperSnapBlockPin;
using QtRocket::Test::CaliperSnapPins;
using QtRocket::Test::CaliperSnapScenarioPin;
using QtRocket::Test::CaliperSnapTargetPin;

constexpr std::string_view kSimpleRocket = "A simple model rocket.ork";

/// The relative tolerance of a snapped position against the pins (the CG and CP of QtRocket's
/// mass and aerodynamics differ from Java's in the last bits; plan risk 4).
constexpr double kSnapTolerance = 1e-9;
/// How far, in pixels, a target's position must be from every other position for a drag to it to
/// find it alone: the drop pixel is the target's, rounded.
constexpr double kIsolation = 3.0;

/// Delivers the posted events until the layouts and the figure are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

/// "A simple model rocket" in a document, its component tree's selection, and its design view,
/// 1000 x 600 pixels and shown; the component popups it asks for counted.
struct CaliperPanel
{
    CaliperPanel() : design(QtRocket::Test::loadPinnedDesign("example", kSimpleRocket))
    {
        if (design.document == nullptr)
        {
            return;
        }
        model     = std::make_unique<ComponentTreeModel>(*design.document, preferences);
        view      = std::make_unique<ComponentTreeView>(*model);
        selection = makeChild<DocumentSelectionModel>(view.get());
        panel     = std::make_unique<RocketPanel>(*design.document, preferences, nullptr);
        panel->setSelectionModel(selection);
        QObject::connect(panel.get(), &RocketPanel::componentPopupRequested, panel.get(),
                         [this] { ++popups; });
        panel->resize(1000, 600);
        panel->show();
        settle();
    }
    ~CaliperPanel() { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); }
    CaliperPanel(const CaliperPanel&)            = delete;
    CaliperPanel& operator=(const CaliperPanel&) = delete;
    CaliperPanel(CaliperPanel&&)                 = delete;
    CaliperPanel& operator=(CaliperPanel&&)      = delete;

    [[nodiscard]] bool            isReady() const noexcept { return panel != nullptr; }
    [[nodiscard]] RocketFigure&   figure() const { return panel->figure(); }
    [[nodiscard]] CaliperManager& calipers() const { return panel->calipers(); }
    /// The names of the selected components, "[A, B]".
    [[nodiscard]] std::string selected() const
    {
        std::string text = "[";
        for (const RocketComponent* component : selection->selectedComponents())
        {
            text += (text.size() > 1 ? ", " : "") + component->getName();
        }
        return text + "]";
    }
    /// The calipers on, through their toggle.
    void turnOn() const
    {
        panel->showCalipersButton().click();
        settle();
    }

    InMemoryPreferences                 preferences;
    QtRocket::Test::PinnedDesign        design;
    std::unique_ptr<ComponentTreeModel> model;
    std::unique_ptr<ComponentTreeView>  view;
    DocumentSelectionModel*             selection = nullptr;
    std::unique_ptr<RocketPanel>        panel;
    int                                 popups = 0;
};

/// The pixel of the figure where the model coordinate @p value of @p mode lies (x for VERTICAL, y
/// for HORIZONTAL), the other coordinate @p across.
[[nodiscard]] QPoint pixelOf(const CaliperManager& calipers, CaliperMode mode, double value,
                             int across)
{
    const QPointF pixel = calipers.modelToScreenTransform().map(QPointF(value, value));
    return mode == CaliperMode::VERTICAL ? QPoint(static_cast<int>(std::lround(pixel.x())), across)
                                         : QPoint(across, static_cast<int>(std::lround(pixel.y())));
}

/// The pixel of caliper @p caliper's line of @p mode now, the other coordinate @p across.
[[nodiscard]] QPoint linePixel(const CaliperManager& calipers, CaliperMode mode, int caliper,
                               int across)
{
    return pixelOf(calipers, mode, calipers.caliperPosition(caliper), across);
}

/// A drag of the left button from @p from to @p to, pixels of @p figure, with @p modifiers held.
void dragOnFigure(RocketFigure& figure, QPoint from, QPoint to,
                  Qt::KeyboardModifiers modifiers = {})
{
    Gui::Test::dragFrom(figure, figure.mapToParent(from), figure.mapToParent(to), Qt::LeftButton,
                        modifiers);
}

/// A move without a button to @p pixel of @p figure.
void hoverOver(RocketFigure& figure, QPoint pixel)
{
    Gui::Test::sendMouse(figure, QEvent::MouseMove, pixel, Qt::NoButton, Qt::NoButton);
}

/// The pinned side view at rotation 0 of the design, or null after a failure.
[[nodiscard]] const CaliperSnapScenarioPin* pinnedSideView()
{
    const Result<CaliperSnapPins>& pins = QtRocket::Test::caliperSnapPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().toString();
        return nullptr;
    }
    const QtRocket::Test::CaliperSnapDesignPin* design = pins->find("example", kSimpleRocket);
    if (design == nullptr)
    {
        ADD_FAILURE() << "no pins of " << kSimpleRocket;
        return nullptr;
    }
    for (const CaliperSnapScenarioPin& scenario : design->scenarios)
    {
        if (scenario.view == FigureView::SIDE && scenario.rotation == 0.0)
        {
            return &scenario;
        }
    }
    ADD_FAILURE() << "no side view";
    return nullptr;
}

/// A pinned target a caliper of a mode snaps to: its description and its position in the mode.
struct PinnedSnap
{
    std::string description;
    double      value{};
};

/// The positions of the targets of @p mode in @p scenario that lie at least kIsolation pixels at
/// @p scale from every other position of the mode, once each.
[[nodiscard]] std::vector<PinnedSnap> isolatedSnaps(const CaliperSnapScenarioPin& scenario,
                                                    CaliperMode mode, double scale)
{
    std::vector<PinnedSnap> values;
    for (const CaliperSnapBlockPin& block : scenario.blocks)
    {
        if (std::ranges::find(block.modes, mode) == block.modes.end())
        {
            continue;
        }
        for (const CaliperSnapTargetPin& target : block.targets)
        {
            values.push_back(
                {.description = target.description,
                 .value       = mode == CaliperMode::VERTICAL ? target.start.x : target.start.y});
        }
    }
    std::vector<PinnedSnap> isolated;
    for (const PinnedSnap& snap : values)
    {
        const bool alone = std::ranges::all_of(values, [&snap, scale](const PinnedSnap& other) {
            const double apart = std::abs(other.value - snap.value);
            return apart < 1e-12 || apart * scale >= kIsolation;
        });
        const bool seen  = std::ranges::any_of(isolated, [&snap](const PinnedSnap& other) {
            return std::abs(other.value - snap.value) < 1e-12;
        });
        if (alone && !seen)
        {
            isolated.push_back(snap);
        }
    }
    return isolated;
}

/// Drags caliper 1 of @p mode to each of @p snaps (see expectDragsSnapToThePins()). Each drag
/// ends 40 pixels off the line's middle across the mode, so that the mouse moves whatever the
/// line's way: a drag to the target the line is at already would otherwise be a still click.
void dragCaliperOneTo(const CaliperPanel& shown, CaliperMode mode,
                      const std::vector<PinnedSnap>& snaps)
{
    const CaliperManager& calipers = shown.calipers();
    RocketFigure&         figure   = shown.figure();
    const QRect           visible  = figure.visibleRect();
    const int across = mode == CaliperMode::VERTICAL ? visible.center().y() : visible.center().x();
    constexpr int kAside = 40;
    for (const PinnedSnap& snap : snaps)
    {
        SCOPED_TRACE(snap.description);
        dragOnFigure(figure, linePixel(calipers, mode, 1, across),
                     pixelOf(calipers, mode, snap.value, across + kAside));
        EXPECT_NEAR(calipers.caliperPosition(1), snap.value,
                    kSnapTolerance * std::max(1.0, std::abs(snap.value)));
        EXPECT_FALSE(calipers.isDragging());
    }
}

/// Drags caliper 1 of @p mode from its line to the pixel of each isolated pinned target of the
/// side view (at least @p least of them) and checks that it snapped there, and that the drag
/// neither rotated nor panned the figure, nor clicked a component.
void expectDragsSnapToThePins(const CaliperPanel& shown, CaliperMode mode, std::size_t least)
{
    const CaliperSnapScenarioPin* scenario = pinnedSideView();
    if (scenario == nullptr)
    {
        return;
    }
    const RocketFigure&           figure     = shown.figure();
    const QScrollBar&             horizontal = *shown.panel->scrollArea().horizontalScrollBar();
    const QScrollBar&             vertical   = *shown.panel->scrollArea().verticalScrollBar();
    const int                     scrolledX  = horizontal.value();
    const int                     scrolledY  = vertical.value();
    const std::vector<PinnedSnap> snaps = isolatedSnaps(*scenario, mode, figure.absoluteScale());
    EXPECT_GE(snaps.size(), least);
    dragCaliperOneTo(shown, mode, snaps);
    EXPECT_EQ(figure.rotation(), 0.0);
    EXPECT_EQ(horizontal.value(), scrolledX);
    EXPECT_EQ(vertical.value(), scrolledY);
    EXPECT_EQ(shown.selected(), "[]");
}

/// How many lines @p records hold in the caliper colour from top to bottom at the device's x
/// @p lineX (a vertical caliper line).
[[nodiscard]] std::ptrdiff_t caliperLinesAt(const std::vector<Gui::Test::RecordedPaint>& records,
                                            double                                       lineX)
{
    const QColor caliper = CaliperColors::color(CaliperColors::Key::CALIPER);
    return std::ranges::count_if(
        records, [lineX, &caliper](const Gui::Test::RecordedPaint& record) {
            const QRectF bounds = record.devicePath().boundingRect();
            return record.kind == Gui::Test::RecordedPaint::Kind::LINE &&
                   record.pen.color() == caliper && std::abs(bounds.left() - lineX) < 1e-9 &&
                   bounds.width() < 1e-9 && bounds.height() > 0;
        });
}

// ------------------------------------------------------------------------------------ the drags

// A drag of a vertical line from anywhere on it to each pinned target of the side view (Snap on)
// snaps it to OpenRocket's position of that target; the drag is the calipers' alone.
TEST_F(RocketPanelCaliperTest, AVerticalLinesDragSnapsToThePinnedTargets)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    expectDragsSnapToThePins(shown, CaliperMode::VERTICAL, 10);
}

// The same for a horizontal line, the mode chosen in the ribbon.
TEST_F(RocketPanelCaliperTest, AHorizontalLinesDragSnapsToThePinnedTargets)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    shown.panel->caliperRibbonPanel().horizontalRadio().click();
    ASSERT_EQ(shown.calipers().mode(), CaliperMode::HORIZONTAL);
    expectDragsSnapToThePins(shown, CaliperMode::HORIZONTAL, 4);
}

// With Snap off a drag is free, with Shift it snaps; with the rotation lock on (a left drag pans
// the figure) a caliper's drag does not pan either.
TEST_F(RocketPanelCaliperTest, WithSnapOffADragSnapsOnlyWithShiftAndNeverPans)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    const CaliperManager& calipers = shown.calipers();
    RocketFigure&         figure   = shown.figure();
    shown.panel->caliperRibbonPanel().snapToggle().click();
    ASSERT_FALSE(calipers.isSnapEnabled());
    const int    y    = figure.visibleRect().center().y();
    const QPoint drop = pixelOf(calipers, CaliperMode::VERTICAL, 0.1, y) + QPoint(3, 0);
    dragOnFigure(figure, linePixel(calipers, CaliperMode::VERTICAL, 1, y), drop);
    EXPECT_NEAR(calipers.caliperPosition(1), calipers.screenToModel(QPointF(drop)).x, 1e-12);
    dragOnFigure(figure, linePixel(calipers, CaliperMode::VERTICAL, 1, y), drop, Qt::ShiftModifier);
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);

    shown.panel->rotationControl().setDragRotationLocked(true);
    const QScrollBar& horizontal = *shown.panel->scrollArea().horizontalScrollBar();
    const int         scrolled   = horizontal.value();
    const QPoint      further    = drop + QPoint(-60, 0);
    dragOnFigure(figure, linePixel(calipers, CaliperMode::VERTICAL, 1, y), further);
    EXPECT_NEAR(calipers.caliperPosition(1), calipers.screenToModel(QPointF(further)).x, 1e-12);
    EXPECT_EQ(horizontal.value(), scrolled);
    EXPECT_EQ(figure.rotation(), 0.0);
    shown.panel->rotationControl().setDragRotationLocked(false);
}

// A drag of a line by fewer pixels than the platform's drag distance moves the line and is no
// click (AWT sends no mouseClicked after a drag: nothing is selected); a still press and release
// on the line is a click, of the component under it (Java's).
TEST_F(RocketPanelCaliperTest, ANudgeOfALineMovesItAndClicksNothing)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    const CaliperManager& calipers = shown.calipers();
    RocketFigure&         figure   = shown.figure();
    const int             y        = figure.visibleRect().center().y();
    constexpr int         kNudge   = 3;
    ASSERT_GT(QApplication::startDragDistance(), kNudge);
    const double before = calipers.caliperPosition(1);
    const QPoint line   = linePixel(calipers, CaliperMode::VERTICAL, 1, y);
    dragOnFigure(figure, line, line + QPoint(kNudge, 0));
    EXPECT_GT(calipers.caliperPosition(1), before);
    EXPECT_FALSE(calipers.isDragging());
    EXPECT_EQ(shown.selected(), "[]");
    EXPECT_EQ(shown.popups, 0);

    Gui::Test::clickAt(figure, linePixel(calipers, CaliperMode::VERTICAL, 1, y));
    EXPECT_EQ(shown.selected(), "[Nose cone]");
    EXPECT_FALSE(calipers.isDragging());
}

// Another button's release ends a line's drag (Java's mouseReleased()), and the rest of the
// left button's drag neither moves the line nor rotates the figure (Java's dragRotating ends with
// any release); nothing is clicked.
TEST_F(RocketPanelCaliperTest, AnotherButtonsReleaseEndsALinesDragWithoutARotation)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    const CaliperManager&  calipers = shown.calipers();
    RocketFigure&          figure   = shown.figure();
    const ScaleScrollArea& area     = shown.panel->scrollArea();
    const int              y        = figure.visibleRect().center().y();
    const QPoint           line     = linePixel(calipers, CaliperMode::VERTICAL, 1, y);
    const QPoint           dragged  = line + QPoint(20, 0);
    Gui::Test::sendMouse(figure, QEvent::MouseButtonPress, line, Qt::LeftButton, Qt::LeftButton);
    Gui::Test::sendMouse(figure, QEvent::MouseMove, dragged, Qt::NoButton, Qt::LeftButton);
    ASSERT_TRUE(calipers.isDragging());
    const double position = calipers.caliperPosition(1);
    Gui::Test::sendMouse(figure, QEvent::MouseButtonPress, dragged, Qt::RightButton,
                         Qt::LeftButton | Qt::RightButton);
    Gui::Test::sendMouse(figure, QEvent::MouseButtonRelease, dragged, Qt::RightButton,
                         Qt::LeftButton);
    EXPECT_FALSE(calipers.isDragging());
    EXPECT_FALSE(area.isPanning());

    Gui::Test::sendMouse(figure, QEvent::MouseMove, dragged + QPoint(0, 80), Qt::NoButton,
                         Qt::LeftButton);
    EXPECT_EQ(figure.rotation(), 0.0);
    EXPECT_EQ(calipers.caliperPosition(1), position);
    Gui::Test::sendMouse(figure, QEvent::MouseButtonRelease, dragged + QPoint(0, 80),
                         Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(figure.rotation(), 0.0);
    EXPECT_FALSE(area.isPanning());
    EXPECT_EQ(shown.selected(), "[]");
    EXPECT_EQ(shown.popups, 0);
}

// The hover: over a line the hand cursor, off it the figure's own; the mouse leaving the figure
// clears the hover and the cursor.
TEST_F(RocketPanelCaliperTest, TheCursorIsTheHandOverALine)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    RocketFigure& figure = shown.figure();
    EXPECT_TRUE(figure.hasMouseTracking());
    shown.turnOn();
    const CaliperManager& calipers = shown.calipers();
    const int             y        = figure.visibleRect().center().y();
    hoverOver(figure, linePixel(calipers, CaliperMode::VERTICAL, 1, y) + QPoint(3, 0));
    EXPECT_TRUE(calipers.caliperLine(1).isHovered());
    EXPECT_EQ(figure.cursor().shape(), Qt::PointingHandCursor);
    hoverOver(figure, linePixel(calipers, CaliperMode::VERTICAL, 1, y) + QPoint(40, 0));
    EXPECT_FALSE(calipers.isAnyLineHovered());
    EXPECT_EQ(figure.cursor().shape(), Qt::ArrowCursor);

    hoverOver(figure, linePixel(calipers, CaliperMode::VERTICAL, 2, y));
    EXPECT_EQ(figure.cursor().shape(), Qt::PointingHandCursor);
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&figure, &leave);
    EXPECT_FALSE(calipers.isAnyLineHovered());
    EXPECT_EQ(figure.cursor().shape(), Qt::ArrowCursor);
}

// A click on an out-of-view indicator brings its line back into view, and clicks no component.
TEST_F(RocketPanelCaliperTest, AClickOnAnIndicatorBringsItsLineBack)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    CaliperManager& calipers = shown.calipers();
    RocketFigure&   figure   = shown.figure();
    calipers.setCaliperPosition(1, -1.0);
    const QTransform transform = calipers.modelToScreenTransform();
    const QRect      visible   = figure.visibleRect();
    const QRectF     bounds    = Gui::Test::boundsOrEmpty(
        calipers.caliperLine(1).indicatorBounds(calipers.caliperLine(1).screenX(transform), visible,
                                                calipers.caliperLine(2).screenX(transform)));
    ASSERT_FALSE(bounds.isEmpty());
    Gui::Test::clickAt(figure, bounds.center().toPoint());
    const double inView = calipers.caliperLine(1).screenX(calipers.modelToScreenTransform());
    EXPECT_GE(inView, visible.left());
    EXPECT_LE(inView, visible.right());
    EXPECT_EQ(shown.selected(), "[]");
}

// OpenRocket bug 89: with "Show CG/CP" off, the calipers are painted still (Java hid them, still
// draggable): the line of caliper 1 across the visible height in the caliper colour.
TEST_F(RocketPanelCaliperTest, WithoutTheCaretsTheCalipersArePaintedStillBug89)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    shown.panel->showCgCpCheckBox().click();
    RocketFigure& figure = shown.figure();
    ASSERT_FALSE(figure.isDrawCarets());
    Gui::Test::RecordingPaintDevice device(figure.size());
    figure.render(&device, QPoint(), QRegion(figure.rect()), QWidget::RenderFlags());
    const double lineX =
        shown.calipers().caliperLine(1).screenX(shown.calipers().modelToScreenTransform());
    EXPECT_EQ(caliperLinesAt(device.records(), lineX), 1);

    // And draggable, as before.
    const int y = figure.visibleRect().center().y();
    dragOnFigure(figure, linePixel(shown.calipers(), CaliperMode::VERTICAL, 1, y),
                 pixelOf(shown.calipers(), CaliperMode::VERTICAL, 0.1, y));
    EXPECT_EQ(shown.calipers().caliperPosition(1), 0.1);
}

// ------------------------------------------------------------------------------------ snap mode

// Snap mode from the ribbon's position popup: the hint and the overlay are the snap mode's, Escape
// is on; a press, a drag and a right-click do nothing (no rotation, no pan, no selection, no
// popup); a click on a target puts the caliper there and leaves snap mode.
TEST_F(RocketPanelCaliperTest, SnapModeTakesTheMouseAndAClickSnapsTheCaliper)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    const CaliperManager&     calipers = shown.calipers();
    RocketFigure&             figure   = shown.figure();
    const CaliperRibbonPanel& ribbon   = shown.panel->caliperRibbonPanel();
    {
        const Gui::Test::OffscreenPopupWarnings popupWarnings;
        ribbon.diamondButton(2).click();
        ASSERT_NE(ribbon.positionPopup(), nullptr);
        auto* snap = ribbon.positionPopup()->findChild<QToolButton*>(QStringLiteral("snapBtn"));
        ASSERT_NE(snap, nullptr);
        snap->click();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_TRUE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.activeSnapCaliper(), 2);
    EXPECT_TRUE(shown.panel->snapModeEscape().isEnabled());
    EXPECT_EQ(shown.panel->infoMessage().text(),
              CaliperManager::infoMessageText(CaliperManager::InfoMessage::SNAP_MODE));
    EXPECT_EQ(calipers.overlay(), CaliperManager::Overlay::SNAP_MODE_INFO);

    // The nose cone's aft end, at mid height of the figure (a line from -r to +r at 0.1 m).
    const QPoint target = calipers.modelToScreenTransform().map(QPointF(0.1, 0.0)).toPoint();
    hoverOver(figure, target);
    ASSERT_TRUE(calipers.hoveredSnapTarget().has_value());
    dragOnFigure(figure, target, target + QPoint(0, 40));
    EXPECT_EQ(figure.rotation(), 0.0);
    EXPECT_TRUE(calipers.isSnapModeActive());
    Gui::Test::clickAt(figure, target, Qt::RightButton);
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.caliperPosition(2), 0.1);
    EXPECT_EQ(shown.popups, 0);
    EXPECT_EQ(shown.selected(), "[]");
    EXPECT_FALSE(shown.panel->snapModeEscape().isEnabled());
    EXPECT_EQ(shown.panel->infoMessage().text(),
              CaliperManager::infoMessageText(CaliperManager::InfoMessage::CALIPER_SNAP));

    // Outside snap mode the same click is a component's.
    Gui::Test::clickAt(figure, target + QPoint(-20, 0));
    EXPECT_NE(shown.selected(), "[]");
}

// In snap mode a second button's press is taken too (Java's mousePressed() returns for every
// press in snap mode): the scroll area does not pan, and the first button's click comes at its
// release and snaps the caliper.
TEST_F(RocketPanelCaliperTest, InSnapModeASecondButtonNeitherPansNorClicks)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    CaliperManager&        calipers = shown.calipers();
    RocketFigure&          figure   = shown.figure();
    const ScaleScrollArea& area     = shown.panel->scrollArea();
    calipers.enterSnapMode(1);
    // The nose cone's aft end, at mid height of the figure (a line from -r to +r at 0.1 m).
    const QPoint target = calipers.modelToScreenTransform().map(QPointF(0.1, 0.0)).toPoint();
    hoverOver(figure, target);
    ASSERT_TRUE(calipers.hoveredSnapTarget().has_value());
    Gui::Test::sendMouse(figure, QEvent::MouseButtonPress, target, Qt::LeftButton, Qt::LeftButton);
    EXPECT_TRUE(Gui::Test::sendMouse(figure, QEvent::MouseButtonPress, target, Qt::RightButton,
                                     Qt::LeftButton | Qt::RightButton));
    EXPECT_FALSE(area.isPanning());
    Gui::Test::sendMouse(figure, QEvent::MouseButtonRelease, target, Qt::RightButton,
                         Qt::LeftButton);
    EXPECT_TRUE(calipers.isSnapModeActive());
    EXPECT_FALSE(area.isPanning());
    Gui::Test::sendMouse(figure, QEvent::MouseButtonRelease, target, Qt::LeftButton, Qt::NoButton);
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);
    EXPECT_EQ(figure.rotation(), 0.0);
    EXPECT_EQ(shown.selected(), "[]");
    EXPECT_EQ(shown.popups, 0);
}

// Escape leaves snap mode wherever the focus is in the design view's window (a shortcut of the
// window, on in snap mode only); in another window it does not.
TEST_F(RocketPanelCaliperTest, EscapeLeavesSnapModeInTheWindowOfTheDesignView)
{
    const CaliperPanel shown;
    ASSERT_TRUE(shown.isReady());
    shown.turnOn();
    CaliperManager&  calipers = shown.calipers();
    const QShortcut& escape   = shown.panel->snapModeEscape();
    EXPECT_EQ(escape.objectName(), QStringLiteral("exitTransientRocketPanelMode"));
    EXPECT_EQ(escape.key(), QKeySequence(Qt::Key_Escape));
    EXPECT_EQ(escape.context(), Qt::WindowShortcut);
    EXPECT_FALSE(escape.isEnabled());

    shown.panel->activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(shown.panel.get()));
    calipers.enterSnapMode(1);
    EXPECT_TRUE(escape.isEnabled());
    // Snap mode gives the scroll area the focus.
    EXPECT_TRUE(shown.panel->scrollArea().hasFocus());
    QComboBox& views = shown.panel->viewSelector();
    views.setFocus();
    QTest::keyClick(&views, Qt::Key_Escape);
    EXPECT_FALSE(calipers.isSnapModeActive());
    EXPECT_FALSE(escape.isEnabled());

    // Another window's Escape is not the design view's.
    calipers.enterSnapMode(1);
    QWidget other;
    auto*   field  = makeChild<QLineEdit>(&other);
    auto*   layout = makeChild<QVBoxLayout>(&other);
    layout->addWidget(field);
    other.show();
    other.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&other));
    field->setFocus();
    QTest::keyClick(field, Qt::Key_Escape);
    EXPECT_TRUE(calipers.isSnapModeActive());
    calipers.exitSnapMode();
}

}  // namespace

}  // namespace QtRocket::Gui
