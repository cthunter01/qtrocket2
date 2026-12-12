#include "QtRocket/gui/plot/CAPlot.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QList>
#include <QPoint>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QTest>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include <gtest/gtest.h>
#include <rocketplot/Axis.h>
#include <rocketplot/Legend.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/Series.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotColors.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Uuid.h"
#include "TestGuiServices.h"
#include "plot/CAPlotTestSupport.h"
#include "plot/PlotReadback.h"

// The component analysis plot (OpenRocket's CAPlot and Plot, swing gui/dialogs/componentanalysis
// and gui/plot) over a hand-made sweep: what the core's CAPlotModel computes (tests/core/plot)
// drawn on a rocketplot plot, read back without pixels (PlotReadback.h). The comparisons with
// OpenRocket's own plots of the examples are in ca_plot_chart_golden_tests.cpp.

namespace QtRocket::Gui
{

namespace
{

using CAPlotTest = Gui::Test::GuiTest;

constexpr int kPlotWidth  = 800;
constexpr int kPlotHeight = 600;

/// The zero-width space, the symbol of the units of the groups NONE and COEFFICIENT.
constexpr std::string_view kZwsp = "\xE2\x80\x8B";

[[nodiscard]] const CADataType& caType(CADataTypeId id)
{
    return CADataType::get(id);
}

[[nodiscard]] const CADomainDataType& machDomain()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

using SweptDesign = Gui::Test::CASweptDesign;

[[nodiscard]] CAPlotConfiguration threeRows(const SweptDesign& design)
{
    return Gui::Test::caThreeRows(design);
}

[[nodiscard]] CAPlotModel threeRowsModel(const SweptDesign& design)
{
    return Gui::Test::caThreeRowsModel(design);
}

/// What a readout hook was given: each text.
struct ReadoutTexts
{
    void operator()(const QPoint& /*position*/, const QString& text) const
    {
        texts->push_back(text);
    }

    std::shared_ptr<std::vector<QString>> texts = std::make_shared<std::vector<QString>>();
};

/// A plot of @p model over the test's services, at the plot's size.
class PlotUnderTest
{
public:
    explicit PlotUnderTest(CAPlotModel model, bool showPoints = false)
      : m_plot(m_services.services(), std::move(model), showPoints)
    {
        m_plot.resize(kPlotWidth, kPlotHeight);
        m_plot.setReadoutHook(m_readout);
    }

