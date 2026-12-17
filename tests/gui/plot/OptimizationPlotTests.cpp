#include "QtRocket/gui/plot/OptimizationPlot.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QCoreApplication>
#include <QGradientStops>
#include <QList>
#include <QPoint>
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
#include <rocketplot/Legend.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/ReferenceLine.h>
#include <rocketplot/Series.h>
#include <rocketplot/TextAnnotation.h>
#include <rocketplot/Theme.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/gui/util/OptimizationText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/plot/OptimizationPlotModel.h"
#include "QtRocket/unit/UnitGroup.h"
#include "ScopedApplicationPalette.h"
#include "TestGuiServices.h"
#include "plot/OptimizationPlotTestSupport.h"
#include "plot/PlotReadback.h"

// The optimization plot (OpenRocket's OptimizationPlotDialog's chart, swing
// gui/dialogs/optimization) over the probe optimization-plot's evaluation histories: what the
// core's OptimizationPlotModel computes (tests/core/plot, which compares it with OpenRocket's own
// plots) drawn on a rocketplot plot, read back without pixels (PlotReadback.h).

namespace QtRocket::Gui
{

namespace
{

using OptimizationPlotTest = Gui::Test::GuiTest;
using Palette              = Gui::Test::ScopedApplicationPalette;

constexpr int kPlotWidth  = 800;
constexpr int kPlotHeight = 600;

/// What a readout hook was given: each text.
struct OptimizationReadoutTexts
{
    void operator()(const QPoint& /*position*/, const QString& text) const
    {
        texts->push_back(text);
    }

    std::shared_ptr<std::vector<QString>> texts = std::make_shared<std::vector<QString>>();
};

/// The probe's case "1d-sorted-tooltips": the nose cone's length in [5, 15] cm, the apogee in m,
/// the path ending at (11.18034 cm, 115.5 m).
[[nodiscard]] OptimizationPlotModel resultModel()
{
    const std::unique_ptr<QtRocket::Test::OptimizationPlotDesign> design =
        QtRocket::Test::makeOptimizationPlotDesign();
    const std::vector<FunctionEvaluationData> history =
        QtRocket::Test::optimizationPlotGoldenSectionHistory();
    const std::vector<OptimizationPoint> path{history[0].point, history[2].point, history[3].point};
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        QtRocket::Test::optimizationPlotNoseLength(*design, 0.05, 0.15)};
    const MaximumAltitudeParameter apogee;
    return {path,
            history,
            modifiers,
            apogee,
            QtRocket::Test::optimizationPlotUnit(UnitGroupId::DISTANCE, "m"),
            design->rocket,
            OptimizationPlot::translator()};
}

/// A 2D model of the nose cone's and the body tube's lengths in [5, 15] and [20, 40] cm, the
/// relative stability in calibers, of @p path and @p history.
[[nodiscard]] OptimizationPlotModel pathModel(std::span<const OptimizationPoint>      path,
                                              std::span<const FunctionEvaluationData> history)
{
    const std::unique_ptr<QtRocket::Test::OptimizationPlotDesign> design =
        QtRocket::Test::makeOptimizationPlotDesign();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers{
        QtRocket::Test::optimizationPlotNoseLength(*design, 0.05, 0.15),
        QtRocket::Test::optimizationPlotTubeLength(*design, 0.2, 0.4)};
    const StabilityParameter stability(false, 0.3);
    return {path,
            history,
            modifiers,
            stability,
            unitGroup(UnitGroupId::STABILITY_CALIBERS).getDefaultUnit(),
            design->rocket,
            OptimizationPlot::translator()};
}

/// The probe's case "2d-path": the path through four of the six evaluations, ending at (12.5 cm,
/// 35 cm).
[[nodiscard]] OptimizationPlotModel twoDimensionalModel()
{
    const std::vector<FunctionEvaluationData> history =
        QtRocket::Test::optimizationPlotTwoDimensionalHistory();
    const std::vector<OptimizationPoint> path{history[0].point, history[1].point, history[4].point,
                                              history[5].point};
    return pathModel(path, history);
}

/// A plot of @p model over the test's services, at the plot's size.
class OptimizationPlotUnderTest
{
public:
    explicit OptimizationPlotUnderTest(OptimizationPlotModel model)
      : m_plot(m_services.services(), std::move(model))
    {
        m_plot.resize(kPlotWidth, kPlotHeight);
        m_plot.setReadoutHook(m_readout);
    }

