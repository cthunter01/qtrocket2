#include "plot/PlotReadback.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <QColor>
#include <QGradientStops>
#include <QIcon>
#include <QImage>
#include <QLocale>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>
#include <rocketplot/Annotation.h>
#include <rocketplot/Axis.h>
#include <rocketplot/BarSeries.h>
#include <rocketplot/BoxSeries.h>
#include <rocketplot/BoxStatistics.h>
#include <rocketplot/ColorScale.h>
#include <rocketplot/EventMarker.h>
#include <rocketplot/HistogramSeries.h>
#include <rocketplot/IconAnnotation.h>
#include <rocketplot/Legend.h>
#include <rocketplot/LineSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/RectAnnotation.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/ScatterSeries.h>
#include <rocketplot/Series.h>
#include <rocketplot/ShadedSpan.h>
#include <rocketplot/TextAnnotation.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/plot/PlotColors.h"
#include "QtRocket/gui/util/QtStrings.h"

// The tests of the plot read-back (tests/gui/plot/PlotReadback.h), the test support of the plots:
// what it reads of plots made for the purpose. Tick labels are checked for what they must be (the
// numbers of the axis, in order), never for the numbers rocketplot picks.

namespace QtRocket::Gui
{

namespace
{

using PlotReadbackTest = Gui::Test::GuiTest;

constexpr int    kPlotWidth    = 600;
constexpr int    kPlotHeight   = 400;
constexpr double kSelectedSize = 6.0;
constexpr double kSelectedLine = 1.5;

/// Adds a thrust curve named @p name (given as it is, through literalText()) from (0, 0) to
/// (@p duration, 0) with its peak @p peak to @p plot.
rocketplot::LineSeries* addCurve(rocketplot::PlotWidget& plot, const QString& name, double duration,
                                 double peak)
{
    const std::vector<double> time{0.0, 0.1 * duration, 0.5 * duration, duration};
    const std::vector<double> thrust{0.0, peak, 0.4 * peak, 0.0};
    return plot.addLine(time, thrust, name.isEmpty() ? QString() : rocketplot::literalText(name));
}

/// A plot as the thrust-curve dialog shows one: a title, axis labels, two named curves, the
/// legend under the plot area.
void makeDialogPlot(rocketplot::PlotWidget& plot)
{
    plot.setTitle(rocketplot::literalText(QStringLiteral("Motor thrust curves")));
    plot.xAxis()->setLabel(rocketplot::literalText(QStringLiteral("Time / s")));
    plot.yAxis()->setLabel(rocketplot::literalText(QStringLiteral("Thrust / N")));
    static_cast<void>(addCurve(plot, QStringLiteral("Estes C6"), 2.0, 14.0));
    static_cast<void>(addCurve(plot, QStringLiteral("Estes C6 (1)"), 1.8, 12.0));
    plot.legend()->setVisible(true);
    plot.legend()->setAnchor(rocketplot::LegendAnchor::OUTSIDE_BOTTOM);
    plot.resize(kPlotWidth, kPlotHeight);
}

/// Whether @p labels are at least two numbers (in the test's locale, as the axis writes them),
/// increasing, within @p range.
[[nodiscard]] bool areAxisNumbers(const QStringList& labels, rocketplot::Range range)
{
    if (labels.size() < 2)
    {
        return false;
    }
    const QLocale         locale;
    std::optional<double> previous;
    for (const QString& label : labels)
    {
        bool         ok    = false;
        const double value = locale.toDouble(label, &ok);
        if (!ok || value < range.min || value > range.max ||
            (previous.has_value() && value <= *previous))
        {
            return false;
        }
        previous = value;
    }
    return true;
}

/// @p labels joined for a failure message.
[[nodiscard]] std::string joined(const QStringList& labels)
{
    return QtStrings::toUtf8(labels.join(QStringLiteral(" | ")));
}

/// The text @p text of @p texts; one without characters when there is none.
[[nodiscard]] Gui::Test::SvgText textNamed(const std::vector<Gui::Test::SvgText>& texts,
                                           const QString&                         text)
{
    const auto found = std::ranges::find(texts, text, &Gui::Test::SvgText::text);
    return found != texts.end() ? *found : Gui::Test::SvgText{};
}

TEST_F(PlotReadbackTest, ReadsASeriesAsThePlotShowsIt)
{
    rocketplot::PlotWidget        plot;
    rocketplot::LineSeries* const curve = addCurve(plot, QStringLiteral("Estes C6"), 2.0, 14.0);
    curve->setColor(PlotColors::plotColor(1));
    curve->setLineWidth(kSelectedLine);
    curve->setMarker(rocketplot::Marker::SQUARE);
    curve->setMarkerSize(kSelectedSize);
    curve->setMarkerRingWidth(0.0);
    curve->setMarkersAlwaysVisible(true);

    const Gui::Test::SeriesReadback expected{.name                 = QStringLiteral("Estes C6"),
                                             .legendGroup          = QString(),
                                             .visible              = true,
                                             .color                = PlotColors::plotColor(1),
                                             .marker               = rocketplot::Marker::SQUARE,
                                             .markerSize           = kSelectedSize,
                                             .markerRingWidth      = 0.0,
                                             .lineWidth            = kSelectedLine,
                                             .markersAlwaysVisible = true,
                                             .x                    = {0.0, 0.2, 1.0, 2.0},
                                             .y                    = {0.0, 14.0, 0.4 * 14.0, 0.0}};
    EXPECT_EQ(Gui::Test::readSeries(*curve), expected);
}

TEST_F(PlotReadbackTest, ReadsThePlotItsAxesAndItsSeriesInOrder)
{
    rocketplot::PlotWidget plot;
    makeDialogPlot(plot);
    static_cast<void>(addCurve(plot, QString(), 1.0, 1.0));
    plot.xAxis()->setAutoscaleMargin(0.05);
    plot.yAxis()->setRange(0.0, 20.0);

    const Gui::Test::PlotReadback read = Gui::Test::readPlot(plot);
    EXPECT_EQ(read.title, QStringLiteral("Motor thrust curves"));
    EXPECT_EQ(read.xAxis.label, QStringLiteral("Time / s"));
    EXPECT_TRUE(read.xAxis.autoscale);
    EXPECT_EQ(read.xAxis.autoscaleMargin, 0.05);
    EXPECT_EQ(read.xAxis.min, plot.xAxis()->min());
    EXPECT_EQ(read.xAxis.max, plot.xAxis()->max());
    EXPECT_EQ(read.yAxis.label, QStringLiteral("Thrust / N"));
    EXPECT_FALSE(read.yAxis.autoscale);
    EXPECT_EQ(read.yAxis.min, 0.0);
    EXPECT_EQ(read.yAxis.max, 20.0);
    EXPECT_TRUE(read.yAxis.tickLabelsVisible);
    ASSERT_EQ(read.series.size(), 3U);
    EXPECT_EQ(read.series.at(1).name, QStringLiteral("Estes C6 (1)"));
    // The order added, an unnamed series too.
    EXPECT_EQ(Gui::Test::seriesNames(plot),
              (QStringList{QStringLiteral("Estes C6"), QStringLiteral("Estes C6 (1)"), QString()}));
}

TEST_F(PlotReadbackTest, ReadsTheLegendsEntriesAndTheTickLabelsFromTheSvgExport)
{
    rocketplot::PlotWidget plot;
    makeDialogPlot(plot);
    const Gui::Test::PlotTexts texts = Gui::Test::readPlotTexts(plot);
    EXPECT_EQ(texts.legendEntries,
              (QStringList{QStringLiteral("Estes C6"), QStringLiteral("Estes C6 (1)")}));
    EXPECT_TRUE(areAxisNumbers(texts.xTickLabels, plot.xAxis()->range()))
        << joined(texts.xTickLabels);
    EXPECT_TRUE(areAxisNumbers(texts.yTickLabels, plot.yAxis()->range()))
        << joined(texts.yTickLabels);
    // Every text is in all, the title and the axis labels in none of the others.
    EXPECT_EQ(texts.all.size(),
              texts.legendEntries.size() + texts.xTickLabels.size() + texts.yTickLabels.size() + 3);
    EXPECT_TRUE(texts.all.contains(QStringLiteral("Motor thrust curves")));
    EXPECT_TRUE(texts.all.contains(QStringLiteral("Time / s")));
    EXPECT_TRUE(texts.all.contains(QStringLiteral("Thrust / N")));
}

TEST_F(PlotReadbackTest, ReadsALegendInsideThePlotArea)
{
    rocketplot::PlotWidget plot;
    makeDialogPlot(plot);
    plot.legend()->setAnchor(rocketplot::LegendAnchor::TOP_RIGHT);
    const Gui::Test::PlotTexts texts = Gui::Test::readPlotTexts(plot);
    EXPECT_EQ(texts.legendEntries,
              (QStringList{QStringLiteral("Estes C6"), QStringLiteral("Estes C6 (1)")}));
    EXPECT_TRUE(areAxisNumbers(texts.xTickLabels, plot.xAxis()->range()))
        << joined(texts.xTickLabels);
    EXPECT_TRUE(areAxisNumbers(texts.yTickLabels, plot.yAxis()->range()))
        << joined(texts.yTickLabels);
}

TEST_F(PlotReadbackTest, AnAxisWithoutTickLabelsHasNone)
{
    rocketplot::PlotWidget plot;
    makeDialogPlot(plot);
    plot.xAxis()->setTickLabelsVisible(false);
    plot.yAxis()->setTickLabelsVisible(false);
    const Gui::Test::PlotTexts texts = Gui::Test::readPlotTexts(plot);
    EXPECT_TRUE(texts.xTickLabels.isEmpty()) << joined(texts.xTickLabels);
    EXPECT_TRUE(texts.yTickLabels.isEmpty()) << joined(texts.yTickLabels);
    EXPECT_EQ(texts.legendEntries.size(), 2);
    EXPECT_EQ(texts.all.size(), 5);
}

TEST_F(PlotReadbackTest, ANameWithMarkupCharactersReadsAsWritten)
{
    const QString          name = QStringLiteral("Thrust <b> & $5");
    rocketplot::PlotWidget plot;
    static_cast<void>(addCurve(plot, name, 1.0, 10.0));
    plot.legend()->setVisible(true);
    plot.resize(kPlotWidth, kPlotHeight);
    EXPECT_EQ(Gui::Test::seriesNames(plot), QStringList{rocketplot::literalText(name)});
    EXPECT_EQ(Gui::Test::readPlotTexts(plot).legendEntries, QStringList{name});
}

TEST_F(PlotReadbackTest, TheYAxisLabelIsRotatedAndTheTitleIsNot)
{
    rocketplot::PlotWidget plot;
    makeDialogPlot(plot);
    const std::vector<Gui::Test::SvgText> texts = Gui::Test::svgTexts(plot);
    const Gui::Test::SvgText              label = textNamed(texts, QStringLiteral("Thrust / N"));
    const Gui::Test::SvgText title = textNamed(texts, QStringLiteral("Motor thrust curves"));
    ASSERT_EQ(label.text, QStringLiteral("Thrust / N"));
    ASSERT_EQ(title.text, QStringLiteral("Motor thrust curves"));
    EXPECT_TRUE(label.rotated);
    EXPECT_FALSE(title.rotated);
    // The title starts above the plot area, the y axis' label left of it.
    EXPECT_LT(title.position.y(), plot.plotArea().top());
    EXPECT_LT(label.position.x(), plot.plotArea().left());
}

TEST_F(PlotReadbackTest, ReadsTheSubtitleAndTheSecondaryAxis)
{
    rocketplot::PlotWidget plot;
    plot.resize(kPlotWidth, kPlotHeight);
    plot.setSubtitle(rocketplot::literalText(QStringLiteral("Vertical motion vs. time")));
    const rocketplot::LineSeries* const left  = addCurve(plot, QStringLiteral("Left"), 1.0, 10.0);
    rocketplot::LineSeries* const       right = addCurve(plot, QStringLiteral("Right"), 1.0, 50.0);
    plot.yAxis2()->setLabel(rocketplot::literalText(QStringLiteral("Right axis")));
    {
        const Gui::Test::PlotReadback read = Gui::Test::readPlot(plot);
        EXPECT_EQ(read.subtitle,
                  rocketplot::literalText(QStringLiteral("Vertical motion vs. time")));
        EXPECT_FALSE(read.yAxis2Shown);
    }
    right->setYAxis(plot.yAxis2());
    right->setDashPattern({6.0, 4.0});
    right->setCapStyle(Qt::FlatCap);
    const Gui::Test::PlotReadback read = Gui::Test::readPlot(plot);
    EXPECT_TRUE(read.yAxis2Shown);
    EXPECT_EQ(read.yAxis2.label, rocketplot::literalText(QStringLiteral("Right axis")));
    EXPECT_EQ(read.yAxis2.max, plot.yAxis2()->max());
    EXPECT_EQ(Gui::Test::readSeriesLine(*left),
              (Gui::Test::SeriesLineReadback{
                  .secondaryYAxis = false, .dashPattern = {}, .capStyle = Qt::RoundCap}));
    EXPECT_EQ(Gui::Test::readSeriesLine(*right),
              (Gui::Test::SeriesLineReadback{
                  .secondaryYAxis = true, .dashPattern = {6.0, 4.0}, .capStyle = Qt::FlatCap}));
}

TEST_F(PlotReadbackTest, ReadsTheAnnotationsByKind)
{
    rocketplot::PlotWidget plot;
    plot.resize(kPlotWidth, kPlotHeight);
    static_cast<void>(addCurve(plot, QStringLiteral("Curve"), 1.0, 10.0));
    QPixmap red(16, 16);
    red.fill(Qt::red);
    const QIcon                    icon(red);
    rocketplot::EventMarker* const event =
        plot.addEvent(0.5, rocketplot::literalText(QStringLiteral("Apogee")));
    event->setColor(QColor::fromRgb(15, 120, 15));
    event->setIcon(icon);
    rocketplot::IconAnnotation* const marker = plot.addIcon(0.25, 5.0, icon);
    marker->setYAxis(plot.yAxis2());
    marker->setToolTip(QStringLiteral("<html>Apogee</html>"));
    static_cast<void>(plot.addIcon(0.0, 0.0, QIcon()));
    rocketplot::TextAnnotation* const text = plot.addText(0.01, 0.02, QStringLiteral("Abort"));
    text->setCoordinates(rocketplot::AnnotationCoordinates::PLOT_AREA);
    text->setFrameColor(QColor::fromRgb(200, 0, 0));
    rocketplot::ReferenceLine* const zero = plot.addHorizontalLine(0.0);
    zero->setLineWidth(0.5);
    static_cast<void>(plot.addVerticalSpan(0.1, 0.2));

    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(plot);
    ASSERT_EQ(read.events.size(), 1U);
    EXPECT_EQ(read.events[0].x, 0.5);
    EXPECT_EQ(read.events[0].label, rocketplot::literalText(QStringLiteral("Apogee")));
    EXPECT_EQ(read.events[0].color, QColor::fromRgb(15, 120, 15));
    EXPECT_EQ(read.events[0].icon, Gui::Test::iconImage(icon));
    ASSERT_EQ(read.icons.size(), 2U);
    EXPECT_EQ(read.icons[0].position, QPointF(0.25, 5.0));
    EXPECT_TRUE(read.icons[0].secondaryYAxis);
    EXPECT_EQ(read.icons[0].toolTip, QStringLiteral("<html>Apogee</html>"));
    EXPECT_FALSE(read.icons[0].icon.isNull());
    // An icon annotation without an icon, which draws nothing, has a null image.
    EXPECT_EQ(read.icons[1].position, QPointF(0.0, 0.0));
    EXPECT_TRUE(read.icons[1].icon.isNull());
    ASSERT_EQ(read.texts.size(), 1U);
    EXPECT_EQ(read.texts[0].text, QStringLiteral("Abort"));
    EXPECT_EQ(read.texts[0].coordinates, rocketplot::AnnotationCoordinates::PLOT_AREA);
    EXPECT_EQ(read.texts[0].position, QPointF(0.01, 0.02));
    EXPECT_EQ(read.texts[0].frameColor, QColor::fromRgb(200, 0, 0));
    ASSERT_EQ(read.lines.size(), 1U);
    EXPECT_EQ(read.lines[0].orientation, Qt::Horizontal);
    EXPECT_EQ(read.lines[0].lineWidth, 0.5);
    EXPECT_EQ(read.lines[0].lineStyle, Qt::DashLine);
    EXPECT_EQ(read.others, 1U);
}

TEST_F(PlotReadbackTest, ReadsTheLegendsEntriesWithTheirSeries)
{
    rocketplot::PlotWidget        plot;
    rocketplot::LineSeries* const first = addCurve(plot, QStringLiteral("Altitude (m)"), 1.0, 1.0);
    rocketplot::LineSeries* const second =
        addCurve(plot, QStringLiteral("Booster: Altitude (m)"), 1.0, 2.0);
    static_cast<void>(addCurve(plot, QStringLiteral("Velocity"), 1.0, 3.0));
    first->setLegendGroup(QStringLiteral("altitude"));
    second->setLegendGroup(QStringLiteral("altitude"));
    second->setVisible(false);
    const std::vector<Gui::Test::LegendEntryReadback> entries = Gui::Test::readLegend(plot);
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0], (Gui::Test::LegendEntryReadback{
                              .name    = rocketplot::literalText(QStringLiteral("Altitude (m)")),
                              .group   = QStringLiteral("altitude"),
                              .series  = {0, 1},
                              .visible = true}));
    EXPECT_EQ(entries[1].series, (std::vector<std::size_t>{2}));
    EXPECT_TRUE(entries[1].group.isEmpty());
}

