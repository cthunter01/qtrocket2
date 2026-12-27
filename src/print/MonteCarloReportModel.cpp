#include "QtRocket/print/MonteCarloReportModel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Chars.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The padding of every cell of the report's tables (MonteCarloReport: setPadding(3)).
constexpr float kCellPadding = 3.0F;

/// The spacings of the report's tables (MonteCarloReport.table()).
constexpr float kTableSpacingBefore = 5.0F;
constexpr float kTableSpacingAfter  = 10.0F;

/// The containment probabilities of R50, R90 and R95.
constexpr double kR50 = 0.50;
constexpr double kR90 = 0.90;
constexpr double kR95 = 0.95;

/// True for a length a page can have.
[[nodiscard]] bool isPageLength(float length) noexcept
{
    return std::isfinite(length) && length > 2.0F * ReportFlow::kMargin;
}

// The comment is formatted by hand: the marker stays on one line, unbroken.
// clang-format off
/// NUMBER_FORMAT.format(value): the pattern "0.###".
///
/// OpenRocket bug (to be numbered): The report's numbers follow the JVM's locale
/// Java's DecimalFormat takes its symbols from the default locale. util/DecimalFormat has no
/// locale: a point in every one, whatever the C or the C++ global locale is.
// clang-format on
[[nodiscard]] std::string number(double value)
{
    static const DecimalFormat kNumberFormat("0.###");
    return kNumberFormat.format(value);
}

// The comment is formatted by hand: the marker stays on one line, unbroken.
// clang-format off
/// MonteCarloReport.format(value, unit): the number and the unit's name, neither blank nor name
/// for a unit whose name is blank (String.isBlank()).
///
/// OpenRocket bug (to be numbered): Degrees are printed two ways in one report
/// OpenRocket puts a blank before every unit's name, the degree sign too, while the report's
/// bearings have the sign right after the number. Here the blank stands only where the unit has
/// one (Unit::hasSpace(): not for degrees).
// clang-format on
[[nodiscard]] std::string format(double value, const Unit& unit)
{
    std::string text = number(value);
    if (Strings::javaIsBlank(unit.getUnit()))
    {
        return text;
    }
    if (unit.hasSpace())
    {
        text += ' ';
    }
    text += unit.getUnit();
    return text;
}

/// MonteCarloReport.formatValue(): a metric's value in @p unit, "-" for one that is not finite.
[[nodiscard]] std::string formatValue(double value, const Unit& unit)
{
    return std::isfinite(value) ? number(unit.toUnit(value)) : std::string("-");
}

/// A bearing in degrees with the degree sign right after the number.
[[nodiscard]] std::string formatDegrees(double degrees)
{
    return number(degrees) + std::string(Chars::kDegree);
}

/// The unit a spread of @p parameter is printed in; nullptr for a parameter without one
/// (formatSpread()'s switch).
[[nodiscard]] const Unit* spreadUnit(MonteCarloParameter parameter)
{
    switch (parameter)
    {
        case MonteCarloParameter::WIND_SPEED:
            return &unitGroup(UnitGroupId::WINDSPEED).getDefaultUnit();
        case MonteCarloParameter::WIND_DIRECTION:
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
            return &unitGroup(UnitGroupId::ANGLE).getDefaultUnit();
        case MonteCarloParameter::CG_AXIAL:
            return &unitGroup(UnitGroupId::MOTOR_DIMENSIONS).getDefaultUnit();
        case MonteCarloParameter::IGNITION_DELAY:
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            return &unitGroup(UnitGroupId::SHORT_TIME).getDefaultUnit();
        case MonteCarloParameter::AIR_DENSITY:
        case MonteCarloParameter::TOTAL_MASS:
        case MonteCarloParameter::AXIAL_DRAG:
        case MonteCarloParameter::NORMAL_FORCE:
        case MonteCarloParameter::THRUST:
        case MonteCarloParameter::RECOVERY_DRAG:
            return nullptr;
    }
    return nullptr;
}

