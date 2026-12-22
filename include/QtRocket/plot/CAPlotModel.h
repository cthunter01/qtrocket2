#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/PlotToolTip.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class CADataType;
class RocketComponent;
class Unit;

/// What OpenRocket's component analysis plot shows, without the chart (swing
/// gui/dialogs/componentanalysis/CAPlot and its base gui/plot/Plot, their data parts): for the data
/// of a parameter sweep (CAParameterSweep's CADataBranch) and a plot configuration
/// (CAPlotConfiguration), the axes with their labels and ranges, a series for every row and every
/// component chosen for it, in the units of the configuration, the legend and the tool tips. The
/// GUI's plot (gui/plot/CAPlot) draws this with rocketplot; the tests compare it with OpenRocket's
/// own plots without Qt (tools/openrocket-plots, ca-plots.json).
///
/// What is computed, at construction, as Plot's and CAPlot's constructors do:
/// - The filled configuration (getFilledConfiguration()): the configuration's fillAutoAxes() on
///   the sweep, then fitAxes() over it (CAPlotConfiguration's ranges).
/// - The series (getSeries()), axis by axis (the left one first), row by row on it, component by
///   component in the order chosen: x the domain type's values in the domain unit, y the row's
///   type's values of the component in the row's unit, named "<label> (<component name>)" (the
///   component's name left out when it is empty), the label being "<type name> (<unit>)" (the unit
///   left out for a unit of the groups NONE and COEFFICIENT, or one without a symbol: Plot's
///   getLabel()), the type's name without its HTML. Its legend key is "<row>:<index of the
///   component among the row's>" (Java's setLegendKey(): components need not have distinct
///   names).
/// - The colours: a row's colour when the configuration gives it one, else the plot colour of the
///   series' colour index, the series' place among all series (the left axis' first): Java's
///   Util.getPlotColor(cumulativeSeriesCount + seriesIndex) with one branch. The row's line style.
/// - The axes: the domain labelled as a series is, and ranging over the series' x values with 0.5
///   added on both sides (JFreeChart's interval width of 1 for an XYSeriesCollection); each y axis
///   labelled with the names of its rows' types (without HTML) joined by "; ", and ranging over the
///   filled configuration's range.
/// - The legend (getLegend()): an entry per series (a component's own, so that two components of
///   the same name have two entries), axis by axis, in the series' order.
/// - The markers: a line across the plot at x = 0 and one at y = 0 on the left axis
///   (kDomainMarker, kRangeMarker: Plot's ValueMarker(0) on both axes; the component analysis plot
///   has no events, so its domain marker stays).
/// - The tool tips (getToolTip()): Plot.formatTooltip() (PlotToolTip) with the series' name, the
///   row's type's name as it is (Java's toString(): the name with its HTML), and the domain's; no
///   time line (a sweep has no time: Java's time view of the branch is null).
///
/// Texts: the names OpenRocket translates (the types', the domain's, the configuration's) are
/// English unless a Translator is given, which the model asks for each with its key of
/// messages.properties: a type's getDisplayKey() (CNa has none and keeps its name) and the
/// configuration's getNameKey(). The title and the components' names are taken as given.
///
/// Lifetime: the model keeps a copy of the sweep and of the configuration and the components'
/// names; it holds no component. A value object: built on the thread that owns the design, read
/// anywhere.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 132's plot part, fixed: a chosen component that has no column in the sweep (it
///   was removed from the design, or made inactive, after it was chosen) makes Java's plot fail
///   (IndexOutOfBoundsException: CAPlot.java:57-63 reads its empty column by index). Here such a
///   component has no series (nor legend entry, nor colour index); a row left without any has
///   none either.
/// - One sweep: the plot is of one branch, as OpenRocket's Plot / Export tab gives it
///   (CAPlotPanel.doPlot()); Java's CAPlot takes a list, whose other branches would name their
///   series after themselves.
/// - A sweep without a column of the configuration's domain type gives no series (Java:
///   NullPointerException); the Plot / Export tab sweeps over the domain it plots.
/// - A row without components chosen has no series (Java: NullPointerException; the plot panel
///   always chooses).
/// - The axes' ranges are CAPlotConfiguration's (bug 131 fixed, NaN and infinite extremes
///   replaced: OpenRocket bug 171), so that the plot can always be drawn.
class CAPlotModel
{
public:
    /// Translates the text of OpenRocket's key @p key whose English text is @p englishText (see
    /// the class comment); never asked for an empty key.
    using Translator =
        std::function<std::string(std::string_view key, std::string_view englishText)>;

    /// Where the plot draws its lines across: at x = 0 (Plot's domain marker) and at y = 0 on the
    /// left axis (its range marker).
    static constexpr double kDomainMarker = 0.0;
    static constexpr double kRangeMarker  = 0.0;

    /// The range an axis shows: NaN for an axis without data.
    struct Range
    {
        double min{std::numeric_limits<double>::quiet_NaN()};
        double max{std::numeric_limits<double>::quiet_NaN()};
    };

    /// A y axis (0 the left one, 1 the right one).
    struct YAxis
    {
        /// The names of the types of its rows joined by "; ", without units (Java's axisLabel).
        std::string label;
        /// The filled configuration's range of the axis.
        Range range;
        /// Whether a series is on the axis; Java shows an axis only then.
        bool hasSeries{false};
    };