    [[nodiscard]] const OptimizationPlot& plot() const noexcept { return m_plot; }
    [[nodiscard]] rocketplot::PlotWidget& widget() const noexcept { return m_plot.plotWidget(); }
    [[nodiscard]] const OptimizationReadoutTexts& readout() const noexcept { return m_readout; }

private:
    Gui::Test::TestGuiServices m_services;
    OptimizationReadoutTexts   m_readout;
    OptimizationPlot           m_plot;
};

/// @p model's points' coordinates.
[[nodiscard]] std::pair<std::vector<double>, std::vector<double>> pointCoordinates(
    const OptimizationPlotModel& model)
{
    std::vector<double> x;
    std::vector<double> y;
    for (const OptimizationPlotModel::Point& point : model.getPoints())
    {
        x.push_back(point.x);
        y.push_back(point.y);
    }
    return {std::move(x), std::move(y)};
}

/// Whether @p actual holds @p expected, NaN for NaN.
[[nodiscard]] testing::AssertionResult sameValues(const std::vector<double>& expected,
                                                  const std::vector<double>& actual)
{
    if (expected.size() != actual.size())
    {
        return testing::AssertionFailure() << actual.size() << " values";
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        if (expected[i] != actual[i] && !(std::isnan(expected[i]) && std::isnan(actual[i])))
        {
            return testing::AssertionFailure() << "value " << i << ": " << actual[i];
        }
    }
    return testing::AssertionSuccess();
}

/// The points of the evaluations of @p plot (its second series), with a failure when it has none.
[[nodiscard]] Gui::Test::ScatterReadback evaluationsScatterOf(const rocketplot::PlotWidget& plot)
{
    std::optional<Gui::Test::ScatterReadback> scatter =
        plot.series().size() < 2 ? std::nullopt : Gui::Test::readScatter(*plot.series().at(1));
    if (!scatter.has_value())
    {
        ADD_FAILURE() << "no scatter series of the evaluations";
        return {};
    }
    return std::move(*scatter);
}

/// The colour the evaluation @p index of @p plot is drawn in; an invalid colour, with a failure,
/// when there is no such evaluation.
[[nodiscard]] QColor evaluationColorAt(const rocketplot::PlotWidget& plot, std::size_t index)
{
    const Gui::Test::ScatterReadback scatter = evaluationsScatterOf(plot);
    if (index >= scatter.pointColors.size())
    {
        ADD_FAILURE() << "no evaluation " << index;
        return {};
    }
    return scatter.pointColors[index];
}

/// A limit's line at @p x in @p color, as the plot draws it.
[[nodiscard]] Gui::Test::ReferenceLineReadback limitLine(double x, const QColor& color)
{
    return {.orientation    = Qt::Vertical,
            .value          = x,
            .label          = {},
            .color          = color,
            .lineWidth      = 1.0,
            .lineStyle      = Qt::SolidLine,
            .secondaryYAxis = false,
            .visible        = true};
}

/// The first annotation of type @p T of @p plot; null when it has none.
template <class T>
[[nodiscard]] T* firstAnnotationOf(const rocketplot::PlotWidget& plot)
{
    for (rocketplot::Annotation* const annotation : plot.annotations())
    {
        if (auto* const found = qobject_cast<T*>(annotation); found != nullptr)
        {
            return found;
        }
    }
    return nullptr;
}

/// Whether the optimum's pointer of @p plot is "Optimum" at (@p x, @p y), its label
/// kOptimumLabelDistance pixels away at @p angle, its corner @p alignment there, with an arrow and
/// no box.
[[nodiscard]] testing::AssertionResult optimumPointerAt(const rocketplot::PlotWidget& plot,
                                                        double x, double y, double angle,
                                                        Qt::Alignment alignment)
{
    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(plot);
    if (read.texts.size() != 1)
    {
        return testing::AssertionFailure() << read.texts.size() << " texts";
    }
    const Gui::Test::TextReadback& text     = read.texts.front();
    const double                   distance = OptimizationPlotModel::kOptimumLabelDistance;
    const auto* const              pointer  = firstAnnotationOf<rocketplot::TextAnnotation>(plot);
    if (pointer == nullptr || text.text != rocketplot::literalText(QStringLiteral("Optimum")) ||
        text.position != QPointF(x, y) || text.alignment != alignment || !text.arrowVisible ||
        std::abs(text.offset.x() - (distance * std::cos(angle))) > 1e-12 ||
        std::abs(text.offset.y() - (distance * std::sin(angle))) > 1e-12 ||
        pointer->isBackgroundVisible())
    {
        return testing::AssertionFailure()
               << "the pointer \"" << QtStrings::toUtf8(text.text) << "\" at (" << text.position.x()
               << ", " << text.position.y() << "), offset (" << text.offset.x() << ", "
               << text.offset.y() << ")";
    }
    return testing::AssertionSuccess();
}

// ------------------------------------------------------------------------------------- 1D

TEST_F(OptimizationPlotTest, TheResultIsARedLineThroughHollowSquares)
{
    const OptimizationPlotUnderTest test(resultModel());
    ASSERT_EQ(test.widget().series().size(), 1);
    const rocketplot::Series& series = *test.widget().series().at(0);
    auto [x, y]                      = pointCoordinates(test.plot().model());
    const Gui::Test::SeriesReadback expected{
        .name                 = rocketplot::literalText(QStringLiteral("Optimization result")),
        .legendGroup          = {},
        .visible              = true,
        .color                = QColor(220, 0, 0),
        .marker               = rocketplot::Marker::SQUARE,
        .markerSize           = 6.0 / DataPlot::kRocketplotSquareScale,
        .markerRingWidth      = 0.0,
        .lineWidth            = 1.0,
        .markersAlwaysVisible = true,
        .x                    = std::move(x),
        .y                    = std::move(y)};
    EXPECT_EQ(Gui::Test::readSeries(series), expected);
    EXPECT_EQ(Gui::Test::readSeriesStyle(series),
              (Gui::Test::SeriesStyleReadback{
                  .kind = rocketplot::SeriesKind::LINE, .markerFilled = false, .zValue = 0.0}));
    EXPECT_EQ(test.plot().pointSeries(), &series);
    EXPECT_EQ(test.plot().evaluationSeries(), nullptr);
}

TEST_F(OptimizationPlotTest, TitleLabelsAndRangesAreTheModels)
{
    const OptimizationPlotUnderTest test(resultModel());
    const Gui::Test::PlotReadback   read = Gui::Test::readPlot(test.widget());
    EXPECT_EQ(read.title, rocketplot::literalText(QStringLiteral("Optimization result")));
    EXPECT_EQ(read.xAxis.label, rocketplot::literalText(QStringLiteral("Nose cone: Length / cm")));
    EXPECT_EQ(read.yAxis.label, rocketplot::literalText(QStringLiteral("Apogee altitude / m")));
    EXPECT_TRUE(read.xAxis.gridVisible);
    EXPECT_TRUE(read.yAxis.gridVisible);
    EXPECT_EQ(read.xAxis.autoscaleMargin, 0.0);
    EXPECT_EQ(read.yAxis.autoscaleMargin, 0.0);
    // JFreeChart's ranges: the limits, and [0, 126] for apogees of 90 to 120 m.
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().xAxis()).homeRange,
              (rocketplot::Range{.min = 5.0, .max = 15.0}));
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().yAxis()).homeRange,
              (rocketplot::Range{.min = 0.0, .max = 126.0}));
    EXPECT_EQ(read.xAxis.min, 5.0);
    EXPECT_EQ(read.xAxis.max, 15.0);
}

