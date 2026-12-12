#include "plot/CAPlotGoldens.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameterSweep.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/plot/PlotToolTip.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGeometry.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// A member of the table that is missing or of the wrong type: thrown by the readers below and
/// turned into the Error of the parse, so that the readers read straight on.
class CAPlotGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw CAPlotGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw CAPlotGoldenFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

[[nodiscard]] double number(const Json& object, std::string_view key)
{
    return numberOf(member(object, key), key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw CAPlotGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string string(const Json& object, std::string_view key)
{
    return stringOf(member(object, key), key);
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw CAPlotGoldenFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

[[nodiscard]] int integer(const Json& object, std::string_view key)
{
    return static_cast<int>(integerOf(member(object, key), key));
}

[[nodiscard]] std::size_t countOf(const Json& value, std::string_view what)
{
    const long long count = integerOf(value, what);
    if (count < 0)
    {
        throw CAPlotGoldenFormatError(std::format("{} is negative", what));
    }
    return static_cast<std::size_t>(count);
}

[[nodiscard]] std::size_t count(const Json& object, std::string_view key)
{
    return countOf(member(object, key), key);
}

[[nodiscard]] bool boolean(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_boolean())
    {
        throw CAPlotGoldenFormatError(std::format("{} is not a boolean", key));
    }
    return value.get<bool>();
}

/// Refuses @p value unless it is an array of @p size elements (any number when @p size is null).
void requireArray(const Json& value, std::string_view what,
                  std::optional<std::size_t> size = std::nullopt)
{
    if (!value.is_array() || (size.has_value() && value.size() != *size))
    {
        throw CAPlotGoldenFormatError(std::format("{} is not an array of its size", what));
    }
}

[[nodiscard]] const Json& array(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

[[nodiscard]] std::vector<double> numbers(const Json& value, std::string_view what)
{
    requireArray(value, what);
    std::vector<double> result;
    result.reserve(value.size());
    for (const Json& element : value)
    {
        result.push_back(numberOf(element, what));
    }
    return result;
}

[[nodiscard]] GoldenCAPlotRange rangeOf(const Json& value, std::string_view what)
{
    requireArray(value, what, 2);
    return {numberOf(value.at(0), what), numberOf(value.at(1), what)};
}

[[nodiscard]] std::vector<int> axesOf(const Json& value, std::string_view what)
{
    requireArray(value, what);
    std::vector<int> axes;
    for (const Json& element : value)
    {
        axes.push_back(static_cast<int>(integerOf(element, what)));
    }
    return axes;
}

[[nodiscard]] CADataTypeId typeOf(const Json& value, std::string_view what)
{
    const std::optional<CADataTypeId> type = goldenCADataType(stringOf(value, what));
    if (!type.has_value())
    {
        throw CAPlotGoldenFormatError(std::format("{}: an unknown data type", what));
    }
    return *type;
}

[[nodiscard]] GoldenCAPlotRow rowOf(const Json& value)
{
    GoldenCAPlotRow row{.type       = typeOf(member(value, "type"), "type"),
                        .unit       = string(value, "unit"),
                        .axis       = integer(value, "axis"),
                        .components = {}};
    const Json&     components = member(value, "components");
    if (components.is_array())
    {
        for (const Json& component : components)
        {
            requireArray(component, "component", 2);
            row.components.push_back(
                GoldenCAPlotComponent{.path = stringOf(component.at(0), "component path"),
                                      .name = stringOf(component.at(1), "component name")});
        }
    }
    return row;
}

[[nodiscard]] GoldenCAPlotAxes plotAxesOf(const Json& value)
{
    return GoldenCAPlotAxes{.axes  = axesOf(member(value, "axes"), "axes"),
                            .left  = rangeOf(member(value, "left"), "left"),
                            .right = rangeOf(member(value, "right"), "right")};
}

[[nodiscard]] GoldenCAPlotSeries seriesOf(const Json& value)
{
    return GoldenCAPlotSeries{.name       = string(value, "name"),
                              .axis       = integer(value, "axis"),
                              .row        = count(value, "row"),
                              .component  = count(value, "component"),
                              .path       = string(value, "path"),
                              .legendKey  = string(value, "legendKey"),
                              .unit       = string(value, "unit"),
                              .colorIndex = integer(value, "colorIndex"),
                              .y          = numbers(member(value, "y"), "y")};
}

[[nodiscard]] GoldenCAPlotSweep sweepOf(const Json& value)
{
    return GoldenCAPlotSweep{.name   = string(value, "name"),
                             .domain = typeOf(member(value, "domain"), "domain"),
                             .min    = number(value, "min"),
                             .max    = number(value, "max"),
                             .delta  = number(value, "delta"),
                             .points = count(value, "points")};
}

[[nodiscard]] GoldenCAPlotConfiguration configurationOf(const Json& value)
{
    GoldenCAPlotConfiguration configuration{
        .name = string(value, "name"), .domainUnit = string(value, "domainUnit"), .rows = {}};
    for (const Json& row : array(value, "rows"))
    {
        configuration.rows.push_back(rowOf(row));
    }
    return configuration;
}

void readChart(GoldenCAPlot& plot, const Json& value)
{
    plot.title        = string(value, "title");
    plot.subtitle     = string(value, "subtitle");
    plot.domainLabel  = string(value, "domainLabel");
    plot.domainRange  = rangeOf(member(value, "domainRange"), "domainRange");
    const Json& yAxes = member(value, "yAxes");
    requireArray(yAxes, "yAxes", 2);
    for (std::size_t axis = 0; axis < 2; ++axis)
    {
        const Json& each    = yAxes.at(axis);
        const Json& text    = member(each, "label");
        plot.yAxes.at(axis) = GoldenCAPlotYAxis{
            .series = count(each, "series"),
            .label  = text.is_null() ? std::nullopt : std::optional(stringOf(text, "label")),
            .range  = rangeOf(member(each, "range"), "range")};
    }
    plot.x = numbers(member(value, "x"), "x");
    for (const Json& series : array(value, "series"))
    {
        plot.series.push_back(seriesOf(series));
    }
    for (const Json& entry : array(value, "legend"))
    {
        requireArray(entry, "legend entry", 2);
        plot.legend.push_back(
            {stringOf(entry.at(0), "legend label"), stringOf(entry.at(1), "legend key")});
    }
    for (const Json& toolTip : array(value, "toolTips"))
    {
        requireArray(toolTip, "tool tip", 4);
        if (!toolTip.at(3).is_boolean())
        {
            throw CAPlotGoldenFormatError("a tool tip's risk is not a boolean");
        }
        plot.toolTips.push_back(GoldenCAPlotToolTip{.series = countOf(toolTip.at(0), "tool tip"),
                                                    .point  = countOf(toolTip.at(1), "tool tip"),
                                                    .html   = stringOf(toolTip.at(2), "tool tip"),
                                                    .risky  = toolTip.at(3).get<bool>()});
    }
}

[[nodiscard]] GoldenCAPlot plotOf(const Json& value)
{
    GoldenCAPlot plot;
    plot.input         = string(value, "input");
    plot.plot          = string(value, "plot");
    plot.sweep         = sweepOf(member(value, "sweep"));
    plot.configuration = configurationOf(member(value, "configuration"));
    plot.automatic     = axesOf(member(value, "auto"), "auto");
    plot.filled        = plotAxesOf(member(value, "filled"));
    readChart(plot, value);
    for (const Json& fix : array(value, "fixes"))
    {
        plot.fixes.push_back(stringOf(fix, "fix"));
    }
    if (value.contains("openRocket"))
    {
        const Json& openRocket = member(value, "openRocket");
        plot.openRocket = GoldenCAPlotOpenRocket{.filled = plotAxesOf(member(openRocket, "filled")),
                                                 .draw   = string(openRocket, "draw")};
    }
    return plot;
}

[[nodiscard]] GoldenCAPlotPreset presetOf(const Json& value)
{
    GoldenCAPlotPreset preset{.name       = string(value, "name"),
                              .domain     = typeOf(member(value, "domain"), "domain"),
                              .domainUnit = string(value, "domainUnit"),
                              .rows       = {}};
    for (const Json& row : array(value, "rows"))
    {
        preset.rows.push_back(rowOf(row));
    }
    return preset;
}

[[nodiscard]] GoldenCAPlotTable tableOf(const Json& document)
{
    GoldenCAPlotTable table;
    if (string(document, "schema") != "ca-plots")
    {
        throw CAPlotGoldenFormatError("not the table of the component analysis plots");
    }
    table.schemaVersion     = integer(document, "schemaVersion");
    const Json& openrocket  = member(document, "openrocket");
    table.openrocketCommit  = string(openrocket, "commit");
    table.openrocketVersion = string(openrocket, "version");
    table.dirty             = boolean(openrocket, "dirty");
    const Json& conditions  = member(document, "conditions");
    table.conditions        = GoldenCAConditions{.theta    = number(conditions, "theta"),
                                                 .aoa      = number(conditions, "aoa"),
                                                 .mach     = number(conditions, "mach"),
                                                 .rollRate = number(conditions, "rollRate")};
    for (const Json& preset : array(document, "presets"))
    {
        table.presets.push_back(presetOf(preset));
    }
    for (const Json& plot : array(document, "plots"))
    {
        table.plots.push_back(plotOf(plot));
    }
    return table;
}

/// The unit named @p symbol of @p group, or ErrorCode::NOT_FOUND.
[[nodiscard]] Result<const Unit*> unitNamed(const UnitGroup& group, std::string_view symbol)
{
    const Unit* unit = group.getUnit(symbol);
    if (unit == nullptr)
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no unit \"{}\"", symbol));
    }
    return unit;
}