/// MonteCarloReport.formatSpread().
[[nodiscard]] std::string formatSpread(MonteCarloParameter parameter, double spread)
{
    if (isRelative(parameter))
    {
        return number(spread * 100) + "%";
    }
    const Unit* const unit = spreadUnit(parameter);
    return unit == nullptr ? number(spread) : format(unit->toUnit(spread), *unit);
}

/// MonteCarloReport.bearingDegrees(): the bearing of (east, north) from the pad, clockwise from
/// north, brought into 0 to 360 degrees.
[[nodiscard]] double bearingDegrees(double east, double north)
{
    const double degrees = MathUtil::javaToDegrees(std::atan2(east, north));
    return std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0);
}

/// MonteCarloReport.maximumValidMetrics(): the largest count of values among @p branch's
/// metrics.
[[nodiscard]] int maximumValidMetrics(const MonteCarloResult&       result,
                                      const MonteCarloFlightBranch& branch)
{
    std::size_t maximum = 0;
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        maximum = std::max(maximum, result.getMetricValues(branch.branchId(), metric).size());
    }
    return static_cast<int>(maximum);
}

/// @p textTemplate with its %1 replaced by @p argument.
[[nodiscard]] std::string filled(std::string_view textTemplate, std::string_view argument)
{
    const std::array<std::string_view, 1> arguments{argument};
    return MonteCarloChartText::fill(textTemplate, arguments);
}

/// MonteCarloReport.table(): a table of the columns @p widths with the report's spacings.
[[nodiscard]] ReportTable tableOf(std::vector<float> widths)
{
    ReportTable table(std::move(widths));
    table.setSpacingBefore(kTableSpacingBefore);
    table.setSpacingAfter(kTableSpacingAfter);
    return table;
}

/// MonteCarloReport.bodyCell(): @p value in the small style, without a border.
[[nodiscard]] ReportCell bodyCell(std::string value)
{
    return ReportCell::ofPhrase(std::move(value), ReportTextStyle::smallStyle(), kCellPadding);
}

/// A body cell over @p columns columns.
[[nodiscard]] ReportCell bodyCellOver(std::string value, int columns)
{
    ReportCell cell = bodyCell(std::move(value));
    cell.colspan    = columns;
    return cell;
}

/// MonteCarloReport.addHeaderRow(): a row of @p values in the small style, centred, each cell
/// with a border at its bottom; the table's one header row.
void addHeaderRow(ReportTable& table, std::span<const std::string_view> values)
{
    for (const std::string_view value : values)
    {
        ReportCell cell =
            ReportCell::ofPhrase(std::string(value), ReportTextStyle::smallStyle(), kCellPadding);
        cell.setBorders(false, true, false, false);
        cell.paragraphs.front().alignment = ReportAlignment::CENTER;
        table.addCell(std::move(cell));
    }
    table.setHeaderRows(1);
}

/// MonteCarloReport.addLabelValue(): @p label in the bold style and @p value in a body cell.
void addLabelValue(ReportTable& table, std::string label, std::string value)
{
    table.addCell(
        ReportCell::ofPhrase(std::move(label), ReportTextStyle::boldStyle(), kCellPadding));
    table.addCell(bodyCell(std::move(value)));
}

/// MonteCarloReport.addOutcomeRow().
void addOutcomeRow(ReportTable& table, std::string name, int valid, int total)
{
    table.addCell(bodyCell(std::move(name)));
    table.addCell(bodyCell(std::format("{}", valid)));
    table.addCell(bodyCell(std::format("{}", total - valid)));
    table.addCell(bodyCell(std::format("{}", total)));
}

/// Writes the report of one MonteCarloReportData to a flow, as MonteCarloReport writes its own
/// to an iText Document.
class ReportWriter
{
public:
    ReportWriter(ReportFlow& flow, const MonteCarloReportTexts& texts, const PageSize& pageSize,
                 std::vector<MonteCarloReportChart>& charts)
      : m_flow(&flow), m_texts(&texts), m_pageSize(&pageSize), m_charts(&charts)
    {
    }

