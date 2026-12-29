#include "QtRocket/gui/plot/LandingDispersionPlot.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QImage>
#include <QList>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>
#include <QtGlobal>
#include <QtTypes>

#include <gtest/gtest.h>
#include <rocketplot/Annotation.h>
#include <rocketplot/Axis.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/Series.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotExport.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "ScopedApplicationPalette.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "plot/PlotReadback.h"

// The Monte Carlo landing chart (OpenRocket's LandingDispersionResultsDialog, its chart): the
// core's LandingDispersionPlotModel (tests/core/plot, which compares it with OpenRocket's own
// charts) drawn on a rocketplot plot, read back without pixels (PlotReadback.h). Ports the widget
// half of LandingDispersionResultsDialogTest that is about the chart.

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionPlotTest = Gui::Test::GuiTest;
using Palette                   = Gui::Test::ScopedApplicationPalette;
using SeriesKind                = LandingDispersionPlotModel::SeriesKind;
using Key                       = ThemeColors::Key;

/// The widths the plot is shown at.
constexpr int kShownWidth  = 540;
constexpr int kShownHeight = 420;
/// A wider size it is resized to.
constexpr int kWiderWidth = 800;
/// How far a zoom's units per pixel may be from the factor times those before (see
/// TheZoomButtonsZoomAboutTheMiddleAndFitComesBack).
constexpr double kZoomTolerance = 0.03;

/// The metre, the distance unit of the tests.
[[nodiscard]] const Unit& metres()
{
    return unitGroup(UnitGroupId::DISTANCE).getSIUnit();
}

/// The model of the body "Main" with landings at @p points (east, north, m), the nominal landing
/// @p nominal, of 20 runs with the seed 7, in metres, with the GUI's texts.
[[nodiscard]] LandingDispersionPlotModel mainModel(
    const std::vector<std::pair<double, double>>& points,
    std::optional<std::pair<double, double>>      nominal = std::nullopt)
{
    LandingDispersionPlotModel::Input input{.body           = LandingBody("main", 0, "Main"),
                                            .points         = {},
                                            .nominal        = std::nullopt,
                                            .runCount       = 20,
                                            .seed           = 7,
                                            .simulationName = "Alpha III"};
    for (const auto& [east, north] : points)
    {
        input.points.emplace_back("main", 0, "Main", east, north);
    }
    if (nominal.has_value())
    {
        input.nominal = LandingPoint("main", 0, "Main", nominal->first, nominal->second);
    }
    return {std::move(input), metres(), LandingDispersionPlot::texts()};
}

/// A cloud of five landings around (-16, -1) with a nominal landing at (-15, -2).
[[nodiscard]] LandingDispersionPlotModel cloudModel()
{
    return mainModel({{-20.0, 2.0}, {-12.0, -4.0}, {-18.0, -3.0}, {-14.0, 1.0}, {-16.0, -1.5}},
                     std::pair(-15.0, -2.0));
}

/// The chart of no body (Java's null body: nothing landed).
[[nodiscard]] LandingDispersionPlotModel noBodyModel()
{
    return {LandingDispersionPlotModel::Input{.body           = std::nullopt,
                                              .points         = {},
                                              .nominal        = std::nullopt,
                                              .runCount       = 5,
                                              .seed           = 1,
                                              .simulationName = "Empty"},
            metres(), LandingDispersionPlot::texts()};
}

/// What a readout hook was given: each text.
struct LandingReadoutTexts
{
    void operator()(const QPoint& /*position*/, const QString& text) const
    {
        texts->push_back(text);
    }

    std::shared_ptr<std::vector<QString>> texts = std::make_shared<std::vector<QString>>();
};

/// A chart of @p model, its readout recorded.
class LandingPlotUnderTest
{
public:
    explicit LandingPlotUnderTest(LandingDispersionPlotModel model) : m_plot(std::move(model))
    {
        m_plot.setReadoutHook(m_readout);
    }

    [[nodiscard]] LandingDispersionPlot&       plot() noexcept { return m_plot; }
    [[nodiscard]] const LandingDispersionPlot& plot() const noexcept { return m_plot; }
    [[nodiscard]] rocketplot::PlotWidget& widget() const noexcept { return m_plot.plotWidget(); }

