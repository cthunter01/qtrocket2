#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// A chart of the Monte Carlo report: which one a CHART item of MonteCarloReportModel::pages()
/// shows (the item's reference is the chart's index in MonteCarloReportModel::charts()).
struct MonteCarloReportChart
{
    enum class Kind
    {
        /// A landing body's landing points with the nominal point, the mean, the launch pad and
        /// the 1, 2 and 3 sigma ellipses (MonteCarloReportCharts.landingChart()).
        LANDING,
        /// The histogram of a flight branch's metric (histogramChart()).
        HISTOGRAM,
        /// The box plot of a flight branch's metric (boxPlotChart()).
        BOX_PLOT,
    };

    Kind kind{Kind::LANDING};
    /// The index of the chart's entry in MonteCarloReportData::entries.
    std::size_t entry{0};
    /// A LANDING chart's landing body (LandingBody::bodyId()), another chart's flight branch
    /// (MonteCarloFlightBranch::branchId()).
    std::string id;
    /// The metric of a HISTOGRAM or a BOX_PLOT (APOGEE_ALTITUDE, and meaningless, for a LANDING).
    MonteCarloMetric metric{MonteCarloMetric::APOGEE_ALTITUDE};

    [[nodiscard]] bool operator==(const MonteCarloReportChart&) const = default;
};

// The comment is formatted by hand: the markers of the OpenRocket bugs stay on one line each,
// unbroken, so that they are found when the bugs get their numbers.
// clang-format off
/// The Monte Carlo report of Print design info ("Monte Carlo report"): OpenRocket's
/// MonteCarloReport (swing gui/print/MonteCarloReport.java) as pages of PrintItems, Qt-free. The
/// GUI paints the items into the PDF and each chart into its CHART item's place.
///
/// create() lays the report out on a ReportFlow in the order of MonteCarloReport.
/// writeToDocument():
/// - the title, big and bold;
/// - when simulations were left out, a heading and a paragraph with their names, joined by ", ";
/// - without an entry the paragraph that says there are no results, and nothing else (the
///   omitted simulations come before it);
/// - per entry, each but the first on a new page, the overview: the simulation's name as a
///   heading; the summary table of four label and value pairs (the configuration, the seed, the
///   run count, the runtime in seconds); a subheading and the uncertainties table (a row per
///   uncertainty, in the parameters' order, or one cell that says there is none); a subheading
///   and the outcomes table (per landing body its landing points' count, the runs without one
///   and the run count, then per flight branch the same for the largest count of values among
///   its metrics);
/// - per landing body of the entry a new page with a heading and, when no run gave a landing
///   point, a paragraph that says so; otherwise the statistics table (twelve label and value
///   pairs: the valid runs, the mean range from the pad, the containment radii R50, R90 and R95,
///   the mean bearing, the nominal range and bearing ("-" when the nominal trajectory has no
///   landing point of the body or failed for it), the 1, 2 and 3 sigma ellipses as twice their
///   semi-axes, the major axis' bearing) and the landing chart, centred;
/// - per flight branch of the entry a new page with a heading and the metrics table (a row per
///   metric that has a value, in the metrics' order: its label and unit, the nominal value, the
///   mean, the median, the standard deviation, the 5 % and 95 % quantiles and the count of
///   values), then per such metric a new page with its histogram above its box plot.
///
/// Every new page of the report is forced (MonteCarloReport.startNewPage() tells the writer that
/// the page is not empty): a landing body without a table still has its page.
///
/// The numbers are util/DecimalFormat's with the pattern "0.###" (OpenRocket's NUMBER_FORMAT).
/// Distances are in the default distance unit, a metric in the default unit of its unit group
/// (monteCarloMetricUnitGroup()), bearings in degrees with the degree sign right after the
/// number. A spread: a relative parameter's (isRelative()) times 100 with "%"; the wind speed's
/// in the default wind speed unit, an angle's in the default angle unit, the axial CG's in the
/// default unit of the motor dimensions, a delay's in the default short time unit.
///
/// The charts: a CHART item is a chart's place, of chartSize() (OpenRocket's image of 1400 by
/// 820 pixels fitted into 520 by 430 points: 520 by 304.571 on A4), and its reference the
/// chart's index in charts(), which is in the report's order. A metric's two charts stand in one
/// rectangle, of chartPairSize(), that the flow places as one picture (OpenRocket draws both
/// into one image of 1400 by 1664 pixels, fitted into 520 by 680 points): the histogram at its
/// top, the box plot the image's 24 pixels (kChartPairGapPixel, 8.914 points on A4) below the
/// histogram's bottom. What a chart shows is MonteCarloReportCharts'.
///
/// OpenRocket bug (to be numbered): The report's charts have a fixed size and run off small or landscape pages
/// OpenRocket fits every chart into the same rectangle whatever the page is: on A5 and on a
/// landscape page a chart runs over the page's edges and is cut. QtRocket fits it into what the
/// page has between the reports' margins too (chartSize(), chartPairSize()). On A4 and Letter
/// upright, and on every larger page, the sizes are OpenRocket's. A picture that does not fit
/// what its page has left starts a new page (ReportFlow::addBox()).
///
/// OpenRocket bug (to be numbered): A table without a body row is not printed
/// The outcomes table of a result without a landing body and a flight branch, and the metrics
/// table of a branch none of whose metrics has a value, hold their header row alone in
/// OpenRocket, and iText prints nothing of such a table: a subheading or a heading stands over
/// nothing. QtRocket gives the table one row that says why it has no other: one cell over the
/// outcomes table's 4 columns with MonteCarloReportTexts::noOutcome, one over the metrics
/// table's 8 columns with MonteCarloReportTexts::noMetric.
///
/// OpenRocket bug (to be numbered): The report's numbers follow the JVM's locale
/// OpenRocket's NUMBER_FORMAT takes the decimal separator of the JVM's default locale ("1,5 s"
/// under a German one). QtRocket's numbers have a point in every locale: util/DecimalFormat has
/// none, and neither the C nor the C++ global locale reaches it.
///
/// OpenRocket bug (to be numbered): Degrees are printed two ways in one report
/// OpenRocket's format() puts a blank between a number and every unit's name, so that an
/// angle's spread is "5 " and the degree sign while the bearings of the same report are "5" and
/// the degree sign. QtRocket puts the blank only where the unit has one (Unit::hasSpace()).
///
/// Kept as OpenRocket has it: a metric's label is its name, " (", its unit's name and ")", also
/// for a metric without a unit. The maximum Mach number's unit is the coefficients', whose name
/// is a zero width space (Chars::kZwsp), which is not printed: "Maximum Mach number ()".
// clang-format on
class MonteCarloReportModel
{
public:
    /// OpenRocket's chart image in pixels (MonteCarloReport's CHART_WIDTH and CHART_HEIGHT), and
    /// the pixels between the two charts of a metric's image (CHART_PAIR_GAP).
    static constexpr float kChartPixelWidth   = 1400.0F;
    static constexpr float kChartPixelHeight  = 820.0F;
    static constexpr float kChartPairGapPixel = 24.0F;
    /// The width, in points, an image is fitted into (addChart() and addMetricChartPair()).
    static constexpr float kChartMaximumWidth = 520.0F;
    /// The heights, in points, a landing chart and a pair of a metric's charts are fitted into.
    static constexpr float kChartMaximumHeight = 430.0F;
    static constexpr float kPairMaximumHeight  = 680.0F;
    /// How much lower than what stands above it a chart is set, in points: half the leading, 18,
    /// of the report's headings, the last text before every chart (ReportFlow::addBox()).
    static constexpr float kChartDrop = 9.0F;