TEST_F(PlotReadbackTest, MovesTheCrosshairOntoThePointNearThePointer)
{
    rocketplot::PlotWidget plot;
    plot.resize(kPlotWidth, kPlotHeight);
    static_cast<void>(addCurve(plot, QStringLiteral("Low"), 1.0, 10.0));
    static_cast<void>(addCurve(plot, QStringLiteral("High"), 2.0, 40.0));
    plot.setCrosshairEnabled(true);
    plot.setCrosshairMode(rocketplot::CrosshairMode::SNAP);
    EXPECT_EQ(Gui::Test::moveCrosshairToPoint(plot, 1, 1, QPointF(3.0, -2.0)),
              (Gui::Test::CrosshairReadback{.series = 1, .point = 1}));
    // Far from every point: on none.
    EXPECT_EQ(Gui::Test::moveCrosshairTo(plot, plot.plotArea().topLeft() + QPointF(1.0, 1.0)),
              (Gui::Test::CrosshairReadback{}));
}

TEST_F(PlotReadbackTest, ANullIconHasANullImage)
{
    EXPECT_TRUE(Gui::Test::iconImage(QIcon()).isNull());
    QPixmap blue(32, 32);
    blue.fill(Qt::blue);
    const QImage image = Gui::Test::iconImage(QIcon(blue));
    EXPECT_EQ(image.size(), QSize(16, 16));
}

