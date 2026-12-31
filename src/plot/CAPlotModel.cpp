#include "QtRocket/plot/CAPlotModel.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/PlotAxisBounds.h"
#include "QtRocket/plot/PlotToolTip.h"
#include "QtRocket/plot/PlotUtil.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

/// Half the interval width JFreeChart's XYSeriesCollection adds around the domain's values
/// (IntervalXYDelegate: a fixed width of 1, centred).
constexpr double kDomainIntervalHalfWidth = 0.5;

/// The time line of a tool tip, which a sweep never has (Java: the branch's time view is null, so
/// its time is NaN): FlightDataType.TYPE_TIME's name and its default unit.
constexpr std::string_view kTimeName = "Time";
constexpr std::string_view kTimeUnit = "s";

/// Whether Plot.getLabel() leaves the unit out: a unit of UNITS_NONE or UNITS_COEFFICIENT, or
/// one without a symbol.
[[nodiscard]] bool hasNoLabelUnit(const Unit& unit)
{
    return unitGroup(UnitGroupId::NONE).contains(unit) ||
           unitGroup(UnitGroupId::COEFFICIENT).contains(unit) || unit.getUnit().empty();
}

/// A copy of @p configuration as the CAPlotConfiguration it is (fillAutoAxes() clones with
/// cloneConfiguration(), which keeps the class).
[[nodiscard]] std::unique_ptr<CAPlotConfiguration> asCAPlotConfiguration(
    const CAPlotConfiguration::Base& configuration)
{
    const auto* typed = dynamic_cast<const CAPlotConfiguration*>(&configuration);
    QTROCKET_ASSERT(typed != nullptr);
    return std::make_unique<CAPlotConfiguration>(*typed);
}

}  // namespace

CAPlotModel::CAPlotModel(std::string title, CADataBranch data, CAPlotConfiguration configuration,
                         const RocketComponent& root, Translator translator)
  : m_title(std::move(title)),
    m_data(std::move(data)),
    m_configuration(std::move(configuration)),
    m_translator(std::move(translator))
{
    // Fill the auto-selections based on first branch selected.
    m_filled = asCAPlotConfiguration(*m_configuration.fillAutoAxes(m_data));

    // Compute the axes based on the min and max value of all branches
    const std::array<const CADataBranch*, 1> allBranches{&m_data};
    m_filled->fitAxes(allBranches);

    m_subtitle = PlotUtil::formatHtmlString(
        translate(m_configuration.getNameKey(), m_configuration.getName()));

    buildSeries(root);
    buildAxes();
}

std::string CAPlotModel::translate(std::string_view key, std::string_view englishText) const
{
    if (key.empty() || !m_translator)
    {
        return std::string(englishText);
    }
    return m_translator(key, englishText);
}

std::string CAPlotModel::typeName(const CADataType& type) const
{
    return translate(type.getDisplayKey(), type.getName());
}

std::string CAPlotModel::label(const CADataType& type, const Unit& unit) const
{
    std::string name = PlotUtil::formatHtmlString(typeName(type));
    if (!hasNoLabelUnit(unit))
    {
        name += " (" + unit.getUnit() + ")";
    }
    return name;
}

void CAPlotModel::buildSeries(const RocketComponent& root)
{
    const CAPlotConfiguration& filled = *m_filled;
    const std::vector<double>* plotx  = m_data.getView(filled.getDomainAxisType());
    // Ignore an empty sweep, and one without the domain's values.
    if (m_data.getLength() == 0 || plotx == nullptr)
    {
        return;
    }

    for (int axis = 0; axis < CAPlotConfiguration::kAxesCount; ++axis)
    {
        for (std::size_t row = 0; row < filled.getDataCount(); ++row)
        {
            if (filled.getAxis(row) == axis)
            {
                buildRowSeries(row, *plotx, root);
            }
        }
    }
}

