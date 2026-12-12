#include "plot/CAPlotGoldenChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QList>
#include <QString>
#include <Qt>
#include <QtTypes>

#include <rocketplot/Axis.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>
#include <rocketplot/Series.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/gui/plot/DataPlot.h"
#include "QtRocket/gui/plot/PlotColors.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "plot/CAPlotGoldens.h"
#include "plot/PlotReadback.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::GoldenCAPlot;
using QtRocket::Test::GoldenCAPlotRange;
using QtRocket::Test::GoldenCAPlotToolTip;

/// The differences found, one line each, and how many values and texts were compared.
class ChartDifferences
{
public:
    explicit ChartDifferences(std::size_t& compared) : m_compared(&compared) { }

    /// A text the chart was given (@p actual) against the table's, given to rocketplot as its
    /// literal text (rocketplot::literalText()).
    void literal(std::string_view what, std::string_view expected, const QString& actual)
    {
        exact(what, rocketplot::literalText(QtStrings::fromUtf8(expected)), actual);
    }

    /// A text against the table's, as it is.
    void exact(std::string_view what, const QString& expected, const QString& actual)
    {
        ++*m_compared;
        if (expected != actual)
        {
            m_report += std::format("{}: \"{}\" against QtRocket's \"{}\"\n", what,
                                    QtStrings::toUtf8(expected), QtStrings::toUtf8(actual));
        }
    }

    void integer(std::string_view what, long long expected, long long actual)
    {
        ++*m_compared;
        if (expected != actual)
        {
            m_report += std::format("{}: {} against QtRocket's {}\n", what, expected, actual);
        }
    }

    void flag(std::string_view what, bool expected, bool actual)
    {
        integer(what, expected ? 1 : 0, actual ? 1 : 0);
    }

    /// Within kGoldenCAPlotRelative of the larger magnitude, or kGoldenCAPlotZeroFloor; two NaNs
    /// and two equal infinities match.
    void value(std::string_view what, double expected, double actual)
    {
        ++*m_compared;
        if (!std::isfinite(expected) || !std::isfinite(actual))
        {
            if (!(std::isnan(expected) && std::isnan(actual)) && expected != actual)
            {
                m_report += std::format("{}: {} against QtRocket's {}\n", what, expected, actual);
            }
            return;
        }
        const double tolerance = std::max(
            QtRocket::Test::kGoldenCAPlotRelative * std::max(std::abs(expected), std::abs(actual)),
            QtRocket::Test::kGoldenCAPlotZeroFloor);
        if (std::abs(expected - actual) > tolerance)
        {
            m_report += std::format("{}: {} against QtRocket's {}\n", what, expected, actual);
        }
    }

    void values(std::string_view what, const std::vector<double>& expected,
                const std::vector<double>& actual)
    {
        integer(std::format("{}: points", what), static_cast<long long>(expected.size()),
                static_cast<long long>(actual.size()));
        for (std::size_t i = 0; i < std::min(expected.size(), actual.size()); ++i)
        {
            value(std::format("{}[{}]", what, i), expected[i], actual[i]);
        }
    }

    /// The home range of @p axis against the table's @p expected range: none when the table's
    /// axis has no data (NaN, the axis without series).
    void homeRange(std::string_view what, const GoldenCAPlotRange& expected, bool hasData,
                   const rocketplot::Axis& axis)
    {
        const std::optional<rocketplot::Range> home = axis.homeRange();
        flag(std::format("{}: a home range", what), hasData, home.has_value());
        if (hasData && home.has_value())
        {
            value(std::format("{} (minimum)", what), expected[0], home->min);
            value(std::format("{} (maximum)", what), expected[1], home->max);
        }
    }

    void note(std::string_view message) { m_report += std::format("{}\n", message); }

    [[nodiscard]] const std::string& report() const noexcept { return m_report; }

private:
    std::size_t* m_compared;
    std::string  m_report;
};

/// Whether @p range has data (the table's NaN pair for an axis without series).
[[nodiscard]] bool hasData(const GoldenCAPlotRange& range)
{
    return !std::isnan(range[0]) && !std::isnan(range[1]);
}

