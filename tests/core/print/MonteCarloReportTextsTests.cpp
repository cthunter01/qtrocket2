#include "QtRocket/print/MonteCarloReportTexts.h"

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

// MonteCarloReportTexts: every default is the English text of OpenRocket's messages.properties
// (core/src/main/resources/l10n/messages.properties: the keys monteCarloReport.* at 3028-3060,
// LandingDispersionDlg.* at 1007-1043, LandingDispersionResultsDlg.* at 1069-1129 and the
// metrics' labels MonteCarloLabels.metricKey() names), each with its key here. A text's
// placeholder is Qt's %1 where the properties have Java's %s or %d.

namespace
{

using QtRocket::kAllMonteCarloDistributions;
using QtRocket::kAllMonteCarloMetrics;
using QtRocket::kAllMonteCarloParameters;
using QtRocket::MonteCarloChartText;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloReportTexts;

/// A text of messages.properties: its key, its English text as the file has it, and the default
/// that stands for it.
struct PropertiesText
{
    PropertiesText(std::string_view itsKey, std::string_view itsEnglish, std::string itsText)
      : key(itsKey), english(itsEnglish), text(std::move(itsText))
    {
    }

    std::string_view key;
    std::string_view english;
    std::string      text;
};

/// @p english with Java's one placeholder, %s or %d, as Qt's %1.
[[nodiscard]] std::string withQtPlaceholder(std::string_view english)
{
    std::string text{english};
    for (const std::string_view placeholder : {std::string_view{"%s"}, std::string_view{"%d"}})
    {
        const std::size_t at = text.find(placeholder);
        if (at != std::string::npos)
        {
            text.replace(at, placeholder.size(), "%1");
        }
    }
    return text;
}

/// The keys whose defaults are not their English texts, one line each.
[[nodiscard]] std::vector<std::string> wrongDefaults(const std::vector<PropertiesText>& texts)
{
    std::vector<std::string> wrong;
    for (const PropertiesText& entry : texts)
    {
        if (entry.text != withQtPlaceholder(entry.english))
        {
            wrong.push_back(std::format("{}: \"{}\"", entry.key, entry.text));
        }
    }
    return wrong;
}

}  // namespace

// The 29 texts of monteCarloReport.* that the report writes (of the other four, three are the
// charts' titles, their models', and .metrics.charts is used nowhere in OpenRocket).
TEST(MonteCarloReportTexts, TheReportsTextsAreTheProperties)
{
    const MonteCarloReportTexts       texts;
    const std::vector<PropertiesText> expected{
        {"monteCarloReport.title", "Monte Carlo analysis report", texts.title},
        {"monteCarloReport.noResults", "No Monte Carlo results were available for this report.",
         texts.noResults},
        {"monteCarloReport.omitted.title", "Omitted simulations", texts.omittedTitle},
        {"monteCarloReport.omitted.text", "No valid cached results were available for: %s.",
         texts.omittedText},
        {"monteCarloReport.configuration", "Flight configuration", texts.configuration},
        {"monteCarloReport.seed", "Seed", texts.seed},
        {"monteCarloReport.runs", "Dispersed runs", texts.runs},
        {"monteCarloReport.runtime", "Analysis runtime", texts.runtime},
        {"monteCarloReport.uncertainties", "Input uncertainties", texts.uncertainties},
        {"monteCarloReport.parameter", "Parameter", texts.parameter},
        {"monteCarloReport.distribution", "Distribution", texts.distribution},
        {"monteCarloReport.spread", "Spread", texts.spread},
        {"monteCarloReport.noUncertainties", "All parameters were fixed at their nominal values.",
         texts.noUncertainties},
        {"monteCarloReport.outcomes", "Trajectory outcomes", texts.outcomes},
        {"monteCarloReport.trajectory", "Flight branch or landing body", texts.trajectory},
        {"monteCarloReport.valid", "Valid", texts.valid},
        {"monteCarloReport.failed", "Failed or missing", texts.failed},
        {"monteCarloReport.total", "Total", texts.total},
        {"monteCarloReport.outcome.landing", "%s - landing", texts.outcomeLanding},
        {"monteCarloReport.outcome.metrics", "%s - flight metrics", texts.outcomeMetrics},
        {"monteCarloReport.landing.title", "Landing dispersion - %s", texts.landingTitle},
        {"monteCarloReport.validRuns", "Valid landing runs", texts.validRuns},
        {"monteCarloReport.meanRange", "Mean range from launch pad", texts.meanRange},
        {"monteCarloReport.meanBearing", "Mean bearing", texts.meanBearing},
        {"monteCarloReport.nominalRange", "Nominal range from launch pad", texts.nominalRange},
        {"monteCarloReport.nominalBearing", "Nominal bearing", texts.nominalBearing},
        // U+03C3 and U+00D7.
        {"monteCarloReport.ellipse", "%d\xCF\x83 ellipse (major \xC3\x97 minor)", texts.ellipse},
        {"monteCarloReport.majorAxisBearing", "Major-axis bearing", texts.majorAxisBearing},
        {"monteCarloReport.metrics.title", "Flight metrics - %s", texts.metricsTitle},
    };
    EXPECT_EQ(expected.size(), 29U);
    EXPECT_EQ(wrongDefaults(expected), std::vector<std::string>{});
}