    /// Shows the chart (offscreen) at @p width x @p height, laid out.
    void show(int width, int height)
    {
        m_plot.resize(width, height);
        m_plot.show();
        QCoreApplication::processEvents();
    }

private:
    LandingReadoutTexts   m_readout;
    LandingDispersionPlot m_plot;
};

/// The series @p kind of @p plot read back; a failure and an empty readback without it.
[[nodiscard]] Gui::Test::SeriesReadback seriesOf(const LandingDispersionPlot& plot, SeriesKind kind)
{
    const rocketplot::Series* const series = plot.series(kind);
    if (series == nullptr)
    {
        ADD_FAILURE() << "no series " << static_cast<int>(kind);
        return {};
    }
    return Gui::Test::readSeries(*series);
}

/// The dashes and caps of the series @p kind of @p plot; a failure without it.
[[nodiscard]] Gui::Test::SeriesLineReadback lineOf(const LandingDispersionPlot& plot,
                                                   SeriesKind                   kind)
{
    const rocketplot::Series* const series = plot.series(kind);
    if (series == nullptr)
    {
        ADD_FAILURE() << "no series " << static_cast<int>(kind);
        return {};
    }
    return Gui::Test::readSeriesLine(*series);
}

/// The x and y of the points of the model's series @p kind.
[[nodiscard]] std::pair<std::vector<double>, std::vector<double>> modelCoordinates(
    const LandingDispersionPlotModel& model, SeriesKind kind)
{
    std::vector<double> x;
    std::vector<double> y;
    for (const LandingDispersionPlotModel::Point& point : model.series(kind).points)
    {
        x.push_back(point.x);
        y.push_back(point.y);
    }
    return {std::move(x), std::move(y)};
}

/// A point series as the chart draws it: @p name, filled @p marker of @p size in @p color, no
/// ring, at the model's points of @p kind.
[[nodiscard]] Gui::Test::SeriesReadback pointSeries(const LandingDispersionPlotModel& model,
                                                    SeriesKind kind, const QString& name,
                                                    rocketplot::Marker marker, double size,
                                                    const QColor& color)
{
    auto [x, y] = modelCoordinates(model, kind);
    return {.name                 = name,
            .legendGroup          = {},
            .visible              = true,
            .color                = color,
            .marker               = marker,
            .markerSize           = size,
            .markerRingWidth      = 0.0,
            .lineWidth            = 0.0,
            .markersAlwaysVisible = false,
            .x                    = std::move(x),
            .y                    = std::move(y)};
}

/// The light theme's colour of @p key.
[[nodiscard]] QColor lightColor(Key key)
{
    return ThemeColors::themeColor(key, ThemeColors::Theme::LIGHT);
}

/// The dark theme's colour of @p key.
[[nodiscard]] QColor darkColor(Key key)
{
    return ThemeColors::themeColor(key, ThemeColors::Theme::DARK);
}

/// The width of @p range.
[[nodiscard]] double spanOf(const rocketplot::Range& range)
{
    return range.max - range.min;
}

/// The middle of @p range.
[[nodiscard]] double middleOf(const rocketplot::Range& range)
{
    return (range.min + range.max) / 2.0;
}

/// Whether @p a and @p b are within @p tolerance of each other, relative to the larger.
[[nodiscard]] testing::AssertionResult relativelyNear(double a, double b, double tolerance)
{
    const double scale = std::max(std::abs(a), std::abs(b));
    if (std::abs(a - b) <= tolerance * std::max(scale, 1e-12))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << a << " and " << b << " differ";
}

/// The plot's axes' units per pixel: both, as x and y.
[[nodiscard]] QPointF unitsPerPixelOf(const rocketplot::PlotWidget& plot)
{
    const QSizeF area = plot.plotArea().size();
    return {spanOf(plot.xAxis()->range()) / area.width(),
            spanOf(plot.yAxis()->range()) / area.height()};
}

