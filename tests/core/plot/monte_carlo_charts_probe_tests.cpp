// The Monte Carlo chart models (MonteCarloMetricPlotModel, LandingDispersionPlotModel,
// MonteCarloChartText) against what OpenRocket's own charts show for one hand-made result: the
// probe tools/openrocket-probes/monte-carlo-charts (MonteCarloChartsProbeTranscript.h), which
// builds a real MonteCarloMetricsPanel and the landing chart's dataset as
// LandingDispersionResultsDialog does, in the metric and the imperial units. QtRocket's lines are
// made from the models in the probe's format and compared line by line: the texts exactly, the
// numbers exactly where they come from + - * / alone (the bins, the markers, the axes' ranges,
// the landings, the means), and within a relative 1e-12 where cos and sin are involved (the
// ellipses' points and the fits they reach: O-M7-10).
//
// One expected difference: OpenRocket bug 159 (a nominal value outside the values' range is
// left off the metric charts' axes). The RANGES lines print OpenRocket's ranges, the bounds of
// the model's bins and box alone (NumberAxisAutoRange); the model's own home ranges equal them
// where the nominal value lies within the data, and hold the nominal value where it does not
// (the two metrics of the probe whose nominal value lies outside, in both units: 8 charts).

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "plot/MonteCarloChartsProbeTranscript.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::BoxAndWhiskerStatistics;
using QtRocket::HistogramBins;
using QtRocket::LandingBody;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingDispersionPlotModel;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloChartText;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloMetricPlotModel;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::NumberAxisAutoRange;
using QtRocket::Unit;
using QtRocket::UnitGroup;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::kMonteCarloChartsProbeTranscript;
using Lines      = std::vector<std::string>;
using PlotType   = MonteCarloMetricPlotModel::PlotType;
using SeriesKind = LandingDispersionPlotModel::SeriesKind;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

// ================================================================================== the result

// The probe's names.
constexpr std::string_view kSimulation = "Sim 1/Main <x>";
constexpr std::string_view kBooster    = "Booster <B> & \"C\"";

// The probe's SUSTAINER: the sustainer's metrics of runs 1 to 10 (apogee, maximum velocity, Mach,
// acceleration, time to apogee, flight time, landing velocity), a NaN for a missing value.
constexpr std::array<std::array<double, QtRocket::kMonteCarloMetricCount>, 10> kSustainer{{
    {1012.25, 101.5, 0.3, 10.0, 9.0005, 60.5, kNaN},
    {987.5, 98.25, 0.29, 10.0, 9.25, 61.25, kNaN},
    {1050.75, 104.0, 0.315, 10.0, 9.5, 62.0, kNaN},
    {1003.125, 99.0, 0.301, 10.0, 9.0015, kInfinity, kNaN},
    {999.0, 97.5, 0.295, 10.0, 8.75, 60.0, kNaN},
    {1021.5, 102.75, 0.305, 10.0, 9.125, kNaN, kNaN},
    {1110.6170107089363, 109.5, 0.33, 10.0, 9.375, 64.5, kNaN},
    {872.5556303307596, 95.25, 0.28, 10.0, 9.0625, 59.75, kNaN},
    {1005.5, 100.0, 0.3, 10.0, 9.1875, 63.0, kNaN},
    {1011.0, 100.5, 0.31, 10.0, 9.3125, 62.5, kNaN},
}};

// The probe's SUSTAINER_LANDINGS: the sustainer's landing points of runs 1 to 10.
constexpr std::array<std::array<double, 2>, 10> kSustainerLandings{{
    {130.25, -25.5},
    {1234.5678, -0.0004},
    {98.0, -40.75},
    {110.125, 12.5},
    {-15.5, -60.0},
    {140.0, -35.25},
    {125.75, -28.0},
    {101.0, -45.5},
    {118.5, -22.0},
    {122.0, -31.5},
}};