    /// MonteCarloReport.writeToDocument().
    void write(const MonteCarloReportData& data)
    {
        addTitle(m_texts->title);
        addOmittedSimulations(data);
        if (data.entries.empty())
        {
            addParagraph(m_texts->noResults);
            return;
        }
        for (std::size_t index = 0; index < data.entries.size(); index++)
        {
            if (index > 0)
            {
                startNewPage();
            }
            const MonteCarloReportData::Entry& entry  = data.entries.at(index);
            const MonteCarloResult&            result = *entry.result;
            writeSimulationOverview(entry, result);
            writeLandingSections(index, result);
            writeMetricSections(index, result);
        }
    }

private:
    /// MonteCarloReport.addOmittedSimulations().
    void addOmittedSimulations(const MonteCarloReportData& data)
    {
        if (data.omittedSimulations.empty())
        {
            return;
        }
        addHeading(m_texts->omittedTitle);
        // String.join(", ", names): a separator between any two names, empty ones too.
        std::string names = data.omittedSimulations.front();
        for (const std::string& name : data.omittedSimulations | std::views::drop(1))
        {
            names += ", ";
            names += name;
        }
        addParagraph(filled(m_texts->omittedText, names));
    }

    /// MonteCarloReport.writeSimulationOverview().
    void writeSimulationOverview(const MonteCarloReportData::Entry& entry,
                                 const MonteCarloResult&            result)
    {
        const MonteCarloSettings& settings = result.getSettings();
        addHeading(entry.simulationName);
        ReportTable summary = tableOf({1.2F, 2.3F, 1.2F, 2.3F});
        addLabelValue(summary, m_texts->configuration, entry.configurationName);
        addLabelValue(summary, m_texts->seed, std::format("{}", settings.getSeed()));
        addLabelValue(summary, m_texts->runs, std::format("{}", settings.getRunCount()));
        addLabelValue(summary, m_texts->runtime,
                      number(static_cast<double>(result.getElapsedMillis()) / 1000.0) + " s");
        m_flow->add(summary);

        addSubheading(m_texts->uncertainties);
        m_flow->add(uncertaintiesTable(settings));

        addSubheading(m_texts->outcomes);
        m_flow->add(outcomesTable(result));
    }

    [[nodiscard]] ReportTable uncertaintiesTable(const MonteCarloSettings& settings) const
    {
        ReportTable                           table = tableOf({2.4F, 1.4F, 1.2F});
        const std::array<std::string_view, 3> header{m_texts->parameter, m_texts->distribution,
                                                     m_texts->spread};
        addHeaderRow(table, header);
        // The map is in the parameters' order, as Java's EnumMap.
        for (const auto& [parameter, uncertainty] : settings.getUncertainties())
        {
            table.addCell(bodyCell(m_texts->parameterName(parameter)));
            table.addCell(bodyCell(m_texts->distributionName(uncertainty.distribution())));
            table.addCell(bodyCell(formatSpread(parameter, uncertainty.spread())));
        }
        if (settings.getUncertainties().empty())
        {
            table.addCell(bodyCellOver(m_texts->noUncertainties, 3));
        }
        return table;
    }

    // The comment is formatted by hand: the marker stays on one line, unbroken.
    // clang-format off
    /// The outcomes table: a row per landing body, then one per flight branch.
    ///
    /// OpenRocket bug (to be numbered): A table without a body row is not printed
    /// A result without a landing body and a flight branch (every trajectory failed) gives a
    /// table of its header row alone, which iText does not print. Here it has one cell over its
    /// 4 columns that says so.
    // clang-format on
    [[nodiscard]] ReportTable outcomesTable(const MonteCarloResult& result) const
    {
        const int                             runCount = result.getSettings().getRunCount();
        ReportTable                           table    = tableOf({2.4F, 1.0F, 1.0F, 1.0F});
        const std::array<std::string_view, 4> header{m_texts->trajectory, m_texts->valid,
                                                     m_texts->failed, m_texts->total};
        addHeaderRow(table, header);
        const std::vector<LandingBody>            bodies   = result.getLandingBodies();
        const std::vector<MonteCarloFlightBranch> branches = result.getFlightBranches();
        for (const LandingBody& body : bodies)
        {
            const int valid = static_cast<int>(result.getLandingPoints(body.bodyId()).size());
            addOutcomeRow(table, filled(m_texts->outcomeLanding, body.branchName()), valid,
                          runCount);
        }
        for (const MonteCarloFlightBranch& branch : branches)
        {
            addOutcomeRow(table, filled(m_texts->outcomeMetrics, branch.branchName()),
                          maximumValidMetrics(result, branch), runCount);
        }
        if (bodies.empty() && branches.empty())
        {
            table.addCell(bodyCellOver(m_texts->noOutcome, 4));
        }
        return table;
    }