// ------------------------------------------------------- Milestone 7's charts: rocketplot's kinds

/// readBars() of @p series, which must be a bar series (a test failure and nothing else).
[[nodiscard]] Gui::Test::BarsReadback barsOf(const rocketplot::Series& series)
{
    const std::optional<Gui::Test::BarsReadback> read = Gui::Test::readBars(series);
    if (!read.has_value())
    {
        ADD_FAILURE() << "not a bar series";
        return {};
    }
    return *read;
}

/// readBox() of @p series, which must be a box (a test failure and nothing else).
[[nodiscard]] Gui::Test::BoxReadback boxOf(const rocketplot::Series& series)
{
    const std::optional<Gui::Test::BoxReadback> read = Gui::Test::readBox(series);
    if (!read.has_value())
    {
        ADD_FAILURE() << "not a box";
        return {};
    }
    return *read;
}

/// readScatter() of @p series, which must be a scatter series (a test failure and nothing else).
[[nodiscard]] Gui::Test::ScatterReadback scatterOf(const rocketplot::Series& series)
{
    const std::optional<Gui::Test::ScatterReadback> read = Gui::Test::readScatter(series);
    if (!read.has_value())
    {
        ADD_FAILURE() << "not a scatter series";
        return {};
    }
    return *read;
}

