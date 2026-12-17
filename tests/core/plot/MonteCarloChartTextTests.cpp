#include "QtRocket/plot/MonteCarloChartText.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

// The Monte Carlo charts' shared texts: OpenRocket's MonteCarloLabels' metric keys and their
// English texts (the probe monte-carlo-charts pins every one: monte_carlo_charts_probe_tests.cpp)
// and fill(), the models' QString::arg().

namespace
{

using QtRocket::MonteCarloChartText;
using QtRocket::MonteCarloMetric;

/// fill() of @p textTemplate with @p arguments.
template <std::size_t N>
[[nodiscard]] std::string filled(std::string_view                       textTemplate,
                                 const std::array<std::string_view, N>& arguments)
{
    return MonteCarloChartText::fill(textTemplate, arguments);
}

// Port of MonteCarloMetricsPanelTest.testApogeeUsesTheExistingSimulationMetricLabel.
TEST(MonteCarloChartText, ApogeeUsesTheExistingSimulationMetricLabel)
{
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::APOGEE_ALTITUDE),
              "simpanel.col.Apogee");
}

TEST(MonteCarloChartText, EveryMetricHasOpenRocketsKeyAndEnglishText)
{
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::MAXIMUM_VELOCITY),
              "MaximumVelocityParameter.name");
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::MAXIMUM_MACH),
              "LandingDispersionResultsDlg.metric.maximum_mach");
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::MAXIMUM_ACCELERATION),
              "MaximumAccelerationParameter.name");
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::TIME_TO_APOGEE),
              "simpanel.col.Timetoapogee");
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::FLIGHT_TIME),
              "simpanel.col.Flighttime");
    EXPECT_EQ(MonteCarloChartText::metricLabelKey(MonteCarloMetric::LANDING_VELOCITY),
              "LandingDispersionResultsDlg.metric.landing_velocity");

    const auto labels = MonteCarloChartText::englishMetricLabels();
    EXPECT_EQ(labels.at(0), "Apogee");
    EXPECT_EQ(labels.at(2), "Maximum Mach number");
    EXPECT_EQ(labels.at(6), "Landing velocity");
    EXPECT_EQ(MonteCarloChartText::englishMetricLabel(MonteCarloMetric::TIME_TO_APOGEE),
              "Time to apogee");
}

// Port of MonteCarloMetricsPanelTest.testMetricChartTitleIdentifiesThePlotAndMetric: Java's
// String.format() of "%s" is fill() of Qt's "%1" (the GUI's tr() texts).
TEST(MonteCarloChartText, MetricChartTitleIdentifiesThePlotAndMetric)
{
    EXPECT_EQ(
        filled("Monte Carlo histogram \xE2\x80\x94 %1", std::array<std::string_view, 1>{"Apogee"}),
        "Monte Carlo histogram \xE2\x80\x94 Apogee");
}

TEST(MonteCarloChartText, FillPutsEachArgumentAtItsNumber)
{
    EXPECT_EQ(filled("%1 \xC2\xB7 %2 of %3 \xC2\xB7 seed %4",
                     std::array<std::string_view, 4>{"Sustainer", "487", "500", "24680"}),
              "Sustainer \xC2\xB7 487 of 500 \xC2\xB7 seed 24680");
    EXPECT_EQ(filled("%2-%1", std::array<std::string_view, 2>{"a", "b"}), "b-a");
    EXPECT_EQ(filled("%1%1", std::array<std::string_view, 1>{"x"}), "xx");
}

TEST(MonteCarloChartText, FillReplacesInOnePass)
{
    // An argument that holds a placeholder stays as it is (QString::arg() of several arguments).
    EXPECT_EQ(filled("%1 and %2", std::array<std::string_view, 2>{"%2", "b"}), "%2 and b");
}

TEST(MonteCarloChartText, FillKeepsWhatIsNoPlaceholderOfAnArgument)
{
    const std::array<std::string_view, 1> one{"x"};
    EXPECT_EQ(filled("100% of %1", one), "100% of x");
    EXPECT_EQ(filled("%1 %2 %0", one), "x %2 %0");
    EXPECT_EQ(filled("ends with %", one), "ends with %");
    EXPECT_EQ(filled("", one), "");
    EXPECT_EQ(filled("%1", std::array<std::string_view, 1>{""}), "");
}

TEST(MonteCarloChartText, FillReadsTwoDigitsAsQtDoes)
{
    const std::array<std::string_view, 12> arguments{"a", "-", "-", "-", "-", "-",
                                                     "-", "-", "-", "j", "-", "l"};
    EXPECT_EQ(filled("%10|%1|%12|%13|%123", arguments), "j|a|l|%13|l3");
}

}  // namespace
