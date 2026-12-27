#include "QtRocket/print/MonteCarloReportCharts.h"

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

namespace
{

using Kind     = MonteCarloReportChart::Kind;
using PlotType = MonteCarloMetricPlotModel::PlotType;

// The raster is the image MonteCarloReportModel gives a chart its place for.
static_assert(MonteCarloReportCharts::kRasterWidth ==
                  static_cast<double>(MonteCarloReportModel::kChartPixelWidth) &&
              MonteCarloReportCharts::kRasterHeight ==
                  static_cast<double>(MonteCarloReportModel::kChartPixelHeight));

/// The kind of plot of a metric's chart.
[[nodiscard]] PlotType plotTypeOf(Kind kind) noexcept
{
    return kind == Kind::BOX_PLOT ? PlotType::BOX_PLOT : PlotType::HISTOGRAM;
}

/// The entry of @p data @p chart is of.
[[nodiscard]] const MonteCarloReportData::Entry& entryOf(const MonteCarloReportData&  data,
                                                         const MonteCarloReportChart& chart)
{
    if (chart.entry >= data.entries.size() || data.entries[chart.entry].result == nullptr)
    {
        bug(std::format("The Monte Carlo report has no result {} for its chart", chart.entry));
    }
    return data.entries[chart.entry];
}

/// landingChart(): the model of the landing chart @p chart of @p entry.
[[nodiscard]] std::shared_ptr<const LandingDispersionPlotModel> landingModel(
    const MonteCarloReportData::Entry& entry, const MonteCarloReportChart& chart, const Unit& unit,
    const MonteCarloReportChartTexts& texts)
{
    const MonteCarloResult&        result = *entry.result;
    const std::vector<LandingBody> bodies = result.getLandingBodies();
    const auto                     body = std::ranges::find(bodies, chart.id, &LandingBody::bodyId);
    if (body == bodies.end())
    {
        bug("The Monte Carlo report has no landing body " + chart.id);
    }
    // The comment is formatted by hand: the marker stays on one line, unbroken.
    // clang-format off
    // OpenRocket bug (to be numbered): The report's landing chart is not drawn to scale
    // Java sets the axes no range. The model's homeRanges() are the results dialog's fit, and
    // Chart::aspectRatio() asks for a painting to scale.
    // clang-format on
    return std::make_shared<const LandingDispersionPlotModel>(
        LandingDispersionPlotModel::inputOf(result, &*body, entry.simulationName), unit,
        texts.landingTexts());
}

/// histogramChart() and boxPlotChart(): the model of both charts of @p chart's metric.
[[nodiscard]] std::shared_ptr<const MonteCarloMetricPlotModel> metricModel(
    const MonteCarloReportData::Entry& entry, const MonteCarloReportChart& chart, const Unit& unit,
    const MonteCarloReportChartTexts& texts)
{
    const MonteCarloResult&                   result   = *entry.result;
    const std::vector<MonteCarloFlightBranch> branches = result.getFlightBranches();
    const auto branch = std::ranges::find(branches, chart.id, &MonteCarloFlightBranch::branchId);
    if (branch == branches.end())
    {
        bug("The Monte Carlo report has no flight branch " + chart.id);
    }
    // The comment is formatted by hand: the marker stays on one line, unbroken.
    // clang-format off
    // OpenRocket bug (to be numbered): The Nominal line is off the report's histogram and box plot
    // Java leaves the value axes to JFreeChart, which ranges them without the markers. The
    // model's home ranges hold the nominal value (bug 159's rule).
    // clang-format on
    return std::make_shared<const MonteCarloMetricPlotModel>(
        MonteCarloMetricPlotModel::inputOf(result, *branch, chart.metric, entry.simulationName),
        unit, texts.metricTexts());
}

/// Whether @p before is the other chart of @p chart's metric, whose model serves both.
[[nodiscard]] bool sharesTheModel(const MonteCarloReportChart& before,
                                  const MonteCarloReportChart& chart)
{
    return before.kind != Kind::LANDING && before.entry == chart.entry && before.id == chart.id &&
           before.metric == chart.metric;
}

}  // namespace

