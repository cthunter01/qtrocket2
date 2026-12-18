#include "QtRocket/gui/dialogs/simulation/MonteCarloLabels.h"

#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

// The names OpenRocket's Monte Carlo screens share (MonteCarloLabels): the English texts of
// messages.properties.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloLabelsTest = Gui::Test::GuiTest;

/// MonteCarloLabels::parameter() of every parameter, in their order.
[[nodiscard]] QStringList parameterNames()
{
    QStringList names;
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        names.push_back(MonteCarloLabels::parameter(parameter));
    }
    return names;
}

/// MonteCarloLabels::distribution() of every distribution, in their order.
[[nodiscard]] QStringList distributionNames()
{
    QStringList names;
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        names.push_back(MonteCarloLabels::distribution(distribution));
    }
    return names;
}

/// Whether MonteCarloLabels::metric() of every metric is the metric chart's label.
[[nodiscard]] testing::AssertionResult metricsAreTheChartsLabels()
{
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        if (MonteCarloLabels::metric(metric) != MonteCarloMetricPlot::metricLabel(metric))
        {
            return testing::AssertionFailure() << monteCarloMetricName(metric);
        }
    }
    return testing::AssertionSuccess();
}

TEST_F(MonteCarloLabelsTest, TheParametersAreNamedAsInOpenRocket)
{
    EXPECT_EQ(
        parameterNames(),
        (QStringList{QStringLiteral("Wind speed"), QStringLiteral("Wind direction"),
                     QStringLiteral("Air density"), QStringLiteral("Guide tilt"),
                     QStringLiteral("Guide azimuth"), QStringLiteral("Total mass"),
                     QStringLiteral("Axial CG"), QStringLiteral("Axial drag"),
                     QStringLiteral("Normal force and moments"), QStringLiteral("Motor thrust"),
                     QStringLiteral("Ignition timing"), QStringLiteral("Recovery drag area"),
                     QStringLiteral("Deployment timing")}));
}

TEST_F(MonteCarloLabelsTest, TheDistributionsAreNamedAsInOpenRocket)
{
    EXPECT_EQ(distributionNames(),
              (QStringList{QStringLiteral("Normal (1\u03c3)"), QStringLiteral("Uniform (\u00b1)"),
                           QStringLiteral("Log-normal (1\u03c3 of log)")}));
}

TEST_F(MonteCarloLabelsTest, TheMetricsAreTheChartsNames)
{
    EXPECT_TRUE(metricsAreTheChartsLabels());
    EXPECT_EQ(MonteCarloLabels::metric(MonteCarloMetric::APOGEE_ALTITUDE),
              QStringLiteral("Apogee"));
    EXPECT_EQ(MonteCarloLabels::metric(MonteCarloMetric::LANDING_VELOCITY),
              QStringLiteral("Landing velocity"));
}

}  // namespace

}  // namespace QtRocket::Gui