void compareTitlesAndAxes(ChartDifferences& d, const rocketplot::PlotWidget& widget,
                          const GoldenCAPlot& golden)
{
    const PlotReadback read = readPlot(widget);
    d.literal("the title", golden.title, read.title);
    d.literal("the subtitle", golden.subtitle, read.subtitle);
    d.literal("the x axis' label", golden.domainLabel, read.xAxis.label);
    d.homeRange("the x axis' home range", golden.domainRange, hasData(golden.domainRange),
                *widget.xAxis());
    const std::array<const rocketplot::Axis*, 2> yAxes{widget.yAxis(), widget.yAxis2()};
    const std::array<const QString*, 2>          labels{&read.yAxis.label, &read.yAxis2.label};
    for (std::size_t axis = 0; axis < yAxes.size(); ++axis)
    {
        const QtRocket::Test::GoldenCAPlotYAxis& expected = golden.yAxes.at(axis);
        const bool                               shown    = expected.series > 0;
        d.literal(std::format("the y axis {}'s label", axis),
                  shown ? expected.label.value_or(std::string()) : std::string(), *labels.at(axis));
        d.homeRange(std::format("the y axis {}'s home range", axis), expected.range, shown,
                    *yAxes.at(axis));
    }
    d.flag("the right axis shown", golden.yAxes[1].series > 0, read.yAxis2Shown);
}

void compareSeries(ChartDifferences& d, const CAPlot& plot, const GoldenCAPlot& golden)
{
    const std::vector<SeriesReadback> all = readAllSeries(plot.plotWidget());
    d.integer("the series", static_cast<long long>(golden.series.size()),
              static_cast<long long>(all.size()));
    const QList<rocketplot::Series*> drawn = plot.plotWidget().series();
    const rocketplot::Marker         marker =
        plot.showsPoints() ? DataPlot::pointShape(CAPlot::kPointShape) : rocketplot::Marker::NONE;
    for (std::size_t i = 0; i < std::min(golden.series.size(), all.size()); ++i)
    {
        const QtRocket::Test::GoldenCAPlotSeries& expected = golden.series[i];
        const SeriesReadback&                     actual   = all[i];
        const std::string                         what     = std::format("series {}", i);
        d.literal(what + ": the name", expected.name, actual.name);
        d.exact(what + ": the legend group", QtStrings::fromUtf8(expected.legendKey),
                actual.legendGroup);
        d.flag(what + ": on the right axis", expected.axis == 1,
               drawn.at(static_cast<qsizetype>(i))->isOnSecondaryYAxis());
        d.exact(what + ": the colour", PlotColors::plotColor(expected.colorIndex).name(),
                actual.color.name());
        d.flag(what + ": visible", true, actual.visible);
        d.value(what + ": the line's width", DataPlot::kLineWidth, actual.lineWidth);
        d.flag(what + ": a solid line", true,
               readSeriesLine(*drawn.at(static_cast<qsizetype>(i))).dashPattern.isEmpty());
        d.integer(what + ": the marker", static_cast<long long>(marker),
                  static_cast<long long>(actual.marker));
        d.values(what + ": x", golden.x, actual.x);
        d.values(what + ": y", expected.y, actual.y);
    }
}

void compareLegend(ChartDifferences& d, const rocketplot::PlotWidget& widget,
                   const GoldenCAPlot& golden)
{
    const std::vector<LegendEntryReadback> entries = readLegend(widget);
    d.integer("the legend's entries", static_cast<long long>(golden.legend.size()),
              static_cast<long long>(entries.size()));
    for (std::size_t i = 0; i < std::min(golden.legend.size(), entries.size()); ++i)
    {
        const std::string what = std::format("legend entry {}", i);
        d.literal(what + ": the name", golden.legend[i][0], entries[i].name);
        d.exact(what + ": the group", QtStrings::fromUtf8(golden.legend[i][1]), entries[i].group);
        d.flag(what + ": its series alone", true,
               entries[i].series == std::vector<std::size_t>{i} && !entries[i].annotation);
    }
}

/// The lines at x = 0 and at y = 0 (Plot's ValueMarker(0) on both axes), and nothing else.
void compareMarkers(ChartDifferences& d, const rocketplot::PlotWidget& widget)
{
    const AnnotationsReadback read = readAnnotations(widget);
    d.integer("the lines across the plot", 2, static_cast<long long>(read.lines.size()));
    const bool horizontal = std::ranges::any_of(read.lines, [](const ReferenceLineReadback& line) {
        return line.orientation == Qt::Horizontal && line.value == 0.0 && !line.secondaryYAxis;
    });
    const bool vertical   = std::ranges::any_of(read.lines, [](const ReferenceLineReadback& line) {
        return line.orientation == Qt::Vertical && line.value == 0.0;
    });
    d.flag("a line at y = 0", true, horizontal);
    d.flag("a line at x = 0", true, vertical);
    const std::size_t others =
        read.events.size() + read.icons.size() + read.texts.size() + read.others;
    d.integer("other annotations", 0, static_cast<long long>(others));
}