/// The probe's metrics(): the values by ordinal, a NaN left out (a missing metric).
[[nodiscard]] MonteCarloBranchResult::Metrics probeMetrics(
    const std::array<double, QtRocket::kMonteCarloMetricCount>& values)
{
    MonteCarloBranchResult::Metrics metrics;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        if (!std::isnan(values.at(i)))
        {
            metrics.at(i) = values.at(i);
        }
    }
    return metrics;
}

[[nodiscard]] MonteCarloBranchResult sustainerBranch(
    const std::array<double, QtRocket::kMonteCarloMetricCount>& values,
    std::optional<std::string>                                  failure = std::nullopt)
{
    return {"stage-a", 0, "Sustainer", probeMetrics(values), std::move(failure)};
}

[[nodiscard]] MonteCarloBranchResult boosterBranch(double apogee, double velocity)
{
    return {"stage-b", 1, std::string(kBooster),
            probeMetrics({apogee, velocity, kNaN, kNaN, kNaN, kNaN, kNaN}), std::nullopt};
}

/// The probe's dispersed run @p run (1 to 10).
[[nodiscard]] MonteCarloRunResult probeRun(int run)
{
    const auto                          index = static_cast<std::size_t>(run - 1);
    std::vector<LandingPoint>           points{LandingPoint("stage-a", 0, "Sustainer",
                                                            kSustainerLandings.at(index)[0],
                                                            kSustainerLandings.at(index)[1])};
    std::vector<LandingBodyFailure>     failures;
    std::vector<MonteCarloBranchResult> branches{sustainerBranch(kSustainer.at(index))};
    if (run == 1)
    {
        points.emplace_back("stage-b", 1, std::string(kBooster), -20.5, 15.25);
        branches.push_back(boosterBranch(250.0, 33.5));
    }
    else if (run == 2)
    {
        points.emplace_back("stage-b", 1, std::string(kBooster), -22.0, 18.0);
        branches.push_back(boosterBranch(240.5, kNaN));
    }
    else if (run == 3)
    {
        points.emplace_back("stage-b", 1, std::string(kBooster), -19.75, 14.5);
        branches.push_back(boosterBranch(260.25, kNaN));
    }
    else if (run == 4)
    {
        failures.emplace_back("stage-c", 2, "Side", "Lost");
    }
    else if (run == 5)
    {
        points.emplace_back("stage-d", 3, "Pod", 7.5, -3.25);
    }
    return {MonteCarloSample(run, 1000 + run, {}),
            std::move(points),
            std::move(failures),
            std::move(branches),
            kSustainer.at(index)[0],
            60.0,
            std::nullopt};
}

/// The probe's result: 12 runs, seed -24680, four bodies and two flight branches.
[[nodiscard]] MonteCarloResult probeResult()
{
    auto built = MonteCarloSettings::builder(-24680).runCount(12).build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return {MonteCarloSettings::builder(0).build().value(),
                MonteCarloRunResult(MonteCarloSample::nominal(0), {}, kNaN, kNaN, std::nullopt),
                {},
                0};
    }
    const MonteCarloRunResult nominal(
        MonteCarloSample::nominal(0),
        {LandingPoint("stage-a", 0, "Sustainer", 120.5, -30.25),
         LandingPoint("stage-b", 1, std::string(kBooster), 5.0, 5.0),
         LandingPoint("stage-d", 3, "Pod", 6.0, -2.0)},
        {LandingBodyFailure("stage-b", 1, std::string(kBooster), "Booster broke")},
        {sustainerBranch({1001.5, 140.0, 0.3, 9.0, kNaN, 61.0, 4.5})}, 1001.5, 61.0, std::nullopt);
    std::vector<MonteCarloRunResult> runs;
    for (int run = 1; run <= 10; ++run)
    {
        runs.push_back(probeRun(run));
    }
    runs.emplace_back(
        MonteCarloSample(11, 1011, {}),
        std::vector<LandingPoint>{LandingPoint("stage-a", 0, "Sustainer", 50.0, 50.0)},
        std::vector<LandingBodyFailure>{},
        std::vector<MonteCarloBranchResult>{
            sustainerBranch({500.0, 50.0, kNaN, kNaN, kNaN, kNaN, kNaN})},
        500.0, 20.0, "Motor failed");
    runs.emplace_back(
        MonteCarloSample(12, 1012, {}), std::vector<LandingPoint>{},
        std::vector<LandingBodyFailure>{
            LandingBodyFailure("stage-a", 0, "Sustainer", "Stage began to tumble under thrust.")},
        std::vector<MonteCarloBranchResult>{sustainerBranch(
            {400.0, 60.0, kNaN, kNaN, kNaN, kNaN, kNaN}, "Stage began to tumble under thrust.")},
        400.0, 30.0, std::nullopt);
    return {*built, nominal, std::move(runs), 4321};
}