    [[nodiscard]] CAPlot&                 plot() noexcept { return m_plot; }
    [[nodiscard]] rocketplot::PlotWidget& widget() const noexcept { return m_plot.plotWidget(); }
    [[nodiscard]] const ReadoutTexts&     readout() const noexcept { return m_readout; }

private:
    Gui::Test::TestGuiServices m_services;
    ReadoutTexts               m_readout;
    CAPlot                     m_plot;
};

/// @p names as given to rocketplot (rocketplot::literalText()).
[[nodiscard]] QStringList literalTexts(const std::vector<std::string>& names)
{
    QStringList given;
    for (const std::string& name : names)
    {
        given.append(rocketplot::literalText(QtStrings::fromUtf8(name)));
    }
    return given;
}

/// The legend group of each series of @p plot.
[[nodiscard]] QStringList legendGroups(const rocketplot::PlotWidget& plot)
{
    QStringList groups;
    for (const Gui::Test::SeriesReadback& series : Gui::Test::readAllSeries(plot))
    {
        groups.append(series.legendGroup);
    }
    return groups;
}

/// Whether each series of @p plot is drawn against the right axis.
[[nodiscard]] std::vector<bool> onTheRightAxis(const rocketplot::PlotWidget& plot)
{
    std::vector<bool>                secondary;
    const QList<rocketplot::Series*> all = plot.series();
    for (const rocketplot::Series* const series : all)
    {
        secondary.push_back(series->isOnSecondaryYAxis());
    }
    return secondary;
}

/// The colour of each series of @p plot.
[[nodiscard]] std::vector<QColor> colorsOf(const rocketplot::PlotWidget& plot)
{
    std::vector<QColor> colors;
    for (const Gui::Test::SeriesReadback& series : Gui::Test::readAllSeries(plot))
    {
        colors.push_back(series.color);
    }
    return colors;
}

/// The marker of each series of @p plot.
[[nodiscard]] std::vector<rocketplot::Marker> markersOf(const rocketplot::PlotWidget& plot)
{
    std::vector<rocketplot::Marker> markers;
    for (const Gui::Test::SeriesReadback& series : Gui::Test::readAllSeries(plot))
    {
        markers.push_back(series.marker);
    }
    return markers;
}

/// Whether each series of @p plot is visible.
[[nodiscard]] std::vector<bool> visibilityOf(const rocketplot::PlotWidget& plot)
{
    std::vector<bool> visible;
    for (const Gui::Test::SeriesReadback& series : Gui::Test::readAllSeries(plot))
    {
        visible.push_back(series.visible);
    }
    return visible;
}

/// Whether @p axis shows @p range as its home range, to the last bit.
[[nodiscard]] bool showsHomeRange(const rocketplot::Axis& axis, const CAPlotModel::Range& range)
{
    const std::optional<rocketplot::Range> home = axis.homeRange();
    return home.has_value() && home->min == range.min && home->max == range.max &&
           axis.min() == range.min && axis.max() == range.max;
}

/// @p axis' home range; NaNs with a test failure when it has none.
[[nodiscard]] rocketplot::Range homeRangeOf(const rocketplot::Axis& axis)
{
    const std::optional<rocketplot::Range> home = axis.homeRange();
    if (!home.has_value())
    {
        ADD_FAILURE() << "the axis has no home range";
        return {.min = std::numeric_limits<double>::quiet_NaN(),
                .max = std::numeric_limits<double>::quiet_NaN()};
    }
    return *home;
}

/// JFreeChart's ValueMarker(0) along @p orientation: Color.GRAY, a 0.5 pixel stroke, alpha 0.8.
[[nodiscard]] Gui::Test::ReferenceLineReadback zeroLine(Qt::Orientation orientation)
{
    QColor gray = QColor::fromRgb(128, 128, 128);
    gray.setAlphaF(0.8F);
    return {.orientation    = orientation,
            .value          = 0.0,
            .label          = {},
            .color          = gray,
            .lineWidth      = 0.5,
            .lineStyle      = Qt::SolidLine,
            .secondaryYAxis = false,
            .visible        = true};
}

/// Clicks the legend entry @p entry of @p plot where it was drawn.
void clickLegendEntry(rocketplot::PlotWidget& plot, qsizetype entry)
{
    static_cast<void>(plot.grab());
    const QList<rocketplot::Legend::Entry> entries = plot.legend()->entries();
    if (entry >= entries.size() || !entries.at(entry).isShown())
    {
        ADD_FAILURE() << "the legend shows no entry " << entry;
        return;
    }
    QTest::mouseClick(&plot, Qt::LeftButton, Qt::NoModifier,
                      entries.at(entry).rect.center().toPoint());
}

/// SimulationChartTest's analysis: the total CD of @p first and @p second at Mach 0.1 and 0.2
/// (its addAnalysisPoint()).
[[nodiscard]] CADataBranch twoComponentsSweep(const Uuid& first, const Uuid& second)
{
    CADataBranch branch("Analysis", {machDomain(), caType(CADataTypeId::TOTAL_CD)});
    for (const std::array<double, 3>& point :
         {std::array{0.1, 0.2, 0.3}, std::array{0.2, 0.25, 0.35}})
    {
        branch.addPoint();
        branch.setDomainValue(machDomain(), point[0]);
        branch.setValue(caType(CADataTypeId::TOTAL_CD), first, point[1]);
        branch.setValue(caType(CADataTypeId::TOTAL_CD), second, point[2]);
    }
    return branch;
}

// ---------------------------------------------------------------------------------- titles, axes

TEST_F(CAPlotTest, TitlesAndLabelsAreTheModels)
{
    const SweptDesign   design;
    CAPlotConfiguration configuration = threeRows(design);
    configuration.setName(std::string(CAPlotConfiguration::kTotalCDName),
                          std::string(CAPlotConfiguration::kTotalCDNameKey));
    const PlotUnderTest test(CAPlotModel("Component Analysis Plot", design.data, configuration,
                                         design.rocket, CAPlot::translator()));
    const Gui::Test::PlotReadback read = Gui::Test::readPlot(test.widget());
    EXPECT_EQ(read.title, rocketplot::literalText(QStringLiteral("Component Analysis Plot")));
    // The preset's name without its HTML (Util.formatHTMLString()).
    EXPECT_EQ(read.subtitle, rocketplot::literalText(QStringLiteral("Total CD vs. Mach number")));
    EXPECT_EQ(read.xAxis.label, rocketplot::literalText(QStringLiteral("Mach number")));
    EXPECT_EQ(read.yAxis.label, rocketplot::literalText(QStringLiteral("CP; Total CD")));
    EXPECT_EQ(read.yAxis2.label, rocketplot::literalText(QString::fromUtf8("CN\xCE\xB1")));
    EXPECT_TRUE(read.yAxis2Shown);
    EXPECT_TRUE(read.xAxis.gridVisible);
    EXPECT_TRUE(read.yAxis.gridVisible);
    EXPECT_FALSE(read.yAxis2.gridVisible);
}

TEST_F(CAPlotTest, ARightAxisWithoutSeriesIsNotShownNorLabelled)
{
    const SweptDesign   design;
    CAPlotConfiguration configuration = CAPlotConfiguration::customConfiguration();
    configuration.addPlotDataType(caType(CADataTypeId::TOTAL_CD), 0);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{design.rocket.getId()});
    const PlotUnderTest test(CAPlotModel("Component Analysis Plot", design.data, configuration,
                                         design.rocket, CAPlot::translator()));
    const Gui::Test::PlotReadback read = Gui::Test::readPlot(test.widget());
    EXPECT_FALSE(read.yAxis2Shown);
    EXPECT_TRUE(read.yAxis2.label.isEmpty());
    EXPECT_FALSE(test.widget().yAxis2()->homeRange().has_value());
    EXPECT_EQ(read.yAxis.label, rocketplot::literalText(QStringLiteral("Total CD")));
}

TEST_F(CAPlotTest, TheAxesShowTheModelsRanges)
{
    const SweptDesign             design;
    PlotUnderTest                 test(threeRowsModel(design));
    const CAPlotModel&            model = test.plot().model();
    const rocketplot::PlotWidget& plot  = test.widget();
    // Plot.PresetNumberAxis: the domain's x values with JFreeChart's half unit on either side, the
    // y axes' filled ranges, to the last bit.
    EXPECT_TRUE(showsHomeRange(*plot.xAxis(), model.getDomainRange()));
    EXPECT_EQ(plot.xAxis()->min(), -0.5);
    EXPECT_EQ(plot.xAxis()->max(), 1.5);
    EXPECT_TRUE(showsHomeRange(*plot.yAxis(), model.getYAxes()[0].range));
    EXPECT_TRUE(showsHomeRange(*plot.yAxis2(), model.getYAxes()[1].range));
    // The right axis is all negative (OpenRocket bug 131, the model's): it spans its values.
    EXPECT_LT(plot.yAxis2()->max(), 0.0);
}

TEST_F(CAPlotTest, GreyLinesMarkZeroOnBothAxes)
{
    const SweptDesign                    design;
    const PlotUnderTest                  test(threeRowsModel(design));
    const Gui::Test::AnnotationsReadback read = Gui::Test::readAnnotations(test.widget());
    // Plot's ValueMarker(0) on the range (DataPlot's) and on the domain (CAPlot's: no events
    // clear it); nothing else.
    ASSERT_EQ(read.lines.size(), 2U);
    EXPECT_EQ(read.lines[0], zeroLine(Qt::Horizontal));
    EXPECT_EQ(read.lines[1], zeroLine(Qt::Vertical));
    EXPECT_TRUE(read.events.empty());
    EXPECT_TRUE(read.icons.empty());
    EXPECT_TRUE(read.texts.empty());
    EXPECT_EQ(read.others, 0U);
}

TEST_F(CAPlotTest, ShowEventsDrawsNothing)
{
    // Plot.setShowEvents() does nothing, and CAPlot does not override it.
    const SweptDesign design;
    PlotUnderTest     test(threeRowsModel(design));
    test.plot().setShowEvents(true);
    const Gui::Test::AnnotationsReadback shown = Gui::Test::readAnnotations(test.widget());
    EXPECT_EQ(shown.lines.size(), 2U);
    EXPECT_TRUE(shown.events.empty());
    EXPECT_TRUE(shown.icons.empty());
    test.plot().setShowEvents(false);
    const Gui::Test::AnnotationsReadback hidden = Gui::Test::readAnnotations(test.widget());
    EXPECT_EQ(hidden.lines, shown.lines);
    EXPECT_EQ(Gui::Test::readAllSeries(test.widget()).size(), 4U);
}

// ---------------------------------------------------------------------------------------- series

TEST_F(CAPlotTest, TheSeriesAreTheModelsAxisByAxisRowByRowComponentByComponent)
{
    const SweptDesign  design;
    PlotUnderTest      test(threeRowsModel(design));
    const CAPlotModel& model = test.plot().model();
    // Plot.java's dataset order, each series named after its type, unit and component.
    EXPECT_EQ(Gui::Test::seriesNames(test.widget()),
              literalTexts({"CP (mm) (Model)", "CP (mm) (Airframe)", "Total CD (Model)",
                            "CN\xCE\xB1 (Fins)"}));
    EXPECT_EQ(onTheRightAxis(test.widget()), (std::vector<bool>{false, false, false, true}));
    // Each its own legend entry, grouped by its legend key "<row>:<component>".
    EXPECT_EQ(legendGroups(test.widget()),
              (QStringList{QStringLiteral("1:0"), QStringLiteral("1:1"), QStringLiteral("2:0"),
                           QStringLiteral("0:0")}));
    // The points in the rows' units.
    const Gui::Test::SeriesReadback airframe = Gui::Test::readSeries(*test.widget().series().at(1));
    EXPECT_EQ(airframe.x, (std::vector<double>{0.0, 0.5, 1.0}));
    EXPECT_EQ(airframe.y, (std::vector<double>{125.0, 125.0, 150.0}));
    EXPECT_EQ(Gui::Test::readSeries(*test.widget().series().at(3)).y, model.getSeries().at(3).y);
    EXPECT_EQ(test.plot().seriesCount(), 4U);
    EXPECT_EQ(test.plot().series(2), test.widget().series().at(2));
}

TEST_F(CAPlotTest, EachSeriesHasTheColourOfItsPlace)
{
    const SweptDesign   design;
    const PlotUnderTest test(threeRowsModel(design));
    // Util.getPlotColor(cumulativeSeriesCount + seriesIndex): one colour per series (one branch).
    EXPECT_EQ(colorsOf(test.widget()),
              (std::vector<QColor>{PlotColors::plotColor(0), PlotColors::plotColor(1),
                                   PlotColors::plotColor(2), PlotColors::plotColor(3)}));
}

TEST_F(CAPlotTest, ARowsOwnColourAndLineStyleAreItsSeries)
{
    const SweptDesign   design;
    CAPlotConfiguration configuration = threeRows(design);
    configuration.setPlotDataColor(1, Color(10, 20, 30));
    configuration.setPlotDataLineStyle(1, LineStyle::DASHED);
    const PlotUnderTest test(CAPlotModel("Component Analysis Plot", design.data, configuration,
                                         design.rocket, CAPlot::translator()));
    const rocketplot::PlotWidget& plot = test.widget();
    EXPECT_EQ(plot.series().at(0)->color(), QColor::fromRgb(10, 20, 30));
    EXPECT_EQ(plot.series().at(1)->color(), QColor::fromRgb(10, 20, 30));
    EXPECT_EQ(plot.series().at(2)->color(), PlotColors::plotColor(2));
    // BasicStroke(1.5f, CAP_BUTT, ...): the style's dashes, none for SOLID.
    const QList<qreal> dashed{6.0, 4.0};
    EXPECT_EQ(Gui::Test::readSeriesLine(*plot.series().at(1)),
              (Gui::Test::SeriesLineReadback{
                  .secondaryYAxis = false, .dashPattern = dashed, .capStyle = Qt::FlatCap}));
    EXPECT_EQ(Gui::Test::readSeriesLine(*plot.series().at(3)),
              (Gui::Test::SeriesLineReadback{
                  .secondaryYAxis = true, .dashPattern = {}, .capStyle = Qt::FlatCap}));
    EXPECT_EQ(Gui::Test::readSeries(*plot.series().at(2)).lineWidth, 1.5);
    // JFreeChart's XYPlot draws the first series on top.
    EXPECT_EQ(plot.seriesDrawOrder(), rocketplot::SeriesDrawOrder::REVERSE);
}

TEST_F(CAPlotTest, EveryPointIsTheSquareWhilePointsAreShown)
{
    // Plot's renderer: DEFAULT_SHAPE_SEQUENCE[series % branch count], with one branch the first.
    const SweptDesign design;
    PlotUnderTest     test(threeRowsModel(design), true);
    using rocketplot::Marker;
    EXPECT_TRUE(test.plot().showsPoints());
    EXPECT_EQ(markersOf(test.widget()), (std::vector<Marker>(4, Marker::SQUARE)));
    const Gui::Test::SeriesReadback square = Gui::Test::readSeries(*test.widget().series().at(3));
    // JFreeChart's 6 x 6 pixel square, filled, at every point, without rocketplot's ring.
    EXPECT_EQ(square.markerSize, 6.0 / 0.85);
    EXPECT_EQ(square.markerRingWidth, 0.0);
    EXPECT_TRUE(square.markersAlwaysVisible);
    test.plot().setShowPoints(false);
    EXPECT_EQ(markersOf(test.widget()), (std::vector<Marker>(4, Marker::NONE)));
    EXPECT_EQ(CAPlot::kPointShape, 0U);
}

TEST_F(CAPlotTest, AnInfiniteValueIsAGapAndTheAxisSpansTheFiniteOnes)
{
    // "Tube fin rocket"'s roll damping at Mach 0: OpenRocket's axis becomes infinite and its chart
    // cannot be drawn; here the axis spans the finite values and the line has a gap there.
    SweptDesign design;
    design.data.setValue(caType(CADataTypeId::CNA), design.fins.getId(),
                         std::numeric_limits<double>::infinity());
    CAPlotConfiguration configuration = CAPlotConfiguration::customConfiguration();
    configuration.addPlotDataType(caType(CADataTypeId::CNA), 0);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{design.fins.getId()});
    PlotUnderTest test(CAPlotModel("Component Analysis Plot", design.data, configuration,
                                   design.rocket, CAPlot::translator()));
    const Gui::Test::SeriesReadback fins = Gui::Test::readSeries(*test.widget().series().at(0));
    ASSERT_EQ(fins.y.size(), 3U);
    EXPECT_TRUE(std::isinf(fins.y[2]));
    const rocketplot::Range home = homeRangeOf(*test.widget().yAxis());
    EXPECT_TRUE(std::isfinite(home.min));
    EXPECT_TRUE(std::isfinite(home.max));
    EXPECT_TRUE(showsHomeRange(*test.widget().yAxis(), test.plot().model().getYAxes()[0].range));
    EXPECT_LE(home.min, -2.25);
    EXPECT_GE(home.max, -2.25);
    // Drawn without a warning (GuiTest fails a test on one); the crosshair keeps to the finite
    // points.
    static_cast<void>(test.widget().grab());
    const Gui::Test::CrosshairReadback crosshair =
        Gui::Test::moveCrosshairToPoint(test.widget(), 0, 1);
    EXPECT_EQ(crosshair, (Gui::Test::CrosshairReadback{.series = 0, .point = 1}));
}

