#include "QtRocket/plot/PlotToolTip.h"

#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/util/DecimalFormatter.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The decimals of the numbers of a tool tip (formatTooltip()).
constexpr int kToolTipDecimals = 2;

}  // namespace

std::string PlotToolTip::toHtml() const
{
    std::string html = "<html>";
    html += std::format("<b><i>{}</i></b><br>", name);
    for (const std::string& warning : warnings)
    {
        html += "<b><i>Warning:  " + warning + "</b></i><br>";
    }
    if (!events.empty())
    {
        html += Strings::join(", ", events) + "<br>";
    }
    for (const std::optional<Value>& line : {y, std::optional<Value>(x), time})
    {
        if (line.has_value())
        {
            html += std::format("{}: {} {}<br>", line->name, line->value, line->unit);
        }
    }
    html += "</html>";
    return html;
}

PlotToolTip PlotToolTip::format(std::string name, const Datum& time, const Datum& x, const Datum& y,
                                std::vector<std::string> warnings, std::vector<std::string> events)
{
    PlotToolTip toolTip;
    toolTip.name     = std::move(name);
    toolTip.warnings = std::move(warnings);
    toolTip.events   = std::move(events);

    // Valid Y data?
    if (!std::isnan(y.value))
    {
        toolTip.y = Value{.name = y.name, .value = formatNumber(y.value), .unit = y.unit};
    }

    // Assuming X data is valid
    toolTip.x = Value{.name = x.name, .value = formatNumber(x.value), .unit = x.unit};

    // If I've got time data, and my domain isn't time, add time to tooltip
    if (!std::isnan(time.value) && x.name != time.name)
    {
        toolTip.time =
            Value{.name = time.name, .value = formatNumber(time.value), .unit = time.unit};
    }
    return toolTip;
}

std::string PlotToolTip::formatNumber(double value)
{
    return DecimalFormatter::format(value, kToolTipDecimals, false);
}

}  // namespace QtRocket