// =================================================================================== the lines

/// A double as the probe prints it: the hexadecimal of its raw bits.
[[nodiscard]] std::string hex(double value)
{
    return std::format("{:016x}", std::bit_cast<std::uint64_t>(value));
}

/// The histogram of @p model; a model without a chart is a failed test (and empty bins).
[[nodiscard]] const HistogramBins& histogramOf(const MonteCarloMetricPlotModel& model)
{
    static const HistogramBins kNoBins(std::span<const double>{}, 1, 0.0, 1.0);
    if (!model.histogram().has_value())
    {
        ADD_FAILURE() << "no histogram of " << model.valueAxisLabel();
        return kNoBins;
    }
    return *model.histogram();
}

/// The box statistics of @p model; a model without a chart is a failed test (and no values).
[[nodiscard]] const BoxAndWhiskerStatistics& boxOf(const MonteCarloMetricPlotModel& model)
{
    static const BoxAndWhiskerStatistics kNoBox{std::span<const double>{}};
    if (!model.box().has_value())
    {
        ADD_FAILURE() << "no box plot of " << model.valueAxisLabel();
        return kNoBox;
    }
    return *model.box();
}

[[nodiscard]] std::string rangeText(const NumberAxisAutoRange::Range& range)
{
    return hex(range.lower) + "," + hex(range.upper);
}

/// What the lines of one pass found of bug 159: the charts whose model's home ranges differ from
/// OpenRocket's, and any other difference between them (a failure).
struct RangeChecks
{
    int                      bug159Charts{0};
    std::vector<std::string> failures;
};

/// The ranges OpenRocket shows of @p model's histogram (the bins alone) and the model's own:
/// the same, or (bug 159) the bounds widened with the nominal value.
void checkHistogramRanges(const MonteCarloMetricPlotModel& model, RangeChecks& checks)
{
    const auto&  bins       = histogramOf(model);
    const auto   javaDomain = NumberAxisAutoRange::histogramDomainRange(bins);
    const auto   javaCount  = NumberAxisAutoRange::histogramCountRange(bins);
    const double nominal    = model.nominalMarker().value_or(kNaN);
    const auto   bounds     = NumberAxisAutoRange::histogramDomainBounds(bins);
    const bool   outside    = !std::isnan(nominal) && bounds.has_value() &&
                              (nominal < bounds->lower || nominal > bounds->upper);
    if (!outside)
    {
        if (model.histogramDomainRange() != javaDomain || model.histogramCountRange() != javaCount)
        {
            checks.failures.push_back("histogram ranges of " + model.valueAxisLabel());
        }
        return;
    }
    ++checks.bug159Charts;
    const NumberAxisAutoRange::Range widened{.lower = std::min(bounds->lower, nominal),
                                             .upper = std::max(bounds->upper, nominal)};
    const auto                       domain =
        NumberAxisAutoRange::autoRange(widened, NumberAxisAutoRange::histogramDomainAxis());
    if (model.histogramDomainRange() != domain || model.histogramDomainRange() == javaDomain ||
        nominal < domain.lower || nominal > domain.upper)
    {
        checks.failures.push_back("bug 159 histogram range of " + model.valueAxisLabel());
    }
}