/// Collects what differs between a model and a golden plot.
class Differences
{
public:
    explicit Differences(std::size_t& compared) : m_compared(&compared) { }

    void text(std::string_view what, std::string_view expected, std::string_view actual)
    {
        ++*m_compared;
        if (expected != actual)
        {
            m_report +=
                std::format("{}: \"{}\" against QtRocket's \"{}\"\n", what, expected, actual);
        }
    }

    void integer(std::string_view what, long long expected, long long actual)
    {
        ++*m_compared;
        if (expected != actual)
        {
            m_report += std::format("{}: {} against QtRocket's {}\n", what, expected, actual);
        }
    }

    /// Within kGoldenCAPlotRelative of the larger magnitude, or kGoldenCAPlotZeroFloor; two NaNs
    /// and two equal infinities match.
    void value(std::string_view what, double expected, double actual)
    {
        ++*m_compared;
        if (std::isnan(expected) || std::isnan(actual) || std::isinf(expected) ||
            std::isinf(actual))
        {
            if (!(std::isnan(expected) && std::isnan(actual)) && expected != actual)
            {
                m_report += std::format("{}: {} against QtRocket's {}\n", what, expected, actual);
            }
            return;
        }
        const double tolerance =
            std::max(kGoldenCAPlotRelative * std::max(std::abs(expected), std::abs(actual)),
                     kGoldenCAPlotZeroFloor);
        if (std::abs(expected - actual) > tolerance)
        {
            m_report += std::format("{}: {} against QtRocket's {}\n", what, expected, actual);
        }
    }

