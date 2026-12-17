#include "QtRocket/plot/MonteCarloMetricPlotModel.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Chars.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The probabilities of the 5 % to 95 % band (createHistogram()).
constexpr double kBandLower = 0.05;
constexpr double kBandUpper = 0.95;

/// formatHistogramTooltip()'s and formatBoxTooltip()'s number patterns, on Java's general path
/// (no grouping: util/DecimalFormat's rule 5 of Milestone 7 run 1).
constexpr std::string_view kValuePattern = "0.###";
constexpr std::string_view kCountPattern = "0";

/// OpenRocket's padding of a zero spread (createHistogramDataset()): max(1e-9, 1 % of |value|).
constexpr double kZeroSpreadPadding  = 1.0e-9;
constexpr double kZeroSpreadFraction = 0.01;

/// The replacement character U+FFFD.
constexpr char32_t kReplacement = 0xFFFDU;

/// The code point of the UTF-8 sequence at @p index of @p text and its length; a malformed byte
/// counts as itself (U+FFFD, which is no white space).
struct CodePoint
{
    char32_t    value{0};
    std::size_t length{1};
};

[[nodiscard]] CodePoint codePointAt(std::string_view text, std::size_t index)
{
    const auto  lead   = static_cast<unsigned char>(text[index]);
    std::size_t length = 0;
    char32_t    value  = 0;
    if (lead < 0x80U)
    {
        return {.value = lead, .length = 1};
    }
    if ((lead & 0xE0U) == 0xC0U)
    {
        length = 2;
        value  = lead & 0x1FU;
    }
    else if ((lead & 0xF0U) == 0xE0U)
    {
        length = 3;
        value  = lead & 0x0FU;
    }
    else if ((lead & 0xF8U) == 0xF0U)
    {
        length = 4;
        value  = lead & 0x07U;
    }
    else
    {
        return {.value = kReplacement, .length = 1};
    }
    if (index + length > text.size())
    {
        return {.value = kReplacement, .length = 1};
    }
    for (std::size_t i = 1; i < length; ++i)
    {
        const auto next = static_cast<unsigned char>(text[index + i]);
        if ((next & 0xC0U) != 0x80U)
        {
            return {.value = kReplacement, .length = 1};
        }
        value = (value << 6U) | (next & 0x3FU);
    }
    return {.value = value, .length = length};
}

/// Java's Character.isWhitespace(): the separators of Unicode (Zs, Zl, Zp) but the no-break
/// spaces U+00A0, U+2007 and U+202F, and the ASCII controls tab, line feed, U+000B, form feed,
/// carriage return and U+001C to U+001F.
[[nodiscard]] bool isJavaWhitespace(char32_t c) noexcept
{
    if (c == U' ' || (c >= U'\t' && c <= U'\r') || (c >= U'\x1C' && c <= U'\x1F'))
    {
        return true;
    }
    return c == 0x1680U || (c >= 0x2000U && c <= 0x2006U) || (c >= 0x2008U && c <= 0x200AU) ||
           c == 0x2028U || c == 0x2029U || c == 0x205FU || c == 0x3000U;
}

/// Java's String.isBlank(): empty or white space only (Character.isWhitespace()).
[[nodiscard]] bool isJavaBlank(std::string_view text)
{
    std::size_t index = 0;
    while (index < text.size())
    {
        const CodePoint point = codePointAt(text, index);
        if (!isJavaWhitespace(point.value))
        {
            return false;
        }
        index += point.length;
    }
    return true;
}

/// Java's name().toLowerCase(Locale.ROOT) of a metric (ASCII).
[[nodiscard]] std::string lowerCaseName(MonteCarloMetric metric)
{
    std::string name(monteCarloMetricName(metric));
    for (char& c : name)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return name;
}

/// @p bounds widened to hold @p value (OpenRocket bug 159), as Java's Math.min and Math.max;
/// just @p value without bounds.
[[nodiscard]] NumberAxisAutoRange::Range widened(
    const std::optional<NumberAxisAutoRange::Range>& bounds, double value)
{
    if (!bounds.has_value())
    {
        return {.lower = value, .upper = value};
    }
    return {.lower = MathUtil::javaMin(bounds->lower, value),
            .upper = MathUtil::javaMax(bounds->upper, value)};
}

[[nodiscard]] bool isFinite(const NumberAxisAutoRange::Range& range) noexcept
{
    return std::isfinite(range.lower) && std::isfinite(range.upper);
}