TEST_F(OptimizationPlotTest, TheLimitsAreBlackVerticalLinesOverTheResult)
{
    const OptimizationPlotUnderTest      test(resultModel());
    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(test.widget());
    ASSERT_EQ(read.lines.size(), 2U);
    EXPECT_EQ(read.lines[0], limitLine(5.0, QColor(Qt::black)));
    EXPECT_EQ(read.lines[1], limitLine(15.0, QColor(Qt::black)));
    const auto* const line = firstAnnotationOf<rocketplot::ReferenceLine>(test.widget());
    ASSERT_NE(line, nullptr);
    EXPECT_EQ(line->layer(), rocketplot::AnnotationLayer::ABOVE_SERIES);
    EXPECT_TRUE(Gui::Test::readRects(test.widget()).empty());
}

TEST_F(OptimizationPlotTest, TheOptimumIsLabelledBelowItsPoint)
{
    const OptimizationPlotUnderTest test(resultModel());
    EXPECT_TRUE(optimumPointerAt(test.widget(), 11.18034, 115.5, std::numbers::pi / 2.0,
                                 Qt::AlignLeft | Qt::AlignTop));
}

TEST_F(OptimizationPlotTest, OneModifierHasNoLegendNorColourScale)
{
    const OptimizationPlotUnderTest    test(resultModel());
    const Gui::Test::PlotSetupReadback setup = Gui::Test::readPlotSetup(test.widget());
    EXPECT_FALSE(setup.legendVisible);
    EXPECT_FALSE(Gui::Test::readColorScale(test.widget()).visible);
}