    void range(std::string_view what, const GoldenCAPlotRange& expected, double min, double max)
    {
        value(std::format("{} (minimum)", what), expected[0], min);
        value(std::format("{} (maximum)", what), expected[1], max);
    }

    void values(std::string_view what, const std::vector<double>& expected,
                const std::vector<double>& actual)
    {
        integer(std::format("{}: points", what), static_cast<long long>(expected.size()),
                static_cast<long long>(actual.size()));
        for (std::size_t i = 0; i < std::min(expected.size(), actual.size()); ++i)
        {
            value(std::format("{}[{}]", what, i), expected[i], actual[i]);
        }
    }

    void note(std::string_view message) { m_report += std::format("{}\n", message); }

    [[nodiscard]] const std::string& report() const noexcept { return m_report; }

private:
    std::size_t* m_compared;
    std::string  m_report;
};

void compareFilled(Differences& d, const CAPlotModel& model, const GoldenCAPlot& plot)
{
    const CAPlotConfiguration& filled = model.getFilledConfiguration();
    std::vector<int>           axes;
    axes.reserve(filled.getDataCount());
    for (std::size_t row = 0; row < filled.getDataCount(); ++row)
    {
        axes.push_back(filled.getAxis(row));
    }
    d.text("the automatic axes", std::format("{}", plot.automatic), std::format("{}", axes));
    d.range("the left range", plot.filled.left, filled.getAllAxes()[0].getMinValue(),
            filled.getAllAxes()[0].getMaxValue());
    d.range("the right range", plot.filled.right, filled.getAllAxes()[1].getMinValue(),
            filled.getAllAxes()[1].getMaxValue());
}