/// Whether the series @p kind of @p plot is a scatter series of filled markers
/// (XYLineAndShapeRenderer's shapes filled, no lines).
[[nodiscard]] testing::AssertionResult isFilledScatter(const LandingDispersionPlot& plot,
                                                       SeriesKind                   kind)
{
    const rocketplot::Series* const series = plot.series(kind);
    if (series == nullptr)
    {
        return testing::AssertionFailure() << "no series " << static_cast<int>(kind);
    }
    const Gui::Test::SeriesStyleReadback style = Gui::Test::readSeriesStyle(*series);
    if (style.kind != rocketplot::SeriesKind::SCATTER || !style.markerFilled || style.zValue != 0.0)
    {
        return testing::AssertionFailure()
               << "series " << static_cast<int>(kind) << " is no filled scatter series";
    }
    return testing::AssertionSuccess();
}

/// Whether the series @p kind of @p plot draws the model's ellipse of that kind: its 97 points
/// in the model's order, kEllipseLineWidth wide with flat caps, no markers, the model's name.
[[nodiscard]] testing::AssertionResult drawsTheEllipse(const LandingDispersionPlot& plot,
                                                       SeriesKind                   kind)
{
    const LandingDispersionPlotModel& model = plot.model();
    const Gui::Test::SeriesReadback   read  = seriesOf(plot, kind);
    auto [x, y]                             = modelCoordinates(model, kind);
    if (read.x != x || read.y != y || read.x.size() != LandingDispersionPlotModel::kEllipsePoints)
    {
        return testing::AssertionFailure() << read.x.size() << " points other than the model's";
    }
    if (read.lineWidth != LandingDispersionPlot::kEllipseLineWidth ||
        read.marker != rocketplot::Marker::NONE || lineOf(plot, kind).capStyle != Qt::FlatCap ||
        QtStrings::toUtf8(read.name) != model.series(kind).name)
    {
        return testing::AssertionFailure() << QtStrings::toUtf8(read.name) << ": width "
                                           << read.lineWidth << " or its marker or caps";
    }
    return testing::AssertionSuccess();
}

/// The names of the entries of @p plot's legend, in its order.
[[nodiscard]] QStringList legendNamesOf(const rocketplot::PlotWidget& plot)
{
    QStringList names;
    for (const Gui::Test::LegendEntryReadback& entry : Gui::Test::readLegend(plot))
    {
        names.push_back(entry.name);
    }
    return names;
}

/// Whether every annotation of @p plot is drawn under the series.
[[nodiscard]] testing::AssertionResult everyAnnotationIsUnderTheSeries(
    const rocketplot::PlotWidget& plot)
{
    for (const rocketplot::Annotation* const annotation : plot.annotations())
    {
        if (annotation->layer() != rocketplot::AnnotationLayer::BELOW_SERIES)
        {
            return testing::AssertionFailure() << "an annotation over the series";
        }
    }
    return testing::AssertionSuccess();
}

// ------------------------------------------------------------------------------------ series

TEST_F(LandingDispersionPlotTest, ThePointsAreJavasShapesInTheMonteCarloColours)
{
    const LandingPlotUnderTest        test(cloudModel());
    const LandingDispersionPlotModel& model = test.plot().model();
    ASSERT_EQ(test.widget().series().size(), 7);
    EXPECT_EQ(seriesOf(test.plot(), SeriesKind::LANDINGS),
              pointSeries(model, SeriesKind::LANDINGS, QStringLiteral("Dispersed landings"),
                          rocketplot::Marker::CIRCLE, 5.0, lightColor(Key::MONTE_CARLO_LANDING)));
    EXPECT_EQ(seriesOf(test.plot(), SeriesKind::NOMINAL),
              pointSeries(model, SeriesKind::NOMINAL, QStringLiteral("Nominal landing"),
                          rocketplot::Marker::SQUARE, 10.0 / DataPlot::kRocketplotSquareScale,
                          lightColor(Key::MONTE_CARLO_NOMINAL)));
    EXPECT_EQ(seriesOf(test.plot(), SeriesKind::MEAN),
              pointSeries(model, SeriesKind::MEAN, QStringLiteral("Mean landing"),
                          rocketplot::Marker::CIRCLE, 10.0, lightColor(Key::MONTE_CARLO_MEAN)));
    EXPECT_EQ(
        seriesOf(test.plot(), SeriesKind::LAUNCH_PAD),
        pointSeries(model, SeriesKind::LAUNCH_PAD, QStringLiteral("Launch pad"),
                    rocketplot::Marker::DIAMOND, 12.0, lightColor(Key::MONTE_CARLO_LAUNCH_PAD)));
    EXPECT_TRUE(isFilledScatter(test.plot(), SeriesKind::LANDINGS));
    EXPECT_TRUE(isFilledScatter(test.plot(), SeriesKind::NOMINAL));
    EXPECT_TRUE(isFilledScatter(test.plot(), SeriesKind::MEAN));
    EXPECT_TRUE(isFilledScatter(test.plot(), SeriesKind::LAUNCH_PAD));
}