// The eight headers of the metrics table, the results dialog's own columns, and its texts for a
// body without a landing and a table without a metric.
TEST(MonteCarloReportTexts, TheMetricsTablesTextsAreTheResultsDialogs)
{
    const MonteCarloReportTexts       texts;
    const std::vector<PropertiesText> expected{
        {"LandingDispersionResultsDlg.metrics.col.metric", "Metric", texts.columnMetric},
        {"LandingDispersionResultsDlg.metrics.col.nominal", "Nominal", texts.columnNominal},
        {"LandingDispersionResultsDlg.metrics.col.mean", "Mean", texts.columnMean},
        {"LandingDispersionResultsDlg.metrics.col.median", "Median", texts.columnMedian},
        {"LandingDispersionResultsDlg.metrics.col.standardDeviation", "Std. dev.",
         texts.columnStandardDeviation},
        {"LandingDispersionResultsDlg.metrics.col.p5", "P5", texts.columnP5},
        {"LandingDispersionResultsDlg.metrics.col.p95", "P95", texts.columnP95},
        {"LandingDispersionResultsDlg.metrics.col.valid", "Valid runs", texts.columnValid},
        {"LandingDispersionResultsDlg.msg.noSuccessfulLandings",
         "No dispersed run produced a landing for this body.", texts.noSuccessfulLandings},
        {"LandingDispersionResultsDlg.metrics.noMetric", "No flight metric available",
         texts.noMetric},
    };
    EXPECT_EQ(wrongDefaults(expected), std::vector<std::string>{});
}

// MonteCarloLabels.parameter(): "LandingDispersionDlg.parameter." and the parameter's key.
TEST(MonteCarloReportTexts, TheParametersNamesAreTheSetupDialogs)
{
    const MonteCarloReportTexts texts;
    using enum MonteCarloParameter;
    const std::vector<PropertiesText> expected{
        {"LandingDispersionDlg.parameter.windSpeed", "Wind speed", texts.parameterName(WIND_SPEED)},
        {"LandingDispersionDlg.parameter.windDirection", "Wind direction",
         texts.parameterName(WIND_DIRECTION)},
        {"LandingDispersionDlg.parameter.airDensity", "Air density",
         texts.parameterName(AIR_DENSITY)},
        {"LandingDispersionDlg.parameter.guideAngle", "Guide tilt",
         texts.parameterName(LAUNCH_GUIDE_ANGLE)},
        {"LandingDispersionDlg.parameter.guideDirection", "Guide azimuth",
         texts.parameterName(LAUNCH_GUIDE_DIRECTION)},
        {"LandingDispersionDlg.parameter.mass", "Total mass", texts.parameterName(TOTAL_MASS)},
        {"LandingDispersionDlg.parameter.axialCg", "Axial CG", texts.parameterName(CG_AXIAL)},
        {"LandingDispersionDlg.parameter.axialDrag", "Axial drag", texts.parameterName(AXIAL_DRAG)},
        {"LandingDispersionDlg.parameter.normalForce", "Normal force and moments",
         texts.parameterName(NORMAL_FORCE)},
        {"LandingDispersionDlg.parameter.thrust", "Motor thrust", texts.parameterName(THRUST)},
        {"LandingDispersionDlg.parameter.ignitionDelay", "Ignition timing",
         texts.parameterName(IGNITION_DELAY)},
        {"LandingDispersionDlg.parameter.recoveryDrag", "Recovery drag area",
         texts.parameterName(RECOVERY_DRAG)},
        {"LandingDispersionDlg.parameter.deploymentDelay", "Deployment timing",
         texts.parameterName(DEPLOYMENT_DELAY)},
    };
    EXPECT_EQ(expected.size(), kAllMonteCarloParameters.size());
    EXPECT_EQ(wrongDefaults(expected), std::vector<std::string>{});
}