void compareAxes(Differences& d, const CAPlotModel& model, const GoldenCAPlot& plot)
{
    d.text("the title", plot.title, model.getTitle());
    d.text("the subtitle", plot.subtitle, model.getSubtitle());
    d.text("the domain's label", plot.domainLabel, model.getDomainLabel());
    d.range("the domain's range", plot.domainRange, model.getDomainRange().min,
            model.getDomainRange().max);
    for (std::size_t axis = 0; axis < 2; ++axis)
    {
        const GoldenCAPlotYAxis&  expected = plot.yAxes.at(axis);
        const CAPlotModel::YAxis& actual   = model.getYAxes().at(axis);
        const auto                series   = std::ranges::count_if(
            model.getSeries(),
            [axis](const CAPlotModel::Series& each) { return std::cmp_equal(each.axis, axis); });
        d.integer(std::format("y axis {}: series", axis), static_cast<long long>(expected.series),
                  static_cast<long long>(series));
        d.integer(std::format("y axis {}: shown", axis), expected.series > 0 ? 1 : 0,
                  actual.hasSeries ? 1 : 0);
        if (expected.label.has_value())
        {
            d.text(std::format("y axis {}: the label", axis), *expected.label, actual.label);
            d.range(std::format("y axis {}", axis), expected.range, actual.range.min,
                    actual.range.max);
        }
    }
}

void compareSeries(Differences& d, const CAPlotModel& model, const GoldenCAPlot& plot)
{
    d.integer("series", static_cast<long long>(plot.series.size()),
              static_cast<long long>(model.getSeries().size()));
    for (std::size_t i = 0; i < std::min(plot.series.size(), model.getSeries().size()); ++i)
    {
        const GoldenCAPlotSeries&  expected = plot.series[i];
        const CAPlotModel::Series& actual   = model.getSeries()[i];
        const std::string          what     = std::format("series {}", i);
        d.text(what + ": the name", expected.name, actual.name);
        d.integer(what + ": the axis", expected.axis, actual.axis);
        d.integer(what + ": the row", static_cast<long long>(expected.row),
                  static_cast<long long>(actual.row));
        d.integer(what + ": the component", static_cast<long long>(expected.component),
                  static_cast<long long>(actual.component));
        // The component: the one the configuration chose there (goldenCAPlotConfiguration() looks
        // the golden paths up).
        const CAPlotConfiguration::Components& chosen =
            model.getFilledConfiguration().getComponents(actual.row);
        d.integer(what + ": the component's id is the row's", 1,
                  chosen.has_value() && actual.component < chosen->size() &&
                          (*chosen)[actual.component] == actual.componentId
                      ? 1
                      : 0);
        d.text(what + ": the legend key", expected.legendKey, actual.legendKey);
        d.text(what + ": the unit", expected.unit, actual.unit);
        d.integer(what + ": the colour index", expected.colorIndex, actual.colorIndex);
        d.text(what + ": the colour", "none", actual.color.has_value() ? "set" : "none");
        d.values(what + ": x", plot.x, actual.x);
        d.values(what + ": y", expected.y, actual.y);
    }
}

void compareLegendAndToolTips(Differences& d, const CAPlotModel& model, const GoldenCAPlot& plot)
{
    d.integer("legend entries", static_cast<long long>(plot.legend.size()),
              static_cast<long long>(model.getLegend().size()));
    for (std::size_t i = 0; i < std::min(plot.legend.size(), model.getLegend().size()); ++i)
    {
        d.text(std::format("legend entry {}: the label", i), plot.legend[i][0],
               model.getLegend()[i].label);
        d.text(std::format("legend entry {}: the key", i), plot.legend[i][1],
               model.getLegend()[i].key);
        d.integer(std::format("legend entry {}: the series", i), static_cast<long long>(i),
                  static_cast<long long>(model.getLegend()[i].series));
    }
    for (const GoldenCAPlotToolTip& toolTip : plot.toolTips)
    {
        if (toolTip.risky)
        {
            continue;
        }
        if (toolTip.series >= model.getSeries().size() ||
            toolTip.point >= model.getSeries()[toolTip.series].x.size())
        {
            d.note(std::format("no point {} of series {} for its tool tip", toolTip.point,
                               toolTip.series));
            continue;
        }
        d.text(std::format("the tool tip of point {} of series {}", toolTip.point, toolTip.series),
               toolTip.html, model.getToolTip(toolTip.series, toolTip.point).toHtml());
    }
}