// Port of LandingDispersionResultsDialogTest.testEllipsesShareColorAndUseDistinctLineStyles: the
// three ellipses in one colour, solid, {6, 4} and {8, 3, 2, 3}.
TEST_F(LandingDispersionPlotTest, EllipsesShareColorAndUseDistinctLineStyles)
{
    const LandingPlotUnderTest      test(cloudModel());
    const Gui::Test::SeriesReadback oneSigma   = seriesOf(test.plot(), SeriesKind::ONE_SIGMA);
    const Gui::Test::SeriesReadback twoSigma   = seriesOf(test.plot(), SeriesKind::TWO_SIGMA);
    const Gui::Test::SeriesReadback threeSigma = seriesOf(test.plot(), SeriesKind::THREE_SIGMA);

    EXPECT_EQ(oneSigma.color, twoSigma.color);
    EXPECT_EQ(twoSigma.color, threeSigma.color);
    EXPECT_EQ(oneSigma.color, lightColor(Key::MONTE_CARLO_ELLIPSE));
    EXPECT_TRUE(lineOf(test.plot(), SeriesKind::ONE_SIGMA).dashPattern.isEmpty());
    EXPECT_EQ(lineOf(test.plot(), SeriesKind::TWO_SIGMA).dashPattern, (QList<qreal>{6, 4}));
    EXPECT_EQ(lineOf(test.plot(), SeriesKind::THREE_SIGMA).dashPattern, (QList<qreal>{8, 3, 2, 3}));
}

TEST_F(LandingDispersionPlotTest, TheEllipsesAreFlatCappedLinesInPerimeterOrder)
{
    const LandingPlotUnderTest test(cloudModel());
    EXPECT_TRUE(drawsTheEllipse(test.plot(), SeriesKind::ONE_SIGMA));
    EXPECT_TRUE(drawsTheEllipse(test.plot(), SeriesKind::TWO_SIGMA));
    EXPECT_TRUE(drawsTheEllipse(test.plot(), SeriesKind::THREE_SIGMA));
    EXPECT_EQ(LandingDispersionPlot::dashPattern(SeriesKind::LANDINGS), QList<qreal>{});
}

TEST_F(LandingDispersionPlotTest, TheEllipsesLieUnderThePoints)
{
    const LandingPlotUnderTest test(cloudModel());
    QList<rocketplot::Series*> expected;
    for (const SeriesKind kind :
         {SeriesKind::ONE_SIGMA, SeriesKind::TWO_SIGMA, SeriesKind::THREE_SIGMA,
          SeriesKind::LANDINGS, SeriesKind::NOMINAL, SeriesKind::MEAN, SeriesKind::LAUNCH_PAD})
    {
        expected.append(test.plot().series(kind));
    }
    EXPECT_EQ(test.widget().seriesInDrawOrder(), expected);
}

TEST_F(LandingDispersionPlotTest, TheLegendListsOnlyTheSeriesTheModelShows)
{
    // One landing and no nominal landing: the statistics of the one point (its mean and its
    // degenerate ellipses, in the legend), no nominal entry (Java: setSeriesVisibleInLegend(1,
    // false)).
    const LandingPlotUnderTest test(mainModel({{3.0, 4.0}}));
    EXPECT_TRUE(seriesOf(test.plot(), SeriesKind::NOMINAL).name.isEmpty());
    EXPECT_TRUE(seriesOf(test.plot(), SeriesKind::NOMINAL).x.empty());
    EXPECT_EQ(seriesOf(test.plot(), SeriesKind::MEAN).x.size(), 1U);
    const QStringList names = legendNamesOf(test.widget());
    EXPECT_EQ(names, (QStringList{QStringLiteral("Dispersed landings"),
                                  QStringLiteral("Mean landing"), QStringLiteral("Launch pad"),
                                  QStringLiteral("1\u03c3 covariance ellipse"),
                                  QStringLiteral("2\u03c3 covariance ellipse"),
                                  QStringLiteral("3\u03c3 covariance ellipse")}));

    // No body: the landings (empty) and the pad.
    const LandingPlotUnderTest none(noBodyModel());
    const QStringList          noneNames = legendNamesOf(none.widget());
    EXPECT_EQ(noneNames,
              (QStringList{QStringLiteral("Dispersed landings"), QStringLiteral("Launch pad")}));
}