TEST_F(PlotReadbackTest, ReadsTheBarsOfABarSeriesAndAHistogram)
{
    rocketplot::PlotWidget       plot;
    rocketplot::BarSeries* const bars =
        plot.addBars(std::vector{0.0, 1.0, 2.5, 3.0}, std::vector{2.0, 5.0, 1.0},
                     rocketplot::literalText(QStringLiteral("Runs")));
    bars->setFillOpacity(0.5);
    bars->setOutlineVisible(true);
    const rocketplot::HistogramSeries* const histogram =
        plot.addHistogram(std::vector{1.0, 2.0, 2.0, 3.0}, QString(), 2);

    EXPECT_EQ(Gui::Test::readBars(*bars), (Gui::Test::BarsReadback{.edges   = {0.0, 1.0, 2.5, 3.0},
                                                                   .heights = {2.0, 5.0, 1.0},
                                                                   .fillOpacity    = 0.5,
                                                                   .outlineVisible = true,
                                                                   .barGap         = 0.0,
                                                                   .histogram      = false}));
    ASSERT_TRUE(Gui::Test::readBars(*histogram).has_value());
    const Gui::Test::BarsReadback counted = barsOf(*histogram);
    EXPECT_TRUE(counted.histogram);
    EXPECT_EQ(counted.edges, (std::vector{1.0, 2.0, 3.0}));
    EXPECT_EQ(counted.heights, (std::vector{1.0, 3.0}));
    EXPECT_EQ(Gui::Test::readSeriesStyle(*bars).kind, rocketplot::SeriesKind::BARS);
    // Of another kind: none.
    const rocketplot::LineSeries* const line = addCurve(plot, QStringLiteral("Line"), 1.0, 1.0);
    EXPECT_EQ(Gui::Test::readBars(*line), std::nullopt);
    EXPECT_EQ(Gui::Test::readBox(*line), std::nullopt);
    EXPECT_EQ(Gui::Test::readScatter(*line), std::nullopt);
}