MonteCarloReportCharts::Units MonteCarloReportCharts::Units::defaults()
{
    Units units;
    units.distance = &unitGroup(UnitGroupId::DISTANCE).getDefaultUnit();
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        units.metrics.at(ordinal(metric)) =
            &unitGroup(monteCarloMetricUnitGroup(metric)).getDefaultUnit();
    }
    return units;
}

std::vector<MonteCarloReportCharts::Chart> MonteCarloReportCharts::create(
    const MonteCarloReportData& data, std::span<const MonteCarloReportChart> charts,
    const Units& units, const MonteCarloReportChartTexts& texts)
{
    std::vector<Chart> described;
    described.reserve(charts.size());
    for (const MonteCarloReportChart& chart : charts)
    {
        const MonteCarloReportData::Entry& entry = entryOf(data, chart);
        Chart                              description;
        description.m_chart = chart;
        if (chart.kind == Kind::LANDING)
        {
            QTROCKET_ASSERT(units.distance != nullptr);
            description.m_landing = landingModel(entry, chart, *units.distance, texts);
        }
        else if (!described.empty() && sharesTheModel(described.back().m_chart, chart))
        {
            description.m_metric = described.back().m_metric;
        }
        else
        {
            const Unit* const unit = units.metrics.at(ordinal(chart.metric));
            QTROCKET_ASSERT(unit != nullptr);
            description.m_metric = metricModel(entry, chart, *unit, texts);
        }
        described.push_back(std::move(description));
    }
    return described;
}

bool MonteCarloReportCharts::Chart::isHorizontal() const noexcept
{
    return m_chart.kind == Kind::BOX_PLOT;
}

std::string MonteCarloReportCharts::Chart::title() const
{
    return m_landing != nullptr ? m_landing->title() : m_metric->title(plotTypeOf(m_chart.kind));
}

std::string MonteCarloReportCharts::Chart::subtitle() const
{
    return m_landing != nullptr ? m_landing->subtitle() : m_metric->subtitle();
}

MonteCarloReportCharts::Axis MonteCarloReportCharts::Chart::horizontalAxis() const
{
    if (m_landing != nullptr)
    {
        return {.label = m_landing->eastAxisLabel(), .range = m_landing->homeRanges().x};
    }
    return {.label = m_metric->valueAxisLabel(),
            .range = m_chart.kind == Kind::BOX_PLOT ? m_metric->boxValueRange()
                                                    : m_metric->histogramDomainRange()};
}

MonteCarloReportCharts::Axis MonteCarloReportCharts::Chart::verticalAxis() const
{
    if (m_landing != nullptr)
    {
        return {.label = m_landing->northAxisLabel(), .range = m_landing->homeRanges().y};
    }
    if (m_chart.kind == Kind::BOX_PLOT)
    {
        return {.label = {}, .range = std::nullopt};
    }
    return {.label = m_metric->countAxisLabel(), .range = m_metric->histogramCountRange()};
}

std::vector<std::string> MonteCarloReportCharts::Chart::legend() const
{
    std::vector<std::string> names;
    if (m_landing != nullptr)
    {
        for (const LandingDispersionPlotModel::Series& series : m_landing->series())
        {
            if (series.visibleInLegend)
            {
                names.push_back(series.name);
            }
        }
        return names;
    }
    for (const MonteCarloMetricPlotModel::LegendEntry& entry : m_metric->legend())
    {
        names.push_back(entry.name);
    }
    return names;
}

std::optional<double> MonteCarloReportCharts::Chart::aspectRatio() const noexcept
{
    return m_landing != nullptr ? std::optional<double>(1.0) : std::nullopt;
}

}  // namespace QtRocket
