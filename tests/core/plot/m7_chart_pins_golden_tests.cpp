// The core's ports of JFreeChart 1.5.6 for Milestone 7's charts (plot/HistogramBins,
// plot/BoxAndWhiskerStatistics, plot/NumberAxisAutoRange) against what JFreeChart and OpenRocket's
// MonteCarloMetricsPanel themselves compute: the table m7-chart-pins.json of tools/openrocket-plots
// (M7ChartsProbe), compared to the last bit (only + - * / and comparisons make the values).

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/util/BugError.h"
#include "goldens/GoldenData.h"
#include "plot/M7ChartPins.h"

namespace
{

using QtRocket::BoxAndWhiskerStatistics;
using QtRocket::BugError;
using QtRocket::HistogramBins;
using QtRocket::NumberAxisAutoRange;
using QtRocket::Test::ChartPinAutoRange;
using QtRocket::Test::ChartPinBin;
using QtRocket::Test::ChartPinBox;
using QtRocket::Test::ChartPinRange;
using QtRocket::Test::ChartPinSeries;
using QtRocket::Test::ChartPinValueSet;
using QtRocket::Test::M7ChartPins;
using Differences = std::vector<std::string>;

[[nodiscard]] const M7ChartPins* chartPinsOrFail()
{
    const auto& pins = QtRocket::Test::m7ChartPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().toString();
        return nullptr;
    }
    return &*pins;
}

/// Whether @p a and @p b are the same double: the same bits, or both NaN.
[[nodiscard]] bool sameDouble(double a, double b)
{
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b) ||
           (std::isnan(a) && std::isnan(b));
}

/// Adds "<what>: <actual> (want <wanted>)" to @p differences unless they are the same double.
void compareDouble(Differences& differences, std::string_view what, double actual, double wanted)
{
    if (!sameDouble(actual, wanted))
    {
        differences.push_back(
            std::format("{}: {} = {:a} (want {} = {:a})", what, actual, actual, wanted, wanted));
    }
}

void compareRange(Differences& differences, std::string_view what,
                  const std::optional<NumberAxisAutoRange::Range>& actual,
                  const ChartPinRange&                             wanted)
{
    if (actual.has_value() != wanted.has_value())
    {
        differences.push_back(std::format("{}: {} (want {})", what,
                                          actual.has_value() ? "a range" : "null",
                                          wanted.has_value() ? "a range" : "null"));
        return;
    }
    if (actual.has_value() && wanted.has_value())
    {
        compareDouble(differences, std::format("{} lower", what), actual->lower, (*wanted)[0]);
        compareDouble(differences, std::format("{} upper", what), actual->upper, (*wanted)[1]);
    }
}

void compareBins(Differences& differences, std::string_view what, const HistogramBins& bins,
                 const std::vector<ChartPinBin>& wanted)
{
    if (bins.bins().size() != wanted.size())
    {
        differences.push_back(
            std::format("{}: {} bins (want {})", what, bins.bins().size(), wanted.size()));
        return;
    }
    for (std::size_t i = 0; i < wanted.size(); ++i)
    {
        const HistogramBins::Bin& bin  = bins.bins()[i];
        const std::string         name = std::format("{} bin {}", what, i);
        compareDouble(differences, name + " start", bin.start, wanted[i].start);
        compareDouble(differences, name + " end", bin.end, wanted[i].end);
        compareDouble(differences, name + " x", bin.middle(), wanted[i].x);
        if (bin.count != wanted[i].count)
        {
            differences.push_back(
                std::format("{} count: {} (want {})", name, bin.count, wanted[i].count));
        }
    }
}

[[nodiscard]] std::optional<NumberAxisAutoRange::Range> rangeOf(const ChartPinRange& pin)
{
    if (!pin.has_value())
    {
        return std::nullopt;
    }
    return NumberAxisAutoRange::Range{.lower = (*pin)[0], .upper = (*pin)[1]};
}

[[nodiscard]] NumberAxisAutoRange::Settings settingsOf(const ChartPinAutoRange& pin)
{
    NumberAxisAutoRange::RangeType type = NumberAxisAutoRange::RangeType::FULL;
    if (pin.rangeType == "POSITIVE")
    {
        type = NumberAxisAutoRange::RangeType::POSITIVE;
    }
    else if (pin.rangeType == "NEGATIVE")
    {
        type = NumberAxisAutoRange::RangeType::NEGATIVE;
    }
    return NumberAxisAutoRange::Settings{.includesZero   = pin.includesZero,
                                         .stickyZero     = pin.stickyZero,
                                         .rangeType      = type,
                                         .fixedAutoRange = pin.fixedAutoRange,
                                         .minimumSize    = pin.minimumSize,
                                         .lowerMargin    = pin.lowerMargin,
                                         .upperMargin    = pin.upperMargin};
}

