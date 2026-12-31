#include "QtRocket/plot/PlotToolTip.h"

#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/logging/Message.h"
#include "QtRocket/util/DecimalFormatter.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The decimals of the numbers of a tool tip (formatTooltip()).
constexpr int kToolTipDecimals = 2;

/// The line of @p datum, its number written.
[[nodiscard]] PlotToolTip::Value lineOf(const PlotToolTip::Datum& datum)
{
    return PlotToolTip::Value{.name       = datum.name,
                              .value      = PlotToolTip::formatNumber(datum.value),
                              .unit       = datum.unit,
                              .nameIsHtml = datum.nameIsHtml};
}

}  // namespace

std::string PlotToolTip::toHtml() const
{
    std::string html = "<html>";
    html += std::format("<b><i>{}</i></b><br>", Strings::escapeMarkup(name));
    for (const std::string& warning : warnings)
    {
        html += "<b><i>Warning:  " + Message::asHtml(warning) + "</b></i><br>";
    }
    if (!events.empty())
    {
        html += Strings::join(", ", events) + "<br>";
    }
    for (const std::optional<Value>& line : {y, std::optional<Value>(x), time})
    {
        if (line.has_value())
        {
            html += std::format("{}: {} {}<br>",
                                line->nameIsHtml ? line->name : Strings::escapeMarkup(line->name),
                                line->value, Strings::escapeMarkup(line->unit));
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
        toolTip.y = lineOf(y);
    }

    // Assuming X data is valid
    toolTip.x = lineOf(x);

    // If I've got time data, and my domain isn't time, add time to tooltip
    if (!std::isnan(time.value) && x.name != time.name)
    {
        toolTip.time = lineOf(time);
    }
    return toolTip;
}

std::string PlotToolTip::formatNumber(double value)
{
    return DecimalFormatter::format(value, kToolTipDecimals, false);
}

}  // namespace QtRocket