TEST_F(CAPlotTest, ASweepWithoutTheDomainHasNoSeriesAndNoRanges)
{
    const SweptDesign   design;
    CAPlotConfiguration overAoa("Custom", CADomainDataType::get(CADataTypeId::AOA));
    overAoa.addPlotDataType(caType(CADataTypeId::CP_X), 0);
    overAoa.setPlotDataComponents(0, std::vector<Uuid>{design.rocket.getId()});
    const PlotUnderTest test(CAPlotModel("Component Analysis Plot", design.data, overAoa,
                                         design.rocket, CAPlot::translator()));
    EXPECT_EQ(test.widget().series().size(), 0);
    EXPECT_FALSE(test.widget().xAxis()->homeRange().has_value());
    EXPECT_FALSE(test.widget().yAxis()->homeRange().has_value());
    EXPECT_EQ(Gui::Test::readAnnotations(test.widget()).lines.size(), 2U);
}

// --------------------------------------------------------------------------------------- legend

// Port of SimulationChartTest.componentAnalysisLegendHighlightsOnlyMatchingSeries (adapted: two
// components of one name give two legend entries with the same label; hiding one leaves the
// other). OpenRocket's legend items carry distinct series keys and highlighting one widens its
// series alone; rocketplot's legend (U-M4-6) hides or shows the series of the entry clicked.
TEST_F(CAPlotTest, TwoComponentsOfOneNameHaveALegendEntryEach)
{
    Rocket      rocket;
    AxialStage& stage  = rocket.addChild(std::make_unique<AxialStage>());
    BodyTube&   first  = stage.addChild(std::make_unique<BodyTube>());
    BodyTube&   second = stage.addChild(std::make_unique<BodyTube>());
    first.setName("Body Tube");
    second.setName("Body Tube");
    CAPlotConfiguration configuration("Test", machDomain());
    configuration.addPlotDataType(caType(CADataTypeId::TOTAL_CD), 0);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{first.getId(), second.getId()});
    const PlotUnderTest test(CAPlotModel("Test", twoComponentsSweep(first.getId(), second.getId()),
                                         configuration, rocket, CAPlot::translator()));
    rocketplot::PlotWidget& plot = test.widget();

    const std::vector<Gui::Test::LegendEntryReadback> entries = Gui::Test::readLegend(plot);
    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0].name, rocketplot::literalText(QStringLiteral("Total CD (Body Tube)")));
    EXPECT_EQ(entries[0].name, entries[1].name);
    EXPECT_NE(entries[0].group, entries[1].group);
    EXPECT_EQ(entries[0].series, (std::vector<std::size_t>{0}));
    EXPECT_EQ(entries[1].series, (std::vector<std::size_t>{1}));

    clickLegendEntry(plot, 0);
    EXPECT_EQ(visibilityOf(plot), (std::vector<bool>{false, true}));
    clickLegendEntry(plot, 0);
    EXPECT_EQ(visibilityOf(plot), (std::vector<bool>{true, true}));
    clickLegendEntry(plot, 1);
    EXPECT_EQ(visibilityOf(plot), (std::vector<bool>{true, false}));
    EXPECT_EQ(Gui::Test::readSeries(*plot.series().at(0)).y, (std::vector<double>{0.2, 0.25}));
}