// ------------------------------------------------------------------------- texts and setup

TEST_F(LandingDispersionPlotTest, TheTextsAndAxesAreTheModels)
{
    const LandingPlotUnderTest    test(cloudModel());
    const Gui::Test::PlotReadback read = Gui::Test::readPlot(test.widget());
    EXPECT_EQ(read.title,
              rocketplot::literalText(QStringLiteral("Landing dispersion \u2014 Alpha III")));
    EXPECT_EQ(read.subtitle, rocketplot::literalText(QStringLiteral(
                                 "Main \u00b7 5 of 20 dispersed runs landed \u00b7 seed 7")));
    EXPECT_EQ(read.xAxis.label, rocketplot::literalText(QStringLiteral("East displacement (m)")));
    EXPECT_EQ(read.yAxis.label, rocketplot::literalText(QStringLiteral("North displacement (m)")));
    EXPECT_TRUE(read.xAxis.gridVisible);
    EXPECT_TRUE(read.yAxis.gridVisible);
    EXPECT_EQ(read.xAxis.autoscaleMargin, 0.0);
    EXPECT_EQ(read.yAxis.autoscaleMargin, 0.0);
    const LandingDispersionPlotModel::Ranges home = test.plot().model().homeRanges();
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().xAxis()).homeRange,
              (rocketplot::Range{.min = home.x.lower, .max = home.x.upper}));
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().yAxis()).homeRange,
              (rocketplot::Range{.min = home.y.lower, .max = home.y.upper}));
    // The texts are the GUI's translations of the model's.
    const LandingDispersionPlotModel::Texts english;
    const LandingDispersionPlotModel::Texts texts = LandingDispersionPlot::texts();
    EXPECT_EQ(texts.title, english.title);
    EXPECT_EQ(texts.subtitle, english.subtitle);
    EXPECT_EQ(texts.eastAxis, english.eastAxis);
    EXPECT_EQ(texts.northAxis, english.northAxis);
    EXPECT_EQ(texts.seriesNames, english.seriesNames);
}

TEST_F(LandingDispersionPlotTest, ItIsToScaleWithTheLandingChartsGesturesAndReadout)
{
    const LandingPlotUnderTest         test(cloudModel());
    const Gui::Test::PlotSetupReadback setup = Gui::Test::readPlotSetup(test.widget());
    EXPECT_EQ(setup.aspectRatio, 1.0);
    EXPECT_EQ(setup.seriesDrawOrder, rocketplot::SeriesDrawOrder::FORWARD);
    EXPECT_TRUE(setup.legendVisible);
    EXPECT_EQ(setup.legendAnchor, rocketplot::LegendAnchor::OUTSIDE_BOTTOM);
    EXPECT_TRUE(setup.legendInteractive);
    EXPECT_FALSE(setup.legendValuesVisible);
    EXPECT_TRUE(setup.crosshairEnabled);
    EXPECT_EQ(setup.crosshairMode, rocketplot::CrosshairMode::SNAP);
    EXPECT_EQ(setup.contextMenuPolicy, Qt::NoContextMenu);
    EXPECT_EQ(test.widget().inputBindings(), PlotInputBindings::landingChart());
    EXPECT_EQ(test.plot().objectName(), QStringLiteral("chartPanel"));
    EXPECT_EQ(test.widget().objectName(), QStringLiteral("chart"));
    EXPECT_EQ(test.plot().sizeHint(), QSize(540, 420));
}