TEST_F(OptimizationPlotTest, TheGesturesAndTheReadoutAreAChartPanels)
{
    const OptimizationPlotUnderTest    test(resultModel());
    const Gui::Test::PlotSetupReadback setup = Gui::Test::readPlotSetup(test.widget());
    EXPECT_EQ(test.widget().inputBindings(), PlotInputBindings::chartPanel());
    EXPECT_TRUE(setup.crosshairEnabled);
    EXPECT_EQ(setup.crosshairMode, rocketplot::CrosshairMode::SNAP);
    EXPECT_EQ(setup.seriesDrawOrder, rocketplot::SeriesDrawOrder::REVERSE);
    EXPECT_EQ(setup.contextMenuPolicy, Qt::DefaultContextMenu);
    EXPECT_EQ(test.plot().objectName(), QStringLiteral("chart"));
    EXPECT_EQ(test.widget().objectName(), QStringLiteral("plot"));
    EXPECT_EQ(test.plot().sizeHint(), QSize(1024, 768));
}

// OpenRocket bug 166: Java's point (8.82 cm, 110 m) reads "Apogee altitude: 120 m" and
// "Stability: 2.25 cal", the tool tip of the evaluation at 15 cm.
TEST_F(OptimizationPlotTest, TheReadoutShowsEachPointsOwnToolTip)
{
    const OptimizationPlotUnderTest    test(resultModel());
    const Gui::Test::CrosshairReadback crosshair =
        Gui::Test::moveCrosshairToPoint(test.widget(), 0, 1, QPointF(2.0, 1.0));
    EXPECT_EQ(crosshair, (Gui::Test::CrosshairReadback{.series = 0, .point = 1}));
    const QString expected = QStringLiteral("<html>Apogee altitude: 110 m<br>Stability: 1.5 cal");
    EXPECT_EQ(test.plot().readout(), expected);
    ASSERT_FALSE(test.readout().texts->empty());
    EXPECT_EQ(test.readout().texts->back(), expected);
    static_cast<void>(Gui::Test::moveCrosshairToPoint(test.widget(), 0, 4));
    EXPECT_EQ(test.plot().readout(),
              QStringLiteral("<html>Apogee altitude: 120 m<br>Stability: 2.25 cal"));
}

// ------------------------------------------------------------------------------------- 2D