/// Whether the range HistogramBins::forMetric() bins @p values over (finite values, at least
/// one), its zero spread padded as there, has a finite length, so that the bins' width does not
/// overflow (a bin would start above its end: HistogramBins refuses it, as JFreeChart does).
[[nodiscard]] bool hasFiniteBinRange(const std::vector<double>& values)
{
    const auto [smallest, largest] = std::ranges::minmax_element(values);
    double minimum                 = *smallest;
    double maximum                 = *largest;
    if (minimum == maximum)
    {
        const double padding =
            MathUtil::javaMax(kZeroSpreadPadding, std::abs(minimum) * kZeroSpreadFraction);
        minimum -= padding;
        maximum += padding;
    }
    return std::isfinite(maximum - minimum);
}

}  // namespace

std::vector<MonteCarloMetric> MonteCarloMetricPlotModel::tableMetrics(
    const MonteCarloResult& result, std::string_view branchId)
{
    const MonteCarloBranchResult* nominalBranch =
        result.getNominalResult().getBranchResult(branchId);
    std::vector<MonteCarloMetric> metrics;
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        const double nominal = nominalBranch == nullptr ? std::numeric_limits<double>::quiet_NaN()
                                                        : nominalBranch->getMetric(metric);
        if (result.getMetricValues(branchId, metric).empty() && !std::isfinite(nominal))
        {
            continue;
        }
        metrics.push_back(metric);
    }
    return metrics;
}

MonteCarloMetricPlotModel::Input MonteCarloMetricPlotModel::inputOf(
    const MonteCarloResult& result, const MonteCarloFlightBranch& branch, MonteCarloMetric metric,
    std::string simulationName)
{
    const MonteCarloBranchResult* nominalBranch =
        result.getNominalResult().getBranchResult(branch.branchId());
    return {.metric         = metric,
            .branchName     = branch.branchName(),
            .values         = result.getMetricValues(branch.branchId(), metric),
            .nominal        = nominalBranch == nullptr ? std::numeric_limits<double>::quiet_NaN()
                                                       : nominalBranch->getMetric(metric),
            .runCount       = result.getSettings().getRunCount(),
            .seed           = result.getSettings().getSeed(),
            .simulationName = std::move(simulationName)};
}

std::string MonteCarloMetricPlotModel::exportName(std::string_view                simulationName,
                                                  const std::string*              branchName,
                                                  std::optional<MonteCarloMetric> metric)
{
    std::string name(simulationName);
    name += '-';
    name += branchName == nullptr ? std::string("flight") : *branchName;
    name += '-';
    name += metric.has_value() ? lowerCaseName(*metric) : std::string("metrics");
    return name;
}

MonteCarloMetricPlotModel::MonteCarloMetricPlotModel(Input input, const Unit& unit)
  : MonteCarloMetricPlotModel(std::move(input), unit, Texts{})
{
}

MonteCarloMetricPlotModel::MonteCarloMetricPlotModel(Input input, const Unit& unit, Texts texts)
  : m_input(std::move(input)), m_texts(std::move(texts)), m_unitSymbol(unit.getUnit())
{
    // MetricTableModel.setBranch() takes getMetricValues(), which holds finite values only.
    std::erase_if(m_input.values, [](double value) { return !std::isfinite(value); });
    m_values.reserve(m_input.values.size());
    for (const double value : m_input.values)
    {
        m_values.push_back(unit.toUnit(value));
    }
    if (std::isfinite(m_input.nominal))
    {
        const double nominal = unit.toUnit(m_input.nominal);
        if (std::isfinite(nominal))
        {
            m_nominalMarker = nominal;
        }
    }
    if (m_input.values.empty())
    {
        return;
    }
    m_statistics = MetricStatistics::from(m_input.values);
    m_p5         = unit.toUnit(m_statistics->getQuantile(kBandLower));
    m_p95        = unit.toUnit(m_statistics->getQuantile(kBandUpper));
    m_mean       = unit.toUnit(m_statistics->getMean());
    computeChart();
}

void MonteCarloMetricPlotModel::computeChart()
{
    const bool finiteValues =
        std::ranges::all_of(m_values, [](double value) { return std::isfinite(value); });
    if (!finiteValues || !std::isfinite(m_p5) || !std::isfinite(m_p95) || !std::isfinite(m_mean) ||
        !hasFiniteBinRange(m_values))
    {
        return;
    }
    const HistogramBins           bins = HistogramBins::forMetric(m_values);
    const BoxAndWhiskerStatistics box(m_values);

    // JFreeChart's automatic ranges, the bounds widened with the nominal value (OpenRocket bug
    // 159: Java's axes leave a nominal marker outside the values' range out of sight).
    std::optional<Range> domainBounds = NumberAxisAutoRange::histogramDomainBounds(bins);
    std::optional<Range> valueBounds  = NumberAxisAutoRange::boxValueBounds(box);
    if (m_nominalMarker.has_value())
    {
        domainBounds = widened(domainBounds, *m_nominalMarker);
        valueBounds  = widened(valueBounds, *m_nominalMarker);
    }
    const Range domainRange =
        NumberAxisAutoRange::autoRange(domainBounds, NumberAxisAutoRange::histogramDomainAxis());
    const Range countRange =
        NumberAxisAutoRange::autoRange(NumberAxisAutoRange::histogramCountBounds(bins, domainRange),
                                       NumberAxisAutoRange::histogramCountAxis());
    const Range valueRange =
        NumberAxisAutoRange::autoRange(valueBounds, NumberAxisAutoRange::boxValueAxis());
    if (!isFinite(domainRange) || !isFinite(countRange) || !isFinite(valueRange))
    {
        return;
    }
    m_histogram            = bins;
    m_box                  = box;
    m_histogramDomainRange = domainRange;
    m_histogramCountRange  = countRange;
    m_boxValueRange        = valueRange;
    m_hasChart             = true;
}

