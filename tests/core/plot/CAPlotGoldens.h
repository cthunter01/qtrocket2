#pragma once

// The core's component analysis plot goldens: OpenRocket's component analysis plots (CAPlot over
// CAPlotConfiguration) of the 16 example designs, which tools/openrocket-plots writes into
// tests/data/goldens/plots/ca-plots.json (its README.md says how they are made and what they
// hold). Test-only, Qt-free: QtRocket_test_support, so that the GUI's tests of the component
// analysis plot and its dialog (gui/plot/CAPlot, dialogs/componentanalysis/) compare with the same
// table.
//
// Five plots of every example, each over one parameter sweep of the selected flight configuration
// at the component analysis goldens' fixed conditions (30 degrees, 5 degrees, Mach 0.8, 60 degrees
// per second): the plot panel's preset "Total CD vs. Mach number" ("preset", over the default Mach
// range: the default plot of the dialog), and four custom configurations ("two-axes", "negative",
// "roll-damping-over-mach", "roll-rate") with several components, units and both axes, an
// all-negative row (bug 131) and roll rows (bug 129, and the infinite extremes of "Tube fin
// rocket"). Each holds the configuration (the components by golden path), the automatic axes and
// the filled ranges, the titles, the axes, the series (their y values; the x values once per
// plot), the legend and readout tool tips.
//
// Where QtRocket fixes OpenRocket the table holds QtRocket's answer, which the probe derives with
// OpenRocket's own code (bugs 129 and 131, and the infinite extremes that keep OpenRocket's chart
// from drawing: GoldenCAPlot::fixes names them per plot, GoldenCAPlot::openRocket holds
// OpenRocket's own ranges where they differ). The swept values are those of the component analysis
// goldens (GoldenComponentAnalysis.h), bit for bit: the generator checks it.
//
// Numbers are OpenRocket's to the last bit; NaN and the infinities are the strings "NaN",
// "Infinity" and "-Infinity". compareCAPlotModel() compares QtRocket's CAPlotModel with a plot:
// the structure, names, colours and texts exactly, the data and ranges within a relative 1e-9.

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenComponentAnalysis.h"

