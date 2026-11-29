// Tests of figure/CaliperRibbonPanel.h: the calipers' controls of the design view's ribbon
// (RocketPanel.buildCaliperRibbonPanel() and showCaliperPositionPopup()) over the calipers of "A
// simple model rocket" (CaliperTestFigure): the controls, their texts and names, what each does to
// the CaliperManager, the distance field, the position popup, the painted icons (their geometry,
// as Java's code draws them; no pixels) and the colours of the palette. No Java test covers the
// ribbon.

#include "QtRocket/gui/figure/CaliperRibbonPanel.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include <QAbstractButton>
#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QRadioButton>
#include <QRect>
#include <QRectF>
#include <QRegion>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QToolButton>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/util/CaliperColors.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "ScopedApplicationPalette.h"
#include "figure/CaliperManagerTestSupport.h"
#include "figure/FigureElementTestSupport.h"
#include "figure/FigureMouse.h"
#include "figure/RecordingPaintDevice.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using CaliperRibbonPanelTest = Gui::Test::GuiTest;
using Gui::Test::CaliperTestFigure;
using Gui::Test::RecordedPaint;
using Gui::Test::RecordingPaintDevice;

constexpr std::string_view kSimpleRocket = "A simple model rocket.ork";

/// The calipers of "A simple model rocket" and their controls in a window of their own, shown
/// (offscreen) so that the rows lay out.
struct Ribbon
{
    Ribbon() : test("example", kSimpleRocket)
    {
        if (test.isReady())
        {
            panel = makeChild<CaliperRibbonPanel>(&window, test.calipers());
            window.show();
            QCoreApplication::processEvents();
        }
    }
    ~Ribbon()
    {
        // The popup, if a test left it open, goes with its panel.
        if (panel != nullptr && panel->positionPopup() != nullptr)
        {
            panel->positionPopup()->hide();
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    Ribbon(const Ribbon&)            = delete;
    Ribbon& operator=(const Ribbon&) = delete;
    Ribbon(Ribbon&&)                 = delete;
    Ribbon& operator=(Ribbon&&)      = delete;

    [[nodiscard]] CaliperManager& calipers() const { return test.calipers(); }

    CaliperTestFigure   test;
    QWidget             window;
    CaliperRibbonPanel* panel = nullptr;
};

/// The left edge of @p widget in @p ancestor's coordinates.
[[nodiscard]] int leftEdgeIn(const QWidget& widget, const QWidget& ancestor)
{
    return widget.mapTo(&ancestor, QPoint(0, 0)).x();
}

/// Success when each widget of @p order is to the right of the one before it in @p ancestor.
[[nodiscard]] ::testing::AssertionResult leftToRight(const std::vector<const QWidget*>& order,
                                                     const QWidget&                     ancestor)
{
    for (std::size_t i = 1; i < order.size(); ++i)
    {
        if (leftEdgeIn(*order[i - 1], ancestor) >= leftEdgeIn(*order[i], ancestor))
        {
            return ::testing::AssertionFailure()
                   << order[i]->objectName().toStdString() << " is not right of "
                   << order[i - 1]->objectName().toStdString();
        }
    }
    return ::testing::AssertionSuccess();
}

/// A click (press and release of the left button) in the middle of @p widget.
void clickMiddleOf(QWidget& widget)
{
    Gui::Test::clickAt(widget, widget.rect().center());
}

/// The corners of a recorded polygon (its closing point dropped).
[[nodiscard]] std::vector<QPointF> polygonCorners(const RecordedPaint& record)
{
    std::vector<QPointF> points = Gui::Test::pathPoints(record.path);
    if (points.size() > 1 && points.front() == points.back())
    {
        points.pop_back();
    }
    return points;
}

/// The records @p paint leaves on a device of @p size.
template <class Paint>
[[nodiscard]] std::vector<RecordedPaint> recordIcon(QSize size, const Paint& paint)
{
    RecordingPaintDevice device(size);
    {
        QPainter painter(&device);
        paint(painter);
    }
    return device.records();
}

/// What Java's createCaliperDoubleDiamondIcon() and createCaliperSingleArrowIcon() draw: lines
/// (drawLine) and filled triangles (fillPolygon), in order.
struct IconShape
{
    RecordedPaint::Kind  kind;
    std::vector<QPointF> points;
};

/// Success when @p records are @p expected in @p color: the lines 1.5 pixels wide with square caps,
/// the triangles filled with no outline, everything antialiased.
[[nodiscard]] ::testing::AssertionResult paintedShapes(const std::vector<RecordedPaint>& records,
                                                       const std::vector<IconShape>&     expected,
                                                       const QColor&                     color)
{
    if (records.size() != expected.size())
    {
        return ::testing::AssertionFailure()
               << records.size() << " records, " << expected.size() << " expected";
    }
    for (std::size_t i = 0; i < records.size(); ++i)
    {
        const RecordedPaint&       record = records[i];
        const bool                 line   = expected[i].kind == RecordedPaint::Kind::LINE;
        const std::vector<QPointF> points =
            line ? Gui::Test::pathPoints(record.path) : polygonCorners(record);
        const bool styled = line ? record.pen.color() == color && record.pen.widthF() == 1.5 &&
                                       record.pen.capStyle() == Qt::SquareCap
                                 : record.pen.style() == Qt::NoPen && record.brush.color() == color;
        if (record.kind != expected[i].kind || points != expected[i].points || !styled ||
            !record.antialiased)
        {
            return ::testing::AssertionFailure() << "record " << i << " differs";
        }
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] IconShape iconLine(QPointF from, QPointF to)
{
    return {.kind = RecordedPaint::Kind::LINE, .points = {from, to}};
}

[[nodiscard]] IconShape iconTriangle(QPointF a, QPointF b, QPointF c)
{
    return {.kind = RecordedPaint::Kind::POLYGON, .points = {a, b, c}};
}

/// Checks the diamond button of @p caliper: its name, tooltip, size, icon and cursor.
void expectDiamondButton(const CaliperRibbonPanel& panel, int caliper)
{
    SCOPED_TRACE(caliper);
    const QAbstractButton& diamond = panel.diamondButton(caliper);
    EXPECT_EQ(diamond.objectName(), QStringLiteral("diamond%1Btn").arg(caliper));
    EXPECT_EQ(diamond.toolTip(),
              QStringLiteral("Click to view/edit caliper %1 position").arg(caliper));
    EXPECT_EQ(diamond.sizeHint(), QSize(18, 18));
    EXPECT_FALSE(diamond.icon().isNull());
    EXPECT_EQ(diamond.cursor().shape(), Qt::PointingHandCursor);
}

/// Checks the distance field's colours for the panel's palette: the value background over the
/// window colour and the value foreground.
void expectDistanceFieldPalette(const CaliperRibbonPanel& panel)
{
    const QPalette& colours    = panel.palette();
    const QColor    background = ColorConversion::compositeColor(
        CaliperColors::color(CaliperColors::Key::VALUE_BACKGROUND, colours),
        colours.color(QPalette::Window));
    const QLineEdit& field = panel.distanceField();
    EXPECT_EQ(field.palette().color(QPalette::Base), background);
    EXPECT_EQ(field.palette().color(QPalette::Text),
              CaliperColors::color(CaliperColors::Key::VALUE_FOREGROUND, colours));
    EXPECT_TRUE(field.autoFillBackground());
}

/// The fills of the caliper colour of the panel's palette that the distance field paints.
[[nodiscard]] std::vector<RecordedPaint> distanceFieldBorders(const CaliperRibbonPanel& panel)
{
    QLineEdit&           field = panel.distanceField();
    RecordingPaintDevice device(field.size());
    field.render(&device, QPoint(), QRegion(field.rect()), QWidget::RenderFlags());
    const QColor caliper = CaliperColors::color(CaliperColors::Key::CALIPER, panel.palette());
    std::vector<RecordedPaint> rings;
    for (const RecordedPaint& fill : Gui::Test::pathFills(device.records()))
    {
        if (fill.brush.color() == caliper)
        {
            rings.push_back(fill);
        }
    }
    return rings;
}

/// Checks the distance field's colours (expectDistanceFieldPalette()) and its border: one even-odd
/// ring of the caliper colour around its whole rectangle.
void expectDistanceFieldColours(const CaliperRibbonPanel& panel)
{
    expectDistanceFieldPalette(panel);
    const std::vector<RecordedPaint> rings = distanceFieldBorders(panel);
    ASSERT_EQ(rings.size(), 1U);
    EXPECT_EQ(rings.front().path.fillRule(), Qt::OddEvenFill);
    EXPECT_EQ(rings.front().devicePath().boundingRect(), QRectF(panel.distanceField().rect()));
}

// ---------------------------------------------------------------------------------- the controls

// Java's controls, by its field names, with their texts and tooltips; the manager's state at first
// (VERTICAL, Snap on), the selector the manager's, showing the vertical distance in cm, which the
// field shows without its unit.
TEST_F(CaliperRibbonPanelTest, MakesOpenRocketsControls)
{
    const Ribbon shown;
    ASSERT_TRUE(shown.test.isReady());
    const CaliperRibbonPanel& panel    = *shown.panel;
    const CaliperManager&     calipers = shown.calipers();
    EXPECT_EQ(panel.objectName(), QStringLiteral("caliperRibbonPanel"));

    EXPECT_EQ(panel.verticalRadio().objectName(), QStringLiteral("verticalRadio"));
    EXPECT_EQ(panel.horizontalRadio().objectName(), QStringLiteral("horizontalRadio"));
    EXPECT_TRUE(panel.verticalRadio().text().isEmpty());
    EXPECT_TRUE(panel.verticalRadio().isChecked());
    EXPECT_FALSE(panel.horizontalRadio().isChecked());
    const QString verticalTip = QStringLiteral("Vertical calipers, measures horizontal distances");
    const QString horizontalTip =
        QStringLiteral("Horizontal calipers, measures vertical distances");
    EXPECT_EQ(panel.verticalRadio().toolTip(), verticalTip);
    EXPECT_EQ(panel.verticalModeIcon().toolTip(), verticalTip);
    EXPECT_EQ(panel.horizontalRadio().toolTip(), horizontalTip);
    EXPECT_EQ(panel.horizontalModeIcon().toolTip(), horizontalTip);
    EXPECT_EQ(panel.verticalModeIcon().objectName(), QStringLiteral("verticalModeIcon"));
    EXPECT_EQ(panel.horizontalModeIcon().objectName(), QStringLiteral("horizontalModeIcon"));
    EXPECT_EQ(panel.verticalModeIcon().pixmap().deviceIndependentSize(), QSizeF(16, 16));
    EXPECT_EQ(panel.verticalModeIcon().cursor().shape(), Qt::PointingHandCursor);
    EXPECT_EQ(panel.horizontalModeIcon().cursor().shape(), Qt::PointingHandCursor);

    const ThemedToggleButton& snap = panel.snapToggle();
    EXPECT_EQ(snap.objectName(), QStringLiteral("snapToggle"));
    EXPECT_EQ(snap.text(), QStringLiteral("Snap"));
    EXPECT_EQ(snap.toolTip(),
              QStringLiteral("Enable snapping to rocket geometry when dragging caliper lines."));
    EXPECT_TRUE(snap.isChecked());
    EXPECT_FALSE(snap.icon().isNull());

    const auto* units = panel.findChild<const QWidget*>(QStringLiteral("unitsDistPanel"));
    ASSERT_NE(units, nullptr);
    const auto* unitsLabel = units->findChild<const QLabel*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_NE(unitsLabel, nullptr);
    EXPECT_EQ(unitsLabel->text(), QStringLiteral("Units:"));
    EXPECT_EQ(panel.unitSelector().objectName(), QStringLiteral("unitSelector"));
    EXPECT_EQ(calipers.unitSelector(), &panel.unitSelector());
    EXPECT_EQ(panel.unitSelector().binding(), calipers.currentDistanceBinding());
    EXPECT_EQ(panel.unitSelector().getSelectedUnit().getUnit(), "cm");

    expectDiamondButton(panel, 1);
    expectDiamondButton(panel, 2);
    EXPECT_THROW((void)panel.diamondButton(3), BugError);
    EXPECT_EQ(panel.leftArrow().objectName(), QStringLiteral("leftArrow"));
    EXPECT_EQ(panel.rightArrow().objectName(), QStringLiteral("rightArrow"));
    EXPECT_EQ(panel.leftArrow().pixmap().deviceIndependentSize(), QSizeF(12, 10));
    EXPECT_EQ(panel.rightArrow().pixmap().deviceIndependentSize(), QSizeF(12, 10));

    const QLineEdit& field = panel.distanceField();
    EXPECT_EQ(field.objectName(), QStringLiteral("distanceField"));
    EXPECT_TRUE(field.isReadOnly());
    EXPECT_EQ(field.alignment(), Qt::AlignCenter);
    EXPECT_TRUE(field.font().bold());
    EXPECT_EQ(field.text(), QStringLiteral("29.8"));
    EXPECT_EQ(field.sizeHint().width(),
              (6 * field.fontMetrics().horizontalAdvance(QLatin1Char('m'))) + 10 + 4);

    // The rows in Java's order.
    EXPECT_TRUE(leftToRight({&panel.verticalRadio(), &panel.verticalModeIcon(),
                             &panel.horizontalRadio(), &panel.horizontalModeIcon(), &snap},
                            panel));
    EXPECT_TRUE(
        leftToRight({unitsLabel, &panel.unitSelector(), &panel.diamondButton(1), &panel.leftArrow(),
                     &field, &panel.rightArrow(), &panel.diamondButton(2)},
                    panel));
    EXPECT_GT(units->mapTo(&panel, QPoint(0, 0)).y(),
              panel.verticalRadio().mapTo(&panel, QPoint(0, 0)).y());
}

// The radios set the manager's mode, an icon's click clicks its radio; the selector and the field
// follow the mode's distance.
TEST_F(CaliperRibbonPanelTest, TheModeRadiosAndTheirIconsSwitchTheMode)
{
    const Ribbon shown;
    ASSERT_TRUE(shown.test.isReady());
    const CaliperRibbonPanel& panel    = *shown.panel;
    CaliperManager&           calipers = shown.calipers();
    calipers.setEnabled(true);

    panel.horizontalRadio().click();
    EXPECT_EQ(calipers.mode(), CaliperMode::HORIZONTAL);
    EXPECT_FALSE(panel.verticalRadio().isChecked());
    EXPECT_EQ(panel.unitSelector().binding(), calipers.distanceBinding(CaliperMode::HORIZONTAL));
    EXPECT_EQ(panel.distanceField().text(),
              QtStrings::fromUtf8(calipers.distanceBinding(CaliperMode::HORIZONTAL)->text()));
    EXPECT_NE(panel.distanceField().text(), QStringLiteral("29.8"));

    clickMiddleOf(panel.verticalModeIcon());
    EXPECT_TRUE(panel.verticalRadio().isChecked());
    EXPECT_EQ(calipers.mode(), CaliperMode::VERTICAL);
    EXPECT_EQ(panel.distanceField().text(), QStringLiteral("29.8"));
    clickMiddleOf(panel.horizontalModeIcon());
    EXPECT_TRUE(panel.horizontalRadio().isChecked());
    EXPECT_EQ(calipers.mode(), CaliperMode::HORIZONTAL);

    // A press on one icon and a release elsewhere is no click.
    Gui::Test::sendMouse(panel.verticalModeIcon(), QEvent::MouseButtonPress, QPoint(8, 8),
                         Qt::LeftButton, Qt::LeftButton);
    Gui::Test::sendMouse(panel.verticalModeIcon(), QEvent::MouseButtonRelease, QPoint(-30, 8),
                         Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(calipers.mode(), CaliperMode::HORIZONTAL);

    // The manager's mode set elsewhere shows too.
    calipers.setMode(CaliperMode::VERTICAL);
    EXPECT_TRUE(panel.verticalRadio().isChecked());
}

// The field shows the current distance in the selector's unit, at every change of either.
TEST_F(CaliperRibbonPanelTest, TheDistanceFieldFollowsTheDistanceAndItsUnit)
{
    const Ribbon shown;
    ASSERT_TRUE(shown.test.isReady());
    const CaliperRibbonPanel& panel    = *shown.panel;
    CaliperManager&           calipers = shown.calipers();
    calipers.setEnabled(true);
    calipers.setCaliperPosition(2, 0.36381);
    EXPECT_EQ(panel.distanceField().text(), QStringLiteral("30"));
    const Unit* millimetres = unitGroup(UnitGroupId::LENGTH).getUnit("mm");
    ASSERT_NE(millimetres, nullptr);
    panel.unitSelector().setSelectedUnit(*millimetres);
    EXPECT_EQ(panel.distanceField().text(), QStringLiteral("300"));
    EXPECT_EQ(&calipers.currentDistanceBinding()->getCurrentUnit(), millimetres);
}

TEST_F(CaliperRibbonPanelTest, SnapTurnsTheDragsSnappingOnAndOff)
{
    const Ribbon shown;
    ASSERT_TRUE(shown.test.isReady());
    const CaliperRibbonPanel& panel    = *shown.panel;
    const CaliperManager&     calipers = shown.calipers();
    panel.snapToggle().click();
    EXPECT_FALSE(calipers.isSnapEnabled());
    panel.snapToggle().click();
    EXPECT_TRUE(calipers.isSnapEnabled());
}

// The field is opaque in the value background over the window colour, its text in the value
// foreground, inside a 1 pixel rounded border in the caliper colour (an even-odd ring around its
// whole rectangle); with a dark palette, the dark theme's colours.
TEST_F(CaliperRibbonPanelTest, TheDistanceFieldHasTheCalipersColours)
{
    const Ribbon shown;
    ASSERT_TRUE(shown.test.isReady());
    const CaliperRibbonPanel& panel = *shown.panel;
    expectDistanceFieldColours(panel);
    {
        const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
        QCoreApplication::sendPostedEvents();
        ASSERT_EQ(ThemeColors::theme(panel.palette()), ThemeColors::Theme::DARK);
        expectDistanceFieldColours(panel);
    }
    QCoreApplication::sendPostedEvents();
    ASSERT_EQ(ThemeColors::theme(panel.palette()), ThemeColors::Theme::LIGHT);
    expectDistanceFieldColours(panel);
}

// ------------------------------------------------------------------------------ the position popup

// A diamond opens its caliper's popup below it: "Position:", the position in the selector's unit
// (a change moves the caliper at once), its unit, and the snap toggle, whose click closes the popup
// and enters snap mode for that caliper, or leaves it.
TEST_F(CaliperRibbonPanelTest, ADiamondOpensThePositionPopupOfItsCaliper)
{
    const Ribbon shown;
    ASSERT_TRUE(shown.test.isReady());
    const CaliperRibbonPanel& panel    = *shown.panel;
    CaliperManager&           calipers = shown.calipers();
    calipers.setEnabled(true);
    const Gui::Test::OffscreenPopupWarnings popupWarnings;

    EXPECT_EQ(panel.positionPopup(), nullptr);
    panel.diamondButton(1).click();
    const QMenu* popup = panel.positionPopup();
    ASSERT_NE(popup, nullptr);
    EXPECT_EQ(popup->objectName(), QStringLiteral("popup"));
    const auto* content = popup->findChild<QWidget*>(QStringLiteral("content"));
    ASSERT_NE(content, nullptr);
    const auto* label = content->findChild<const QLabel*>();
    ASSERT_NE(label, nullptr);
    EXPECT_EQ(label->text(), QStringLiteral("Position:"));
    auto* spinner = content->findChild<UnitSpinBox*>(QStringLiteral("spinner"));
    ASSERT_NE(spinner, nullptr);
    EXPECT_EQ(spinner->text(), QStringLiteral("6.38"));
    const auto* unit = content->findChild<const UnitSelector*>();
    ASSERT_NE(unit, nullptr);
    EXPECT_EQ(unit->binding(), spinner->binding());
    EXPECT_EQ(unit->getSelectedUnit().getUnit(), "cm");
    auto* snapButton = content->findChild<QToolButton*>(QStringLiteral("snapBtn"));
    ASSERT_NE(snapButton, nullptr);
    EXPECT_EQ(snapButton->toolTip(), QStringLiteral("Click to snap this caliper to a geometry "
                                                    "feature (Escape to cancel)"));
    EXPECT_TRUE(snapButton->isCheckable());
    EXPECT_FALSE(snapButton->isChecked());
    EXPECT_FALSE(snapButton->icon().isNull());

    // Live: the spin box's value is the caliper's position.
    ASSERT_TRUE(spinner->binding()->setUnitValue(10.0));
    EXPECT_EQ(calipers.caliperPosition(1), 0.1);
    EXPECT_EQ(panel.distanceField().text(), QStringLiteral("26.2"));

    snapButton->click();
    EXPECT_EQ(panel.positionPopup(), nullptr);
    EXPECT_TRUE(calipers.isSnapModeActive());
    EXPECT_EQ(calipers.activeSnapCaliper(), 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    // The other caliper's popup: its toggle is off; its own again: on, and a click leaves.
    panel.diamondButton(2).click();
    ASSERT_NE(panel.positionPopup(), nullptr);
    const auto* other =
        panel.positionPopup()->findChild<const QToolButton*>(QStringLiteral("snapBtn"));
    ASSERT_NE(other, nullptr);
    EXPECT_FALSE(other->isChecked());
    panel.diamondButton(1).click();
    ASSERT_NE(panel.positionPopup(), nullptr);
    auto* own = panel.positionPopup()->findChild<QToolButton*>(QStringLiteral("snapBtn"));
    ASSERT_NE(own, nullptr);
    EXPECT_TRUE(own->isChecked());
    own->click();
    EXPECT_EQ(panel.positionPopup(), nullptr);
    EXPECT_FALSE(calipers.isSnapModeActive());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // Each popup went once hidden.
    EXPECT_TRUE(panel.findChildren<QMenu*>(QStringLiteral("popup")).isEmpty());
}

// ---------------------------------------------------------------------------------------- the
// icons

// createCaliperDoubleDiamondIcon(true and false): two calipers of a stem and a diamond of two
// triangles, at Java's int coordinates.
TEST_F(CaliperRibbonPanelTest, PaintsTheModeIconsAsOpenRocket)
{
    const QColor color(210, 31, 0);
    const auto   vertical = recordIcon(QSize(16, 16), [&color](QPainter& painter) {
        CaliperRibbonPanel::paintModeIcon(painter, CaliperMode::VERTICAL, color);
    });
    EXPECT_TRUE(paintedShapes(
        vertical,
        {iconLine({3, 3}, {3, 14}), iconTriangle({0, 3}, {4, 0}, {4, 6}),
         iconTriangle({3, 0}, {7, 3}, {3, 6}), iconLine({10, 3}, {10, 14}),
         iconTriangle({7, 3}, {11, 0}, {11, 6}), iconTriangle({10, 0}, {14, 3}, {10, 6})},
        color));
    const auto horizontal = recordIcon(QSize(16, 16), [&color](QPainter& painter) {
        CaliperRibbonPanel::paintModeIcon(painter, CaliperMode::HORIZONTAL, color);
    });
    EXPECT_TRUE(paintedShapes(
        horizontal,
        {iconLine({3, 3}, {14, 3}), iconTriangle({3, 0}, {0, 4}, {6, 4}),
         iconTriangle({0, 3}, {3, 7}, {6, 3}), iconLine({3, 10}, {14, 10}),
         iconTriangle({3, 7}, {0, 11}, {6, 11}), iconTriangle({0, 10}, {3, 14}, {6, 10})},
        color));
}

// createCaliperSingleArrowIcon(true and false): a shaft and a head of two triangles.
TEST_F(CaliperRibbonPanelTest, PaintsTheArrowsAsOpenRocket)
{
    const QColor color(255, 150, 30);
    const auto   left = recordIcon(QSize(12, 10), [&color](QPainter& painter) {
        CaliperRibbonPanel::paintArrowIcon(painter, true, color);
    });
    EXPECT_TRUE(paintedShapes(left,
                              {iconLine({5, 5}, {11, 5}), iconTriangle({5, 6}, {0, 6}, {5, 1}),
                               iconTriangle({5, 10}, {0, 5}, {5, 5})},
                              color));
    const auto right = recordIcon(QSize(12, 10), [&color](QPainter& painter) {
        CaliperRibbonPanel::paintArrowIcon(painter, false, color);
    });
    EXPECT_TRUE(paintedShapes(right,
                              {iconLine({0, 5}, {7, 5}), iconTriangle({7, 6}, {12, 6}, {7, 1}),
                               iconTriangle({7, 10}, {12, 5}, {7, 5})},
                              color));
}

// createCaliperDiamondIcon(): the diamond filled, its outline 80 darker, the number bold at 9
// pixels at ((18 - its width) / 2, 9 + ascent / 2 - 1) in Java's int arithmetic.
TEST_F(CaliperRibbonPanelTest, PaintsTheDiamondsAsOpenRocket)
{
    const QColor color(255, 150, 30);
    const QColor label(10, 20, 30);
    const QFont  font = CaliperRibbonPanel::diamondFont(QApplication::font());
    EXPECT_TRUE(font.bold());
    EXPECT_EQ(font.pixelSize(), 9);
    EXPECT_EQ(CaliperRibbonPanel::diamondBorderColor(color), QColor(175, 70, 0));
    EXPECT_EQ(CaliperRibbonPanel::diamondBorderColor(QColor(210, 31, 0, 128)), QColor(130, 0, 0));

    RecordingPaintDevice device(QSize(18, 18));
    {
        QPainter painter(&device);
        CaliperRibbonPanel::paintDiamondIcon(painter, QStringLiteral("2"), color, label, font);
    }
    const std::vector<RecordedPaint> records = Gui::Test::joinTextRuns(device.records());
    ASSERT_EQ(records.size(), 3U);
    const std::vector<QPointF> diamond{{9, 0}, {17, 9}, {9, 17}, {0, 9}};
    EXPECT_EQ(records[0].kind, RecordedPaint::Kind::POLYGON);
    EXPECT_EQ(polygonCorners(records[0]), diamond);
    EXPECT_EQ(records[0].pen.style(), Qt::NoPen);
    EXPECT_EQ(records[0].brush.color(), color);
    EXPECT_TRUE(records[0].antialiased);
    EXPECT_EQ(records[1].kind, RecordedPaint::Kind::POLYGON);
    EXPECT_EQ(polygonCorners(records[1]), diamond);
    EXPECT_EQ(records[1].pen.color(), QColor(175, 70, 0));
    EXPECT_EQ(records[1].pen.widthF(), 1.0);
    EXPECT_EQ(records[1].brush.style(), Qt::NoBrush);
    EXPECT_EQ(records[2].kind, RecordedPaint::Kind::TEXT);
    EXPECT_EQ(records[2].text, QStringLiteral("2"));
    EXPECT_EQ(records[2].pen.color(), label);
    EXPECT_TRUE(records[2].font.bold());
    const QFontMetrics metrics(font, &device);
    const int          tx = (18 - metrics.horizontalAdvance(QStringLiteral("2"))) / 2;
    const int          ty = 9 + (metrics.ascent() / 2) - 1;
    EXPECT_TRUE(Gui::Test::pointsNear(records[2].position, QPointF(tx, ty),
                                      Gui::Test::kTextPositionTolerance));
}

// The panel does nothing once its manager is gone.
TEST_F(CaliperRibbonPanelTest, OutlivesItsCalipers)
{
    auto test = std::make_unique<CaliperTestFigure>("example", kSimpleRocket);
    ASSERT_TRUE(test->isReady());
    QWidget     window;
    const auto* panel = makeChild<CaliperRibbonPanel>(&window, test->calipers());
    test.reset();
    panel->diamondButton(1).click();
    EXPECT_EQ(panel->positionPopup(), nullptr);
    panel->horizontalRadio().click();
    panel->snapToggle().click();
    EXPECT_EQ(panel->distanceField().text(), QStringLiteral("29.8"));
}

}  // namespace

}  // namespace QtRocket::Gui