TEST_F(PlotReadbackTest, ReadsABoxLyingOnACategoryAxis)
{
    rocketplot::PlotWidget plot;
    plot.yAxis()->setScaleType(rocketplot::ScaleType::CATEGORY);
    plot.yAxis()->setCategories({QStringLiteral("Sustainer")});
    const rocketplot::BoxStatistics statistics{.lowerWhisker = 100.0,
                                               .q1           = 105.0,
                                               .median       = 110.0,
                                               .q3           = 115.0,
                                               .upperWhisker = 120.0,
                                               .mean         = std::nullopt,
                                               .outliers     = {},
                                               .farOuts      = {}};
    rocketplot::BoxSeries* const    box = plot.addBox(statistics, 0.0);
    box->setOrientation(Qt::Horizontal);
    box->setWidth(0.14);
    box->setFillOpacity(0.25);
    box->setLineWidth(1.8);
    box->setMedianColor(QColor::fromRgb(60, 60, 60));
    box->setWhiskerCapRatio(0.8);
    box->setMarker(rocketplot::Marker::NONE);

    ASSERT_TRUE(Gui::Test::readBox(*box).has_value());
    const Gui::Test::BoxReadback read = boxOf(*box);
    EXPECT_EQ(read.statistics, statistics);
    EXPECT_EQ(read.position, 0.0);
    EXPECT_EQ(read.orientation, Qt::Horizontal);
    EXPECT_EQ(read.width, 0.14);
    EXPECT_EQ(read.fillOpacity, 0.25);
    EXPECT_EQ(read.lineWidth, 1.8);
    EXPECT_TRUE(read.medianVisible);
    EXPECT_EQ(read.medianColor, QColor::fromRgb(60, 60, 60));
    EXPECT_FALSE(read.meanVisible);
    EXPECT_EQ(read.whiskerCapRatio, 0.8);
    // Its five statistics, in BoxPart's order: what the crosshair can snap to.
    EXPECT_EQ(read.parts,
              (std::vector{rocketplot::BoxPart::LOWER_WHISKER, rocketplot::BoxPart::FIRST_QUARTILE,
                           rocketplot::BoxPart::MEDIAN, rocketplot::BoxPart::THIRD_QUARTILE,
                           rocketplot::BoxPart::UPPER_WHISKER}));
    EXPECT_EQ(Gui::Test::readSeries(*box).marker, rocketplot::Marker::NONE);
    const Gui::Test::AxisScaleReadback axis = Gui::Test::readAxisScale(*plot.yAxis());
    EXPECT_EQ(axis.scaleType, rocketplot::ScaleType::CATEGORY);
    EXPECT_EQ(axis.categories, QStringList{QStringLiteral("Sustainer")});
}