namespace QtRocket
{
class CAPlotModel;
class Preferences;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// The schema version of the table (gen_ca_plots.py's SCHEMA_VERSION).
inline constexpr int kGoldenCAPlotSchemaVersion = 1;

/// The relative tolerance of the data and ranges, and the absolute one of a value that is zero but
/// for rounding (the component analysis goldens').
inline constexpr double kGoldenCAPlotRelative  = 1e-9;
inline constexpr double kGoldenCAPlotZeroFloor = 1e-15;

/// Two doubles: a range [min, max].
using GoldenCAPlotRange = std::array<double, 2>;

/// A component chosen for a row: its golden path ("/" the rocket, "/0/1") and its name.
struct GoldenCAPlotComponent
{
    std::string path;
    std::string name;
};

/// A row of a configuration: its type, its unit's symbol, its axis (-1 automatic) and its
/// components.
struct GoldenCAPlotRow
{
    CADataTypeId                       type{CADataTypeId::TOTAL_CD};
    std::string                        unit;
    int                                axis{-1};
    std::vector<GoldenCAPlotComponent> components;
};

/// The sweep of a plot: its name among the component analysis goldens' sweeps, its domain and
/// range, and its number of points.
struct GoldenCAPlotSweep
{
    std::string  name;
    CADataTypeId domain{CADataTypeId::MACH};
    double       min{0.0};
    double       max{0.0};
    double       delta{0.0};
    std::size_t  points{0};
};

/// The configuration of a plot: its name (OpenRocket's, the preset's with its HTML), its domain
/// unit's symbol and its rows.
struct GoldenCAPlotConfiguration
{
    std::string                  name;
    std::string                  domainUnit;
    std::vector<GoldenCAPlotRow> rows;
};

/// The axes of the rows and the ranges of the two axes.
struct GoldenCAPlotAxes
{
    std::vector<int>  axes;
    GoldenCAPlotRange left{};
    GoldenCAPlotRange right{};
};

/// A y axis of the chart: its number of series, its label (none without series) and its range.
struct GoldenCAPlotYAxis
{
    std::size_t                series{0};
    std::optional<std::string> label;
    GoldenCAPlotRange          range{};
};

/// A series: its name, axis, row, component (its place among the row's, and its golden path),
/// legend key, unit, colour index (Util.getPlotColor()'s) and y values.
struct GoldenCAPlotSeries
{
    std::string         name;
    int                 axis{0};
    std::size_t         row{0};
    std::size_t         component{0};
    std::string         path;
    std::string         legendKey;
    std::string         unit;
    int                 colorIndex{0};
    std::vector<double> y;
};

/// A readout tool tip of point @p point of series @p series, and whether its text could change
/// within the tolerance of its values (a rounding tie of a number shown: such a tool tip is not
/// compared; the table has none).
struct GoldenCAPlotToolTip
{
    std::size_t series{0};
    std::size_t point{0};
    std::string html;
    bool        risky{false};
};

/// OpenRocket's own plot where QtRocket's fixes make it differ: its filled ranges and whether its
/// chart draws ("ok", or JFreeChart's error).
struct GoldenCAPlotOpenRocket
{
    GoldenCAPlotAxes filled;
    std::string      draw;
};

/// One plot of an example.
struct GoldenCAPlot
{
    /// The golden input: "example-a-simple-model-rocket".
    std::string               input;
    std::string               plot;
    GoldenCAPlotSweep         sweep;
    GoldenCAPlotConfiguration configuration;
    /// The automatic axes fillAutoAxes() chose (the axis of every row).
    std::vector<int>                 automatic;
    GoldenCAPlotAxes                 filled;
    std::string                      title;
    std::string                      subtitle;
    std::string                      domainLabel;
    GoldenCAPlotRange                domainRange{};
    std::array<GoldenCAPlotYAxis, 2> yAxes{};
    /// The x values of every series, in the domain unit.
    std::vector<double>                     x;
    std::vector<GoldenCAPlotSeries>         series;
    std::vector<std::array<std::string, 2>> legend;
    std::vector<GoldenCAPlotToolTip>        toolTips;
    /// The fixes of QtRocket that change something of the plot against OpenRocket: "129", "131",
    /// "131-nan", "infinite-extreme".
    std::vector<std::string>              fixes;
    std::optional<GoldenCAPlotOpenRocket> openRocket;
};

/// A preset as OpenRocket defines it: its name, domain and unit, and its rows (type, unit, axis;
/// no components chosen).
struct GoldenCAPlotPreset
{
    std::string                  name;
    CADataTypeId                 domain{CADataTypeId::MACH};
    std::string                  domainUnit;
    std::vector<GoldenCAPlotRow> rows;
};

/// ca-plots.json.
struct GoldenCAPlotTable
{
    int         schemaVersion{0};
    std::string openrocketCommit;
    std::string openrocketVersion;
    bool        dirty{false};
    /// The conditions of every sweep (the component analysis goldens' fixed ones).
    GoldenCAConditions              conditions;
    std::vector<GoldenCAPlotPreset> presets;
    std::vector<GoldenCAPlot>       plots;

    /// The plot @p plot of the input @p input, or null.
    [[nodiscard]] const GoldenCAPlot* find(std::string_view input, std::string_view plot) const;
};

/// Reads a parsed ca-plots.json (ErrorCode::PARSE when a member is missing or of the wrong type,
/// or a data type is unknown).
[[nodiscard]] Result<GoldenCAPlotTable> parseGoldenCAPlotTable(const nlohmann::json& document);

/// tests/data/goldens/plots/ca-plots.json, read once per process.
[[nodiscard]] const Result<GoldenCAPlotTable>& goldenCAPlotTable();

/// The configuration @p plot describes, on @p rocket: its name ("Custom" with its translation
/// key, the preset's with its own), domain and domain unit, and rows with their units and axes,
/// the components looked up by golden path. ErrorCode::NOT_FOUND for a unit or a component that
/// is not there.
[[nodiscard]] Result<CAPlotConfiguration> goldenCAPlotConfiguration(const GoldenCAPlot& plot,
                                                                    const Rocket&       rocket);

/// QtRocket's sweep of @p plot on @p rocket's selected configuration at @p conditions, the
/// General tab's unit selectors' default units given to the parameters (as the component analysis
/// goldens' sweeps): CAParameterSweep over the plot's domain and range.
[[nodiscard]] Result<CADataBranch> goldenCAPlotSweep(const GoldenCAPlot&       plot,
                                                     const GoldenCAConditions& conditions,
                                                     const Rocket&             rocket,
                                                     const Preferences&        preferences);

/// What differs between @p model and @p plot, one line each, empty when nothing does (see the
/// file comment for the tolerances). @p compared counts the values and texts compared.
[[nodiscard]] std::string compareCAPlotModel(const CAPlotModel& model, const GoldenCAPlot& plot,
                                             std::size_t& compared);

}  // namespace QtRocket::Test