void CAPlotModel::buildRowSeries(std::size_t row, const std::vector<double>& plotx,
                                 const RocketComponent& root)
{
    const CAPlotConfiguration&             filled     = *m_filled;
    const CAPlotConfiguration::Components& components = filled.getComponents(row);
    if (!components.has_value())
    {
        return;
    }
    const Unit&                    domainUnit = filled.getDomainAxisUnit();
    const CADataType&              type       = filled.getType(row);
    const Unit&                    unit       = filled.getUnit(row);
    const std::string              rowLabel   = label(type, unit);
    const std::vector<std::string> names      = filled.getComponentNames(row, root);
    for (std::size_t i = 0; i < components->size(); ++i)
    {
        const Uuid&                componentId = (*components)[i];
        const std::vector<double>& ploty       = m_data.get(type, componentId);
        // Bug 132: a component without a column of the type (gone or inactive).
        if (ploty.size() != plotx.size())
        {
            continue;
        }
        Series series{.row         = row,
                      .component   = i,
                      .componentId = componentId,
                      .axis        = filled.getAxis(row),
                      .label       = rowLabel,
                      .name        = names[i].empty() ? rowLabel : rowLabel + " (" + names[i] + ")",
                      .legendKey   = std::format("{}:{}", row, i),
                      .unit        = unit.getUnit(),
                      .x           = {},
                      .y           = {},
                      .color       = m_configuration.getPlotDataColor(row),
                      .colorIndex  = static_cast<int>(m_series.size()),
                      .lineStyle   = m_configuration.getPlotDataLineStyle(row)};
        series.x.reserve(plotx.size());
        series.y.reserve(plotx.size());
        for (std::size_t j = 0; j < plotx.size(); ++j)
        {
            series.x.push_back(domainUnit.toUnit(plotx[j]));
            series.y.push_back(unit.toUnit(ploty[j]));
        }
        m_legend.push_back(LegendEntry{.series     = m_series.size(),
                                       .axis       = series.axis,
                                       .label      = series.name,
                                       .key        = series.legendKey,
                                       .color      = series.color,
                                       .colorIndex = series.colorIndex,
                                       .lineStyle  = series.lineStyle});
        m_series.push_back(std::move(series));
    }
}

void CAPlotModel::buildAxes()
{
    const CAPlotConfiguration& filled = *m_filled;

    // The axis labels: the names of the rows' types, each axis's joined by "; ".
    std::array<bool, 2> labelled{};
    for (std::size_t row = 0; row < filled.getDataCount(); ++row)
    {
        const auto        axis      = static_cast<std::size_t>(filled.getAxis(row));
        const std::string name      = PlotUtil::formatHtmlString(typeName(filled.getType(row)));
        std::string&      axisLabel = m_yAxes.at(axis).label;
        if (labelled.at(axis))
        {
            axisLabel += "; ";
        }
        axisLabel += name;
        labelled.at(axis) = true;
    }
    for (std::size_t axis = 0; axis < m_yAxes.size(); ++axis)
    {
        const PlotAxisBounds& bounds = filled.getAllAxes().at(axis);
        m_yAxes.at(axis).range = Range{.min = bounds.getMinValue(), .max = bounds.getMaxValue()};
        for (const Series& series : m_series)
        {
            if (std::cmp_equal(series.axis, axis))
            {
                m_yAxes.at(axis).hasSeries = true;
            }
        }
    }

    m_domainLabel = label(filled.getDomainAxisType(), filled.getDomainAxisUnit());

    double lower = std::numeric_limits<double>::infinity();
    double upper = -std::numeric_limits<double>::infinity();
    for (const Series& series : m_series)
    {
        for (const double x : series.x)
        {
            if (!std::isnan(x))
            {
                lower = MathUtil::javaMin(lower, x);
                upper = MathUtil::javaMax(upper, x);
            }
        }
    }
    if (lower <= upper)
    {
        m_domainRange =
            Range{.min = lower - kDomainIntervalHalfWidth, .max = upper + kDomainIntervalHalfWidth};
    }
}

PlotToolTip CAPlotModel::getToolTip(std::size_t series, std::size_t point) const
{
    if (series >= m_series.size())
    {
        bug(std::format("No series {} (the plot has {})", series, m_series.size()));
    }
    const Series& plotted = m_series[series];
    if (point >= plotted.x.size())
    {
        bug(std::format("No point {} (series {} has {})", point, series, plotted.x.size()));
    }
    const CAPlotConfiguration& filled = *m_filled;
    return PlotToolTip::format(plotted.name,
                               PlotToolTip::Datum{.name  = std::string(kTimeName),
                                                  .value = std::numeric_limits<double>::quiet_NaN(),
                                                  .unit  = std::string(kTimeUnit)},
                               PlotToolTip::Datum{.name  = typeName(filled.getDomainAxisType()),
                                                  .value = plotted.x[point],
                                                  .unit  = filled.getDomainAxisUnit().getUnit(),
                                                  .nameIsHtml = true},
                               PlotToolTip::Datum{.name  = typeName(filled.getType(plotted.row)),
                                                  .value = plotted.y[point],
                                                  .unit  = plotted.unit,
                                                  .nameIsHtml = true});
}

}  // namespace QtRocket