/// As checkHistogramRanges() for the box plot's value axis.
void checkBoxRanges(const MonteCarloMetricPlotModel& model, RangeChecks& checks)
{
    const auto&  box     = boxOf(model);
    const auto   java    = NumberAxisAutoRange::boxValueRange(box);
    const double nominal = model.nominalMarker().value_or(kNaN);
    const bool outside = !std::isnan(nominal) &&
                         (nominal < box.getMinRegularValue() || nominal > box.getMaxRegularValue());
    if (!outside)
    {
        if (model.boxValueRange() != java)
        {
            checks.failures.push_back("box range of " + model.valueAxisLabel());
        }
        return;
    }
    ++checks.bug159Charts;
    const NumberAxisAutoRange::Range widened{.lower = std::min(box.getMinRegularValue(), nominal),
                                             .upper = std::max(box.getMaxRegularValue(), nominal)};
    const auto range = NumberAxisAutoRange::autoRange(widened, NumberAxisAutoRange::boxValueAxis());
    if (model.boxValueRange() != range || model.boxValueRange() == java || nominal < range.lower ||
        nominal > range.upper)
    {
        checks.failures.push_back("bug 159 box range of " + model.valueAxisLabel());
    }
}

[[nodiscard]] std::string markersLine(const MonteCarloMetricPlotModel& model, bool withBand)
{
    std::string line = "MARKERS";
    if (withBand)
    {
        line += " band=" + hex(model.p5()) + "," + hex(model.p95());
    }
    if (model.nominalMarker().has_value())
    {
        line += " value=" + hex(*model.nominalMarker());
    }
    line += " value=" + hex(model.mean());
    return line;
}

[[nodiscard]] std::string legendLine(const MonteCarloMetricPlotModel& model)
{
    std::string line  = "LEGEND";
    bool        first = true;
    for (const auto& entry : model.legend())
    {
        line += (first ? " " : "|") + entry.name;
        first = false;
    }
    return line;
}

void appendHistogram(Lines& lines, const MonteCarloMetricPlotModel& model, RangeChecks& checks)
{
    const auto& bins = histogramOf(model);
    lines.push_back("TITLE " + model.title(PlotType::HISTOGRAM));
    lines.push_back("SUBTITLE " + model.subtitle());
    lines.push_back("AXES " + model.valueAxisLabel() + "|" + model.countAxisLabel());
    lines.push_back("RANGES " + rangeText(NumberAxisAutoRange::histogramDomainRange(bins)) + "|" +
                    rangeText(NumberAxisAutoRange::histogramCountRange(bins)));
    checkHistogramRanges(model, checks);
    lines.push_back(markersLine(model, true));
    lines.push_back(legendLine(model));
    for (std::size_t bin = 0; bin < bins.bins().size(); ++bin)
    {
        const auto& item = bins.bins()[bin];
        lines.push_back(std::format("BIN {} {},{} {} {}", bin, hex(item.start), hex(item.end),
                                    item.count, model.histogramToolTip(bin)));
    }
}

void appendBox(Lines& lines, const MonteCarloMetricPlotModel& model, RangeChecks& checks)
{
    lines.push_back("TITLE " + model.title(PlotType::BOX_PLOT));
    lines.push_back("SUBTITLE " + model.subtitle());
    lines.push_back("AXES |" + model.valueAxisLabel());
    lines.push_back("CATEGORIES [" + model.branchName() + "] ROWS [" + model.metricLabel() + "]");
    lines.push_back("RANGES " + rangeText(NumberAxisAutoRange::boxValueRange(boxOf(model))));
    checkBoxRanges(model, checks);
    lines.push_back(markersLine(model, false));
    lines.push_back(legendLine(model));
    lines.push_back("BOX " + model.boxToolTip());
}