// MonteCarloLabels.distribution(): "LandingDispersionDlg.distribution." and the distribution's
// key (U+03C3, U+00B1).
TEST(MonteCarloReportTexts, TheDistributionsNamesAreTheSetupDialogs)
{
    const MonteCarloReportTexts       texts;
    const std::vector<PropertiesText> expected{
        {"LandingDispersionDlg.distribution.normal", "Normal (1\xCF\x83)",
         texts.distributionName(MonteCarloDistribution::NORMAL)},
        {"LandingDispersionDlg.distribution.uniform", "Uniform (\xC2\xB1)",
         texts.distributionName(MonteCarloDistribution::UNIFORM)},
        {"LandingDispersionDlg.distribution.lognormal", "Log-normal (1\xCF\x83 of log)",
         texts.distributionName(MonteCarloDistribution::LOG_NORMAL)},
    };
    EXPECT_EQ(expected.size(), kAllMonteCarloDistributions.size());
    EXPECT_EQ(wrongDefaults(expected), std::vector<std::string>{});
}

// MonteCarloLabels.metric(): the texts of MonteCarloLabels.metricKey()'s keys, which
// MonteCarloChartText keeps.
TEST(MonteCarloReportTexts, TheMetricsLabelsAreTheChartsTexts)
{
    const MonteCarloReportTexts texts;
    using enum MonteCarloMetric;
    const std::vector<PropertiesText> expected{
        {"simpanel.col.Apogee", "Apogee", texts.metricLabel(APOGEE_ALTITUDE)},
        {"MaximumVelocityParameter.name", "Maximum velocity", texts.metricLabel(MAXIMUM_VELOCITY)},
        {"LandingDispersionResultsDlg.metric.maximum_mach", "Maximum Mach number",
         texts.metricLabel(MAXIMUM_MACH)},
        {"MaximumAccelerationParameter.name", "Maximum acceleration",
         texts.metricLabel(MAXIMUM_ACCELERATION)},
        {"simpanel.col.Timetoapogee", "Time to apogee", texts.metricLabel(TIME_TO_APOGEE)},
        {"simpanel.col.Flighttime", "Flight time", texts.metricLabel(FLIGHT_TIME)},
        {"LandingDispersionResultsDlg.metric.landing_velocity", "Landing velocity",
         texts.metricLabel(LANDING_VELOCITY)},
    };
    EXPECT_EQ(expected.size(), kAllMonteCarloMetrics.size());
    EXPECT_EQ(wrongDefaults(expected), std::vector<std::string>{});
    EXPECT_EQ(texts.metricLabels, MonteCarloChartText::englishMetricLabels());
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        EXPECT_EQ(MonteCarloChartText::metricLabelKey(kAllMonteCarloMetrics.at(i)),
                  expected[i].key);
    }
}

// QtRocket's own text, for the row of an outcomes table without a landing body and a flight
// branch (OpenRocket prints no such table and has no message for it).
TEST(MonteCarloReportTexts, TheOutcomesTablesRowIsQtRocketsOwn)
{
    EXPECT_EQ(MonteCarloReportTexts{}.noOutcome, "No landing body or flight branch was observed.");
}

// A text with an argument has the one placeholder %1, which MonteCarloChartText::fill() fills.
TEST(MonteCarloReportTexts, TheArgumentsGoIntoThePlaceholders)
{
    const MonteCarloReportTexts           texts;
    const std::array<std::string_view, 1> name{"Sustainer"};
    const std::array<std::string_view, 1> names{"Simulation 1, Simulation 2"};
    const std::array<std::string_view, 1> sigma{"2"};
    EXPECT_EQ(MonteCarloChartText::fill(texts.omittedText, names),
              "No valid cached results were available for: Simulation 1, Simulation 2.");
    EXPECT_EQ(MonteCarloChartText::fill(texts.outcomeLanding, name), "Sustainer - landing");
    EXPECT_EQ(MonteCarloChartText::fill(texts.outcomeMetrics, name), "Sustainer - flight metrics");
    EXPECT_EQ(MonteCarloChartText::fill(texts.landingTitle, name),
              "Landing dispersion - Sustainer");
    EXPECT_EQ(MonteCarloChartText::fill(texts.metricsTitle, name), "Flight metrics - Sustainer");
    EXPECT_EQ(MonteCarloChartText::fill(texts.ellipse, sigma),
              "2\xCF\x83 ellipse (major \xC3\x97 minor)");
}