TEST_F(OptimizationPlotTest, ThePathIsDrawnOverTheEvaluationsAndListedFirst)
{
    const OptimizationPlotUnderTest test(twoDimensionalModel());
    ASSERT_EQ(test.widget().series().size(), 2);
    const rocketplot::Series& path        = *test.widget().series().at(0);
    const rocketplot::Series& evaluations = *test.widget().series().at(1);
    EXPECT_EQ(test.plot().pointSeries(), &path);
    EXPECT_EQ(test.plot().evaluationSeries(), &evaluations);

    auto [x, y] = pointCoordinates(test.plot().model());
    const Gui::Test::SeriesReadback expectedPath{
        .name                 = rocketplot::literalText(QStringLiteral("Optimization path")),
        .legendGroup          = {},
        .visible              = true,
        .color                = QColor(220, 0, 0),
        .marker               = rocketplot::Marker::CIRCLE,
        .markerSize           = 10.0,
        .markerRingWidth      = 0.0,
        .lineWidth            = 1.0,
        .markersAlwaysVisible = true,
        .x                    = std::move(x),
        .y                    = std::move(y)};
    EXPECT_EQ(Gui::Test::readSeries(path), expectedPath);
    EXPECT_FALSE(Gui::Test::readSeriesStyle(path).markerFilled);

    const Gui::Test::SeriesReadback read = Gui::Test::readSeries(evaluations);
    EXPECT_EQ(read.name, rocketplot::literalText(QStringLiteral("Evaluations")));
    EXPECT_EQ(read.color, QColor(0xff, 0x55, 0x55));
    EXPECT_EQ(read.marker, rocketplot::Marker::CIRCLE);
    EXPECT_EQ(read.markerSize, 10.0);
    EXPECT_EQ(read.markerRingWidth, 0.0);
    EXPECT_EQ(read.x, (std::vector<double>{10.0, 15.0, 10.0, 5.0, 15.0, 12.5}));
    EXPECT_EQ(read.y, (std::vector<double>{30.0, 30.0, 40.0, 30.0, 40.0, 35.0}));
    const Gui::Test::SeriesStyleReadback style = Gui::Test::readSeriesStyle(evaluations);
    EXPECT_EQ(style.kind, rocketplot::SeriesKind::SCATTER);
    EXPECT_TRUE(style.markerFilled);

    const Gui::Test::PlotSetupReadback setup = Gui::Test::readPlotSetup(test.widget());
    EXPECT_EQ(setup.seriesDrawOrder, rocketplot::SeriesDrawOrder::REVERSE);
    EXPECT_TRUE(setup.legendVisible);
    EXPECT_EQ(setup.legendAnchor, rocketplot::LegendAnchor::OUTSIDE_BOTTOM);
    EXPECT_FALSE(setup.legendValuesVisible);
    EXPECT_EQ(Gui::Test::seriesNames(test.widget()),
              (QStringList{rocketplot::literalText(QStringLiteral("Optimization path")),
                           rocketplot::literalText(QStringLiteral("Evaluations"))}));
}

TEST_F(OptimizationPlotTest, TheEvaluationsAreColouredByValueFromBlueToRed)
{
    const OptimizationPlotUnderTest test(twoDimensionalModel());
    EXPECT_TRUE(sameValues({1.5, 2.0, 2.5, std::numeric_limits<double>::quiet_NaN(), 3.0, 2.25},
                           evaluationsScatterOf(test.widget()).colorValues));
    // The ends and the NaN as GradientScale gives them; the values between, rocketplot's
    // interpolation of the gradient.
    EXPECT_EQ(evaluationColorAt(test.widget(), 0), QColor(0, 0, 255));
    EXPECT_EQ(evaluationColorAt(test.widget(), 3), QColor(Qt::black));
    EXPECT_EQ(evaluationColorAt(test.widget(), 4), QColor(255, 0, 0));

    const Gui::Test::ColorScaleReadback scale = Gui::Test::readColorScale(test.widget());
    EXPECT_TRUE(scale.visible);
    EXPECT_EQ(scale.range, (rocketplot::Range{.min = 1.5, .max = 3.0}));
    EXPECT_FALSE(scale.autoscale);
    EXPECT_EQ(scale.colorMap, rocketplot::ColorMap::CUSTOM);
    EXPECT_EQ(scale.gradient, (QGradientStops{{0.0, QColor(0, 0, 255)}, {1.0, QColor(255, 0, 0)}}));
    EXPECT_EQ(scale.nanColor, QColor(Qt::black));
    EXPECT_EQ(scale.label, rocketplot::literalText(QStringLiteral("Stability (cal) / cal")));
}