TEST_F(PlotReadbackTest, ReadsTheColourValuesSizesAndFillOfAScatterSeries)
{
    rocketplot::PlotWidget           plot;
    rocketplot::ScatterSeries* const landings =
        plot.addScatter(std::vector{1.0, 2.0, 3.0}, std::vector{4.0, 5.0, 6.0});
    landings->setColorValues(std::vector{10.0, std::nan(""), 30.0});
    landings->setSizes(std::vector{5.0, 6.0, 7.0});
    landings->setMarkerFilled(false);
    landings->setZValue(1.0);
    rocketplot::ColorScale& scale = *plot.colorScale();
    scale.setGradient({{0.0, QColor(Qt::blue)}, {1.0, QColor(Qt::red)}});
    scale.setNanColor(QColor(Qt::black));
    scale.setLabel(QStringLiteral("Stability / cal"));

    ASSERT_TRUE(Gui::Test::readScatter(*landings).has_value());
    const Gui::Test::ScatterReadback read = scatterOf(*landings);
    EXPECT_EQ(read.sizes, (std::vector{5.0, 6.0, 7.0}));
    EXPECT_TRUE(read.colors.empty());
    ASSERT_EQ(read.colorValues.size(), 3U);
    EXPECT_EQ(read.colorValues.front(), 10.0);
    EXPECT_TRUE(std::isnan(read.colorValues.at(1)));
    // The ends of the scale, and NaN's colour.
    EXPECT_EQ(read.pointColors,
              (std::vector{QColor(Qt::blue), QColor(Qt::black), QColor(Qt::red)}));
    EXPECT_EQ(Gui::Test::readSeriesStyle(*landings),
              (Gui::Test::SeriesStyleReadback{
                  .kind = rocketplot::SeriesKind::SCATTER, .markerFilled = false, .zValue = 1.0}));

    const Gui::Test::ColorScaleReadback key = Gui::Test::readColorScale(plot);
    EXPECT_TRUE(key.visible);
    EXPECT_EQ(key.range, (rocketplot::Range{.min = 10.0, .max = 30.0}));
    EXPECT_TRUE(key.autoscale);
    EXPECT_EQ(key.colorMap, rocketplot::ColorMap::CUSTOM);
    EXPECT_EQ(key.gradient, (QGradientStops{{0.0, QColor(Qt::blue)}, {1.0, QColor(Qt::red)}}));
    EXPECT_EQ(key.nanColor, QColor(Qt::black));
    EXPECT_EQ(key.label, QStringLiteral("Stability / cal"));
}