[[nodiscard]] Differences binCountDifferences(const M7ChartPins& pins)
{
    Differences differences;
    for (const auto& [sampleCount, bins] : pins.binsForSampleCount)
    {
        const int actual = HistogramBins::binsForSampleCount(sampleCount);
        if (actual != bins)
        {
            differences.push_back(
                std::format("{} samples: {} bins (want {})", sampleCount, actual, bins));
        }
    }
    return differences;
}

/// HistogramDataset.addSeries() of @p series, or where JFreeChart throws, a BugError.
void compareSeries(Differences& differences, const ChartPinSeries& series)
{
    const std::string what = "series " + series.name;
    try
    {
        const HistogramBins bins =
            series.range.has_value()
                ? HistogramBins(series.values, series.bins, (*series.range)[0], (*series.range)[1])
                : HistogramBins::overValues(series.values, series.bins);
        if (!series.result.has_value())
        {
            differences.push_back(what + ": no error (want " + series.error + ")");
            return;
        }
        compareBins(differences, what, bins, *series.result);
    }
    catch (const BugError& error)
    {
        if (series.result.has_value())
        {
            differences.push_back(what + ": " + error.what());
        }
    }
}

[[nodiscard]] Differences seriesDifferences(const M7ChartPins& pins)
{
    Differences differences;
    for (const ChartPinSeries& series : pins.histogramSeries)
    {
        compareSeries(differences, series);
    }
    return differences;
}

[[nodiscard]] Differences metricHistogramDifferences(const M7ChartPins& pins)
{
    Differences differences;
    for (const ChartPinValueSet& set : pins.valueSets)
    {
        compareBins(differences, set.name, HistogramBins::forMetric(set.values),
                    set.histogram.bins);
    }
    return differences;
}

void compareBox(Differences& differences, std::string_view what,
                const BoxAndWhiskerStatistics& actual, const ChartPinBox& wanted)
{
    const std::string name(what);
    compareDouble(differences, name + " mean", actual.getMean(), wanted.mean);
    compareDouble(differences, name + " median", actual.getMedian(), wanted.median);
    compareDouble(differences, name + " q1", actual.getQ1(), wanted.q1);
    compareDouble(differences, name + " q3", actual.getQ3(), wanted.q3);
    compareDouble(differences, name + " minRegular", actual.getMinRegularValue(),
                  wanted.minRegular);
    compareDouble(differences, name + " maxRegular", actual.getMaxRegularValue(),
                  wanted.maxRegular);
    compareDouble(differences, name + " minOutlier", actual.getMinOutlier(), wanted.minOutlier);
    compareDouble(differences, name + " maxOutlier", actual.getMaxOutlier(), wanted.maxOutlier);
    if (actual.getOutliers().size() != wanted.outliers.size())
    {
        differences.push_back(std::format("{}: {} outliers (want {})", what,
                                          actual.getOutliers().size(), wanted.outliers.size()));
        return;
    }
    for (std::size_t i = 0; i < wanted.outliers.size(); ++i)
    {
        compareDouble(differences, std::format("{} outlier {}", what, i), actual.getOutliers()[i],
                      wanted.outliers[i]);
    }
}

[[nodiscard]] Differences boxDifferences(const M7ChartPins& pins)
{
    Differences differences;
    for (const ChartPinValueSet& set : pins.valueSets)
    {
        compareBox(differences, set.name, BoxAndWhiskerStatistics(set.values), set.box);
    }
    return differences;
}

/// autoRange() of @p pin, or where JFreeChart throws, a BugError.
void compareAutoRange(Differences& differences, const ChartPinAutoRange& pin, std::size_t index)
{
    const std::string what = std::format("auto range {} ({})", index, pin.settings);
    try
    {
        const NumberAxisAutoRange::Range range =
            NumberAxisAutoRange::autoRange(rangeOf(pin.data), settingsOf(pin));
        if (!pin.range.has_value())
        {
            differences.push_back(what + ": no error (want " + pin.error + ")");
            return;
        }
        compareRange(differences, what, range, pin.range);
    }
    catch (const BugError& error)
    {
        if (pin.range.has_value())
        {
            differences.push_back(what + ": " + error.what());
        }
    }
}