const std::string& MonteCarloMetricPlotModel::metricLabel() const
{
    return m_texts.metricLabels.at(ordinal(m_input.metric));
}

std::string MonteCarloMetricPlotModel::title(PlotType type) const
{
    if (!m_hasChart)
    {
        return m_texts.noMetric;
    }
    const std::array<std::string_view, 1> arguments{metricLabel()};
    return MonteCarloChartText::fill(
        type == PlotType::BOX_PLOT ? m_texts.boxPlotTitle : m_texts.histogramTitle, arguments);
}

std::string MonteCarloMetricPlotModel::subtitle() const
{
    if (!m_hasChart || !m_statistics.has_value())
    {
        return {};
    }
    const std::string                     valid = std::to_string(m_statistics->getSampleCount());
    const std::string                     runs  = std::to_string(m_input.runCount);
    const std::string                     seed  = std::to_string(m_input.seed);
    const std::array<std::string_view, 4> arguments{m_input.branchName, valid, runs, seed};
    return MonteCarloChartText::fill(m_texts.subtitle, arguments);
}

std::string MonteCarloMetricPlotModel::valueAxisLabel() const
{
    return metricLabel() + " (" + m_unitSymbol + ")";
}

std::vector<MonteCarloMetricPlotModel::LegendEntry> MonteCarloMetricPlotModel::legend() const
{
    std::vector<LegendEntry> entries;
    if (!m_hasChart)
    {
        return entries;
    }
    if (m_nominalMarker.has_value())
    {
        entries.push_back({.marker = Marker::NOMINAL, .name = m_texts.nominal});
    }
    entries.push_back({.marker = Marker::MEAN, .name = m_texts.mean});
    return entries;
}

std::string MonteCarloMetricPlotModel::histogramToolTip(std::size_t bin) const
{
    QTROCKET_ASSERT(m_histogram.has_value() && bin < m_histogram->bins().size());
    const HistogramBins::Bin& item = m_histogram->bins()[bin];
    const DecimalFormat       valueFormat(kValuePattern);
    const DecimalFormat       countFormat(kCountPattern);
    const std::string         start = valueFormat.format(item.start);
    const std::string         end   = valueFormat.format(item.end);
    const std::string         count = countFormat.format(static_cast<double>(item.count));
    const std::array<std::string_view, 4> arguments{start, end, m_unitSymbol, count};
    return MonteCarloChartText::fill(m_texts.histogramToolTip, arguments);
}

std::string MonteCarloMetricPlotModel::boxToolTip() const
{
    QTROCKET_ASSERT(m_box.has_value());
    const DecimalFormat format(kValuePattern);
    const std::string   suffix =
        isJavaBlank(m_unitSymbol) ? std::string() : " " + Strings::escapeHtml(m_unitSymbol);
    std::string tooltip = "<html><b>";
    tooltip += Strings::escapeHtml(metricLabel());
    tooltip += ' ';
    tooltip += Chars::kEmDash;
    tooltip += ' ';
    tooltip += Strings::escapeHtml(m_input.branchName);
    tooltip += "</b>";
    const auto appendLine = [&](const std::string& label, double value) {
        tooltip += "<br>";
        tooltip += Strings::escapeHtml(label);
        tooltip += ": ";
        tooltip += format.format(value);
        tooltip += suffix;
    };
    appendLine(m_texts.mean, m_box->getMean());
    appendLine(m_texts.median, m_box->getMedian());
    appendLine(m_texts.firstQuartile, m_box->getQ1());
    appendLine(m_texts.thirdQuartile, m_box->getQ3());
    appendLine(m_texts.lowerWhisker, m_box->getMinRegularValue());
    appendLine(m_texts.upperWhisker, m_box->getMaxRegularValue());
    tooltip += "</html>";
    return tooltip;
}

std::string MonteCarloMetricPlotModel::exportName() const
{
    return exportName(m_input.simulationName, &m_input.branchName, m_input.metric);
}

}  // namespace QtRocket
