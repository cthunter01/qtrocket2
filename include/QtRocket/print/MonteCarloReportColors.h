#pragma once

#include "QtRocket/util/Color.h"

namespace QtRocket
{

/// The colours of the Monte Carlo report's charts (MonteCarloReportCharts): the light theme's
/// values of OpenRocket's twelve theme keys "OR.colors.monteCarlo.report.*"
/// (FlatLightLaf.properties; each constant names its key as UITheme.Keys does).
///
/// They are fixed: OpenRocket's three themes hold the same twelve values, so that a printed
/// chart has the same colours whatever the application's theme is, and QtRocket has one set of
/// them, for every theme.
struct MonteCarloReportColors
{
    /// MONTE_CARLO_REPORT_BACKGROUND: the chart's and the plot's.
    static constexpr Color kBackground{0xFF, 0xFF, 0xFF};
    /// MONTE_CARLO_REPORT_TEXT: the titles, the axes' labels, lines and ticks, the legend.
    static constexpr Color kText{0x20, 0x20, 0x20};
    /// MONTE_CARLO_REPORT_GRID: the grid lines and the plot's outline.
    static constexpr Color kGrid{0xC4, 0xC4, 0xC4};
    /// MONTE_CARLO_REPORT_LANDING: the dispersed landings.
    static constexpr Color kLanding{0x00, 0x72, 0xB2, 0x9B};
    /// MONTE_CARLO_REPORT_HISTOGRAM: the histogram's bars, the box's outline and whiskers.
    static constexpr Color kHistogram{0x00, 0x72, 0xB2};
    /// MONTE_CARLO_REPORT_BOX_FILL: the box.
    static constexpr Color kBoxFill{0x00, 0x72, 0xB2, 0x55};
    /// MONTE_CARLO_REPORT_MEDIAN: the median's line in the box.
    static constexpr Color kMedian{0x20, 0x20, 0x20};
    /// MONTE_CARLO_REPORT_INTERVAL: the histogram's 5 % to 95 % interval (drawn with
    /// MonteCarloReportCharts::kIntervalOpacity on top of its alpha).
    static constexpr Color kInterval{0x00, 0x7D, 0x5A, 0x37};
    /// MONTE_CARLO_REPORT_NOMINAL: the nominal landing and the nominal value's line.
    static constexpr Color kNominal{0xE6, 0x9F, 0x00};
    /// MONTE_CARLO_REPORT_MEAN: the mean landing and the mean's line.
    static constexpr Color kMean{0xD5, 0x5E, 0x00};
    /// MONTE_CARLO_REPORT_LAUNCH_PAD: the launch pad.
    static constexpr Color kLaunchPad{0xAA, 0x28, 0x91};
    /// MONTE_CARLO_REPORT_ELLIPSE: the 1, 2 and 3 sigma ellipses.
    static constexpr Color kEllipse{0x00, 0x7D, 0x5A};
};

}  // namespace QtRocket