    /// MonteCarloReport.writeLandingSections().
    void writeLandingSections(std::size_t entry, const MonteCarloResult& result)
    {
        for (const LandingBody& body : result.getLandingBodies())
        {
            startNewPage();
            addHeading(filled(m_texts->landingTitle, body.branchName()));
            const std::vector<LandingPoint> points = result.getLandingPoints(body.bodyId());
            if (points.empty())
            {
                addParagraph(m_texts->noSuccessfulLandings);
                continue;
            }
            m_flow->add(landingStatistics(result, body, points));
            addChart({.kind   = MonteCarloReportChart::Kind::LANDING,
                      .entry  = entry,
                      .id     = body.bodyId(),
                      .metric = MonteCarloMetric::APOGEE_ALTITUDE});
        }
    }

    /// MonteCarloReport.addLandingStatistics().
    [[nodiscard]] ReportTable landingStatistics(const MonteCarloResult&       result,
                                                const LandingBody&            body,
                                                std::span<const LandingPoint> points) const
    {
        const Unit&                unit       = unitGroup(UnitGroupId::DISTANCE).getDefaultUnit();
        const DispersionStatistics statistics = DispersionStatistics::from(points);
        ReportTable                table      = tableOf({1.4F, 1.4F, 1.4F, 1.4F});
        addLabelValue(table, m_texts->validRuns,
                      std::format("{} / {}", points.size(), result.getSettings().getRunCount()));
        addLabelValue(table, m_texts->meanRange,
                      format(unit.toUnit(statistics.getMeanRangeFromPad()), unit));
        addLabelValue(table, "R50",
                      format(unit.toUnit(statistics.getContainmentRadius(kR50)), unit));
        addLabelValue(table, "R90",
                      format(unit.toUnit(statistics.getContainmentRadius(kR90)), unit));
        addLabelValue(table, "R95",
                      format(unit.toUnit(statistics.getContainmentRadius(kR95)), unit));
        addLabelValue(table, m_texts->meanBearing,
                      formatDegrees(MathUtil::javaToDegrees(statistics.getMeanBearing())));
        // The nominal landing point, unless the nominal trajectory failed for the body.
        const MonteCarloRunResult& nominalResult = result.getNominalResult();
        const LandingPoint* const  nominal =
            nominalResult.getFailureMessage(body.bodyId()).has_value()
                ? nullptr
                : nominalResult.getLandingPoint(body.bodyId());
        addLabelValue(
            table, m_texts->nominalRange,
            nominal == nullptr
                ? std::string("-")
                : format(unit.toUnit(std::hypot(nominal->east(), nominal->north())), unit));
        addLabelValue(table, m_texts->nominalBearing,
                      nominal == nullptr
                          ? std::string("-")
                          : formatDegrees(bearingDegrees(nominal->east(), nominal->north())));
        for (int sigma = 1; sigma <= 3; sigma++)
        {
            const DispersionStatistics::DispersionEllipse ellipse = statistics.getEllipse(sigma);
            std::string axes = format(unit.toUnit(2 * ellipse.semiMajor), unit);
            axes += ' ';
            axes += Chars::kTimes;
            axes += ' ';
            axes += format(unit.toUnit(2 * ellipse.semiMinor), unit);
            addLabelValue(table, filled(m_texts->ellipse, std::format("{}", sigma)),
                          std::move(axes));
        }
        addLabelValue(table, m_texts->majorAxisBearing,
                      formatDegrees(MathUtil::javaToDegrees(statistics.getMajorAxisBearing())));
        return table;
    }