    /// One curve: a row of the configuration for one of its components (Java: a MetadataXYSeries
    /// of CAPlot).
    struct Series
    {
        /// The row of the configuration (Java: getDataIdx()).
        std::size_t row{0};
        /// The place of the component among the row's chosen ones (Java's componentIndex).
        std::size_t component{0};
        /// The component's id.
        Uuid componentId;
        /// The y axis, 0 or 1.
        int axis{0};
        /// "<type name> (<unit>)", or the type's name alone (see the class comment): Java's
        /// baseName before the component's name is added.
        std::string label;
        /// The label and " (<component name>)" (Java: getDescription()); the legend entry's text.
        std::string name;
        /// "<row>:<component>" (Java: getLegendKey()).
        std::string legendKey;
        /// The symbol of the row's unit (Java: getUnit()).
        std::string unit;
        /// The domain's values in the domain unit and the component's values of the row's type in
        /// the row's unit, point by point (a NaN or an infinity is kept).
        std::vector<double> x;
        std::vector<double> y;
        /// The row's colour: color when set, else the plot colour of colorIndex (the GUI's
        /// PlotColors::plotColor(), Java's Util.getPlotColor()).
        std::optional<Color> color;
        int                  colorIndex{0};
        /// The row's line style.
        LineStyle lineStyle{LineStyle::SOLID};
    };

    /// One entry of the legend: a series.
    struct LegendEntry
    {
        /// The series in getSeries().
        std::size_t series{0};
        int         axis{0};
        /// The series' name (Series::name) and legend key (Series::legendKey).
        std::string          label;
        std::string          key;
        std::optional<Color> color;
        int                  colorIndex{0};
        LineStyle            lineStyle{LineStyle::SOLID};
    };

    /// The plot titled @p title (the plot dialog's "Component Analysis Plot") of @p data, a
    /// sweep, as @p configuration describes it, the chosen components named as @p root's tree
    /// names them (see the class comment).
    /// @throws BugError as PlotConfiguration::fitAxes() (a row on an automatic axis cannot remain)
    CAPlotModel(std::string title, CADataBranch data, CAPlotConfiguration configuration,
                const RocketComponent& root, Translator translator = {});

    //// What is plotted

    /// The sweep.
    [[nodiscard]] const CADataBranch& getData() const noexcept { return m_data; }
    /// The configuration as given.
    [[nodiscard]] const CAPlotConfiguration& getConfiguration() const noexcept
    {
        return m_configuration;
    }
    /// The configuration with its automatic axes chosen and its ranges fitted to the sweep
    /// (Java: Plot.filledConfig).
    [[nodiscard]] const CAPlotConfiguration& getFilledConfiguration() const noexcept
    {
        return *m_filled;
    }

    //// Titles and axes

    /// The title, as given (the chart's title).
    [[nodiscard]] const std::string& getTitle() const noexcept { return m_title; }
    /// The configuration's name without HTML tags (the chart's subtitle).
    [[nodiscard]] const std::string& getSubtitle() const noexcept { return m_subtitle; }

    /// "<domain type name> (<unit>)", without the unit for a dimensionless one (the Mach number).
    [[nodiscard]] const std::string& getDomainLabel() const noexcept { return m_domainLabel; }
    /// The series' x values from the smallest to the largest, 0.5 added on both sides; NaN
    /// without series.
    [[nodiscard]] const Range& getDomainRange() const noexcept { return m_domainRange; }

    /// The left (0) and the right (1) y axis.
    [[nodiscard]] const std::array<YAxis, 2>& getYAxes() const noexcept { return m_yAxes; }

    //// Series and legend

    /// The series, axis by axis, row by row, component by component (see the class comment).
    [[nodiscard]] const std::vector<Series>& getSeries() const noexcept { return m_series; }
    /// The legend's entries, one per series in the same order.
    [[nodiscard]] const std::vector<LegendEntry>& getLegend() const noexcept { return m_legend; }

    /// The tool tip of point @p point of series @p series (Java: the tool tip generator of the
    /// series' axis): the series' name, the row's type's raw name with y in the row's unit, and
    /// the domain's name with x in the domain unit; no time.
    /// @throws BugError when there is no such series or point
    [[nodiscard]] PlotToolTip getToolTip(std::size_t series, std::size_t point) const;

private:
    [[nodiscard]] std::string translate(std::string_view key, std::string_view englishText) const;
    [[nodiscard]] std::string typeName(const CADataType& type) const;
    /// Plot.getLabel().
    [[nodiscard]] std::string label(const CADataType& type, const Unit& unit) const;

    void buildSeries(const RocketComponent& root);
    /// The series of row @p row over the domain's values @p plotx (in SI).
    void buildRowSeries(std::size_t row, const std::vector<double>& plotx,
                        const RocketComponent& root);
    void buildAxes();

    std::string                          m_title;
    CADataBranch                         m_data;
    CAPlotConfiguration                  m_configuration;
    Translator                           m_translator;
    std::unique_ptr<CAPlotConfiguration> m_filled;
    std::string                          m_subtitle;
    std::string                          m_domainLabel;
    Range                                m_domainRange;
    std::array<YAxis, 2>                 m_yAxes{};
    std::vector<Series>                  m_series;
    std::vector<LegendEntry>             m_legend;
};

}  // namespace QtRocket