TEST_F(CAPlotTest, TheLegendIsUnderThePlotWithoutValues)
{
    const SweptDesign                                 design;
    const PlotUnderTest                               test(threeRowsModel(design));
    const std::vector<Gui::Test::LegendEntryReadback> entries =
        Gui::Test::readLegend(test.widget());
    ASSERT_EQ(entries.size(), 4U);
    // A legend entry per series, axis by axis (Plot.LegendItems).
    EXPECT_EQ(entries[3].name, rocketplot::literalText(QString::fromUtf8("CN\xCE\xB1 (Fins)")));
    EXPECT_EQ(entries[3].group, QStringLiteral("0:0"));
    EXPECT_EQ(entries[3].series, (std::vector<std::size_t>{3}));
    const rocketplot::Legend& legend = *test.widget().legend();
    EXPECT_TRUE(legend.isVisible());
    EXPECT_EQ(legend.anchor(), rocketplot::LegendAnchor::OUTSIDE_BOTTOM);
    EXPECT_FALSE(legend.areValuesVisible());
}

// ------------------------------------------------------------------------- gestures and readout

TEST_F(CAPlotTest, TheGesturesAndTheReadoutAreSimulationChartsOnes)
{
    const SweptDesign             design;
    PlotUnderTest                 test(threeRowsModel(design));
    const rocketplot::PlotWidget& plot = test.widget();
    EXPECT_EQ(plot.inputBindings(), PlotInputBindings::simulationChart());
    EXPECT_TRUE(plot.isCrosshairEnabled());
    EXPECT_EQ(plot.crosshairMode(), rocketplot::CrosshairMode::SNAP);
    EXPECT_EQ(test.plot().objectName(), QStringLiteral("chartPanel"));
    EXPECT_EQ(plot.objectName(), QStringLiteral("chart"));
}