[[nodiscard]] Differences autoRangeDifferences(const M7ChartPins& pins)
{
    Differences differences;
    for (std::size_t i = 0; i < pins.autoRanges.size(); ++i)
    {
        compareAutoRange(differences, pins.autoRanges[i], i);
    }
    return differences;
}

/// The axes of the metric charts of @p set; JFreeChart cannot draw a set with an infinity
/// (chartError), whose axes are not compared.
void compareChartAxes(Differences& differences, const ChartPinValueSet& set)
{
    if (set.histogram.chartError.empty())
    {
        const HistogramBins bins = HistogramBins::forMetric(set.values);
        compareRange(differences, set.name + " histogram x",
                     NumberAxisAutoRange::histogramDomainRange(bins), set.histogram.xRange);
        compareRange(differences, set.name + " histogram y",
                     NumberAxisAutoRange::histogramCountRange(bins), set.histogram.yRange);
    }
    if (set.box.chartError.empty())
    {
        compareRange(differences, set.name + " box values",
                     NumberAxisAutoRange::boxValueRange(BoxAndWhiskerStatistics(set.values)),
                     set.box.valueRange);
    }
}

[[nodiscard]] Differences chartAxisDifferences(const M7ChartPins& pins)
{
    Differences differences;
    for (const ChartPinValueSet& set : pins.valueSets)
    {
        compareChartAxes(differences, set);
    }
    return differences;
}

/// The value sets whose charts JFreeChart cannot draw.
[[nodiscard]] std::vector<std::string> undrawableSets(const M7ChartPins& pins)
{
    std::vector<std::string> names;
    for (const ChartPinValueSet& set : pins.valueSets)
    {
        if (!set.histogram.chartError.empty() || !set.box.chartError.empty())
        {
            names.push_back(set.name);
        }
    }
    return names;
}

// The table comes from the OpenRocket commit of the goldens' manifest, unmodified, and from
// JFreeChart 1.5.6, and holds what this test expects.
TEST(M7ChartPinsGolden, AreOfTheGoldensOpenRocketCommitAndJFreeChart156)
{
    const auto manifest = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, QtRocket::Test::kM7ChartPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, manifest->openrocketCommit);
    EXPECT_EQ(pins->openrocketVersion, manifest->openrocketVersion);
    EXPECT_FALSE(pins->dirty);
    EXPECT_EQ(pins->jfreechart, "1.5.6");
    EXPECT_EQ(pins->binsForSampleCount.size(), 54U);
    EXPECT_EQ(pins->autoRanges.size(), 15U * 28U);
    EXPECT_EQ(pins->histogramSeries.size(), 18U);
    EXPECT_EQ(pins->valueSets.size(), 29U);
    EXPECT_EQ(undrawableSets(*pins), std::vector<std::string>{"withInfinity"});
}

TEST(HistogramBinsGolden, TheBinCountIsOpenRockets)
{
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(binCountDifferences(*pins), QtRocket::Test::noGoldenMismatches());
}

TEST(HistogramBinsGolden, TheBinsAreJFreeChartsHistogramDatasets)
{
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(seriesDifferences(*pins), QtRocket::Test::noGoldenMismatches());
}

TEST(HistogramBinsGolden, TheMetricHistogramsAreOpenRockets)
{
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(metricHistogramDifferences(*pins), QtRocket::Test::noGoldenMismatches());
}

TEST(BoxAndWhiskerStatisticsGolden, TheStatisticsAreJFreeCharts)
{
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(boxDifferences(*pins), QtRocket::Test::noGoldenMismatches());
}

TEST(NumberAxisAutoRangeGolden, TheAutomaticRangesAreJFreeCharts)
{
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(autoRangeDifferences(*pins), QtRocket::Test::noGoldenMismatches());
}

TEST(NumberAxisAutoRangeGolden, TheMetricChartsAxesAreJFreeCharts)
{
    // The markers (a nominal far beyond the data, the mean, the 5 % to 95 % band) are on the
    // probe's charts and not in their ranges.
    const M7ChartPins* pins = chartPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(chartAxisDifferences(*pins), QtRocket::Test::noGoldenMismatches());
}

}  // namespace