TEST_F(LandingDispersionPlotTest, TheZeroLinesRunUnderTheSeriesInTheTextColour)
{
    const LandingPlotUnderTest           test(cloudModel());
    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(test.widget());
    ASSERT_EQ(read.lines.size(), 2U);
    const QColor text = test.widget().theme().text;
    EXPECT_EQ(read.lines[0], (Gui::Test::ReferenceLineReadback{.orientation    = Qt::Horizontal,
                                                               .value          = 0.0,
                                                               .label          = {},
                                                               .color          = text,
                                                               .lineWidth      = 0.5,
                                                               .lineStyle      = Qt::SolidLine,
                                                               .secondaryYAxis = false,
                                                               .visible        = true}));
    EXPECT_EQ(read.lines[1], (Gui::Test::ReferenceLineReadback{.orientation    = Qt::Vertical,
                                                               .value          = 0.0,
                                                               .label          = {},
                                                               .color          = text,
                                                               .lineWidth      = 0.5,
                                                               .lineStyle      = Qt::SolidLine,
                                                               .secondaryYAxis = false,
                                                               .visible        = true}));
    EXPECT_TRUE(everyAnnotationIsUnderTheSeries(test.widget()));
}

// Java's theme listener (refreshChartThemes()): the Monte Carlo keys read again.
TEST_F(LandingDispersionPlotTest, AThemeChangeGivesTheSeriesTheThemesColours)
{
    const LandingPlotUnderTest test(cloudModel());
    {
        const Palette dark(Palette::dark());
        QCoreApplication::sendPostedEvents();
        EXPECT_EQ(seriesOf(test.plot(), SeriesKind::LANDINGS).color,
                  darkColor(Key::MONTE_CARLO_LANDING));
        EXPECT_EQ(seriesOf(test.plot(), SeriesKind::NOMINAL).color,
                  darkColor(Key::MONTE_CARLO_NOMINAL));
        EXPECT_EQ(seriesOf(test.plot(), SeriesKind::MEAN).color, darkColor(Key::MONTE_CARLO_MEAN));
        EXPECT_EQ(seriesOf(test.plot(), SeriesKind::LAUNCH_PAD).color,
                  darkColor(Key::MONTE_CARLO_LAUNCH_PAD));
        EXPECT_EQ(seriesOf(test.plot(), SeriesKind::THREE_SIGMA).color,
                  darkColor(Key::MONTE_CARLO_ELLIPSE));
        EXPECT_EQ(Gui::Test::readAnnotations(test.widget()).lines.at(0).color,
                  test.widget().theme().text);
    }
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(seriesOf(test.plot(), SeriesKind::LANDINGS).color,
              lightColor(Key::MONTE_CARLO_LANDING));
}

// --------------------------------------------------------------------------- the view

TEST_F(LandingDispersionPlotTest, ShownItFitsAllLandingsAsJava)
{
    LandingPlotUnderTest test(cloudModel());
    test.show(kShownWidth, kShownHeight);
    const QSizeF                             area = test.widget().plotArea().size();
    const LandingDispersionPlotModel::Ranges fitted =
        test.plot().model().fittedRanges(area.width() / area.height());
    const rocketplot::Range x = test.widget().xAxis()->range();
    const rocketplot::Range y = test.widget().yAxis()->range();
    EXPECT_TRUE(relativelyNear(x.min, fitted.x.lower, 1e-9));
    EXPECT_TRUE(relativelyNear(x.max, fitted.x.upper, 1e-9));
    EXPECT_TRUE(relativelyNear(y.min, fitted.y.lower, 1e-9));
    EXPECT_TRUE(relativelyNear(y.max, fitted.y.upper, 1e-9));
    const QPointF unitsPerPixel = unitsPerPixelOf(test.widget());
    EXPECT_TRUE(relativelyNear(unitsPerPixel.x(), unitsPerPixel.y(), 1e-9));
}