void appendMetricChart(Lines& lines, const MonteCarloMetricPlotModel& model, PlotType type,
                       RangeChecks& checks)
{
    lines.push_back("CHART " + model.branchName() + "|" + model.valueAxisLabel() + "|" +
                    (type == PlotType::HISTOGRAM ? "histogram" : "boxPlot"));
    if (!model.hasChart())
    {
        lines.push_back("TITLE " + model.title(type));
        lines.push_back("AXES |" + model.countAxisLabel());
        lines.emplace_back("PLACEHOLDER");
    }
    else if (type == PlotType::HISTOGRAM)
    {
        appendHistogram(lines, model, checks);
    }
    else
    {
        appendBox(lines, model, checks);
    }
    const std::string name = model.exportName();
    lines.push_back("EXPORT " + name + "|" + LandingDispersionPlotModel::safeFileName(name) +
                    ".png");
}

void appendMetricsPanel(Lines& lines, const MonteCarloResult& result, RangeChecks& checks)
{
    for (const MonteCarloFlightBranch& branch : result.getFlightBranches())
    {
        std::vector<MonteCarloMetricPlotModel> models;
        for (const MonteCarloMetric metric :
             MonteCarloMetricPlotModel::tableMetrics(result, branch.branchId()))
        {
            const Unit& unit =
                unitGroup(QtRocket::monteCarloMetricUnitGroup(metric)).getDefaultUnit();
            models.emplace_back(MonteCarloMetricPlotModel::inputOf(result, branch, metric,
                                                                   std::string(kSimulation)),
                                unit);
        }
        std::string table = std::format("TABLE {} rows={}", branch.branchName(), models.size());
        bool        first = true;
        for (const auto& model : models)
        {
            const int valid =
                model.statistics().has_value() ? model.statistics()->getSampleCount() : 0;
            table += std::format("{}{} valid={} / {}", first ? " " : "|", model.valueAxisLabel(),
                                 valid, result.getSettings().getRunCount());
            first = false;
        }
        lines.push_back(table);
        for (const auto& model : models)
        {
            appendMetricChart(lines, model, PlotType::HISTOGRAM, checks);
            appendMetricChart(lines, model, PlotType::BOX_PLOT, checks);
        }
    }
}

void appendSeries(Lines& lines, const LandingDispersionPlotModel& model)
{
    for (std::size_t s = 0; s < model.series().size(); ++s)
    {
        const auto& series = model.series()[s];
        lines.push_back(std::format("SERIES {} {} legend={} count={}", s, series.name,
                                    series.visibleInLegend, series.points.size()));
        for (std::size_t i = 0; i < series.points.size(); ++i)
        {
            if (s < 4 || i % 12 == 0)
            {
                lines.push_back(std::format("POINT {} {} {},{} {}", s, i, hex(series.points[i].x),
                                            hex(series.points[i].y),
                                            model.toolTip(series.kind, i)));
            }
        }
    }
}

void appendLandingChart(Lines& lines, const MonteCarloResult& result, const LandingBody* body)
{
    const Unit&                      unit = unitGroup(UnitGroupId::DISTANCE).getDefaultUnit();
    const LandingDispersionPlotModel model(
        LandingDispersionPlotModel::inputOf(result, body, std::string(kSimulation)), unit);
    lines.push_back("BODY " + (body == nullptr ? std::string("none")
                                               : body->bodyId() + "|" + body->branchName()));
    lines.push_back("TITLE " + model.title());
    lines.push_back("SUBTITLE " + model.subtitle());
    lines.push_back("AXES " + model.eastAxisLabel() + "|" + model.northAxisLabel());
    appendSeries(lines, model);
    for (const double aspect : {540.0 / 420.0, 1.0, 3.0, 0.25})
    {
        const auto fit = model.fittedRanges(aspect);
        lines.push_back("FIT " + hex(aspect) + " " + rangeText(fit.x) + "|" + rangeText(fit.y));
    }
    const std::string name = model.exportName();
    lines.push_back("EXPORT " + name + "|" + LandingDispersionPlotModel::safeFileName(name) +
                    ".png");
}