TEST_F(CAPlotTest, TheReadoutShowsTheModelsToolTipOfThePointUnderTheCrosshair)
{
    const SweptDesign                  design;
    PlotUnderTest                      test(threeRowsModel(design));
    const Gui::Test::CrosshairReadback crosshair =
        Gui::Test::moveCrosshairToPoint(test.widget(), 0, 2, QPointF(2.0, 1.0));
    EXPECT_EQ(crosshair, (Gui::Test::CrosshairReadback{.series = 0, .point = 2}));
    const QString expected = QtStrings::fromUtf8(test.plot().model().getToolTip(0, 2).toHtml());
    EXPECT_EQ(test.plot().readout(), expected);
    ASSERT_EQ(test.readout().texts->size(), 1U);
    EXPECT_EQ(test.readout().texts->back(), expected);
    // Plot.formatTooltip(): the series, the type with the value in the row's unit, the Mach number
    // with its zero-width "unit"; no time.
    EXPECT_EQ(expected, QtStrings::fromUtf8("<html><b><i>CP (mm) (Model)</i></b><br>CP: 300 mm<br>"
                                            "Mach number: 1 " +
                                            std::string(kZwsp) + "<br></html>"));
    // The total CD's tool tip names its type with its HTML, as OpenRocket's.
    static_cast<void>(Gui::Test::moveCrosshairToPoint(test.widget(), 2, 1));
    EXPECT_EQ(test.plot().readout(),
              QtStrings::fromUtf8(test.plot().model().getToolTip(2, 1).toHtml()));
    EXPECT_TRUE(test.plot().readout().contains(QStringLiteral("<html>Total C<sub>D</sub>: 0.75")));
}

TEST_F(CAPlotTest, TheTranslatorGivesTheGuisTexts)
{
    // No translator installed: the English text, whatever the key.
    const CAPlotModel::Translator translate = CAPlot::translator();
    EXPECT_EQ(translate("CADomainDataType.lbl.machnumber", "Mach number"), "Mach number");
    EXPECT_EQ(translate("CAPlotConfiguration.TotalCD",
                        "<html>Total C<sub>D</sub> vs. Mach number</html>"),
              "<html>Total C<sub>D</sub> vs. Mach number</html>");
}

TEST_F(CAPlotTest, ASeriesThatIsNotThereIsABug)
{
    const SweptDesign design;
    PlotUnderTest     test(threeRowsModel(design));
    EXPECT_THROW(static_cast<void>(test.plot().series(4)), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