    /// MonteCarloReport.writeMetricSections().
    void writeMetricSections(std::size_t entry, const MonteCarloResult& result)
    {
        for (const MonteCarloFlightBranch& branch : result.getFlightBranches())
        {
            startNewPage();
            addHeading(filled(m_texts->metricsTitle, branch.branchName()));
            std::vector<MonteCarloMetric> available;
            m_flow->add(metricSummary(result, branch, available));
            for (const MonteCarloMetric metric : available)
            {
                startNewPage();
                addMetricChartPair(entry, branch, metric);
            }
        }
    }

    // The comment is formatted by hand: the marker stays on one line, unbroken.
    // clang-format off
    /// MonteCarloReport.addMetricSummary(): the metrics table of @p branch, a row per metric
    /// that has a value, and those metrics in @p available.
    ///
    /// OpenRocket bug (to be numbered): A table without a body row is not printed
    /// A branch none of whose metrics has a value gives a table of its header row alone, which
    /// iText does not print. Here it has one cell over its 8 columns that says so.
    ///
    /// Kept as OpenRocket has it: the label is the metric's name, " (", its unit's name and ")",
    /// also for the Mach number, whose unit's name is a zero width space: "Maximum Mach number
    /// ()" on the page.
    // clang-format on
    [[nodiscard]] ReportTable metricSummary(const MonteCarloResult&        result,
                                            const MonteCarloFlightBranch&  branch,
                                            std::vector<MonteCarloMetric>& available) const
    {
        ReportTable table = tableOf({2.2F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F});
        const std::array<std::string_view, 8> header{m_texts->columnMetric,
                                                     m_texts->columnNominal,
                                                     m_texts->columnMean,
                                                     m_texts->columnMedian,
                                                     m_texts->columnStandardDeviation,
                                                     m_texts->columnP5,
                                                     m_texts->columnP95,
                                                     m_texts->columnValid};
        addHeaderRow(table, header);
        const MonteCarloBranchResult* const nominalBranch =
            result.getNominalResult().getBranchResult(branch.branchId());
        for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
        {
            const std::vector<double> values = result.getMetricValues(branch.branchId(), metric);
            if (values.empty())
            {
                continue;
            }
            available.push_back(metric);
            const Unit& unit = unitGroup(monteCarloMetricUnitGroup(metric)).getDefaultUnit();
            const MetricStatistics statistics = MetricStatistics::from(values);
            const double           nominal =
                nominalBranch == nullptr ? std::nan("") : nominalBranch->getMetric(metric);
            table.addCell(bodyCell(m_texts->metricLabel(metric) + " (" + unit.getUnit() + ")"));
            table.addCell(bodyCell(formatValue(nominal, unit)));
            table.addCell(bodyCell(formatValue(statistics.getMean(), unit)));
            table.addCell(bodyCell(formatValue(statistics.getMedian(), unit)));
            table.addCell(bodyCell(formatValue(statistics.getStandardDeviation(), unit)));
            table.addCell(bodyCell(formatValue(statistics.getQuantile(0.05), unit)));
            table.addCell(bodyCell(formatValue(statistics.getQuantile(0.95), unit)));
            table.addCell(bodyCell(
                std::format("{} / {}", values.size(), result.getSettings().getRunCount())));
        }
        if (available.empty())
        {
            table.addCell(bodyCellOver(m_texts->noMetric, 8));
        }
        return table;
    }

    /// MonteCarloReport.addChart(): the landing chart's picture, centred.
    void addChart(MonteCarloReportChart chart)
    {
        const MonteCarloReportModel::FittedSize size =
            MonteCarloReportModel::chartSize(*m_pageSize);
        const int reference = static_cast<int>(m_charts->size());
        m_charts->push_back(std::move(chart));
        static_cast<void>(
            m_flow->addBox(PrintItem::Kind::CHART, size.width, size.height, reference));
    }