TEST_F(PlotReadbackTest, ReadsTheOwnColoursOfAScatterSeriesPoints)
{
    rocketplot::PlotWidget           plot;
    rocketplot::ScatterSeries* const points =
        plot.addScatter(std::vector{1.0, 2.0}, std::vector{1.0, 2.0});
    points->setColors(std::vector{QColor(Qt::green), QColor(Qt::magenta)});
    ASSERT_TRUE(Gui::Test::readScatter(*points).has_value());
    const Gui::Test::ScatterReadback read = scatterOf(*points);
    EXPECT_TRUE(read.sizes.empty());
    EXPECT_TRUE(read.colorValues.empty());
    EXPECT_EQ(read.colors, (std::vector{QColor(Qt::green), QColor(Qt::magenta)}));
    EXPECT_EQ(read.pointColors, read.colors);
    EXPECT_FALSE(Gui::Test::readColorScale(plot).visible);
}

TEST_F(PlotReadbackTest, ReadsShadedSpansAndRectanglesBesideTheOtherAnnotations)
{
    rocketplot::PlotWidget plot;
    static_cast<void>(addCurve(plot, QStringLiteral("Curve"), 1.0, 10.0));
    rocketplot::ShadedSpan* const interval = plot.addVerticalSpan(0.2, 0.6);
    interval->setColor(QColor::fromRgb(0, 125, 90, 55));
    interval->setOpacity(1.0);
    interval->setLegendName(QStringLiteral("P5 - P95"));
    rocketplot::RectAnnotation* const domain =
        plot.addRect(QRectF(QPointF(0.8, 9.0), QPointF(0.1, 2.0)));
    domain->setColor(QColor(Qt::black));
    domain->setLineWidth(1.0);

    const std::vector<Gui::Test::ShadedSpanReadback> spans = Gui::Test::readShadedSpans(plot);
    ASSERT_EQ(spans.size(), 1U);
    EXPECT_EQ(spans[0],
              (Gui::Test::ShadedSpanReadback{.orientation = Qt::Vertical,
                                             .min         = 0.2,
                                             .max         = 0.6,
                                             .label       = QString(),
                                             .color       = QColor::fromRgb(0, 125, 90, 55),
                                             .opacity     = 1.0,
                                             .layer = rocketplot::AnnotationLayer::BELOW_SERIES,
                                             .secondaryYAxis = false,
                                             .visible        = true,
                                             .legendName     = QStringLiteral("P5 - P95")}));
    const std::vector<Gui::Test::RectReadback> rects = Gui::Test::readRects(plot);
    ASSERT_EQ(rects.size(), 1U);
    // Normalized.
    EXPECT_EQ(rects[0].rect, QRectF(QPointF(0.1, 2.0), QPointF(0.8, 9.0)));
    EXPECT_EQ(rects[0].color, QColor(Qt::black));
    EXPECT_EQ(rects[0].lineWidth, 1.0);
    EXPECT_EQ(rects[0].lineStyle, Qt::SolidLine);
    EXPECT_EQ(rects[0].fillOpacity, 0.0);
    EXPECT_TRUE(rects[0].legendName.isEmpty());
    // readAnnotations() counts them as of another kind.
    EXPECT_EQ(Gui::Test::readAnnotations(plot).others, 2U);
}