    /// The Monte Carlo report of @p data on pages of @p pageSize (the plan's page: the paper in
    /// its orientation), its texts measured by @p measurer and taken from @p texts. Nothing of
    /// @p data is kept: the report holds values.
    ///
    /// An Error (INVALID_ARGUMENT) for a page that leaves no room between the reports' margins
    /// (a width or a height that is not finite or not above twice ReportFlow::kMargin) and for
    /// an entry without a result.
    [[nodiscard]] static Result<MonteCarloReportModel> create(
        const MonteCarloReportData& data, const PageSize& pageSize,
        const ReportTextMeasurer& measurer, const MonteCarloReportTexts& texts = {});

    /// The report's pages, each its items in the order they were laid out; at least the one
    /// with the title.
    [[nodiscard]] std::span<const std::vector<PrintItem>> pages() const noexcept { return m_pages; }

    /// The report's charts, in the order of the report: per entry its landing bodies' charts
    /// (those with a landing point), then per flight branch and metric with a value the
    /// histogram and the box plot. A CHART item's reference is an index into it.
    [[nodiscard]] std::span<const MonteCarloReportChart> charts() const noexcept
    {
        return m_charts;
    }

    /// The page size the report was laid out for.
    [[nodiscard]] const PageSize& pageSize() const noexcept { return m_pageSize; }

    /// The width and the height of a picture of @p pixelWidth by @p pixelHeight pixels fitted
    /// into @p maximumWidth by @p maximumHeight points, in iText's float arithmetic
    /// (Image.scaleToFit()): the smaller of the two percentages, applied to both sides.
    struct FittedSize
    {
        float width{0.0F};
        float height{0.0F};
        /// Points per pixel.
        float scale{0.0F};
    };
    [[nodiscard]] static FittedSize fitted(float pixelWidth, float pixelHeight, float maximumWidth,
                                           float maximumHeight) noexcept;

    /// A landing chart's place on a page of @p pageSize (see the class comment): fitted() of the
    /// chart's image into kChartMaximumWidth by kChartMaximumHeight, but no wider than the page
    /// between its margins (ReportFlow::kMargin) and no higher than that less kChartDrop, so
    /// that a chart alone on a page fits it. (A page that has no height left for the drop, less
    /// than 18 points between its margins, gives a chart half of what it has.)
    [[nodiscard]] static FittedSize chartSize(const PageSize& pageSize) noexcept;

    /// The rectangle of a metric's two charts on a page of @p pageSize: fitted() of the image
    /// that holds both into kChartMaximumWidth by kPairMaximumHeight, bounded by the page as
    /// chartSize() is.
    [[nodiscard]] static FittedSize chartPairSize(const PageSize& pageSize) noexcept;

private:
    MonteCarloReportModel() = default;

    PageSize                            m_pageSize;
    std::vector<std::vector<PrintItem>> m_pages;
    std::vector<MonteCarloReportChart>  m_charts;
};

}  // namespace QtRocket
