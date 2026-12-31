#include "QtRocket/plot/PlotToolTip.h"

#include <limits>
#include <optional>
#include <string>
#include <type_traits>

#include <gtest/gtest.h>

#include "QtRocket/plot/SimulationPlotModel.h"
#include "QtRocket/util/DecimalFormatter.h"

namespace
{

using QtRocket::PlotToolTip;
using Datum = PlotToolTip::Datum;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// Plot.formatTooltip() (swing gui/plot/Plot.java:346-403), the base class's, which the simulation
// plots (SimulationPlotModelTests and the plot goldens pin those) and Milestone 7's component
// analysis plot share.

TEST(PlotToolTip, IsTheSimulationPlotsToolTip)
{
    // SimulationPlotModel's tool tips are this type (moved out in Milestone 7).
    static_assert(std::is_same_v<QtRocket::SimulationPlotModel::ToolTip, PlotToolTip>);
    static_assert(std::is_same_v<QtRocket::SimulationPlotModel::ToolTipValue, PlotToolTip::Value>);
}

TEST(PlotToolTip, WritesTheYTheXAndTheTimeLines)
{
    const PlotToolTip toolTip =
        PlotToolTip::format("Altitude (m)", Datum{.name = "Time", .value = 1.5, .unit = "s"},
                            Datum{.name = "Position East of launch", .value = 1.5, .unit = "m"},
                            Datum{.name = "Altitude", .value = 12.3456, .unit = "m"});
    EXPECT_EQ(toolTip.toHtml(),
              "<html><b><i>Altitude (m)</i></b><br>Altitude: 12.35 m<br>Position East of launch: "
              "1.5 m<br>Time: 1.5 s<br></html>");
    EXPECT_EQ(toolTip.y.value_or(PlotToolTip::Value{}).value, "12.35");
    EXPECT_TRUE(toolTip.warnings.empty());
    EXPECT_TRUE(toolTip.events.empty());
}

TEST(PlotToolTip, LeavesOutANaNYAndANaNTime)
{
    // A component analysis branch has no time (Java's dataT stays NaN): no time line. A NaN y has
    // no line either; the x line is always there.
    const PlotToolTip toolTip = PlotToolTip::format(
        "Total CD (Body tube)", Datum{.name = "Time", .value = kNaN, .unit = "s"},
        Datum{.name = "Mach number", .value = 0.3, .unit = ""},
        Datum{.name = "Total CD", .value = kNaN, .unit = ""});
    EXPECT_FALSE(toolTip.y.has_value());
    EXPECT_FALSE(toolTip.time.has_value());
    EXPECT_EQ(toolTip.toHtml(),
              "<html><b><i>Total CD (Body tube)</i></b><br>Mach number: 0.3 "
              "<br></html>");
}

TEST(PlotToolTip, LeavesOutTheTimeOverTime)
{
    // The x line's name is the time's: the domain is the time.
    const PlotToolTip toolTip =
        PlotToolTip::format("Altitude (m)", Datum{.name = "Time", .value = 1.5, .unit = "s"},
                            Datum{.name = "Time", .value = 1.5, .unit = "s"},
                            Datum{.name = "Altitude", .value = 12.3456, .unit = "m"});
    EXPECT_EQ(toolTip.toHtml(),
              "<html><b><i>Altitude (m)</i></b><br>Altitude: 12.35 m<br>Time: 1.5 s<br></html>");
}

TEST(PlotToolTip, PutsTheWarningsBeforeTheEvents)
{
    const PlotToolTip toolTip =
        PlotToolTip::format("Altitude (m)", Datum{.name = "Time", .value = 3.0, .unit = "s"},
                            Datum{.name = "Time", .value = 3.0, .unit = "s"},
                            Datum{.name = "Altitude", .value = kNaN, .unit = "m"},
                            {"Too fast", "Too slow"}, {"Apogee", "Ground hit"});
    EXPECT_EQ(toolTip.toHtml(),
              "<html><b><i>Altitude (m)</i></b><br><b><i>Warning:  Too fast</b></i><br><b><i>"
              "Warning:  Too slow</b></i><br>Apogee, Ground hit<br>Time: 3 s<br></html>");
}

// The stages, the components, the warnings that quote them and the custom expressions with their
// units come from the design's file: Java puts them into the HTML as they are, and Qt would load
// the picture an <img> in one names.
TEST(PlotToolTip, HoldsNoMarkupOfTheDesigns)
{
    const std::string name = R"(<img src="data:image/svg+xml;base64,PHN2Zy8+"> A & B < C)";
    const std::string html =
        PlotToolTip::format(name, Datum{.name = "Time", .value = 3.0, .unit = "s"},
                            Datum{.name = name, .value = 1.0, .unit = name},
                            Datum{.name = name, .value = 2.0, .unit = name}, {name}, {"Apogee"})
            .toHtml();
    const std::string shown =
        R"(&lt;img src="data:image/svg+xml;base64,PHN2Zy8+"> A &amp; B &lt; C)";
    EXPECT_EQ(html, "<html><b><i>" + shown + "</i></b><br><b><i>Warning:  " + shown +
                        "</b></i><br>Apogee<br>" + shown + ": 2 " + shown + "<br>" + shown +
                        ": 1 " + shown + "<br>Time: 3 s<br></html>");
}

// The component analysis' types have names in QtRocket's own HTML.
TEST(PlotToolTip, KeepsTheHtmlOfANameThatIsQtRocketsOwn)
{
    const PlotToolTip toolTip = PlotToolTip::format(
        "Total CD (A & B)", Datum{},
        Datum{.name = "<html>C<sub>N</sub>", .value = 1.0, .unit = "", .nameIsHtml = true},
        Datum{.name = "<html>C<sub>D</sub>", .value = 2.0, .unit = "", .nameIsHtml = true});
    EXPECT_EQ(toolTip.toHtml(),
              "<html><b><i>Total CD (A &amp; B)</i></b><br><html>C<sub>D</sub>: 2 "
              "<br><html>C<sub>N</sub>: 1 <br></html>");
}

TEST(PlotToolTip, WritesItsNumbersAsTheDecimalFormatter)
{
    for (const double value : {0.0, -0.0, 3.0, 12.3456, 0.012345, -98765.4321, 1e-7, kNaN})
    {
        EXPECT_EQ(PlotToolTip::formatNumber(value),
                  QtRocket::DecimalFormatter::format(value, 2, false))
            << value;
    }
}

}  // namespace
