// The painter of the design report's figure (print/DesignReportFigurePainter) on a recording
// device. Against OpenRocket's drawing calls it is compared in print_report_pages_golden_tests.cpp;
// here what those cannot show: the colours under a dark theme, a stored default colour, the
// markers a preference hides, the carets that are not shown.

#include "QtRocket/gui/print/DesignReportFigurePainter.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QColor>
#include <QPainter>
#include <QPen>
#include <QSizeF>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "ScopedApplicationPalette.h"
#include "TestTempDir.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PaintedItems.h"
#include "print/PrintPageChecks.h"

namespace QtRocket::Gui
{

namespace
{

using DesignReportFigurePainterTest = Gui::Test::GuiTest;
using Gui::Test::RecordedPaint;
using Gui::Test::ScopedApplicationPalette;
using Gui::Test::settledExample;

constexpr QSizeF kLetter(612, 792);

/// The figure of @p rocket on Letter as the design report has it, unturned.
[[nodiscard]] DesignReportFigure figureOf(const Rocket& rocket, const Preferences& preferences)
{
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();
    return DesignReportFigure::create(
        paperPageSize(PaperSize::LETTER), configuration, 0.0,
        DesignReportPhysics::compute(rocket, configuration, preferences));
}

/// What is painted of @p figure of @p rocket.
[[nodiscard]] std::vector<RecordedPaint> painted(const DesignReportFigure& figure,
                                                 const Rocket&             rocket,
                                                 const Preferences&        preferences)
{
    return Gui::Test::paintedOn(kLetter, [&](QPainter& painter) {
        DesignReportFigurePainter(preferences).paint(painter, figure, rocket);
    });
}

[[nodiscard]] std::vector<RecordedPaint> painted(const Rocket&      rocket,
                                                 const Preferences& preferences)
{
    return painted(figureOf(rocket, preferences), rocket, preferences);
}

/// The records of @p records whose outline is not in @p color.
[[nodiscard]] std::vector<RecordedPaint> withoutLinesIn(const std::vector<RecordedPaint>& records,
                                                        const QColor&                     color)
{
    std::vector<RecordedPaint> others;
    for (const RecordedPaint& record : records)
    {
        if (record.pen.style() == Qt::NoPen || record.pen.color() != color)
        {
            others.push_back(record);
        }
    }
    return others;
}

/// How many of @p records are outlines in @p color.
[[nodiscard]] std::size_t linesIn(const std::vector<RecordedPaint>& records, const QColor& color)
{
    return records.size() - withoutLinesIn(records, color).size();
}

TEST_F(DesignReportFigurePainterTest, TheColoursAreTheLightThemesUnderADarkOne)
{
    // OpenRocket bug 235: the program's preferences, whose defaults follow the theme shown.
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const QtRocket::Test::TempDir directory;
    const SettingsPreferences     preferences(QtStrings::fromPath(directory.resolve("prefs.ini")));
    std::vector<RecordedPaint>    light;
    {
        const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
        light = painted(design->getRocket(), preferences);
    }
    const ScopedApplicationPalette   dark(ScopedApplicationPalette::dark());
    const std::vector<RecordedPaint> printed = painted(design->getRocket(), preferences);
    EXPECT_EQ(Gui::Test::firstRecordDifference(printed, light), std::string{});
    // The light theme's body tube, CP and CG.
    EXPECT_GT(linesIn(printed, QColor(0, 0, 240)), 0U);
    ASSERT_GE(printed.size(), 2U);
    EXPECT_EQ(printed.at(printed.size() - 2).brush.color(), QColor(255, 0, 0));
    EXPECT_EQ(printed.back().brush.color(), QColor(0, 0, 255));
}

TEST_F(DesignReportFigurePainterTest, ADefaultColourTheUserSavedIsPrinted)
{
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    InMemoryPreferences preferences;
    const std::size_t tubes = linesIn(painted(design->getRocket(), preferences), QColor(0, 0, 240));
    preferences.setDefaultColor("BodyTube", Color(1, 2, 3));
    const std::vector<RecordedPaint> printed = painted(design->getRocket(), preferences);
    EXPECT_GT(linesIn(printed, QColor(1, 2, 3)), 0U);
    // The nose cone and the transitions have theirs.
    EXPECT_EQ(linesIn(printed, QColor(1, 2, 3)) + linesIn(printed, QColor(0, 0, 240)), tubes);
}

TEST_F(DesignReportFigurePainterTest, HiddenMarkersLeaveTheRestOfTheFigure)
{
    // "Only show pod set/booster markers when the pod set/booster is selected": nothing is
    // selected on paper, so the sets' own shapes go and their children stay.
    struct MarkedExample
    {
        std::string file;
        QColor      marker;
    };
    for (const MarkedExample& example :
         {MarkedExample{.file = "Parallel booster staging.ork", .marker = QColor(198, 163, 184)},
          MarkedExample{.file   = "Pods--airframes and winglets.ork",
                        .marker = QColor(160, 160, 215)}})
    {
        const std::unique_ptr<OpenRocketDocument> design = settledExample(example.file);
        ASSERT_NE(design, nullptr) << example.file;
        InMemoryPreferences              preferences;
        const std::vector<RecordedPaint> shown = painted(design->getRocket(), preferences);
        preferences.setShowMarkers(true);
        const std::vector<RecordedPaint> hidden = painted(design->getRocket(), preferences);
        EXPECT_GT(linesIn(shown, example.marker), 0U) << example.file;
        EXPECT_EQ(Gui::Test::firstRecordDifference(hidden, withoutLinesIn(shown, example.marker)),
                  std::string{})
            << example.file;
    }
}

TEST_F(DesignReportFigurePainterTest, ACaretWithoutAPlaceIsNotShown)
{
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences        preferences;
    const DesignReportFigure         figure = figureOf(design->getRocket(), preferences);
    const std::vector<RecordedPaint> both   = painted(figure, design->getRocket(), preferences);
    constexpr double                 kNaN   = std::numeric_limits<double>::quiet_NaN();
    const std::vector<RecordedPaint> cpAlone =
        painted(DesignReportFigure::create(figure.pageSize(), 0.0, figure.subjectBounds(),
                                           Point2D{kNaN, kNaN}, figure.cpCaretMetres()),
                design->getRocket(), preferences);
    ASSERT_EQ(cpAlone.size() + 1, both.size());
    EXPECT_EQ(cpAlone.back().brush.color(), QColor(255, 0, 0));
    const std::vector<RecordedPaint> none =
        painted(DesignReportFigure::create(figure.pageSize(), 0.0, figure.subjectBounds(),
                                           Point2D{kNaN, kNaN}, Point2D{kNaN, kNaN}),
                design->getRocket(), preferences);
    EXPECT_EQ(none.size() + 2, both.size());
}

TEST_F(DesignReportFigurePainterTest, AFigureThatIsNotDrawnLeavesNoMark)
{
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    ASSERT_FALSE(DesignReportFigure{}.drawn());
    EXPECT_TRUE(painted(DesignReportFigure{}, design->getRocket(), preferences).empty());
}

TEST_F(DesignReportFigurePainterTest, ThePainterMayStandAnywhereAndKeepsItsState)
{
    // The figure follows the painter's transform, its lines and carets with it (a preview at
    // twice the size), and the painter is as it was afterwards.
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences        preferences;
    const DesignReportFigure         figure = figureOf(design->getRocket(), preferences);
    const std::vector<RecordedPaint> plain  = painted(figure, design->getRocket(), preferences);
    const QTransform                 twice(2, 0, 0, 2, 10, 20);
    std::vector<RecordedPaint>       moved = Gui::Test::paintedOn(kLetter, [&](QPainter& painter) {
        painter.setPen(QPen(Qt::red, 3));
        painter.setWorldTransform(twice);
        DesignReportFigurePainter(preferences).paint(painter, figure, design->getRocket());
        EXPECT_EQ(painter.worldTransform(), twice);
        EXPECT_EQ(painter.pen(), QPen(Qt::red, 3));
    });
    ASSERT_EQ(moved.size(), plain.size());
    for (std::size_t index = 0; index < plain.size(); ++index)
    {
        const QRectF expected = twice.mapRect(plain.at(index).devicePath().boundingRect());
        const QRectF actual   = moved.at(index).devicePath().boundingRect();
        EXPECT_NEAR(actual.left(), expected.left(), 1e-6) << index;
        EXPECT_NEAR(actual.top(), expected.top(), 1e-6) << index;
        EXPECT_NEAR(actual.width(), expected.width(), 1e-6) << index;
        EXPECT_NEAR(actual.height(), expected.height(), 1e-6) << index;
        if (plain.at(index).pen.style() != Qt::NoPen)
        {
            EXPECT_NEAR(moved.at(index).pen.widthF(), 0.8, 1e-9) << index;
        }
    }
}

}  // namespace

}  // namespace QtRocket::Gui
