#pragma once

// The inputs of the interop check (tools/openrocket-goldens/InteropCheck.java, README.md there,
// "Interop check") whose saves the GUI tests write, which no manifest lists: InteropCheck's names
// for them, which the GUI's DISABLED_ writers (tests/gui/exit/*InteropSave*) give their files
// (<input>.<form>.ork) and the core's writer (OrkInteropSaves of ork_interop_saves_tests.cpp)
// removes as the saves of an earlier run before it writes its own; the table of the 3D
// document preferences the GUI's writer of kGuiDocprefsInput sets (kGuiDocprefs), which
// InteropCheck expects in its save; and the examples the GUI's writers of Milestone 7 change with
// its analysis tools (kGuiEdits), with the custom expressions one of them makes
// (kGuiCustomExpressions), the optimizer golden whose optimization another applies
// (kGuiOptimizedCase) and the Monte Carlo settings the last one types (kGuiLandingDispersionRuns,
// kGuiLandingDispersionSeed, kGuiLandingDispersionSpreads), which InteropCheck's references make
// through OpenRocket's own API.

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/util/Color.h"
#include "figure3d/Figure3DMaterialSupport.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Test
{

/// The input of the GUI's from-scratch design (FromScratchInteropSave of
/// tests/gui/exit/from_scratch_exit_tests.cpp; InteropCheck.GUI_INPUT).
inline constexpr std::string_view kGuiFromScratchInput = "gui-from-scratch";

/// A flight QtRocket's GUI runs for the interop check's mode of flight data QtRocket ran (plan
/// section 11.6 E7; FlightDataInteropSave of tests/gui/exit/flight_data_interop_tests.cpp,
/// InteropCheck.GUI_RUNS): an example opened with File > Open, one of its simulations run with
/// the Run button of the Flight simulations tab on the application's executor, and the design
/// saved with Save as, its simulation data included.
struct GuiFlightRun
{
    /// InteropCheck's name of the save's input: "gui-run-" and the example's input.
    std::string_view input;
    /// The example's input of the goldens' manifest ("example-a-simple-model-rocket"),
    /// findGoldenExample() of GoldenExamples.h.
    std::string_view example;
    /// The index of the simulation that runs, from 0 (Java's getSimulation(index)).
    std::size_t simulation{0};
};

/// What GoogleTest prints for a flight that is the parameter of a test (and ctest's test name):
/// its input.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const GuiFlightRun& run, std::ostream* out)
{
    *out << run.input;
}

/// The flights (plan section 11.6: fresh runs in tests fly only "A simple model rocket" #1,
/// "Clustered motors" #1 or "3D printable" #1): the first simulation of "A simple model rocket"
/// and of "Clustered motors". InteropCheck.GUI_RUNS has the same list.
inline constexpr std::array<GuiFlightRun, 2> kGuiFlightRuns{
    GuiFlightRun{.input      = "gui-run-example-a-simple-model-rocket",
                 .example    = "example-a-simple-model-rocket",
                 .simulation = 0},
    GuiFlightRun{.input      = "gui-run-example-clustered-motors",
                 .example    = "example-clustered-motors",
                 .simulation = 0}};

/// The input of the design whose 3D document preferences QtRocket's GUI set (Milestone 6, plan
/// section 13.6 E6; View3DSettingsInteropSave of tests/gui/exit/view3d_settings_interop_tests.cpp,
/// InteropCheck.GUI_DOCPREFS_INPUT): the example kGuiDocprefsExample opened with File > Open in a
/// design window whose 3D view is live, the eleven preferences of kGuiDocprefs set through View
/// settings, and the design saved with Save as. InteropCheck has OpenRocket load the example as the
/// input and expects the eleven <pref> lines in the save's file as its own saver writes them, and
/// the document preferences it gets from its own save of the example with those of kGuiDocprefs
/// put (all but the level of detail, which OpenRocket's loader drops from any file: it reads no
/// <pref> of type "integer"; QtRocket's DocumentPreferencesHandler reads it, a deviation).
inline constexpr std::string_view kGuiDocprefsInput = "gui-3d-docprefs";

/// The example kGuiDocprefsInput opens (InteropCheck.GUI_DOCPREFS_EXAMPLE), the input of the
/// goldens' manifest findGoldenExample() of GoldenExamples.h finds.
inline constexpr std::string_view kGuiDocprefsExample = "example-a-simple-model-rocket";

/// How OpenRocket reads a 3D document preference of kGuiDocprefs back (InteropCheck's kinds of
/// GuiDocpref, guiDocprefKindName()).
enum class GuiDocprefKind : std::uint8_t
{
    /// A colour, "R,G,B" (DocumentPreferences.getColor(), a string value).
    COLOR,
    /// The level of detail, the name of a RenderQuality constant (getInt(), the constant's ordinal
    /// as an integer value, read as GraphicsQualitySettings.RenderQuality).
    QUALITY,
    /// A flag, "true" or "false" (getBoolean(), a boolean value).
    BOOLEAN,
};

/// InteropCheck's name of @p kind: "color", "quality" or "boolean".
[[nodiscard]] constexpr std::string_view guiDocprefKindName(GuiDocprefKind kind) noexcept
{
    switch (kind)
    {
        case GuiDocprefKind::COLOR:
            return "color";
        case GuiDocprefKind::QUALITY:
            return "quality";
        case GuiDocprefKind::BOOLEAN:
            return "boolean";
    }
    return "";
}

/// A 3D document preference of kGuiDocprefs: its key, how it is read, and its value as the table
/// writes it ("R,G,B" for a colour, the RenderQuality constant's name for the level of detail,
/// "true" or "false" for a flag).
struct GuiDocpref
{
    std::string_view key;
    GuiDocprefKind   kind{GuiDocprefKind::BOOLEAN};
    std::string_view value;
};

/// The eleven 3D document preferences View3DSettingsInteropSave sets through View settings and
/// InteropCheck expects in its save (InteropCheck.GUI_DOCPREFS, the same table: the
/// GuiInteropInputs test holds the two equal), in DocumentPreferences' order of the keys
/// (kPref3DBackgroundColor to kPref3DCaretScaleWithView): the two 3D colours (colour buttons), the
/// level of detail (its combo box) and the eight 3D check boxes. Each one is away from its default
/// (the theme's colours, which a design without colours of its own shows; View3DPreferences'
/// application defaults of a store that holds none), so that View settings stores it
/// (View3DPreferences::saveToDocument() removes a value equal to the application's default).
inline constexpr std::array<GuiDocpref, 11> kGuiDocprefs{
    GuiDocpref{.key   = DocumentPreferences::kPref3DBackgroundColor,
               .kind  = GuiDocprefKind::COLOR,
               .value = "32,48,64"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DTextColor,
               .kind  = GuiDocprefKind::COLOR,
               .value = "240,200,40"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DRenderQuality,
               .kind  = GuiDocprefKind::QUALITY,
               .value = "MEDIUM"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DShadowsEnabled,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DAmbientOcclusionEnabled,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DRoughnessBumpEnabled,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "false"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DOriginAxesVisible,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DLightVisualizersVisible,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DCameraPointOfInterestVisible,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DRotateRocketOnDrag,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "false"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DCaretScaleWithView,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"}};

/// The value a document holds for @p docpref once View settings stored it (a
/// DocumentPreferences::Value, as OpenRocket's DocumentPreferences holds it): a colour's "R,G,B" as
/// a string (DocumentPreferences::putColor()), the level of detail's RenderQuality as its ordinal,
/// an int (View3DPreferences::saveToDocument()), a flag as a bool; nullopt for a value of the table
/// that its kind cannot have (a colour that DocumentPreferences::parseColor() and stringifyColor()
/// do not give back as written, the name of no RenderQuality, a flag neither "true" nor "false").
[[nodiscard]] inline std::optional<DocumentPreferences::Value> guiDocprefStoredValue(
    const GuiDocpref& docpref)
{
    switch (docpref.kind)
    {
        case GuiDocprefKind::COLOR:
        {
            const std::optional<Color> color = DocumentPreferences::parseColor(docpref.value);
            if (!color.has_value() || DocumentPreferences::stringifyColor(*color) != docpref.value)
            {
                return std::nullopt;
            }
            return DocumentPreferences::Value(std::string(docpref.value));
        }
        case GuiDocprefKind::QUALITY:
        {
            const std::optional<RenderQuality> quality = renderQualityNamed(docpref.value);
            if (!quality.has_value())
            {
                return std::nullopt;
            }
            return DocumentPreferences::Value(static_cast<int>(*quality));
        }
        case GuiDocprefKind::BOOLEAN:
            if (docpref.value == "true" || docpref.value == "false")
            {
                return DocumentPreferences::Value(docpref.value == "true");
            }
            return std::nullopt;
    }
    return std::nullopt;
}

/// An example QtRocket's GUI changes with the analysis tools of Milestone 7 (plan section 14.6,
/// "Interop"; the writers of tests/gui/exit/analysis_interop_tests.cpp, InteropCheck.GUI_EDITS, the
/// same list): the example opened with File > Open in an application of the test's own
/// (exit/InteropApplication.h), changed through the dialogs a user changes it with, its first
/// simulation run with the Run button of the Flight simulations tab on the application's executor
/// when runsFirstSimulation says so, and the design saved with Save as with the storage option the
/// chooser offers ("<input>.zip-data.ork": the examples save their simulation data). InteropCheck
/// has OpenRocket load the example and make the same changes through its own API (the reference,
/// its ReferenceEdit) and compares QtRocket's save with that reference and OpenRocket's own save of
/// it; a run's flight as a flight of kGuiFlightRuns is compared.
struct GuiEdit
{
    /// InteropCheck's name of the save's input ("gui-extensions").
    std::string_view input;
    /// The example's input of the goldens' manifest ("example-simulation-extensions"),
    /// findGoldenExample() of GoldenExamples.h.
    std::string_view example;
    /// Whether the writer runs the example's first simulation (InteropCheck's ran: Set.of(0); else
    /// Set.of()).
    bool runsFirstSimulation{false};
};

/// The input of the extensions QtRocket's GUI added, configured, copied and deleted in the
/// Simulation options tab of "Simulation extensions" (ExtensionsInteropSave).
inline constexpr std::string_view kGuiExtensionsInput = "gui-extensions";

/// The input of the custom expressions QtRocket's GUI made with Tools > Custom expressions on "A
/// simple model rocket" (kGuiCustomExpressions), its first simulation run with them
/// (CustomExpressionsInteropSave): the flight's columns of the expressions saved with it.
inline constexpr std::string_view kGuiRunCustomExpressionsInput = "gui-run-custom-expressions";

/// The input of the stability optimization of kGuiOptimizedCase that QtRocket's GUI ran with Tools
/// > Rocket optimization on "A simple model rocket" and applied with Apply optimization
/// (OptimizedInteropSave): the design's new dimensions.
inline constexpr std::string_view kGuiOptimizedInput = "gui-optimized";

/// The input of the Monte Carlo settings QtRocket's GUI set for the first simulation of "A simple
/// model rocket" in its setup dialog (the Flight simulations tab's Monte Carlo button; the run
/// count kGuiLandingDispersionRuns and the seed kGuiLandingDispersionSeed typed, the rows of
/// kGuiLandingDispersionSpreads changed in the parameter table) and kept with Close, without a run
/// (LandingDispersionInteropSave): the save's <landingdispersion>.
inline constexpr std::string_view kGuiLandingDispersionInput = "gui-landing-dispersion";

/// The examples QtRocket's GUI changes, in InteropCheck's order (InteropCheck.GUI_EDITS: the
/// GuiInteropInputs test holds each input and example to it).
inline constexpr std::array<GuiEdit, 4> kGuiEdits{
    GuiEdit{.input               = kGuiExtensionsInput,
            .example             = "example-simulation-extensions",
            .runsFirstSimulation = false},
    GuiEdit{.input               = kGuiRunCustomExpressionsInput,
            .example             = "example-a-simple-model-rocket",
            .runsFirstSimulation = true},
    GuiEdit{.input               = kGuiOptimizedInput,
            .example             = "example-a-simple-model-rocket",
            .runsFirstSimulation = false},
    GuiEdit{.input               = kGuiLandingDispersionInput,
            .example             = "example-a-simple-model-rocket",
            .runsFirstSimulation = false}};

/// The edit of kGuiEdits of the input @p input, or null.
[[nodiscard]] constexpr const GuiEdit* findGuiEdit(std::string_view input) noexcept
{
    for (const GuiEdit& edit : kGuiEdits)
    {
        if (edit.input == input)
        {
            return &edit;
        }
    }
    return nullptr;
}

/// A custom expression of kGuiCustomExpressions: its name, symbol, unit and expression, as the
/// Expression Builder's fields are typed.
struct GuiCustomExpression
{
    std::string_view name;
    std::string_view symbol;
    std::string_view unit;
    std::string_view expression;
};

/// The custom expressions the writer of kGuiRunCustomExpressionsInput makes, in order (New
/// expression, each typed into the Expression Builder, OK), which InteropCheck's reference adds
/// (InteropCheck.GUI_CUSTOM_EXPRESSIONS, the same table: the GuiInteropInputs test holds them
/// equal): each with a symbol of its own (its type goes into the process-wide registry of flight
/// data types), no name one of OpenRocket's flight data types' (its loader finds a column's type by
/// its name before it looks at the custom expressions), no text with a character XML escapes
/// (OpenRocket's saver writes them unescaped). The first is the altitude
/// (CustomExpressionColumnChecks.h's altitudeExpressionProblem() checks its column), the second an
/// expression of the first, the last a mean over a range.
inline constexpr std::array<GuiCustomExpression, 4> kGuiCustomExpressions{
    GuiCustomExpression{
        .name = "Interop altitude", .symbol = "qtrIopH", .unit = "m", .expression = "h"},
    GuiCustomExpression{.name       = "Interop doubled altitude",
                        .symbol     = "qtrIopTwiceH",
                        .unit       = "m",
                        .expression = "qtrIopH*2"},
    GuiCustomExpression{.name       = "Interop kinetic energy",
                        .symbol     = "qtrIopEk",
                        .unit       = "J",
                        .expression = ".5*m*Vt^2"},
    GuiCustomExpression{.name       = "Interop mean altitude",
                        .symbol     = "qtrIopMeanH",
                        .unit       = "m",
                        .expression = "mean(h[0:t])"}};

/// The case of the optimizer goldens (tests/data/goldens/analysis/optimizer/, GoldenOptimizer.h's
/// loadGoldenOptimizerCase()) whose optimization the writer of kGuiOptimizedInput runs through
/// the Rocket optimization dialog (its path checked against the case's) and applies, and whose
/// optimum InteropCheck's reference applies through OpenRocket's modifiers
/// (InteropCheck.GUI_OPTIMIZED_CASE): "A simple model rocket", the fin height and the nose cone
/// length for a stability of 2 cal, at least 1 cal (the multidirectional search, stability only:
/// no flight).
inline constexpr std::string_view kGuiOptimizedCase = "seek-2-cal-fin-height-nose-length";

/// The run count the writer of kGuiLandingDispersionInput types into the Monte Carlo setup
/// dialog's "Dispersed runs" spinner (InteropCheck.GUI_LANDING_DISPERSION_RUNS: the
/// GuiInteropInputs test holds them equal): away from the dialog's default of 500.
inline constexpr std::string_view kGuiLandingDispersionRuns = "250";

/// The master seed the writer of kGuiLandingDispersionInput types into the setup dialog's "Master
/// seed" field (InteropCheck.GUI_LANDING_DISPERSION_SEED): a negative one, which the save writes
/// signed.
inline constexpr std::string_view kGuiLandingDispersionSeed = "-271828";

/// A row of the Monte Carlo setup dialog's parameter table that the writer of
/// kGuiLandingDispersionInput changes: the row of the parameter named @c parameter (Java's
/// MonteCarloParameter constant, monteCarloParameterName()), its distribution chosen as
/// @c distribution (Java's MonteCarloDistribution constant, monteCarloDistributionName(); a row
/// shows NORMAL until it is changed, and the writer chooses only another one), and its spread typed
/// as @c spread in the row's unit (the default unit of its unit group), as Java's Double reads it;
/// an empty @c spread is not typed (the row keeps its default spread).
struct GuiLandingDispersionSpread
{
    std::string_view parameter;
    std::string_view distribution;
    std::string_view spread;
};

/// The rows the writer of kGuiLandingDispersionInput changes, in the table's order
/// (InteropCheck.GUI_LANDING_DISPERSION_SPREADS, the same table: the GuiInteropInputs test holds
/// them equal): the wind speed uniform, 2.5 m/s; the wind direction 15 degrees; the air density
/// fixed (a spread of 0 leaves it out of the settings); the total mass log-normal (a relative
/// parameter), 3 %; the axial CG uniform, 7.5 mm; the thrust log-normal with its default spread;
/// the deployment delay uniform, 0.25 s. The other rows keep their defaults (normal, the default
/// spreads, which pass through the unit's conversion and back as in OpenRocket's dialog).
inline constexpr std::array<GuiLandingDispersionSpread, 7> kGuiLandingDispersionSpreads{
    GuiLandingDispersionSpread{
        .parameter = "WIND_SPEED", .distribution = "UNIFORM", .spread = "2.5"},
    GuiLandingDispersionSpread{
        .parameter = "WIND_DIRECTION", .distribution = "NORMAL", .spread = "15"},
    GuiLandingDispersionSpread{.parameter = "AIR_DENSITY", .distribution = "NORMAL", .spread = "0"},
    GuiLandingDispersionSpread{
        .parameter = "TOTAL_MASS", .distribution = "LOG_NORMAL", .spread = "3"},
    GuiLandingDispersionSpread{.parameter = "CG_AXIAL", .distribution = "UNIFORM", .spread = "7.5"},
    GuiLandingDispersionSpread{.parameter = "THRUST", .distribution = "LOG_NORMAL", .spread = ""},
    GuiLandingDispersionSpread{
        .parameter = "DEPLOYMENT_DELAY", .distribution = "UNIFORM", .spread = "0.25"}};

/// The parameter of the row @p spread changes (its Java name, monteCarloParameterName()); nullopt
/// when it names none.
[[nodiscard]] inline std::optional<MonteCarloParameter> guiLandingDispersionParameter(
    const GuiLandingDispersionSpread& spread) noexcept
{
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (monteCarloParameterName(parameter) == spread.parameter)
        {
            return parameter;
        }
    }
    return std::nullopt;
}

/// The distribution @p spread chooses (its Java name, monteCarloDistributionName()); nullopt when
/// it names none.
[[nodiscard]] inline std::optional<MonteCarloDistribution> guiLandingDispersionDistribution(
    const GuiLandingDispersionSpread& spread) noexcept
{
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        if (monteCarloDistributionName(distribution) == spread.distribution)
        {
            return distribution;
        }
    }
    return std::nullopt;
}

/// InteropCheck's name of the save of the RockSim design QtRocket's GUI imported (Milestone 8;
/// RockSimImportInteropSave of tests/gui/exit/rocksim_interop_tests.cpp,
/// InteropCheck.GUI_IMPORT_INPUT): kGuiRockSimImportFile through File > Import > RockSim, saved
/// with Save as, which offers no storage option (an import brings no simulation): an archive
/// without simulation data.
inline constexpr std::string_view kGuiRockSimImportInput = "gui-rocksim-import";

/// The RockSim file of kGuiRockSimImportInput, one of tests/data/rkt
/// (InteropCheck.GUI_IMPORT_FILE): 30 components, two launch lugs among them, imported without a
/// warning, and with nothing that QtRocket's fixes of OpenRocket's import (bugs 173 to 179, 204 to
/// 207, 221, 261, 262 and 264) would change: both programs import one design.
inline constexpr std::string_view kGuiRockSimImportFile = "apocdecals.rkt";

/// InteropCheck's name of the RockSim file QtRocket's GUI exports (Milestone 8;
/// RockSimExportInteropSave of tests/gui/exit/rocksim_interop_tests.cpp,
/// InteropCheck.GUI_EXPORT_INPUT): kGuiRockSimExportExample opened with File > Open and exported
/// with File > Export as > RockSim. Its file is guiRockSimExportFile(), not "<input>.<form>.ork".
inline constexpr std::string_view kGuiRockSimExportInput = "gui-rocksim-export";

/// The example kGuiRockSimExportInput exports, an input of the goldens' manifest and of the RockSim
/// export goldens (InteropCheck.GUI_EXPORT_EXAMPLE): three stages and two launch lugs, exported
/// without a warning.
inline constexpr std::string_view kGuiRockSimExportExample = "example-three-stage-low-power-rocket";

/// The name of the file of kGuiRockSimExportInput among the interop check's saves.
[[nodiscard]] inline std::string guiRockSimExportFile()
{
    return std::format("{}.rkt", kGuiRockSimExportInput);
}

/// Every input of the GUI's saves, in InteropCheck's order: kGuiFromScratchInput; "gui-<scenario>"
/// of the scenarios of the tabs (kGuiTabScenarios, the Motors & Configuration tab's, then
/// kGuiSimulationsScenario, the Flight simulations tab's, then kGuiDesignTabScenario, the Design
/// tab's, then kGuiDesignView3DScenario, the Design tab's design view in 3D (Milestone 6, plan
/// section 13.6 E7), then kGuiAnalysisToolsScenario, the analysis tools' (Milestone 7, plan section
/// 14.6 "Interop"): FlightConfigurationsInteropSave of flight_configurations_exit_tests.cpp,
/// SimulationsInteropSave of simulations_exit_tests.cpp, DesignTabInteropSave of
/// design_tab_exit_tests.cpp, DesignView3DInteropSave of design_view_3d_exit_tests.cpp and
/// AnalysisToolsInteropSave of analysis_tools_exit_tests.cpp, InteropCheck.GUI_TAB_SCENARIOS); then
/// the inputs of kGuiFlightRuns; then kGuiDocprefsInput; then the inputs of kGuiEdits; last
/// Milestone 8's two of the RockSim format, kGuiRockSimImportInput and kGuiRockSimExportInput
/// (whose file is the only one that is no .ork).
[[nodiscard]] inline std::vector<std::string> guiInteropInputs()
{
    std::vector<std::string> inputs{std::string(kGuiFromScratchInput)};
    for (const std::string_view scenario : kGuiTabScenarios)
    {
        inputs.push_back(std::format("gui-{}", scenario));
    }
    inputs.push_back(std::format("gui-{}", kGuiSimulationsScenario));
    inputs.push_back(std::format("gui-{}", kGuiDesignTabScenario));
    inputs.push_back(std::format("gui-{}", kGuiDesignView3DScenario));
    inputs.push_back(std::format("gui-{}", kGuiAnalysisToolsScenario));
    for (const GuiFlightRun& run : kGuiFlightRuns)
    {
        inputs.emplace_back(run.input);
    }
    inputs.emplace_back(kGuiDocprefsInput);
    for (const GuiEdit& edit : kGuiEdits)
    {
        inputs.emplace_back(edit.input);
    }
    inputs.emplace_back(kGuiRockSimImportInput);
    inputs.emplace_back(kGuiRockSimExportInput);
    return inputs;
}

}  // namespace QtRocket::Test
