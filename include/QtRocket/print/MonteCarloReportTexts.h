#pragma once

#include <array>
#include <cstddef>
#include <string>

#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket
{

/// The texts of the Monte Carlo report (MonteCarloReportModel), each with the English text of
/// OpenRocket's messages.properties as its default and its key beside it. The core is Qt-free and
/// translates nothing: the GUI gives the tr() of each.
///
/// A text with an argument has Qt's placeholder %1 where Java's has %s or %d; the model fills it
/// with MonteCarloChartText::fill(). The labels "R50", "R90" and "R95" are literals of the
/// report, as in OpenRocket, and so are the units' names and the signs around the numbers.
///
/// The charts' titles (monteCarloReport.landing.chartTitle, .metrics.chartTitle and
/// .metrics.boxPlotTitle) are not here: they belong to the charts' models. OpenRocket uses
/// monteCarloReport.metrics.charts nowhere.
struct MonteCarloReportTexts
{
    /// monteCarloReport.title
    std::string title{"Monte Carlo analysis report"};
    /// monteCarloReport.noResults
    std::string noResults{"No Monte Carlo results were available for this report."};
    /// monteCarloReport.omitted.title
    std::string omittedTitle{"Omitted simulations"};
    /// monteCarloReport.omitted.text; %1: the omitted simulations' names, joined by ", "
    std::string omittedText{"No valid cached results were available for: %1."};

    /// monteCarloReport.configuration
    std::string configuration{"Flight configuration"};
    /// monteCarloReport.seed
    std::string seed{"Seed"};
    /// monteCarloReport.runs
    std::string runs{"Dispersed runs"};
    /// monteCarloReport.runtime
    std::string runtime{"Analysis runtime"};

    /// monteCarloReport.uncertainties
    std::string uncertainties{"Input uncertainties"};
    /// monteCarloReport.parameter
    std::string parameter{"Parameter"};
    /// monteCarloReport.distribution
    std::string distribution{"Distribution"};
    /// monteCarloReport.spread
    std::string spread{"Spread"};
    /// monteCarloReport.noUncertainties
    std::string noUncertainties{"All parameters were fixed at their nominal values."};

    /// monteCarloReport.outcomes
    std::string outcomes{"Trajectory outcomes"};
    /// monteCarloReport.trajectory
    std::string trajectory{"Flight branch or landing body"};
    /// monteCarloReport.valid
    std::string valid{"Valid"};
    /// monteCarloReport.failed
    std::string failed{"Failed or missing"};
    /// monteCarloReport.total
    std::string total{"Total"};
    /// monteCarloReport.outcome.landing; %1: the landing body's name
    std::string outcomeLanding{"%1 - landing"};
    /// monteCarloReport.outcome.metrics; %1: the flight branch's name
    std::string outcomeMetrics{"%1 - flight metrics"};

    /// monteCarloReport.landing.title; %1: the landing body's name
    std::string landingTitle{"Landing dispersion - %1"};
    /// monteCarloReport.validRuns
    std::string validRuns{"Valid landing runs"};
    /// monteCarloReport.meanRange
    std::string meanRange{"Mean range from launch pad"};
    /// monteCarloReport.meanBearing
    std::string meanBearing{"Mean bearing"};
    /// monteCarloReport.nominalRange
    std::string nominalRange{"Nominal range from launch pad"};
    /// monteCarloReport.nominalBearing
    std::string nominalBearing{"Nominal bearing"};
    /// monteCarloReport.ellipse; %1: the sigma, 1, 2 or 3 (U+03C3, U+00D7)
    std::string ellipse{"%1\xCF\x83 ellipse (major \xC3\x97 minor)"};
    /// monteCarloReport.majorAxisBearing
    std::string majorAxisBearing{"Major-axis bearing"};

    /// monteCarloReport.metrics.title; %1: the flight branch's name
    std::string metricsTitle{"Flight metrics - %1"};

    /// LandingDispersionResultsDlg.metrics.col.metric
    std::string columnMetric{"Metric"};
    /// LandingDispersionResultsDlg.metrics.col.nominal
    std::string columnNominal{"Nominal"};
    /// LandingDispersionResultsDlg.metrics.col.mean
    std::string columnMean{"Mean"};
    /// LandingDispersionResultsDlg.metrics.col.median
    std::string columnMedian{"Median"};
    /// LandingDispersionResultsDlg.metrics.col.standardDeviation
    std::string columnStandardDeviation{"Std. dev."};
    /// LandingDispersionResultsDlg.metrics.col.p5
    std::string columnP5{"P5"};
    /// LandingDispersionResultsDlg.metrics.col.p95
    std::string columnP95{"P95"};
    /// LandingDispersionResultsDlg.metrics.col.valid
    std::string columnValid{"Valid runs"};

    /// LandingDispersionResultsDlg.msg.noSuccessfulLandings
    std::string noSuccessfulLandings{"No dispersed run produced a landing for this body."};

    /// The parameters' names, by ordinal() (MonteCarloLabels.parameter()):
    /// LandingDispersionDlg.parameter.windSpeed, .windDirection, .airDensity, .guideAngle,
    /// .guideDirection, .mass, .axialCg, .axialDrag, .normalForce, .thrust, .ignitionDelay,
    /// .recoveryDrag and .deploymentDelay
    std::array<std::string, kMonteCarloParameterCount> parameterNames{
        "Wind speed",       "Wind direction",  "Air density",
        "Guide tilt",       "Guide azimuth",   "Total mass",
        "Axial CG",         "Axial drag",      "Normal force and moments",
        "Motor thrust",     "Ignition timing", "Recovery drag area",
        "Deployment timing"};

    /// The distributions' names, in declaration order (MonteCarloLabels.distribution()):
    /// LandingDispersionDlg.distribution.normal, .uniform and .lognormal (U+03C3, U+00B1)
    std::array<std::string, kAllMonteCarloDistributions.size()> distributionNames{
        "Normal (1\xCF\x83)", "Uniform (\xC2\xB1)", "Log-normal (1\xCF\x83 of log)"};

    /// The metrics' labels, by ordinal() (MonteCarloLabels.metric()): the texts of
    /// MonteCarloChartText::metricLabelKey()
    std::array<std::string, kMonteCarloMetricCount> metricLabels{
        MonteCarloChartText::englishMetricLabels()};

    // The comment is formatted by hand: the marker stays on one line, unbroken, so that it is
    // found when the bug gets its number.
    // clang-format off
    /// LandingDispersionResultsDlg.metrics.noMetric: the row of a metrics table without a metric.
    /// OpenRocket bug (to be numbered): A table without a body row is not printed
    /// OpenRocket's table has no row there, and nothing of it is printed (MonteCarloReportModel).
    // clang-format on
    std::string noMetric{"No flight metric available"};
    /// The row of an outcomes table without a landing body and a flight branch, for the same
    /// bug: QtRocket's own text (OpenRocket has no message for it).
    std::string noOutcome{"No landing body or flight branch was observed."};

    /// The name of the parameter @p which.
    [[nodiscard]] const std::string& parameterName(MonteCarloParameter which) const
    {
        return parameterNames.at(ordinal(which));
    }

    /// The name of the distribution @p which.
    [[nodiscard]] const std::string& distributionName(MonteCarloDistribution which) const
    {
        return distributionNames.at(static_cast<std::size_t>(which));
    }

    /// The label of @p metric.
    [[nodiscard]] const std::string& metricLabel(MonteCarloMetric metric) const
    {
        return metricLabels.at(ordinal(metric));
    }
};

}  // namespace QtRocket