/// The table's tool tip of point @p point of series @p series, or null.
[[nodiscard]] const GoldenCAPlotToolTip* toolTipAt(const GoldenCAPlot& golden, std::size_t series,
                                                   std::size_t point)
{
    const auto found = std::ranges::find_if(golden.toolTips, [&](const GoldenCAPlotToolTip& each) {
        return each.series == series && each.point == point && !each.risky;
    });
    return found == golden.toolTips.end() ? nullptr : &*found;
}

/// Whether the crosshair can stop at point @p point of series @p series of @p golden: both its
/// coordinates finite (rocketplot leaves a gap at any other).
[[nodiscard]] bool isFinitePoint(const GoldenCAPlot& golden, std::size_t series, std::size_t point)
{
    return point < golden.x.size() && point < golden.series.at(series).y.size() &&
           std::isfinite(golden.x[point]) && std::isfinite(golden.series.at(series).y[point]);
}

/// The readout at a point the crosshair stops at, against the table's tool tip of that point.
struct ReadoutAt
{
    const GoldenCAPlotToolTip* toolTip = nullptr;
    QString                    readout;
};

void compareReadout(ChartDifferences& d, const ReadoutAt& at)
{
    d.exact(
        std::format("the readout at point {} of series {}", at.toolTip->point, at.toolTip->series),
        QtStrings::fromUtf8(at.toolTip->html), at.readout);
}

/// The readout at the first tool tip of series @p series whose point the crosshair stops at when
/// the pointer is on it; where it stops at another series' point every time (two series meet
/// there), at the first of those that the table has a tool tip of. Whether one was compared.
bool compareSeriesReadout(ChartDifferences& d, const CAPlot& plot, const GoldenCAPlot& golden,
                          std::size_t series)
{
    std::optional<ReadoutAt> elsewhere;
    for (const GoldenCAPlotToolTip& toolTip : golden.toolTips)
    {
        if (toolTip.series != series || toolTip.risky ||
            !isFinitePoint(golden, series, toolTip.point))
        {
            continue;
        }
        const CrosshairReadback at = moveCrosshairToPoint(plot.plotWidget(), series, toolTip.point);
        if (!at.series.has_value() || !at.point.has_value())
        {
            d.note(std::format("the crosshair stops at no point at point {} of series {}",
                               toolTip.point, series));
            return false;
        }
        const GoldenCAPlotToolTip* const landed = toolTipAt(golden, *at.series, *at.point);
        if (landed != nullptr && *at.series == series)
        {
            compareReadout(d, {.toolTip = landed, .readout = plot.readout()});
            return true;
        }
        if (landed != nullptr && !elsewhere.has_value())
        {
            elsewhere = ReadoutAt{.toolTip = landed, .readout = plot.readout()};
        }
    }
    if (elsewhere.has_value())
    {
        compareReadout(d, *elsewhere);
        return true;
    }
    return false;
}

void compareReadouts(ChartDifferences& d, const CAPlot& plot, const GoldenCAPlot& golden)
{
    bool              any   = false;
    const std::size_t count = std::min(golden.series.size(), plot.seriesCount());
    for (std::size_t series = 0; series < count; ++series)
    {
        any = compareSeriesReadout(d, plot, golden, series) || any;
    }
    if (count > 0 && !any)
    {
        d.note("no readout could be compared");
    }
}

}  // namespace

std::string compareCAPlotChart(const CAPlot& plot, const GoldenCAPlot& golden,
                               std::size_t& compared)
{
    const std::string report = QtRocket::Test::compareCAPlotModel(plot.model(), golden, compared);
    ChartDifferences  d(compared);
    compareTitlesAndAxes(d, plot.plotWidget(), golden);
    compareSeries(d, plot, golden);
    compareLegend(d, plot.plotWidget(), golden);
    compareMarkers(d, plot.plotWidget());
    compareReadouts(d, plot, golden);
    return report + d.report();
}

}  // namespace QtRocket::Gui::Test
