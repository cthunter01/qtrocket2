#pragma once

// The landing-dispersion pins: what OpenRocket's Monte Carlo dialogs show, which the gui-pins
// family "landing-dispersion" (tools/openrocket-gui-pins/landing-dispersion,
// LandingDispersionSetupProbe and LandingDispersionResultsProbe; README.md, "landing-dispersion")
// writes into tests/data/goldens/gui/landing-dispersion/landing-dispersion.json. Test-only,
// Qt-free: QtRocket_test_support, for the family's own consistency (LandingDispersionPinsGolden)
// and the GUI's Monte Carlo dialogs (tests/gui/dialogs/simulation/LandingDispersionPinChecks.h; the
// exit MonteCarloExitGolden, Milestone 7's run 4).
//
// The table holds:
// - "setup": OpenRocket's setup dialog (LandingDispersionDialog) as it opens over the first
//   simulation of each of the 16 example designs, which is the same for all of them but for its
//   title: its walk (SwingEntryPin), the index of the seed field's entry (whose text, a random
//   seed, the table leaves out) and the parameter table's 13 rows
//   (LandingDispersionParameterRowPin);
// - "designs": per example design, its file, the first simulation's name, its number of
//   simulations, and the setup dialog's title and modality;
// - "results": OpenRocket's results dialog (LandingDispersionResultsDialog with its
//   MonteCarloMetricsPanel) over OpenRocket's own result of each case of the Monte Carlo goldens
//   (GoldenMonteCarlo.h: the same samples and results, shown with an elapsed time of 0 as
//   GoldenMonteCarloCase::result() holds them): its walk of both tabs, per landing body the
//   summary, the landing chart and the run table, per flight branch the metrics table with each
//   row's histogram and box plot.

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{

/// A distribution the parameter table's editor offers, as its renderer shows it.
struct LandingDispersionDistributionPin
{
    std::string text;
    bool        enabled{true};
    /// The tooltip (OpenRocket's "relativeOnly" text on a disabled Log-normal), or nullopt.
    std::optional<std::string> tip;
};

/// A row of the setup dialog's parameter table.
struct LandingDispersionParameterRowPin
{
    /// The five cells (group, parameter, distribution, spread, unit) as the renderers show them;
    /// whether each is bold and whether each is editable.
    std::vector<std::string> cells;
    std::vector<bool>        bold;
    std::vector<bool>        editable;
    /// The "Selected parameter" box's text while the row is selected: the parameter's help, two
    /// spaces and the distribution's explanation.
    std::string help;
    /// The editor's selected distribution, as rendered, and every distribution it offers.
    std::string                                   editor;
    std::vector<LandingDispersionDistributionPin> distributions;
};

/// The setup dialog as it opens (with its defaults: 500 runs, a random seed, the default spreads).
struct LandingDispersionSetupPin
{
    std::vector<SwingEntryPin> walk;
    /// The entry of the seed field: its text (a random seed) is left out of the table.
    std::size_t                                   randomSeedEntry{0};
    std::vector<LandingDispersionParameterRowPin> rows;
};

/// An example design the setup dialog was walked over.
struct LandingDispersionDesignPin
{
    /// The file name in data/examples ("A simple model rocket.ork").
    std::string file;
    /// The first simulation's name and the number of simulations.
    std::string simulation;
    int         simulations{0};
    /// The dialog's title ("Monte Carlo analysis (em dash) Simulation 1") and modality
    /// ("APPLICATION_MODAL", Java's ModalityType).
    std::string title;
    std::string modality;
};

/// A series of the landing chart.
struct LandingDispersionSeriesPin
{
    std::string name;
    int         points{0};
    /// Whether the legend lists it.
    bool legend{false};
};

/// The landing chart of one body.
struct LandingDispersionChartPin
{
    std::string              title;
    std::vector<std::string> subtitles;
    /// The axis labels.
    std::string                             east;
    std::string                             north;
    std::vector<LandingDispersionSeriesPin> series;
    /// The legend's labels.
    std::vector<std::string> legend;
};

/// A landing body of the results, selected in the body combo box.
struct LandingDispersionBodyPin
{
    int         index{0};
    std::string name;
    /// The "Dispersion summary" text.
    std::string               summary;
    LandingDispersionChartPin chart;
    /// The run table's column names, their header tooltips and the rows as the renderers show
    /// them (the nominal run first, then the runs in order).
    std::vector<std::string>              columns;
    std::vector<std::string>              columnTips;
    std::vector<std::vector<std::string>> rows;
};

/// A marker of a metric chart: the 5 % to 95 % interval (kind "interval": start, end and alpha) or
/// a value marker (kind "value": the nominal or the mean value).
struct MonteCarloMarkerPin
{
    std::string kind;
    double      start{0.0};
    double      end{0.0};
    double      alpha{0.0};
    double      value{0.0};
};

/// A bin of a metric's histogram.
struct MonteCarloBinPin
{
    double start{0.0};
    double end{0.0};
    double count{0.0};
};

/// A metric's histogram.
struct MonteCarloHistogramPin
{
    std::string                      title;
    std::vector<std::string>         subtitles;
    std::string                      xLabel;
    std::string                      yLabel;
    std::vector<MonteCarloBinPin>    bins;
    std::vector<MonteCarloMarkerPin> markers;
    std::vector<std::string>         legend;
};

/// A metric's box plot.
struct MonteCarloBoxPin
{
    std::string              title;
    std::vector<std::string> subtitles;
    std::string              categoryLabel;
    std::string              valueLabel;
    /// The dataset's column key (the branch's name) and row key (the metric's name).
    std::string                      category;
    std::string                      series;
    double                           mean{0.0};
    double                           median{0.0};
    double                           q1{0.0};
    double                           q3{0.0};
    double                           minRegular{0.0};
    double                           maxRegular{0.0};
    std::vector<MonteCarloMarkerPin> markers;
    std::vector<std::string>         legend;
};

/// The charts of one row of the metrics table.
struct MonteCarloMetricChartsPin
{
    MonteCarloHistogramPin histogram;
    MonteCarloBoxPin       box;
};

/// A flight branch of the results, selected in the metrics panel's branch combo box.
struct LandingDispersionBranchPin
{
    int         index{0};
    std::string name;
    /// The metrics table's column names, their header tooltips and the rows as the renderers show
    /// them, and each row's charts.
    std::vector<std::string>               columns;
    std::vector<std::string>               columnTips;
    std::vector<std::vector<std::string>>  rows;
    std::vector<MonteCarloMetricChartsPin> charts;
};

/// The results dialog over a Monte Carlo golden case's own result.
struct LandingDispersionResultsPin
{
    /// The case of the Monte Carlo goldens ("two-stage-high-power"), its example, simulation, run
    /// count and seed.
    std::string caseName;
    std::string example;
    std::string simulation;
    int         runCount{0};
    int         seed{0};
    /// The dialog's title, modality and the result's elapsed time (0).
    std::string                             title;
    std::string                             modality;
    long long                               elapsedMillis{0};
    std::vector<SwingEntryPin>              walk;
    std::vector<LandingDispersionBodyPin>   bodies;
    std::vector<LandingDispersionBranchPin> branches;
};

/// The whole table.
struct LandingDispersionPins
{
    /// The OpenRocket commit the probes ran against.
    std::string                              commit;
    LandingDispersionSetupPin                setup;
    std::vector<LandingDispersionDesignPin>  designs;
    std::vector<LandingDispersionResultsPin> results;

    /// The design of the file @p file, or the results of the case @p caseName; null when there is
    /// none.
    [[nodiscard]] const LandingDispersionDesignPin*  design(std::string_view file) const;
    [[nodiscard]] const LandingDispersionResultsPin* resultsOf(std::string_view caseName) const;
};

/// Interprets parsed landing-dispersion.json (ErrorCode::PARSE, with the place, when a member is
/// missing, unknown or of the wrong type, the seed's entry is no FIELD of the walk or the schema
/// is another).
[[nodiscard]] Result<LandingDispersionPins> parseLandingDispersionPins(
    const nlohmann::json& document);

/// parseLandingDispersionPins() of the JSON text @p text (ErrorCode::PARSE also when it is not
/// JSON).
[[nodiscard]] Result<LandingDispersionPins> parseLandingDispersionPinsText(std::string_view text);

/// tests/data/goldens/gui/landing-dispersion/landing-dispersion.json, the file.
[[nodiscard]] std::filesystem::path landingDispersionPinsPath();

/// tests/data/goldens/gui/landing-dispersion/landing-dispersion.json, read and interpreted once
/// per test process.
[[nodiscard]] const Result<LandingDispersionPins>& landingDispersionPins();

}  // namespace QtRocket::Test