    /// MonteCarloReport.addMetricChartPair(): the histogram and the box plot of @p metric in
    /// one picture, centred. The flow places the picture; MonteCarloReportModel::create() puts
    /// the two charts' items in its place.
    void addMetricChartPair(std::size_t entry, const MonteCarloFlightBranch& branch,
                            MonteCarloMetric metric)
    {
        const MonteCarloReportModel::FittedSize size =
            MonteCarloReportModel::chartPairSize(*m_pageSize);
        const int reference = static_cast<int>(m_charts->size());
        m_charts->push_back({.kind   = MonteCarloReportChart::Kind::HISTOGRAM,
                             .entry  = entry,
                             .id     = branch.branchId(),
                             .metric = metric});
        m_charts->push_back({.kind   = MonteCarloReportChart::Kind::BOX_PLOT,
                             .entry  = entry,
                             .id     = branch.branchId(),
                             .metric = metric});
        static_cast<void>(
            m_flow->addBox(PrintItem::Kind::CHART, size.width, size.height, reference));
    }

    /// MonteCarloReport.startNewPage(): a new page also after an empty one.
    void startNewPage() { m_flow->newPage(true); }

    /// MonteCarloReport.addTitle().
    void addTitle(const std::string& text)
    {
        ReportParagraph paragraph = ReportParagraph::ofText(text, ReportTextStyle::bigBoldStyle());
        paragraph.spacingAfter    = 10.0F;
        m_flow->add(paragraph);
    }

    /// MonteCarloReport.addHeading().
    void addHeading(const std::string& text)
    {
        ReportParagraph paragraph = ReportParagraph::ofText(text, ReportTextStyle::bigBoldStyle());
        paragraph.spacingBefore   = 6.0F;
        paragraph.spacingAfter    = 6.0F;
        m_flow->add(paragraph);
    }

    /// MonteCarloReport.addSubheading().
    void addSubheading(const std::string& text)
    {
        ReportParagraph paragraph = ReportParagraph::ofText(text, ReportTextStyle::boldStyle());
        paragraph.spacingBefore   = 8.0F;
        paragraph.spacingAfter    = 3.0F;
        m_flow->add(paragraph);
    }

    /// MonteCarloReport.addParagraph().
    void addParagraph(const std::string& text)
    {
        ReportParagraph paragraph = ReportParagraph::ofText(text, ReportTextStyle::normalStyle());
        paragraph.spacingAfter    = 8.0F;
        m_flow->add(paragraph);
    }

    ReportFlow*                         m_flow;
    const MonteCarloReportTexts*        m_texts;
    const PageSize*                     m_pageSize;
    std::vector<MonteCarloReportChart>* m_charts;
};

/// The items of @p page, of @p pageSize, with the picture of each pair of a metric's charts (a
/// CHART item whose reference is a HISTOGRAM) replaced by the two charts' items: the histogram
/// at the picture's top, the box plot below it.
[[nodiscard]] std::vector<PrintItem> withChartPairs(std::span<const PrintItem>             page,
                                                    const PageSize&                        pageSize,
                                                    std::span<const MonteCarloReportChart> charts)
{
    const MonteCarloReportModel::FittedSize pair = MonteCarloReportModel::chartPairSize(pageSize);
    const auto                              chartHeight =
        static_cast<double>(MonteCarloReportModel::kChartPixelHeight * pair.scale);
    const auto secondTop = static_cast<double>(
        (MonteCarloReportModel::kChartPixelHeight + MonteCarloReportModel::kChartPairGapPixel) *
        pair.scale);
    std::vector<PrintItem> items;
    items.reserve(page.size());
    for (const PrintItem& item : page)
    {
        const bool isPair = item.kind() == PrintItem::Kind::CHART &&
                            charts[static_cast<std::size_t>(item.reference())].kind ==
                                MonteCarloReportChart::Kind::HISTOGRAM;
        if (!isPair)
        {
            items.push_back(item);
            continue;
        }
        const Rectangle2D& bounds = item.bounds();
        items.push_back(PrintItem::box(
            PrintItem::Kind::CHART,
            {.x = bounds.x, .y = bounds.y, .width = bounds.width, .height = chartHeight},
            item.reference()));
        items.push_back(PrintItem::box(PrintItem::Kind::CHART,
                                       {.x      = bounds.x,
                                        .y      = bounds.y + secondTop,
                                        .width  = bounds.width,
                                        .height = chartHeight},
                                       item.reference() + 1));
    }
    return items;
}

