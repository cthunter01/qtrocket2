#pragma once

#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace QtRocket
{

/// The tool tip of a plot's point or event icon (OpenRocket's swing gui/plot/Plot.formatTooltip(),
/// the base class's: the simulation plots, Milestone 7's component analysis plot and the other
/// plots on Plot format theirs alike). It is kept in parts, which toHtml() joins into Java's HTML.
///
/// The numbers are written with DecimalFormatter::format(value, 2, false) (Java:
/// DecimalFormatter.df(value, 2, false)), whose digit count rests on log10() and pow(): see
/// util/DecimalFormatter.h.
///
/// Moved out of SimulationPlotModel in Milestone 7 (SimulationPlotModel::ToolTip and ToolTipValue
/// are this type and its Value); the simulation plots' tool tips are unchanged.
struct PlotToolTip
{
    /// A line of a tool tip: "<name>: <value> <unit>".
    struct Value
    {
        std::string name;
        /// The number as text (formatNumber()).
        std::string value;
        std::string unit;
        /// Whether name is QtRocket's own HTML (the component analysis' "<html>Total
        /// C<sub>D</sub>"), which toHtml() keeps.
        bool nameIsHtml{false};
    };

    /// A named number in a unit before it is written (formatTooltip()'s name, data and unit
    /// arguments of each line).
    struct Datum
    {
        std::string name;
        /// NaN leaves the line out where Java does (format()).
        double      value{std::numeric_limits<double>::quiet_NaN()};
        std::string unit;
        /// Value::nameIsHtml of the line.
        bool nameIsHtml{false};
    };

    /// The series' name at the point (Java's dataName).
    std::string name;
    /// The text of each warning of an icon's events (Java: Warning.toString() of each SIM_WARN
    /// event).
    std::vector<std::string> warnings;
    /// The names of the types of an icon's other events.
    std::vector<std::string> events;
    /// The y value; nullopt when it is NaN.
    std::optional<Value> y;
    /// The x value.
    Value x;
    /// The time, when the point has one and the domain is not the time.
    std::optional<Value> time;

    /// Java's HTML: "<html><b><i>name</i></b><br>", then "<b><i>Warning:  text</b></i><br>" for
    /// each warning, the events' names joined by ", " and "<br>", the lines "name: value unit<br>"
    /// of y, x and the time, and "</html>". The names, warnings and units come from the design's
    /// file (stages, components, custom expressions with their units): their '&' and '<' are
    /// escaped (Strings::escapeMarkup(), Message::asHtml()), which Java's are not.
    [[nodiscard]] std::string toHtml() const;

    /// The parts Plot.formatTooltip() writes for the series @p name at the point (@p x, @p y) of
    /// the time @p time, with @p warnings and @p events of an icon's group (empty for a plain
    /// point): the y line unless y is NaN; the x line, whatever its value; the time line unless
    /// the time is NaN or the x name is the time's name (the domain is the time). Java formats each
    /// number as it writes it; so does this.
    [[nodiscard]] static PlotToolTip format(std::string name, const Datum& time, const Datum& x,
                                            const Datum& y, std::vector<std::string> warnings = {},
                                            std::vector<std::string> events = {});

    /// A number of a tool tip: DecimalFormatter::format(@p value, 2, false).
    [[nodiscard]] static std::string formatNumber(double value);
};

}  // namespace QtRocket