TEST_F(OptimizationPlotTest, TheDomainIsABlackRectangleAndTheAxesShowIt)
{
    const OptimizationPlotUnderTest            test(twoDimensionalModel());
    const std::vector<Gui::Test::RectReadback> rects = Gui::Test::readRects(test.widget());
    ASSERT_EQ(rects.size(), 1U);
    const Gui::Test::RectReadback expected{.rect  = QRectF(QPointF(5.0, 20.0), QPointF(15.0, 40.0)),
                                           .label = {},
                                           .color = QColor(Qt::black),
                                           .lineWidth   = 1.0,
                                           .lineStyle   = Qt::SolidLine,
                                           .fillOpacity = 0.0,
                                           .layer       = rocketplot::AnnotationLayer::ABOVE_SERIES,
                                           .secondaryYAxis = false,
                                           .visible        = true};
    EXPECT_EQ(rects.front(), expected);
    EXPECT_TRUE(Gui::Test::readAnnotations(test.widget()).lines.empty());
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().xAxis()).homeRange,
              (rocketplot::Range{.min = 5.0, .max = 15.0}));
    EXPECT_EQ(Gui::Test::readAxisScale(*test.widget().yAxis()).homeRange,
              (rocketplot::Range{.min = 20.0, .max = 40.0}));
    const Gui::Test::PlotReadback read = Gui::Test::readPlot(test.widget());
    EXPECT_EQ(read.title, rocketplot::literalText(QStringLiteral("Optimization path")));
    EXPECT_EQ(read.yAxis.label, rocketplot::literalText(QStringLiteral("Body tube: Length / cm")));
}

TEST_F(OptimizationPlotTest, TheOptimumIsLabelledUpAndRightOfThePathsEnd)
{
    const OptimizationPlotUnderTest test(twoDimensionalModel());
    EXPECT_TRUE(optimumPointerAt(test.widget(), 12.5, 35.0, -std::numbers::pi / 5.0,
                                 Qt::AlignLeft | Qt::AlignBottom));
}

TEST_F(OptimizationPlotTest, TheReadoutShowsThePathsAndTheEvaluationsToolTips)
{
    const OptimizationPlotUnderTest test(twoDimensionalModel());
    // The path's second point lies on an evaluation; the path is drawn and found over it.
    EXPECT_EQ(Gui::Test::moveCrosshairToPoint(test.widget(), 0, 1),
              (Gui::Test::CrosshairReadback{.series = 0, .point = 1}));
    EXPECT_EQ(test.plot().readout(),
              QStringLiteral("<html>Stability (cal): 2 cal<br>Stability: 2 cal"));
    // The evaluation outside the domain: no point of the path there.
    const Gui::Test::CrosshairReadback outside =
        Gui::Test::moveCrosshairToPoint(test.widget(), 1, 3);
    EXPECT_EQ(outside, (Gui::Test::CrosshairReadback{.series = 1, .point = 3}));
    EXPECT_EQ(test.plot().readout(), QStringLiteral("<html>Stability: 0.5 cal"));
}

// OpenRocket bug 169: a path none of whose points was evaluated makes OpenRocket's plot fail; here
// the plot shows the evaluations, an empty path and no optimum.
TEST_F(OptimizationPlotTest, APathWithoutAnEvaluatedPointIsPlottedWithoutAnOptimum)
{
    const std::vector<FunctionEvaluationData> all =
        QtRocket::Test::optimizationPlotTwoDimensionalHistory();
    const std::vector<FunctionEvaluationData> history{all[0], all[1], all[2]};
    const std::vector<OptimizationPoint>      path{OptimizationPoint{-0.5, 1.5},
                                                   OptimizationPoint{-0.25, 1.25}};
    const OptimizationPlotUnderTest           test(pathModel(path, history));
    ASSERT_EQ(test.widget().series().size(), 2);
    EXPECT_EQ(test.widget().series().at(0)->size(), 0U);
    EXPECT_EQ(test.widget().series().at(1)->size(), 3U);
    EXPECT_TRUE(Gui::Test::readAnnotations(test.widget()).texts.empty());
    EXPECT_EQ(Gui::Test::readRects(test.widget()).size(), 1U);
}