void appendPass(Lines& lines, std::string_view name, const MonteCarloResult& result,
                RangeChecks& checks)
{
    lines.push_back("== PASS " + std::string(name));
    for (const MonteCarloMetric metric : QtRocket::kAllMonteCarloMetrics)
    {
        lines.push_back(
            "UNIT " + std::string(QtRocket::monteCarloMetricName(metric)) + " " +
            unitGroup(QtRocket::monteCarloMetricUnitGroup(metric)).getDefaultUnit().getUnit());
    }
    appendMetricsPanel(lines, result, checks);
    for (const LandingBody& body : result.getLandingBodies())
    {
        appendLandingChart(lines, result, &body);
    }
    appendLandingChart(lines, result, nullptr);
}

void appendLabels(Lines& lines)
{
    lines.emplace_back("== LABELS");
    for (const MonteCarloMetric metric : QtRocket::kAllMonteCarloMetrics)
    {
        lines.push_back(std::format("METRIC_LABEL {} key={} label={}",
                                    QtRocket::monteCarloMetricName(metric),
                                    MonteCarloChartText::metricLabelKey(metric),
                                    MonteCarloChartText::englishMetricLabel(metric)));
    }
}

void appendExportScales(Lines& lines)
{
    lines.emplace_back("== EXPORT_SCALE");
    for (const int width : {std::numeric_limits<int>::min(),
                            -5,
                            0,
                            1,
                            100,
                            399,
                            400,
                            401,
                            479,
                            480,
                            481,
                            540,
                            599,
                            600,
                            800,
                            900,
                            1199,
                            1200,
                            1201,
                            2399,
                            2400,
                            3000,
                            std::numeric_limits<int>::max()})
    {
        lines.push_back(std::format("EXPORT_SCALE {} {}", width,
                                    LandingDispersionPlotModel::exportScale(width)));
    }
}

void appendSafeFileNames(Lines& lines)
{
    lines.emplace_back("== SAFE_FILE_NAME");
    // The probe's names: U+00E9, U+00FC and U+1F680 in UTF-8.
    for (const std::string_view name :
         {std::string_view("Simulation 1-Main/body-dispersion"), std::string_view(""),
          std::string_view("plain_name-1.2"), std::string_view("  two  spaces  "),
          std::string_view("a//b\\\\c"),
          std::string_view("caf\xC3\xA9 \xC3\xBC"
                           "ber"),
          std::string_view("rocket \xF0\x9F\x9A\x80 launch"), std::string_view("tab\there"),
          std::string_view("---"),
          std::string_view("Sim 1/Main <x>-Booster <B> & \"C\"-landing-dispersion"),
          std::string_view(".."), std::string_view("\xC3\xA9")})
    {
        lines.push_back(std::format("SAFE_FILE_NAME [{}] [{}]", name,
                                    LandingDispersionPlotModel::safeFileName(name)));
    }
}

/// QtRocket's whole transcript, in the probe's order.
[[nodiscard]] Lines qtRocketTranscript(RangeChecks& checks)
{
    const DefaultUnitsGuard units;
    const MonteCarloResult  result = probeResult();
    Lines                   lines;
    appendLabels(lines);
    UnitGroup::setDefaultMetricUnits();
    appendPass(lines, "metric", result, checks);
    UnitGroup::setDefaultImperialUnits();
    appendPass(lines, "imperial", result, checks);
    UnitGroup::setDefaultMetricUnits();
    appendExportScales(lines);
    appendSafeFileNames(lines);
    return lines;
}

// ============================================================================== the comparison

/// Whether @p line holds numbers that cos or sin reach: an ellipse's point or a fit.
[[nodiscard]] bool isToleranceLine(std::string_view line)
{
    return line.starts_with("POINT 4 ") || line.starts_with("POINT 5 ") ||
           line.starts_with("POINT 6 ") || line.starts_with("FIT ");
}

