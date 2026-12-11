#pragma once

// The core's Milestone 7 chart pins: what JFreeChart 1.5.6 and OpenRocket's Monte Carlo metric
// charts compute for the histogram bins, the box statistics and the axes' automatic ranges, which
// tools/openrocket-plots writes into tests/data/goldens/plots/m7-chart-pins.json (M7ChartsProbe;
// its README.md says how the table is made and what it holds). Test-only, Qt-free:
// QtRocket_test_support, so that the GUI's tests of the Monte Carlo charts can compare with the
// same table.
//
// Every double is JFreeChart's to the last bit (only + - * / and comparisons make them, and the
// reader keeps the bits: -0.0, NaN and the infinities included); plot/HistogramBins,
// plot/BoxAndWhiskerStatistics and plot/NumberAxisAutoRange are compared exactly.

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The schema version of the table (gen_m7_chart_pins.py's SCHEMA_VERSION).
inline constexpr int kM7ChartPinsSchemaVersion = 1;

/// A range [lower, upper] of JFreeChart's, nullopt for its null (no data).
using ChartPinRange = std::optional<std::array<double, 2>>;

/// NumberAxis.autoAdjustRange() over a data range with an axis' settings.
struct ChartPinAutoRange
{
    /// The name of the settings in the probe ("default", "noZero", ...).
    std::string   settings;
    ChartPinRange data;
    bool          includesZero{true};
    bool          stickyZero{true};
    /// "FULL", "POSITIVE" or "NEGATIVE".
    std::string rangeType;
    double      fixedAutoRange{0.0};
    double      minimumSize{0.0};
    double      lowerMargin{0.0};
    double      upperMargin{0.0};
    /// The axis' range; nullopt where JFreeChart threw (error).
    ChartPinRange range;
    /// "<exception class>: <message>" where JFreeChart threw, else empty.
    std::string error;
};

/// A bin of a HistogramDataset: its start and end, its count and its x value.
struct ChartPinBin
{
    double start{0.0};
    double end{0.0};
    int    count{0};
    double x{0.0};
};

/// HistogramDataset.addSeries() with a bin count, over the values' range or a given one.
struct ChartPinSeries
{
    std::string name;
    int         bins{0};
    /// The given range, nullopt for the values' own.
    ChartPinRange       range;
    std::vector<double> values;
    /// The bins; nullopt where JFreeChart threw (error).
    std::optional<std::vector<ChartPinBin>> result;
    std::string                             error;
};

/// OpenRocket's metric histogram of a value set and the axes of its chart.
struct ChartPinHistogram
{
    std::vector<ChartPinBin> bins;
    /// The chart's axes; nullopt where JFreeChart cannot draw it (chartError).
    ChartPinRange xRange;
    ChartPinRange yRange;
    std::string   chartError;
};

/// JFreeChart's box statistics of a value set and the value axis of OpenRocket's box chart.
struct ChartPinBox
{
    double              mean{0.0};
    double              median{0.0};
    double              q1{0.0};
    double              q3{0.0};
    double              minRegular{0.0};
    double              maxRegular{0.0};
    double              minOutlier{0.0};
    double              maxOutlier{0.0};
    std::vector<double> outliers;
    /// The chart's value axis; nullopt where JFreeChart cannot draw it (chartError).
    ChartPinRange valueRange;
    std::string   chartError;
};

/// A value set (in the SI unit of distance) with its histogram and box plot.
struct ChartPinValueSet
{
    std::string         name;
    std::vector<double> values;
    ChartPinHistogram   histogram;
    ChartPinBox         box;
};

/// The table.
struct M7ChartPins
{
    int         schemaVersion{0};
    std::string openrocketCommit;
    std::string openrocketVersion;
    bool        dirty{false};
    std::string jfreechart;
    /// [sample count, MonteCarloMetricsPanel.binsForSampleCount()].
    std::vector<std::array<int, 2>> binsForSampleCount;
    std::vector<ChartPinAutoRange>  autoRanges;
    std::vector<ChartPinSeries>     histogramSeries;
    std::vector<ChartPinValueSet>   valueSets;
};

/// tests/data/goldens/plots/m7-chart-pins.json, read and parsed once per process; the Error of
/// a file that cannot be read or that lacks a member of the schema.
[[nodiscard]] const Result<M7ChartPins>& m7ChartPins();

}  // namespace QtRocket::Test