// The comment is formatted by hand: the marker stays on one line, unbroken.
// clang-format off
/// A picture of a chart's width and @p pixelHeight pixels fitted into the charts' width by
/// @p maximumHeight points, and into the page.
///
/// OpenRocket bug (to be numbered): The report's charts have a fixed size and run off small or landscape pages
/// Java's scaleToFit() has no more than the two maxima. Here the page's width and height between
/// its margins bound them, the height less the drop of a chart below what is above it.
// clang-format on
[[nodiscard]] MonteCarloReportModel::FittedSize fittedIntoThePage(float           pixelHeight,
                                                                  float           maximumHeight,
                                                                  const PageSize& pageSize) noexcept
{
    const float width  = pageSize.width - (2.0F * ReportFlow::kMargin);
    const float height = pageSize.height - (2.0F * ReportFlow::kMargin);
    const float room   = std::max(height - MonteCarloReportModel::kChartDrop, height / 2.0F);
    return MonteCarloReportModel::fitted(MonteCarloReportModel::kChartPixelWidth, pixelHeight,
                                         std::min(MonteCarloReportModel::kChartMaximumWidth, width),
                                         std::min(maximumHeight, room));
}

}  // namespace

MonteCarloReportModel::FittedSize MonteCarloReportModel::fitted(float pixelWidth, float pixelHeight,
                                                                float maximumWidth,
                                                                float maximumHeight) noexcept
{
    const float percentX = maximumWidth * 100.0F / pixelWidth;
    const float percentY = maximumHeight * 100.0F / pixelHeight;
    const float percent  = percentX < percentY ? percentX : percentY;
    return {.width  = pixelWidth * percent / 100.0F,
            .height = pixelHeight * percent / 100.0F,
            .scale  = percent / 100.0F};
}

MonteCarloReportModel::FittedSize MonteCarloReportModel::chartSize(
    const PageSize& pageSize) noexcept
{
    return fittedIntoThePage(kChartPixelHeight, kChartMaximumHeight, pageSize);
}

MonteCarloReportModel::FittedSize MonteCarloReportModel::chartPairSize(
    const PageSize& pageSize) noexcept
{
    return fittedIntoThePage((2.0F * kChartPixelHeight) + kChartPairGapPixel, kPairMaximumHeight,
                             pageSize);
}

Result<MonteCarloReportModel> MonteCarloReportModel::create(const MonteCarloReportData&  data,
                                                            const PageSize&              pageSize,
                                                            const ReportTextMeasurer&    measurer,
                                                            const MonteCarloReportTexts& texts)
{
    if (!isPageLength(pageSize.width) || !isPageLength(pageSize.height))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("The Monte Carlo report cannot be laid out on a page of {} by {} "
                                "points.",
                                pageSize.width, pageSize.height));
    }
    for (const MonteCarloReportData::Entry& entry : data.entries)
    {
        if (entry.result == nullptr)
        {
            return fail(ErrorCode::INVALID_ARGUMENT,
                        std::format("The Monte Carlo report's entry of the simulation '{}' has "
                                    "no result.",
                                    entry.simulationName));
        }
    }

    MonteCarloReportModel report;
    report.m_pageSize = pageSize;

    ReportFlow   flow(pageSize, measurer);
    ReportWriter writer(flow, texts, report.m_pageSize, report.m_charts);
    writer.write(data);

    for (const std::vector<PrintItem>& page : flow.pages())
    {
        report.m_pages.push_back(withChartPairs(page, pageSize, report.m_charts));
    }
    return report;
}

}  // namespace QtRocket
