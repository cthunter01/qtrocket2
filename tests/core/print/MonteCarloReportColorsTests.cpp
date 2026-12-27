#include "QtRocket/print/MonteCarloReportColors.h"

#include <gtest/gtest.h>

#include "QtRocket/util/Color.h"

// MonteCarloReportColors: the colours of the Monte Carlo report's charts, OpenRocket's light
// theme's (FlatLightLaf.properties at commit 5f164fd0e, "OR.colors.monteCarlo.report.*", whose
// eight-digit values end with the alpha). MonteCarloReportChartsGolden compares them with what
// OpenRocket's charts are drawn with.

namespace
{

using QtRocket::Color;
using QtRocket::MonteCarloReportColors;

TEST(MonteCarloReportColors, AreTheLightThemes)
{
    EXPECT_EQ(MonteCarloReportColors::kBackground, (Color{255, 255, 255}));
    EXPECT_EQ(MonteCarloReportColors::kText, (Color{32, 32, 32}));
    EXPECT_EQ(MonteCarloReportColors::kGrid, (Color{196, 196, 196}));
    EXPECT_EQ(MonteCarloReportColors::kLanding, (Color{0, 114, 178, 155}));
    EXPECT_EQ(MonteCarloReportColors::kHistogram, (Color{0, 114, 178}));
    EXPECT_EQ(MonteCarloReportColors::kBoxFill, (Color{0, 114, 178, 85}));
    EXPECT_EQ(MonteCarloReportColors::kMedian, (Color{32, 32, 32}));
    EXPECT_EQ(MonteCarloReportColors::kInterval, (Color{0, 125, 90, 55}));
    EXPECT_EQ(MonteCarloReportColors::kNominal, (Color{230, 159, 0}));
    EXPECT_EQ(MonteCarloReportColors::kMean, (Color{213, 94, 0}));
    EXPECT_EQ(MonteCarloReportColors::kLaunchPad, (Color{170, 40, 145}));
    EXPECT_EQ(MonteCarloReportColors::kEllipse, (Color{0, 125, 90}));
}

}  // namespace