// handleChartResize(): rocketplot's own rule would keep the region (its N8).
TEST_F(LandingDispersionPlotTest, AResizeKeepsTheMetresPerPixelAndTheMiddle)
{
    LandingPlotUnderTest test(cloudModel());
    test.show(kShownWidth, kShownHeight);
    const QPointF before  = unitsPerPixelOf(test.widget());
    const double  middleX = middleOf(test.widget().xAxis()->range());
    const double  middleY = middleOf(test.widget().yAxis()->range());

    test.plot().resize(kWiderWidth, kShownHeight);
    QCoreApplication::processEvents();
    const QPointF after = unitsPerPixelOf(test.widget());
    EXPECT_TRUE(relativelyNear(after.x(), before.x(), 1e-9));
    EXPECT_TRUE(relativelyNear(after.y(), before.y(), 1e-9));
    EXPECT_TRUE(relativelyNear(middleOf(test.widget().xAxis()->range()), middleX, 1e-9));
    EXPECT_TRUE(relativelyNear(middleOf(test.widget().yAxis()->range()), middleY, 1e-9));

    // Smaller again: the same scale, a narrower view.
    test.plot().resize(kShownWidth - 100, kShownHeight - 60);
    QCoreApplication::processEvents();
    const QPointF smaller = unitsPerPixelOf(test.widget());
    EXPECT_TRUE(relativelyNear(smaller.x(), before.x(), 1e-9));
    EXPECT_TRUE(relativelyNear(smaller.y(), before.y(), 1e-9));
    EXPECT_TRUE(relativelyNear(middleOf(test.widget().xAxis()->range()), middleX, 1e-9));
}

// zoomChart(0.8) and zoomChart(1.25): rocketplot keeps the chart to scale, and widens one axis a
// little when the new ranges' tick labels change the plot area (kZoomTolerance).
TEST_F(LandingDispersionPlotTest, TheZoomButtonsZoomAboutTheMiddleAndFitComesBack)
{
    LandingPlotUnderTest test(cloudModel());
    test.show(kShownWidth, kShownHeight);
    const rocketplot::Range fittedX     = test.widget().xAxis()->range();
    const rocketplot::Range fittedY     = test.widget().yAxis()->range();
    const QPointF           fittedScale = unitsPerPixelOf(test.widget());

    test.plot().zoomIn();
    QPointF scale = unitsPerPixelOf(test.widget());
    EXPECT_TRUE(relativelyNear(scale.x(), fittedScale.x() * 0.8, kZoomTolerance));
    EXPECT_TRUE(relativelyNear(scale.x(), scale.y(), 1e-9));
    EXPECT_TRUE(relativelyNear(middleOf(test.widget().xAxis()->range()), middleOf(fittedX), 1e-9));
    EXPECT_TRUE(relativelyNear(middleOf(test.widget().yAxis()->range()), middleOf(fittedY), 1e-9));

    test.plot().zoomOut();
    test.plot().zoomOut();
    scale = unitsPerPixelOf(test.widget());
    EXPECT_TRUE(relativelyNear(scale.x(), fittedScale.x() / 0.8, kZoomTolerance));
    EXPECT_TRUE(relativelyNear(scale.x(), scale.y(), 1e-9));
    EXPECT_TRUE(relativelyNear(middleOf(test.widget().xAxis()->range()), middleOf(fittedX), 1e-9));

    test.plot().fitAllLandings();
    const rocketplot::Range x = test.widget().xAxis()->range();
    const rocketplot::Range y = test.widget().yAxis()->range();
    EXPECT_TRUE(relativelyNear(x.min, fittedX.min, 1e-9));
    EXPECT_TRUE(relativelyNear(x.max, fittedX.max, 1e-9));
    EXPECT_TRUE(relativelyNear(y.min, fittedY.min, 1e-9));
    EXPECT_TRUE(relativelyNear(y.max, fittedY.max, 1e-9));
}

TEST_F(LandingDispersionPlotTest, AZoomedViewKeepsItsScaleThroughAResize)
{
    LandingPlotUnderTest test(cloudModel());
    test.show(kShownWidth, kShownHeight);
    test.plot().zoomIn();
    const QPointF before = unitsPerPixelOf(test.widget());
    test.plot().resize(kWiderWidth, kShownHeight + 40);
    QCoreApplication::processEvents();
    const QPointF after = unitsPerPixelOf(test.widget());
    EXPECT_TRUE(relativelyNear(after.x(), before.x(), 1e-9));
    EXPECT_TRUE(relativelyNear(after.y(), before.y(), 1e-9));
}