TEST_F(PlotReadbackTest, ReadsTheAnnotationsLegendNamesAndTheirEntries)
{
    rocketplot::PlotWidget plot;
    static_cast<void>(addCurve(plot, QStringLiteral("Runs"), 1.0, 10.0));
    rocketplot::ReferenceLine* const nominal = plot.addVerticalLine(0.3);
    nominal->setLegendName(QStringLiteral("Nominal"));
    static_cast<void>(plot.addHorizontalLine(0.0));
    rocketplot::ReferenceLine* const mean = plot.addVerticalLine(0.4);
    mean->setLegendName(QStringLiteral("Mean"));
    rocketplot::TextAnnotation* const optimum = plot.addText(0.5, 5.0, QStringLiteral("Optimum"));
    optimum->setOffset(QPointF(0.0, 33.0));

    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(plot);
    ASSERT_EQ(read.lines.size(), 3U);
    EXPECT_EQ(read.lines[0].legendName, QStringLiteral("Nominal"));
    EXPECT_TRUE(read.lines[1].legendName.isEmpty());
    EXPECT_EQ(read.lines[2].legendName, QStringLiteral("Mean"));
    ASSERT_EQ(read.texts.size(), 1U);
    EXPECT_EQ(read.texts[0].offset, QPointF(0.0, 33.0));
    // The series' entries, then the annotations', each with its annotation's index.
    const std::vector<Gui::Test::LegendEntryReadback> entries = Gui::Test::readLegend(plot);
    ASSERT_EQ(entries.size(), 3U);
    EXPECT_EQ(entries[0].annotation, std::nullopt);
    EXPECT_EQ(entries[1], (Gui::Test::LegendEntryReadback{.name       = QStringLiteral("Nominal"),
                                                          .group      = QString(),
                                                          .series     = {},
                                                          .visible    = true,
                                                          .annotation = std::size_t{0}}));
    EXPECT_EQ(entries[2].name, QStringLiteral("Mean"));
    EXPECT_EQ(entries[2].annotation, std::optional(std::size_t{2}));
}

TEST_F(PlotReadbackTest, ReadsAnAxisHomeRangeAndThePlotsSetup)
{
    rocketplot::PlotWidget plot;
    static_cast<void>(addCurve(plot, QStringLiteral("Curve"), 1.0, 10.0));
    plot.xAxis()->setHomeRange(rocketplot::Range{.min = -1.0, .max = 2.0});
    plot.setAspectRatio(1.0);
    plot.setSeriesDrawOrder(rocketplot::SeriesDrawOrder::REVERSE);
    plot.legend()->setAnchor(rocketplot::LegendAnchor::TOP_RIGHT);
    plot.legend()->setInteractive(false);
    plot.setCrosshairEnabled(true);
    plot.setCrosshairMode(rocketplot::CrosshairMode::SNAP);
    plot.setContextMenuPolicy(Qt::NoContextMenu);

    EXPECT_EQ(Gui::Test::readAxisScale(*plot.xAxis()),
              (Gui::Test::AxisScaleReadback{.scaleType  = rocketplot::ScaleType::LINEAR,
                                            .categories = {},
                                            .homeRange = rocketplot::Range{.min = -1.0, .max = 2.0},
                                            .numberFormat = rocketplot::NumberFormat::AUTO,
                                            .visible      = true}));
    EXPECT_EQ(Gui::Test::readAxisScale(*plot.yAxis()).homeRange, std::nullopt);
    // The secondary axis, unused: not drawn.
    EXPECT_FALSE(Gui::Test::readAxisScale(*plot.yAxis2()).visible);
    EXPECT_EQ(
        Gui::Test::readPlotSetup(plot),
        (Gui::Test::PlotSetupReadback{.aspectRatio         = 1.0,
                                      .seriesDrawOrder     = rocketplot::SeriesDrawOrder::REVERSE,
                                      .legendVisible       = plot.legend()->isVisible(),
                                      .legendAnchor        = rocketplot::LegendAnchor::TOP_RIGHT,
                                      .legendInteractive   = false,
                                      .legendValuesVisible = plot.legend()->areValuesVisible(),
                                      .crosshairEnabled    = true,
                                      .crosshairMode       = rocketplot::CrosshairMode::SNAP,
                                      .contextMenuPolicy   = Qt::NoContextMenu}));
}

}  // namespace

}  // namespace QtRocket::Gui