TEST_F(OptimizationPlotTest, ValuesWithinTheSingularWidthGiveTheScaleZeroToOne)
{
    constexpr UnitGroupId                     kCalibers = UnitGroupId::STABILITY_CALIBERS;
    const std::vector<FunctionEvaluationData> history{
        QtRocket::Test::optimizationPlotEvaluation2D(0.5, 0.5, 0.10, 0.30, 1.5, 1.5, kCalibers),
        QtRocket::Test::optimizationPlotEvaluation2D(1.0, 0.5, 0.15, 0.30, 1.50001, 1.5,
                                                     kCalibers)};
    const std::vector<OptimizationPoint> path{history[0].point};
    const OptimizationPlotUnderTest      test(pathModel(path, history));
    EXPECT_EQ(Gui::Test::readColorScale(test.widget()).range,
              (rocketplot::Range{.min = 0.0, .max = 1.0}));
    EXPECT_EQ(evaluationColorAt(test.widget(), 0), QColor(255, 0, 0));
}

// ------------------------------------------------------------------------------------- theme

TEST_F(OptimizationPlotTest, TheForegroundIsBlackOnALightPlotAndTheTextColourOnADarkOne)
{
    EXPECT_EQ(OptimizationPlot::foregroundColor(rocketplot::Theme::light()), QColor(Qt::black));
    EXPECT_EQ(OptimizationPlot::foregroundColor(rocketplot::Theme::dark()),
              rocketplot::Theme::dark().text);
}

TEST_F(OptimizationPlotTest, ADarkPaletteGivesTheLinesTheRectangleAndNaNTheTextColour)
{
    const OptimizationPlotUnderTest result(resultModel());
    const OptimizationPlotUnderTest path(twoDimensionalModel());
    {
        const Palette dark(Palette::dark());
        QCoreApplication::sendPostedEvents();
        const QColor resultText = result.widget().theme().text;
        ASSERT_EQ(OptimizationPlot::foregroundColor(result.widget().theme()), resultText);
        const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(result.widget());
        ASSERT_EQ(read.lines.size(), 2U);
        EXPECT_EQ(read.lines[0], limitLine(5.0, resultText));
        EXPECT_EQ(read.lines[1], limitLine(15.0, resultText));
        const QColor pathText = path.widget().theme().text;
        EXPECT_EQ(Gui::Test::readRects(path.widget()).front().color, pathText);
        EXPECT_EQ(Gui::Test::readColorScale(path.widget()).nanColor, pathText);
    }
    QCoreApplication::sendPostedEvents();
    EXPECT_EQ(Gui::Test::readRects(path.widget()).front().color, QColor(Qt::black));
}

// ------------------------------------------------------------------------------------- texts

TEST_F(OptimizationPlotTest, TheTranslatorGivesThePlotsTextsAndTheOptimizersNames)
{
    const OptimizationPlotModel::Translator translate = OptimizationPlot::translator();
    using Model                                       = OptimizationPlotModel;
    EXPECT_EQ(translate(Model::kPlot1DTitleKey, "x"), "Optimization result");
    EXPECT_EQ(translate(Model::kPlot1DSeriesKey, "x"), "Optimization result");
    EXPECT_EQ(translate(Model::kPlot2DTitleKey, "x"), "Optimization path");
    EXPECT_EQ(translate(Model::kPlot2DPathKey, "x"), "Optimization path");
    EXPECT_EQ(translate(Model::kPlot2DEvaluationsKey, "x"), "Evaluations");
    EXPECT_EQ(translate(Model::kStabilityKey, "x"), "Stability:");
    EXPECT_EQ(translate(Model::kOptimumKey, "x"), "Optimum");
    // The modifiers' and parameters' names: OptimizationText's.
    EXPECT_EQ(OptimizationPlot::text("optimization.modifier.nosecone.length", "x"),
              OptimizationText::text("optimization.modifier.nosecone.length", "x"));
    EXPECT_EQ(OptimizationPlot::text("MaximumAltitudeParameter.name", "x"),
              QStringLiteral("Apogee altitude"));
    EXPECT_EQ(OptimizationPlot::text("No.such.key", "As it is"), QStringLiteral("As it is"));
}

}  // namespace

}  // namespace QtRocket::Gui