TEST_F(LandingDispersionPlotTest, ANewModelShowsItsSeriesAndFitsAgain)
{
    LandingPlotUnderTest test(cloudModel());
    test.show(kShownWidth, kShownHeight);
    test.plot().zoomIn();

    test.plot().setModel(mainModel({{100.0, 50.0}, {120.0, 70.0}, {110.0, 40.0}}));
    EXPECT_EQ(seriesOf(test.plot(), SeriesKind::LANDINGS).x,
              (std::vector<double>{100.0, 110.0, 120.0}));
    EXPECT_TRUE(seriesOf(test.plot(), SeriesKind::NOMINAL).x.empty());
    const QSizeF                             area = test.widget().plotArea().size();
    const LandingDispersionPlotModel::Ranges fitted =
        test.plot().model().fittedRanges(area.width() / area.height());
    EXPECT_TRUE(relativelyNear(test.widget().xAxis()->range().max, fitted.x.upper, 1e-9));
    EXPECT_TRUE(relativelyNear(test.widget().yAxis()->range().max, fitted.y.upper, 1e-9));
    EXPECT_EQ(Gui::Test::readPlot(test.widget()).subtitle,
              rocketplot::literalText(
                  QStringLiteral("Main \u00b7 3 of 20 dispersed runs landed \u00b7 seed 7")));
}

// ------------------------------------------------------------------------- readout, export

TEST_F(LandingDispersionPlotTest, TheReadoutIsThePointsToolTip)
{
    LandingPlotUnderTest test(cloudModel());
    test.show(kShownWidth, kShownHeight);
    const Gui::Test::CrosshairReadback crosshair =
        Gui::Test::moveCrosshairToPoint(test.widget(), 0, 2);
    EXPECT_EQ(crosshair, (Gui::Test::CrosshairReadback{.series = 0, .point = 2}));
    EXPECT_EQ(test.plot().readout(),
              QtStrings::fromUtf8(test.plot().model().toolTip(SeriesKind::LANDINGS, 2)));
    EXPECT_EQ(test.plot().readout(), QStringLiteral("Dispersed landings: (-16, -1.5)"));

    static_cast<void>(Gui::Test::moveCrosshairToPoint(test.widget(), 3, 0));
    EXPECT_EQ(test.plot().readout(), QStringLiteral("Launch pad: (0, 0)"));
}

TEST_F(LandingDispersionPlotTest, AnImageIsTheShownChartScaledUp)
{
    Gui::Test::TestGuiServices    services;
    const QtRocket::Test::TempDir directory;
    LandingPlotUnderTest          test(cloudModel());
    // A wide chart: exportScale(1200) is 2.
    test.show(1200, 300);
    const QSize shown = test.widget().size();
    ASSERT_EQ(test.plot().exportSize(), shown);
    const int scale = LandingDispersionPlotModel::exportScale(shown.width());

    services.prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = directory.resolve("landing"),
                                    .directory          = directory.path(),
                                    .saveSimulationData = std::nullopt,
                                    .selectedNameFilter = {}});
    const UserPrompts::SaveFileRequest request = PlotExport::pngRequest(
        services.services().preferences(), QStringLiteral("Export Monte Carlo plot"),
        QStringLiteral("landing.png"));
    EXPECT_TRUE(test.plot().exportImage(services.services(), request,
                                        QStringLiteral("Export failed"),
                                        QStringLiteral("Could not write: %1")));
    const Gui::Test::ImageReadback image =
        Gui::Test::readImageFile(directory.resolve("landing.png"));
    ASSERT_TRUE(image.valid) << QtStrings::toUtf8(image.error);
    EXPECT_EQ(image.format, QByteArray("png"));
    EXPECT_EQ(image.size, shown * scale);
    // 96 dpi times the scale.
    const auto dotsPerMeter =
        static_cast<int>(std::lround(PlotExport::kDevicePixelsPerInch * scale / 0.0254));
    EXPECT_EQ(image.image.dotsPerMeterX(), dotsPerMeter);
    EXPECT_EQ(image.image.dotsPerMeterY(), dotsPerMeter);
}

TEST_F(LandingDispersionPlotTest, AChartNeverShownIsExportedAtTheFallbackSize)
{
    const LandingPlotUnderTest test(cloudModel());
    EXPECT_EQ(test.plot().exportSize(), QSize(800, 600));
}

}  // namespace

}  // namespace QtRocket::Gui