/// The double of a 16-digit hexadecimal of raw bits, or nullopt for any other text.
[[nodiscard]] std::optional<double> parseHex(std::string_view text)
{
    if (text.size() != 16)
    {
        return std::nullopt;
    }
    std::uint64_t bits = 0;
    for (const char c : text)
    {
        int digit = 0;
        if (c >= '0' && c <= '9')
        {
            digit = c - '0';
        }
        else if (c >= 'a' && c <= 'f')
        {
            digit = c - 'a' + 10;
        }
        else
        {
            return std::nullopt;
        }
        bits = (bits << 4U) | static_cast<std::uint64_t>(digit);
    }
    return std::bit_cast<double>(bits);
}

/// @p line cut at ' ', ',' and '|'.
[[nodiscard]] std::vector<std::string_view> tokensOf(std::string_view line)
{
    std::vector<std::string_view> tokens;
    std::size_t                   start = 0;
    for (std::size_t i = 0; i <= line.size(); ++i)
    {
        if (i == line.size() || line[i] == ' ' || line[i] == ',' || line[i] == '|')
        {
            tokens.push_back(line.substr(start, i - start));
            start = i + 1;
        }
    }
    return tokens;
}

/// Whether @p actual matches @p expected: the same text, the numbers within a relative 1e-12
/// with a floor of 1e-9 (the unit's) for a coordinate that is zero but for rounding.
[[nodiscard]] bool toleranceLinesMatch(std::string_view expected, std::string_view actual)
{
    const auto expectedTokens = tokensOf(expected);
    const auto actualTokens   = tokensOf(actual);
    if (expectedTokens.size() != actualTokens.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < expectedTokens.size(); ++i)
    {
        const auto javaValue = parseHex(expectedTokens[i]);
        const auto ownValue  = parseHex(actualTokens[i]);
        if (!javaValue.has_value() || !ownValue.has_value())
        {
            if (expectedTokens[i] != actualTokens[i])
            {
                return false;
            }
            continue;
        }
        const double tolerance =
            (1.0e-12 * std::max(std::abs(*javaValue), std::abs(*ownValue))) + 1.0e-9;
        if (!(std::abs(*javaValue - *ownValue) <= tolerance))
        {
            return false;
        }
    }
    return true;
}

/// The lines of @p actual that differ from the transcript's, with their numbers.
[[nodiscard]] std::vector<std::string> transcriptDifferences(const Lines& actual)
{
    std::vector<std::string> differences;
    if (actual.size() != kMonteCarloChartsProbeTranscript.size())
    {
        differences.push_back(std::format("{} lines, OpenRocket {}", actual.size(),
                                          kMonteCarloChartsProbeTranscript.size()));
    }
    const std::size_t count = std::min(actual.size(), kMonteCarloChartsProbeTranscript.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::string_view expected = kMonteCarloChartsProbeTranscript.at(i);
        if (actual[i] == expected ||
            (isToleranceLine(expected) && toleranceLinesMatch(expected, actual[i])))
        {
            continue;
        }
        differences.push_back(std::format("line {}:\n  OpenRocket: {}\n  QtRocket:   {}", i + 1,
                                          expected, actual[i]));
    }
    return differences;
}

// ================================================================================== the tests

TEST(MonteCarloChartsProbe, TheChartsAreOpenRocketsForTheProbesResult)
{
    RangeChecks checks;
    const Lines lines       = qtRocketTranscript(checks);
    const auto  differences = transcriptDifferences(lines);
    EXPECT_TRUE(differences.empty()) << differences.size() << " differences, the first:\n"
                                     << (differences.empty() ? "" : differences.front());
    EXPECT_TRUE(checks.failures.empty())
        << (checks.failures.empty() ? std::string() : checks.failures.front());
}

TEST(MonteCarloChartsProbe, Bug159WidensTheRangesOfTheTwoMetricsWhoseNominalValueLiesOutside)
{
    // The maximum velocity (nominal 140 m/s above 109.5) and the maximum acceleration (nominal
    // 9 m/s^2 below a zero spread at 10), each a histogram and a box plot, in two units.
    RangeChecks checks;
    static_cast<void>(qtRocketTranscript(checks));
    EXPECT_EQ(checks.bug159Charts, 8);
}

}  // namespace