/// tests/data/goldens/plots/ca-plots.json, read and parsed.
[[nodiscard]] Result<GoldenCAPlotTable> loadTable()
{
    const Result<Json> document = loadGoldenJson(std::filesystem::path("plots") / "ca-plots.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseGoldenCAPlotTable(*document);
}

/// A configuration named @p name over @p domain: "Custom" and the preset's name with their
/// translation keys.
[[nodiscard]] CAPlotConfiguration namedConfiguration(const std::string&      name,
                                                     const CADomainDataType& domain)
{
    if (name == CAPlotConfiguration::kCustomName)
    {
        return {name, std::string(CAPlotConfiguration::kCustomNameKey), domain};
    }
    if (name == CAPlotConfiguration::kTotalCDName)
    {
        return {name, std::string(CAPlotConfiguration::kTotalCDNameKey), domain};
    }
    return {name, domain};
}

}  // namespace

const GoldenCAPlot* GoldenCAPlotTable::find(std::string_view input, std::string_view plot) const
{
    const auto found = std::ranges::find_if(
        plots, [&](const GoldenCAPlot& each) { return each.input == input && each.plot == plot; });
    return found == plots.end() ? nullptr : &*found;
}

Result<GoldenCAPlotTable> parseGoldenCAPlotTable(const nlohmann::json& document)
{
    try
    {
        return tableOf(document);
    }
    catch (const CAPlotGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("ca-plots.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("ca-plots.json: {}", error.what()));
    }
}

const Result<GoldenCAPlotTable>& goldenCAPlotTable()
{
    static const Result<GoldenCAPlotTable> kTable = loadTable();
    return kTable;
}

Result<CAPlotConfiguration> goldenCAPlotConfiguration(const GoldenCAPlot& plot,
                                                      const Rocket&       rocket)
{
    const CADomainDataType&   domain        = CADomainDataType::get(plot.sweep.domain);
    CAPlotConfiguration       configuration = namedConfiguration(plot.configuration.name, domain);
    const Result<const Unit*> domainUnit =
        unitNamed(domain.getUnitGroup(), plot.configuration.domainUnit);
    if (!domainUnit)
    {
        return std::unexpected(domainUnit.error());
    }
    configuration.setDomainAxisUnit(**domainUnit);
    for (std::size_t i = 0; i < plot.configuration.rows.size(); ++i)
    {
        const GoldenCAPlotRow& row  = plot.configuration.rows[i];
        const CADataType&      type = CADataType::get(row.type);
        if (row.axis < 0)
        {
            configuration.addPlotDataType(type);
        }
        else
        {
            configuration.addPlotDataType(type, row.axis);
        }
        const Result<const Unit*> unit = unitNamed(type.getUnitGroup(), row.unit);
        if (!unit)
        {
            return std::unexpected(unit.error());
        }
        configuration.setPlotDataUnit(i, **unit);
        std::vector<Uuid> components;
        for (const GoldenCAPlotComponent& component : row.components)
        {
            const RocketComponent* found = componentAtGoldenPath(rocket, component.path);
            if (found == nullptr)
            {
                return fail(ErrorCode::NOT_FOUND, std::format("no component {}", component.path));
            }
            components.push_back(found->getId());
        }
        configuration.setPlotDataComponents(i, std::move(components));
    }
    return configuration;
}

Result<CADataBranch> goldenCAPlotSweep(const GoldenCAPlot&       plot,
                                       const GoldenCAConditions& conditions, const Rocket& rocket,
                                       const Preferences& preferences)
{
    BarrowmanCalculator calculator;
    CAParameters        parameters(rocket, conditions.theta, preferences);
    parameters.setTheta(conditions.theta);
    parameters.setAOA(conditions.aoa);
    parameters.setMach(conditions.mach);
    parameters.setRollRate(conditions.rollRate);
    // The General tab's unit selectors give the parameters the default units.
    parameters.setThetaUnit(&unitGroup(UnitGroupId::ANGLE).getDefaultUnit());
    parameters.setAOAUnit(&unitGroup(UnitGroupId::ANGLE).getDefaultUnit());
    parameters.setMachUnit(&unitGroup(UnitGroupId::COEFFICIENT).getDefaultUnit());
    parameters.setRollRateUnit(&unitGroup(UnitGroupId::ROLL).getDefaultUnit());
    const CAParameterSweep sweep(parameters, calculator, rocket);
    return sweep.sweep(CADomainDataType::get(plot.sweep.domain), plot.sweep.min, plot.sweep.max,
                       plot.sweep.delta);
}

std::string compareCAPlotModel(const CAPlotModel& model, const GoldenCAPlot& plot,
                               std::size_t& compared)
{
    Differences d(compared);
    compareFilled(d, model, plot);
    compareAxes(d, model, plot);
    compareSeries(d, model, plot);
    compareLegendAndToolTips(d, model, plot);
    return d.report();
}

}  // namespace QtRocket::Test
