// The reference of the GUI's scenario of the analysis tools (schema version 6:
// tests/data/goldens/gui/analysis-tools/, kGuiAnalysisToolsScenario), written by
// tools/openrocket-gui-reference: OpenRocket's real window of version 4 (its design view without
// the live 3D view) runs scenario.json after OpenRocket's start-up with the bundled motors and
// component presets: Tools > Custom expressions with the Expression Builder and its Operator and
// Variable Selectors (New, Edit, a cancelled Edit and New, Up, Down, Delete), the simulation
// extensions in the settings dialog's answers (the "Add extension" menu's Air-start, Roll Control
// and Stop Simulation with their configurators, Copy extension, a row's Configure and Delete), the
// Monte Carlo setup dialog closed without a run (twice), Tools > Component analysis' conditions,
// Tools > Rocket optimization with a stability optimization run and Apply optimization, and Save
// as; see GoldenGuiReference.h. The GUI's exit test AnalysisToolsExitGolden drives the same
// scenario through QtRocket's GUI and compares with the reference; this file checks, without a
// GUI, that the reference stays usable, as design_view_3d_reference_golden_tests.cpp does for
// version 5:
//
// - the scenario is well formed, opens the design-view-3d reference's save, covers plan 14.6's
//   list (each item named; what the scenario leaves out is named too, the reader refusing it as
//   the tool does where a step could do it), and state.json is the record of exactly this
//   scenario and this input, made with the OpenRocket, the preset database and the start-up of
//   the other references; every record holds its tree and what the analysis tools leave;
// - every step of the analysis tools changes what it is for (the custom expressions as the
//   builder's answer left them, the selected simulation's extensions or Monte Carlo settings as
//   the answer set them, the design view's conditions as typed, the optimization dialog, the
//   design by Apply optimization) and a cancelled one nothing, and none changes what it is not
//   for; every question of a step is one its answer answers, in the order they open, and shows
//   what the answer typed; the optimization seeks a stability (no flight goal);
// - QtRocket loads the input into the tree, the simulations, the custom expressions, the
//   extensions, the Monte Carlo settings and the 3D document preferences the open step recorded
//   (the tool's fix of bug 126 in File > Open), and the saved design (rocket.ork) without warnings
//   into the state OpenRocket's own load gives (with the fix of bug 126), with OpenRocket's masses
//   and length, the last record's custom expressions, extensions and Monte Carlo settings, and the
//   lengths Apply optimization gave; the records' values are values QtRocket stores in the same
//   text (the typed conditions and spreads through QtRocket's units, the extensions' numbers);
// - the records of the tool's fixes of OpenRocket's bugs 126, 136 and 151 and of Milestone 3's
//   bug 6 (Apply optimization) are those kGuiAnalysisToolsToolFixes lists.
// The reader of version 6 is checked on small scenarios (GuiScenarioReaderV6), and the comparison
// of another GUI's records with these (guiRecordDifferences()) on the records
// (GuiRecordComparisonV6).

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <pugixml.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"
#include "TestPaths.h"
#include "file/RocketLoaderTestSupport.h"
#include "file/openrocket/ComponentHandlerTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GuiReferenceEnvironment.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::DocumentPreferences;
using QtRocket::GeneralRocketLoader;
using QtRocket::LoadedDocument;
using QtRocket::Result;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::GuiAnalysisToolsState;
using QtRocket::Test::GuiComponentPath;
using QtRocket::Test::GuiDesignTabState;
using QtRocket::Test::GuiDispersionSettingsState;
using QtRocket::Test::GuiExtensionState;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiReference;
using QtRocket::Test::GuiReferenceEnvironment;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiSimulationState;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiAnalysisToolsScenario;

/// The extensions of every simulation, as a record holds them.
using AnalysisExtensions = std::vector<std::vector<GuiExtensionState>>;

/// The Monte Carlo settings of every simulation, as a record holds them.
using AnalysisDispersions = std::vector<std::optional<GuiDispersionSettingsState>>;

/// Preferences by key, each value as text.
using AnalysisValues = std::map<std::string, std::string, std::less<>>;

/// The bytes of @p file; a test failure and none when it cannot be read.
[[nodiscard]] std::vector<std::byte> analysisFileBytes(const std::filesystem::path& file)
{
    Result<std::vector<std::byte>> bytes = QtRocket::readFile(file);
    if (!bytes)
    {
        ADD_FAILURE() << bytes.error().toString();
        return {};
    }
    return std::move(*bytes);
}

/// The SHA-256 of the bytes of @p file.
[[nodiscard]] std::string analysisFileSha256(const std::filesystem::path& file)
{
    return QtRocket::sha256Hex(analysisFileBytes(file));
}

[[nodiscard]] std::filesystem::path analysisScenarioDir()
{
    return QtRocket::Test::guiScenarioDir(kGuiAnalysisToolsScenario);
}

[[nodiscard]] Result<GuiScenario> loadAnalysisScenario()
{
    return QtRocket::Test::parseGuiScenario(
        QtRocket::bytesToString(analysisFileBytes(analysisScenarioDir() / "scenario.json")));
}

[[nodiscard]] Result<GuiReference> loadAnalysisReferenceOf(std::string_view scenario)
{
    return QtRocket::Test::parseGuiReference(QtRocket::bytesToString(
        analysisFileBytes(QtRocket::Test::guiScenarioDir(scenario) / "state.json")));
}

/// The scenario; a test failure and an empty one when it cannot be read.
[[nodiscard]] GuiScenario analysisScenario()
{
    Result<GuiScenario> scenario = loadAnalysisScenario();
    if (!scenario)
    {
        ADD_FAILURE() << scenario.error().toString();
        return {};
    }
    return std::move(*scenario);
}

/// The reference; a test failure and an empty one when it cannot be read.
[[nodiscard]] GuiReference analysisReference()
{
    Result<GuiReference> reference = loadAnalysisReferenceOf(kGuiAnalysisToolsScenario);
    if (!reference)
    {
        ADD_FAILURE() << reference.error().toString();
        return {};
    }
    return std::move(*reference);
}

[[nodiscard]] std::filesystem::path analysisSavedFile()
{
    return analysisScenarioDir() / "rocket.ork";
}

/// The design file the scenario's open step names; a test failure and "" when it names none.
[[nodiscard]] std::filesystem::path analysisOpenedFile(const GuiScenario& scenario)
{
    if (scenario.steps.empty() || scenario.steps.front().kind != GuiStepKind::OPEN)
    {
        ADD_FAILURE() << "the scenario opens no file";
        return {};
    }
    const Result<std::filesystem::path> file =
        QtRocket::Test::guiRepositoryFile(scenario.steps.front().file);
    if (!file)
    {
        ADD_FAILURE() << file.error().toString();
        return {};
    }
    return *file;
}

/// A design loaded by QtRocket in the environment of the references of versions 2 to 6.
struct AnalysisLoad
{
    GuiReferenceEnvironment environment{GuiReferenceEnvironment::Databases::BUNDLED};
    DefaultUnitsGuard       units;
    Result<LoadedDocument>  loaded;
    explicit AnalysisLoad(const std::filesystem::path& file)
      : loaded(GeneralRocketLoader(environment.get().context()).load(file))
    {
    }
    ~AnalysisLoad() = default;

    AnalysisLoad(const AnalysisLoad&)            = delete;
    AnalysisLoad& operator=(const AnalysisLoad&) = delete;
    AnalysisLoad(AnalysisLoad&&)                 = delete;
    AnalysisLoad& operator=(AnalysisLoad&&)      = delete;

    /// describeRocket() with no known id, as the records print the tree.
    [[nodiscard]] std::vector<std::string> tree()
    {
        return QtRocket::Test::describeRocket(loaded->document->getRocket(),
                                              environment.get().preferences(),
                                              std::set<QtRocket::Uuid>{});
    }
    /// The simulations as the records have them.
    [[nodiscard]] std::vector<GuiSimulationState> simulations()
    {
        return QtRocket::Test::guiSimulationStates(*loaded->document);
    }
    /// The document's materials as storable strings, in their order.
    [[nodiscard]] std::vector<std::string> documentMaterials() const
    {
        std::vector<std::string>         materials;
        const QtRocket::MaterialDatabase all =
            loaded->document->getDocumentMaterials().allMaterials();
        for (const QtRocket::Material& material : all)
        {
            materials.push_back(material.toStorableString());
        }
        return materials;
    }
    /// The document's 2D background as stored ("r,g,b"), nullopt when absent.
    [[nodiscard]] std::optional<std::string> background2D() const
    {
        const DocumentPreferences& preferences = loaded->document->getDocumentPreferences();
        if (!preferences.contains(DocumentPreferences::kPref2DBackgroundColor))
        {
            return std::nullopt;
        }
        return preferences.getString(DocumentPreferences::kPref2DBackgroundColor, "");
    }
    /// The design's 3D document preferences as the records of version 5 hold them.
    [[nodiscard]] AnalysisValues documentPreferences() const
    {
        return QtRocket::Test::guiDesignViewDocumentPreferences(
            loaded->document->getDocumentPreferences());
    }
    /// The custom expressions, the extensions and the Monte Carlo settings as the records hold
    /// them.
    [[nodiscard]] std::vector<QtRocket::Test::GuiCustomExpressionState> customExpressions() const
    {
        return QtRocket::Test::guiCustomExpressions(*loaded->document);
    }
    [[nodiscard]] AnalysisExtensions extensions() const
    {
        return QtRocket::Test::guiSimulationExtensions(*loaded->document);
    }
    [[nodiscard]] AnalysisDispersions dispersions() const
    {
        return QtRocket::Test::guiLandingDispersionSettings(*loaded->document);
    }
    /// The length (m) of the component @p path names; NaN and a test failure without one.
    [[nodiscard]] double lengthOf(const GuiComponentPath& path) const
    {
        const Result<const QtRocket::RocketComponent*> component =
            QtRocket::Test::resolveGuiComponentPath(loaded->document->getRocket(), path);
        if (!component)
        {
            ADD_FAILURE() << component.error().toString();
            return std::numeric_limits<double>::quiet_NaN();
        }
        return (*component)->getLength();
    }
};

/// The kinds of the scenario's steps by name.
[[nodiscard]] std::vector<std::string_view> analysisStepNames(const GuiScenario& scenario)
{
    std::vector<std::string_view> names;
    names.reserve(scenario.steps.size());
    for (const GuiScenarioStep& step : scenario.steps)
    {
        names.push_back(QtRocket::Test::guiStepName(step.kind));
    }
    return names;
}

/// The kinds of the records by name.
[[nodiscard]] std::vector<std::string_view> analysisRecordNames(const GuiReference& reference)
{
    std::vector<std::string_view> names;
    names.reserve(reference.steps.size());
    for (const GuiStepRecord& record : reference.steps)
    {
        names.push_back(QtRocket::Test::guiStepName(record.kind));
    }
    return names;
}

/// What the analysis tools leave in @p record; an empty state when it has none (the records of
/// version 6 all have it: EveryRecordHoldsItsTreeAndTheAnalysisTools).
[[nodiscard]] GuiAnalysisToolsState analysisToolsOf(const GuiStepRecord& record)
{
    return record.analysisTools.value_or(GuiAnalysisToolsState{});
}

/// The Design tab's state of @p record; an empty state when it has none.
[[nodiscard]] GuiDesignTabState analysisDesignTabOf(const GuiStepRecord& record)
{
    return record.designTab.value_or(GuiDesignTabState{});
}

/// The records whose index is not their place, that hold no tree or another digest, a design view
/// (version 6 runs on version 4's), no analysis tools, or extensions and Monte Carlo settings of
/// another number of simulations than they hold, as "<index> <what>".
[[nodiscard]] std::vector<std::string> recordsWithoutTreeOrTools(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (std::size_t at = 0; at < reference.steps.size(); ++at)
    {
        const GuiStepRecord& record = reference.steps[at];
        if (record.index != at)
        {
            wrong.push_back(std::format("{} misplaced", at));
        }
        if (!record.tree || QtRocket::Test::guiTreeSha256(*record.tree) != record.treeSha256)
        {
            wrong.push_back(std::format("{} tree", at));
        }
        if (record.designView)
        {
            wrong.push_back(std::format("{} design view", at));
        }
        const GuiAnalysisToolsState tools = analysisToolsOf(record);
        if (!record.analysisTools ||
            tools.simulationExtensions.size() != record.simulations.size() ||
            tools.landingDispersionSettings.size() != record.simulations.size())
        {
            wrong.push_back(std::format("{} analysis tools", at));
        }
    }
    return wrong;
}

// ======================================================================== what the scenario covers

/// The row of the simulations table selected in @p record when it is exactly one (the simulation
/// the settings dialog of Edit or the Monte Carlo button acts on); nullopt otherwise.
[[nodiscard]] std::optional<std::size_t> selectedSimulationOf(const GuiStepRecord& record)
{
    if (!record.simulationsTab || record.simulationsTab->selectedRows.size() != 1 ||
        record.simulationsTab->selectedRows.front() < 0)
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(record.simulationsTab->selectedRows.front());
}

/// The kinds of what the Expression Builder's answer @p answer of a step of kind @p kind does:
/// "<kind>" or "<kind>:cancelled", "builder:<field>" for each field typed and
/// "builder:text|type|operator|variable" for each edit of the expression.
void addBuilderKinds(GuiStepKind kind, const QtRocket::Test::GuiExpressionBuilderAnswer& answer,
                     std::set<std::string>& kinds)
{
    using QtRocket::Test::GuiExpressionEditKind;
    kinds.insert(std::string(QtRocket::Test::guiStepName(kind)) +
                 (answer.button == "cancel" ? ":cancelled" : ""));
    for (const auto& [name, typed] :
         std::array{std::pair{"name", &answer.name}, std::pair{"symbol", &answer.symbol},
                    std::pair{"unit", &answer.unit}})
    {
        if (typed->has_value())
        {
            kinds.insert(std::format("builder:{}", name));
        }
    }
    for (const QtRocket::Test::GuiExpressionEdit& edit : answer.expression)
    {
        constexpr std::array<std::string_view, 4> kNames{"text", "type", "operator", "variable"};
        kinds.insert(std::format("builder:{}", kNames.at(static_cast<std::size_t>(edit.kind))));
    }
}

/// The kinds of the settings dialog's edits of the extensions in @p answer:
/// "extensionMenu:<item>" ("extensionMenu:Copy extension" for a copy), "configureExtension",
/// "deleteExtension" and "configurator:<field>" for each configurator's edit.
void addExtensionKinds(const QtRocket::Test::GuiSettingsAnswer& answer,
                       std::set<std::string>&                   kinds)
{
    using QtRocket::Test::GuiSettingsEditKind;
    for (const QtRocket::Test::GuiSettingsEdit& edit : answer.edits)
    {
        if (edit.kind == GuiSettingsEditKind::EXTENSION_MENU && !edit.extensionPath.empty())
        {
            kinds.insert("extensionMenu:" + (edit.extensionPath.front() == "Copy extension"
                                                 ? edit.extensionPath.front()
                                                 : edit.extensionPath.back()));
        }
        else if (edit.kind == GuiSettingsEditKind::CONFIGURE_EXTENSION)
        {
            kinds.insert("configureExtension");
        }
        else if (edit.kind == GuiSettingsEditKind::DELETE_EXTENSION)
        {
            kinds.insert("deleteExtension");
        }
        for (const QtRocket::Test::GuiConfiguratorEdit& field :
             edit.configurator.value_or(QtRocket::Test::GuiConfiguratorAnswer{}).edits)
        {
            kinds.insert("configurator:" + field.field);
        }
    }
}

/// The kinds of what the Monte Carlo answer @p answer does where the simulation held @p settings
/// before: "landingDispersion:new" (no settings: a random seed shows) or ":again",
/// ":runs", ":seed", ":distribution", ":spread", ":zeroSpread".
void addDispersionKinds(const QtRocket::Test::GuiLandingDispersionAnswer& answer,
                        const std::optional<GuiDispersionSettingsState>&  settings,
                        std::set<std::string>&                            kinds)
{
    kinds.insert(settings ? "landingDispersion:again" : "landingDispersion:new");
    if (answer.runs)
    {
        kinds.insert("landingDispersion:runs");
    }
    if (answer.seed)
    {
        kinds.insert("landingDispersion:seed");
    }
    for (const QtRocket::Test::GuiMonteCarloEdit& edit : answer.edits)
    {
        if (edit.distribution)
        {
            kinds.insert("landingDispersion:distribution");
        }
        else if (edit.spread)
        {
            const bool zero = QtRocket::Strings::javaParseDouble(*edit.spread) == 0.0;
            kinds.insert(zero ? "landingDispersion:zeroSpread" : "landingDispersion:spread");
        }
    }
}

/// The kinds of the step @p step of the analysis tools and of the settings dialog's extensions,
/// after the record @p before: addBuilderKinds(), addExtensionKinds(), addDispersionKinds(),
/// "moveExpression:<direction>", "close:<the dialog's window>", "componentAnalysis:worst" and
/// "componentAnalysis:<field>", "optimizationSetup:<edit>", else the step's name.
void addAnalysisStepKinds(const GuiScenarioStep& step, const GuiStepRecord& before,
                          std::set<std::string>& kinds)
{
    switch (step.kind)
    {
        case GuiStepKind::NEW_EXPRESSION:
        case GuiStepKind::EDIT_EXPRESSION:
            addBuilderKinds(step.kind,
                            step.builder.value_or(QtRocket::Test::GuiExpressionBuilderAnswer{}),
                            kinds);
            return;
        case GuiStepKind::MOVE_EXPRESSION:
            kinds.insert("moveExpression:" + step.direction);
            return;
        case GuiStepKind::CLOSE:
            kinds.insert("close:" + before.window.value_or("(none)"));
            return;
        case GuiStepKind::NEW_SIMULATION:
        case GuiStepKind::EDIT_SIMULATION:
            addExtensionKinds(step.settings.value_or(QtRocket::Test::GuiSettingsAnswer{}), kinds);
            return;
        case GuiStepKind::LANDING_DISPERSION:
        {
            const std::optional<std::size_t> row = selectedSimulationOf(before);
            const AnalysisDispersions        dispersions =
                analysisToolsOf(before).landingDispersionSettings;
            addDispersionKinds(
                step.landingDispersion.value_or(QtRocket::Test::GuiLandingDispersionAnswer{}),
                row && *row < dispersions.size() ? dispersions[*row] : std::nullopt, kinds);
            return;
        }
        case GuiStepKind::COMPONENT_ANALYSIS:
            for (const QtRocket::Test::GuiConditionEdit& edit :
                 step.componentAnalysis.value_or(QtRocket::Test::GuiComponentAnalysisAnswer{})
                     .edits)
            {
                kinds.insert("componentAnalysis:" +
                             (edit.worst ? std::string("worst") : edit.field));
            }
            return;
        case GuiStepKind::OPTIMIZATION_SETUP:
            for (const QtRocket::Test::GuiOptimizationEdit& edit : step.optimizationEdits)
            {
                constexpr std::array<std::string_view, 8> kNames{
                    "addModifier", "range", "simulation",       "parameter",
                    "goal",        "seek",  "minimumStability", "maximumStability"};
                kinds.insert(std::format("optimizationSetup:{}",
                                         kNames.at(static_cast<std::size_t>(edit.kind))));
            }
            return;
        default:
            kinds.insert(std::string(QtRocket::Test::guiStepName(step.kind)));
            return;
    }
}

/// The kinds of the steps of @p scenario and of what they do (addAnalysisStepKinds()), each after
/// the record before it in @p reference.
[[nodiscard]] std::set<std::string> coveredAnalysisKinds(const GuiScenario&  scenario,
                                                         const GuiReference& reference)
{
    std::set<std::string> kinds;
    const std::size_t     steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        addAnalysisStepKinds(scenario.steps[at], reference.steps[at - 1], kinds);
    }
    return kinds;
}

/// An item of plan 14.6's list of the scenario (U-M7-7) and the kind of step
/// (coveredAnalysisKinds()) that does it.
struct AnalysisItem
{
    std::string_view item;
    std::string_view kind;
};

/// Plan 14.6's list (the custom expressions; the extension menu, the configurators, Copy and
/// Delete; the Monte Carlo settings closed without a run; the component analysis' conditions; an
/// optimizer stability run with Apply; Save as), item by item, each with the kind of the step that
/// does it. Every item is driven: the tool's version 6 drives OpenRocket's own dialogs for each
/// one (what it leaves out is no item: kAnalysisLeftOut).
constexpr std::array kAnalysisItems{
    AnalysisItem{.item = "Tools > Custom expressions", .kind = "customExpressions"},
    AnalysisItem{.item = "New expression", .kind = "newExpression"},
    AnalysisItem{.item = "the builder's name typed", .kind = "builder:name"},
    AnalysisItem{.item = "the builder's symbol typed", .kind = "builder:symbol"},
    AnalysisItem{.item = "the builder's unit typed", .kind = "builder:unit"},
    AnalysisItem{.item = "an expression typed at the caret", .kind = "builder:type"},
    AnalysisItem{.item = "an expression's whole text typed over", .kind = "builder:text"},
    AnalysisItem{.item = "Insert Variable through the Variable Selector",
                 .kind = "builder:variable"},
    AnalysisItem{.item = "Insert Operator through the Operator Selector",
                 .kind = "builder:operator"},
    AnalysisItem{.item = "a row's Edit", .kind = "editExpression"},
    AnalysisItem{.item = "a cancelled Edit", .kind = "editExpression:cancelled"},
    AnalysisItem{.item = "a cancelled New expression", .kind = "newExpression:cancelled"},
    AnalysisItem{.item = "a row's Up", .kind = "moveExpression:up"},
    AnalysisItem{.item = "a row's Down", .kind = "moveExpression:down"},
    AnalysisItem{.item = "a row's Delete", .kind = "deleteExpression"},
    AnalysisItem{.item = "the custom expressions dialog's Close",
                 .kind = "close:CustomExpressionDialog"},
    AnalysisItem{.item = "Add extension: Air-start", .kind = "extensionMenu:Air-start"},
    AnalysisItem{.item = "Add extension: Roll Control", .kind = "extensionMenu:Roll Control"},
    AnalysisItem{.item = "Add extension: Stop Simulation", .kind = "extensionMenu:Stop Simulation"},
    AnalysisItem{.item = "Add extension: Copy extension", .kind = "extensionMenu:Copy extension"},
    AnalysisItem{.item = "a configurator's number in a unit",
                 .kind = "configurator:LaunchAltitude"},
    AnalysisItem{.item = "a configurator's count", .kind = "configurator:StopTime"},
    AnalysisItem{.item = "Roll Control's fin set name", .kind = "configurator:finSetName"},
    AnalysisItem{.item = "an extension's Configure", .kind = "configureExtension"},
    AnalysisItem{.item = "an extension's Delete", .kind = "deleteExtension"},
    AnalysisItem{.item = "the Monte Carlo settings of a simulation without (the seed typed)",
                 .kind = "landingDispersion:new"},
    AnalysisItem{.item = "the Monte Carlo settings again (the dialog shows them)",
                 .kind = "landingDispersion:again"},
    AnalysisItem{.item = "the Monte Carlo seed", .kind = "landingDispersion:seed"},
    AnalysisItem{.item = "the Monte Carlo run count", .kind = "landingDispersion:runs"},
    AnalysisItem{.item = "a parameter's distribution", .kind = "landingDispersion:distribution"},
    AnalysisItem{.item = "a parameter's spread", .kind = "landingDispersion:spread"},
    AnalysisItem{.item = "a spread of zero (the parameter left out)",
                 .kind = "landingDispersion:zeroSpread"},
    AnalysisItem{.item = "Tools > Component analysis: Worst off",
                 .kind = "componentAnalysis:worst"},
    AnalysisItem{.item = "the wind direction", .kind = "componentAnalysis:Theta"},
    AnalysisItem{.item = "the angle of attack", .kind = "componentAnalysis:AOA"},
    AnalysisItem{.item = "the Mach number", .kind = "componentAnalysis:Mach"},
    AnalysisItem{.item = "the roll rate", .kind = "componentAnalysis:RollRate"},
    AnalysisItem{.item = "Tools > Rocket optimization", .kind = "rocketOptimization"},
    AnalysisItem{.item = "a modifier chosen", .kind = "optimizationSetup:addModifier"},
    AnalysisItem{.item = "a modifier's range", .kind = "optimizationSetup:range"},
    AnalysisItem{.item = "the optimized value", .kind = "optimizationSetup:parameter"},
    AnalysisItem{.item = "the goal", .kind = "optimizationSetup:goal"},
    AnalysisItem{.item = "the sought value", .kind = "optimizationSetup:seek"},
    AnalysisItem{.item = "a stability limit", .kind = "optimizationSetup:maximumStability"},
    AnalysisItem{.item = "a stability optimization run to its end", .kind = "startOptimization"},
    AnalysisItem{.item = "Apply optimization", .kind = "applyOptimization"},
    AnalysisItem{.item = "the optimization dialog's Close",
                 .kind = "close:GeneralOptimizationDialog"},
    AnalysisItem{.item = "Save as", .kind = "saveAs"},
    AnalysisItem{.item = "its file chooser", .kind = "chooseFile"},
};

/// What the scenario leaves out (the tool's README, "Left out of version 6", and the scenario's
/// README.md), each as steps the reader refuses as the tool does: a Monte Carlo analysis (Run, a
/// result: QtRocket draws other samples for a seed, U-M7-2, and the flights are not reproducible
/// across the programs) and the dialog's New seed (a random seed); the optimizer's Stop, Reset,
/// Plot path and Save path (bugs 161, 165, 166, 169, 172; run 4's exits cover Plot path and Save
/// path); the component analysis' Plot / Export tab (bugs 127 to 135 and 171; its goldens and
/// ComponentAnalysisExitGolden cover it); Import of custom expressions (bug 154). An optimization
/// with a flight goal is no step of its own: TheOptimizationSeeksAStability checks the scenario's.
constexpr std::array<std::string_view, 8> kAnalysisLeftOut{
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]},
       {"step": "landingDispersion", "answer": {"seed": "1", "button": "run"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]},
       {"step": "landingDispersion", "answer": {"seed": "1", "newSeed": true, "button": "close"}})",
    R"({"step": "rocketOptimization"}, {"step": "stopOptimization"}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "resetOptimization"}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "plotPath"}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "savePath"}, {"step": "close"})",
    R"({"step": "componentAnalysis", "answer": {"edits": [{"worst": false},
       {"field": "Theta", "text": "45", "unit": "\u00b0"}, {"tab": "plotExport"}],
       "button": "close"}})",
    R"({"step": "customExpressions"}, {"step": "importExpressions", "file": "a.ork"},
       {"step": "close"})",
};

/// A scenario of version 6 whose steps are @p steps (JSON text of the array's elements) after the
/// open step.
[[nodiscard]] std::string scenarioV6(std::string_view steps)
{
    return std::format(R"({{"schema": "gui-scenario", "schemaVersion": 6, "title": "t", "steps": [)"
                       R"({{"step": "open", "file": "tests/data/x.ork"}}{}{}]}})",
                       steps.empty() ? "" : ", ", steps);
}

/// The error of parsing @p text, "" when it parses.
[[nodiscard]] std::string scenarioErrorV6(const std::string& text)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(text);
    return parsed ? std::string() : parsed.error().message;
}

/// The steps of @p steps that a scenario of version 6 takes (scenarioV6()).
[[nodiscard]] std::vector<std::string_view> acceptedAnalysisSteps(
    std::span<const std::string_view> steps)
{
    std::vector<std::string_view> accepted;
    for (const std::string_view step : steps)
    {
        if (scenarioErrorV6(scenarioV6(step)).empty())
        {
            accepted.push_back(step);
        }
    }
    return accepted;
}

/// The items of kAnalysisItems whose kind @p kinds does not hold.
[[nodiscard]] std::vector<std::string_view> uncoveredAnalysisItems(
    const std::set<std::string>& kinds)
{
    std::vector<std::string_view> missing;
    for (const AnalysisItem& item : kAnalysisItems)
    {
        if (!kinds.contains(std::string(item.kind)))
        {
            missing.push_back(item.item);
        }
    }
    return missing;
}

// =========================================================================== the steps' changes

/// The expression the Expression Builder's question of @p record shows as its answer left it
/// (its fields), as a record's custom expression; empty without the question.
[[nodiscard]] QtRocket::Test::GuiCustomExpressionState builtExpressionOf(
    const GuiStepRecord& record)
{
    for (const GuiQuestion& question : record.questions)
    {
        if (question.kind == GuiQuestionKind::EXPRESSION_BUILDER)
        {
            const QtRocket::Test::GuiExpressionBuilderState& built = question.builderAnswered;
            return {.name       = built.name,
                    .symbol     = built.symbol,
                    .unit       = built.unit,
                    .expression = built.expression};
        }
    }
    return {};
}

/// The custom expressions @p step of the custom expressions dialog leaves after @p before, where
/// @p after recorded its builder: New adds the builder's expression, Edit replaces its row, Delete
/// removes its row, Up and Down swap it with the one before or after; a cancelled builder, Tools >
/// Custom expressions and Close change nothing. Nullopt for a row the list has not.
[[nodiscard]] std::optional<std::vector<QtRocket::Test::GuiCustomExpressionState>> expressionsAfter(
    const GuiScenarioStep& step, const GuiStepRecord& before, const GuiStepRecord& after)
{
    std::vector<QtRocket::Test::GuiCustomExpressionState> expressions =
        analysisToolsOf(before).customExpressions;
    const bool cancelled = step.builder && step.builder->button == "cancel";
    const auto row       = static_cast<std::size_t>(step.row);
    if (step.kind == GuiStepKind::NEW_EXPRESSION && !cancelled)
    {
        expressions.push_back(builtExpressionOf(after));
    }
    else if ((step.kind == GuiStepKind::EDIT_EXPRESSION && !cancelled) ||
             step.kind == GuiStepKind::DELETE_EXPRESSION ||
             step.kind == GuiStepKind::MOVE_EXPRESSION)
    {
        const std::size_t other = step.direction == "up" ? row - 1 : row + 1;
        if (row >= expressions.size() ||
            (step.kind == GuiStepKind::MOVE_EXPRESSION && other >= expressions.size()))
        {
            return std::nullopt;
        }
        if (step.kind == GuiStepKind::EDIT_EXPRESSION)
        {
            expressions[row] = builtExpressionOf(after);
        }
        else if (step.kind == GuiStepKind::DELETE_EXPRESSION)
        {
            expressions.erase(expressions.begin() + static_cast<std::ptrdiff_t>(row));
        }
        else
        {
            std::swap(expressions[row], expressions[other]);
        }
    }
    return expressions;
}

/// Whether the records' custom expressions dialog shows the custom expressions
/// (CustomExpressionPanel: a row per expression, its name and symbol with a space on each side, its
/// unit, Up shown but on the first row, Down but on the last).
[[nodiscard]] bool dialogShowsTheExpressions(const GuiAnalysisToolsState& tools)
{
    if (!tools.customExpressionsDialog)
    {
        return true;
    }
    const std::vector<QtRocket::Test::GuiCustomExpressionRowState>& rows =
        tools.customExpressionsDialog->rows;
    if (rows.size() != tools.customExpressions.size())
    {
        return false;
    }
    for (std::size_t at = 0; at < rows.size(); ++at)
    {
        const QtRocket::Test::GuiCustomExpressionState& expression = tools.customExpressions[at];
        const bool right = rows[at].name == " " + expression.name + " " &&
                           rows[at].symbol == " " + expression.symbol + " " &&
                           rows[at].unit == expression.unit && rows[at].up == (at > 0) &&
                           rows[at].down == (at + 1 < rows.size());
        if (!right)
        {
            return false;
        }
    }
    return true;
}

/// Whether the step @p step of the custom expressions dialog changed what it is for between
/// @p before and @p after (expressionsAfter(); the dialog opened by Tools > Custom expressions,
/// closed by Close, and showing the expressions in between).
[[nodiscard]] bool expressionStepChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                         const GuiStepRecord& after)
{
    const GuiAnalysisToolsState was = analysisToolsOf(before);
    const GuiAnalysisToolsState is  = analysisToolsOf(after);
    const bool open                 = after.window == QtRocket::Test::kGuiCustomExpressionsWindow &&
                                      is.customExpressionsDialog.has_value();
    if (step.kind == GuiStepKind::CUSTOM_EXPRESSIONS)
    {
        return open && !was.customExpressionsDialog &&
               was.customExpressions == is.customExpressions;
    }
    if (step.kind == GuiStepKind::CLOSE)
    {
        return !after.window && !is.customExpressionsDialog &&
               was.customExpressions == is.customExpressions;
    }
    const bool cancelled = step.builder && step.builder->button == "cancel";
    return open && dialogShowsTheExpressions(is) &&
           expressionsAfter(step, before, after) == is.customExpressions &&
           (cancelled || was.customExpressions != is.customExpressions);
}

/// Whether the extensions of the simulations of @p after are those of @p before but the one of
/// the row @p changed, which differ (each simulation's extensions as the records hold them).
[[nodiscard]] bool onlyTheSimulationChanged(const AnalysisExtensions& before,
                                            const AnalysisExtensions& after, std::size_t changed)
{
    if (before.size() != after.size() || changed >= after.size())
    {
        return false;
    }
    for (std::size_t at = 0; at < after.size(); ++at)
    {
        if ((before[at] != after[at]) != (at == changed))
        {
            return false;
        }
    }
    return true;
}

/// Whether the Monte Carlo step @p step changed what it is for between @p before and @p after: the
/// selected simulation's settings, those of the dialog as the answer left it (its run count and
/// seed); the other simulations' settings as they were.
[[nodiscard]] bool dispersionStepChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                         const GuiStepRecord& after)
{
    const std::optional<std::size_t> row = selectedSimulationOf(before);
    const AnalysisDispersions        was = analysisToolsOf(before).landingDispersionSettings;
    const AnalysisDispersions        is  = analysisToolsOf(after).landingDispersionSettings;
    if (!row || *row >= is.size() || was.size() != is.size() || after.questions.empty() ||
        !is[*row])
    {
        return false;
    }
    for (std::size_t at = 0; at < is.size(); ++at)
    {
        if ((was[at] != is[at]) != (at == *row))
        {
            return false;
        }
    }
    const QtRocket::Test::GuiLandingDispersionState& answered =
        after.questions.front().dispersionAnswered;
    const QtRocket::Test::GuiLandingDispersionAnswer answer =
        step.landingDispersion.value_or(QtRocket::Test::GuiLandingDispersionAnswer{});
    const GuiDispersionSettingsState settings = is[*row].value_or(GuiDispersionSettingsState{});
    return settings.runs == answered.runs &&
           std::to_string(settings.seed) == answered.seed.value_or("") &&
           answer.runs.value_or(std::to_string(answered.runs)) == std::to_string(answered.runs) &&
           (!answer.seed || answered.seed == answer.seed);
}

/// Whether the component analysis step changed what it is for between @p before and @p after: the
/// design view's conditions are the General tab's as the answer left them (Worst off), the figure
/// turned to the wind direction.
[[nodiscard]] bool conditionsStepChanges(const GuiStepRecord& before, const GuiStepRecord& after)
{
    const GuiAnalysisToolsState was = analysisToolsOf(before);
    const GuiAnalysisToolsState is  = analysisToolsOf(after);
    if (after.questions.empty())
    {
        return false;
    }
    const QtRocket::Test::GuiComponentAnalysisState& answered =
        after.questions.front().conditionsAnswered;
    AnalysisValues values;
    for (const QtRocket::Test::GuiConditionFieldState& field : answered.fields)
    {
        values.emplace(field.field, field.value);
    }
    const QtRocket::Test::GuiCpConditionsState expected{.aoa      = values["AOA"],
                                                        .theta    = values["Theta"],
                                                        .mach     = values["Mach"],
                                                        .rollRate = values["RollRate"]};
    return !answered.worst && is.cpConditions == expected && is.figureRotation == expected.theta &&
           was.cpConditions != is.cpConditions;
}

/// The number of the optimization edits of @p step of kind @p kind.
[[nodiscard]] std::size_t optimizationEditCount(const GuiScenarioStep&                  step,
                                                QtRocket::Test::GuiOptimizationEditKind kind)
{
    return static_cast<std::size_t>(std::ranges::count(step.optimizationEdits, kind,
                                                       &QtRocket::Test::GuiOptimizationEdit::kind));
}

/// Whether the optimization edit @p edit shows in the dialog @p dialog as the edit left it: a
/// range's cell (the typed number in the row's unit), a box's item, the goal, the sought value's
/// unit, a stability box's state or its spinner's unit.
[[nodiscard]] bool optimizationEditShows(const QtRocket::Test::GuiOptimizationEdit&        edit,
                                         const QtRocket::Test::GuiOptimizationDialogState& dialog)
{
    using QtRocket::Test::GuiOptimizationEditKind;
    const auto typed = [](const std::string& text) {
        return QtRocket::Strings::javaDoubleToString(
            QtRocket::Strings::javaParseDouble(text).value_or(0.0));
    };
    const auto row = static_cast<std::size_t>(edit.row);
    switch (edit.kind)
    {
        case GuiOptimizationEditKind::RANGE:
            return row < dialog.modifiers.size() &&
                   (edit.column == "min" ? dialog.modifiers[row].min : dialog.modifiers[row].max) ==
                       typed(edit.text);
        case GuiOptimizationEditKind::SIMULATION:
            return dialog.simulation == edit.item;
        case GuiOptimizationEditKind::PARAMETER:
            return dialog.parameter == edit.item;
        case GuiOptimizationEditKind::GOAL:
            return dialog.goal == edit.item;
        case GuiOptimizationEditKind::SEEK:
            return dialog.seek && dialog.seek->unit == edit.unit;
        case GuiOptimizationEditKind::MINIMUM_STABILITY:
        case GuiOptimizationEditKind::MAXIMUM_STABILITY:
        {
            const QtRocket::Test::GuiOptimizationValueState& limit =
                edit.kind == GuiOptimizationEditKind::MINIMUM_STABILITY ? dialog.minimumStability
                                                                        : dialog.maximumStability;
            return edit.checked ? limit.checked == *edit.checked : limit.unit == edit.unit;
        }
        case GuiOptimizationEditKind::ADD_MODIFIER:
            return true;
    }
    return false;
}

/// Whether the step @p step of the Rocket optimization dialog changed what it is for between
/// @p before and @p after: Tools > Rocket optimization opens it with no modifier chosen and no
/// result; its settings show each edit (a modifier's row added per Add); Start ends with a run's
/// results (Plot path and Save path enabled); Apply optimization changes the design under the undo
/// item "Apply optimization"; Close closes it.
[[nodiscard]] bool optimizationStepChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                           const GuiStepRecord& after)
{
    using QtRocket::Test::GuiOptimizationDialogState;
    const std::optional<GuiOptimizationDialogState> was =
        analysisToolsOf(before).optimizationDialog;
    const std::optional<GuiOptimizationDialogState> is = analysisToolsOf(after).optimizationDialog;
    const bool open = after.window == QtRocket::Test::kGuiOptimizationWindow && is.has_value();
    switch (step.kind)
    {
        case GuiStepKind::ROCKET_OPTIMIZATION:
            return open && !was && is->modifiers.empty() && is->stepCount == "0" &&
                   !is->startSelected && !is->plotPath;
        case GuiStepKind::OPTIMIZATION_SETUP:
            return open && was && *was != *is &&
                   is->modifiers.size() ==
                       was->modifiers.size() +
                           optimizationEditCount(
                               step, QtRocket::Test::GuiOptimizationEditKind::ADD_MODIFIER) &&
                   std::ranges::all_of(step.optimizationEdits,
                                       [&is](const QtRocket::Test::GuiOptimizationEdit& edit) {
                                           return optimizationEditShows(edit, *is);
                                       });
        case GuiStepKind::START_OPTIMIZATION:
            return open && was && was->stepCount != is->stepCount && !is->startSelected &&
                   is->plotPath && is->savePath && was->bestValue != is->bestValue;
        case GuiStepKind::APPLY_OPTIMIZATION:
            return open && was == is && before.treeSha256 != after.treeSha256 &&
                   after.undo.text == "Undo (Apply optimization)";
        case GuiStepKind::CLOSE:
            return !after.window && !is;
        default:
            return false;
    }
}

/// Whether @p step is a step done in or closing the Rocket optimization dialog after @p before.
[[nodiscard]] bool isOptimizationDialogStep(const GuiScenarioStep& step,
                                            const GuiStepRecord&   before)
{
    return step.kind == GuiStepKind::ROCKET_OPTIMIZATION ||
           QtRocket::Test::isGuiOptimizationDialogStep(step.kind) ||
           (step.kind == GuiStepKind::CLOSE &&
            before.window == QtRocket::Test::kGuiOptimizationWindow);
}

/// Whether the step @p step of the analysis tools, or a settings dialog's step that edits the
/// extensions, changed what it is for between @p before and @p after (expressionStepChanges(),
/// the selected simulation's extensions alone, dispersionStepChanges(), conditionsStepChanges(),
/// optimizationStepChanges()); true for another step.
[[nodiscard]] bool analysisStepChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                       const GuiStepRecord& after)
{
    if (isOptimizationDialogStep(step, before))
    {
        return optimizationStepChanges(step, before, after);
    }
    if (step.kind == GuiStepKind::CUSTOM_EXPRESSIONS ||
        QtRocket::Test::isGuiCustomExpressionsDialogStep(step.kind) ||
        step.kind == GuiStepKind::CLOSE)
    {
        return expressionStepChanges(step, before, after);
    }
    if (step.settings &&
        std::ranges::any_of(step.settings->edits, QtRocket::Test::isGuiExtensionEdit))
    {
        const std::optional<std::size_t> row = selectedSimulationOf(before);
        return row && onlyTheSimulationChanged(analysisToolsOf(before).simulationExtensions,
                                               analysisToolsOf(after).simulationExtensions, *row);
    }
    if (step.kind == GuiStepKind::LANDING_DISPERSION)
    {
        return dispersionStepChanges(step, before, after);
    }
    if (step.kind == GuiStepKind::COMPONENT_ANALYSIS)
    {
        return conditionsStepChanges(before, after);
    }
    return true;
}

/// The steps whose records do not show what the step is for (analysisStepChanges()), as "step <n>
/// (<kind>)".
[[nodiscard]] std::vector<std::string> wrongAnalysisSteps(const GuiScenario&  scenario,
                                                          const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        if (!analysisStepChanges(scenario.steps[at], reference.steps[at - 1], reference.steps[at]))
        {
            wrong.push_back(std::format("step {} ({})", at,
                                        QtRocket::Test::guiStepName(scenario.steps[at].kind)));
        }
    }
    return wrong;
}

/// What the record @p after changes from @p before that its step @p step (after @p before) is not
/// for, as the members' names: the component tree (Apply optimization only), the custom
/// expressions (the custom expressions dialog's steps), the simulations' extensions (a settings
/// dialog that edits them), their Monte Carlo settings (the Monte Carlo step), the design view's
/// conditions and figure (the component analysis), the open dialogs (their own steps), and the
/// undo history (an analysis step but Apply optimization changes none: the custom expressions'
/// edits are not undoable, bug 151, and the Monte Carlo settings add no undo position).
[[nodiscard]] std::vector<std::string_view> analysisChangesNotFor(const GuiScenarioStep& step,
                                                                  const GuiStepRecord&   before,
                                                                  const GuiStepRecord&   after)
{
    const GuiAnalysisToolsState was  = analysisToolsOf(before);
    const GuiAnalysisToolsState is   = analysisToolsOf(after);
    const GuiStepKind           kind = step.kind;
    const bool expressionStep = kind == GuiStepKind::CUSTOM_EXPRESSIONS ||
                                QtRocket::Test::isGuiCustomExpressionsDialogStep(kind) ||
                                (kind == GuiStepKind::CLOSE &&
                                 before.window == QtRocket::Test::kGuiCustomExpressionsWindow);
    const bool extensionStep =
        step.settings &&
        std::ranges::any_of(step.settings->edits, QtRocket::Test::isGuiExtensionEdit);
    std::vector<std::string_view> changes;
    const auto check = [&changes](bool changed, bool allowed, std::string_view what) {
        if (changed && !allowed)
        {
            changes.push_back(what);
        }
    };
    check(before.treeSha256 != after.treeSha256, kind == GuiStepKind::APPLY_OPTIMIZATION, "tree");
    check(was.customExpressions != is.customExpressions,
          QtRocket::Test::isGuiCustomExpressionsDialogStep(kind), "customExpressions");
    check(was.customExpressionsDialog != is.customExpressionsDialog, expressionStep,
          "customExpressionsDialog");
    check(was.simulationExtensions != is.simulationExtensions, extensionStep,
          "simulationExtensions");
    check(was.landingDispersionSettings != is.landingDispersionSettings,
          kind == GuiStepKind::LANDING_DISPERSION, "landingDispersionSettings");
    check(was.cpConditions != is.cpConditions || was.figureRotation != is.figureRotation,
          kind == GuiStepKind::COMPONENT_ANALYSIS, "cpConditions");
    check(was.optimizationDialog != is.optimizationDialog, isOptimizationDialogStep(step, before),
          "optimizationDialog");
    check(before.undo != after.undo || before.redo != after.redo,
          !QtRocket::Test::isGuiAnalysisStep(kind) || kind == GuiStepKind::APPLY_OPTIMIZATION,
          "undo");
    return changes;
}

/// The steps whose record changes what the step is not for (analysisChangesNotFor()), as "step <n>
/// (<kind>) <member>".
[[nodiscard]] std::vector<std::string> analysisStepsChangingWhatTheyAreNotFor(
    const GuiScenario& scenario, const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiScenarioStep& step = scenario.steps[at];
        for (const std::string_view member :
             analysisChangesNotFor(step, reference.steps[at - 1], reference.steps[at]))
        {
            wrong.push_back(
                std::format("step {} ({}) {}", at, QtRocket::Test::guiStepName(step.kind), member));
        }
    }
    return wrong;
}

/// The kinds of @p questions by name.
[[nodiscard]] std::vector<std::string_view> analysisQuestionNames(
    std::span<const GuiQuestion> questions)
{
    std::vector<std::string_view> names;
    names.reserve(questions.size());
    for (const GuiQuestion& question : questions)
    {
        names.push_back(QtRocket::Test::guiQuestionName(question.kind));
    }
    return names;
}

/// The names of @p kinds.
[[nodiscard]] std::vector<std::string_view> analysisQuestionKindNames(
    std::span<const GuiQuestionKind> kinds)
{
    std::vector<std::string_view> names;
    names.reserve(kinds.size());
    for (const GuiQuestionKind kind : kinds)
    {
        names.push_back(QtRocket::Test::guiQuestionName(kind));
    }
    return names;
}

/// The questions the answer of @p step asks, in the order they open: the simulations tab's
/// (guiSimulationStepQuestions(), the configurators among them), the Design tab's
/// (guiDesignStepQuestions()) or the analysis tools' (guiAnalysisStepQuestions()).
[[nodiscard]] std::vector<GuiQuestionKind> analysisStepQuestions(const GuiScenarioStep& step)
{
    if (QtRocket::Test::isGuiSimulationStep(step.kind))
    {
        return QtRocket::Test::guiSimulationStepQuestions(step);
    }
    if (QtRocket::Test::isGuiAnalysisStep(step.kind))
    {
        return QtRocket::Test::guiAnalysisStepQuestions(step);
    }
    return QtRocket::Test::guiDesignStepQuestions(step);
}

/// The records whose questions are not those the answer of their step asks, in the order they
/// open (analysisStepQuestions()), as "step <n>".
[[nodiscard]] std::vector<std::string> wrongAnalysisQuestionOrders(const GuiScenario&  scenario,
                                                                   const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const std::vector<GuiQuestionKind> asked = analysisStepQuestions(scenario.steps[at]);
        if (analysisQuestionKindNames(asked) !=
            analysisQuestionNames(reference.steps[at].questions))
        {
            wrong.push_back(std::format("step {}", at));
        }
    }
    return wrong;
}

// ============================================================== the values in QtRocket's units

/// The unit of QtRocket's unit groups named @p name, the units the scenario's answers and records
/// name (the degrees and the degrees per second, "%", "mm", "cm", "m", "m/s", "s", and the
/// zero-width space of a number without unit); null for another name.
[[nodiscard]] const QtRocket::Unit* analysisUnitNamed(std::string_view name)
{
    using QtRocket::UnitGroupId;
    constexpr std::array kGroups{
        UnitGroupId::ANGLE,    UnitGroupId::ROLL,       UnitGroupId::RELATIVE, UnitGroupId::LENGTH,
        UnitGroupId::VELOCITY, UnitGroupId::SHORT_TIME, UnitGroupId::NONE};
    for (const UnitGroupId id : kGroups)
    {
        if (const QtRocket::Unit* const unit = QtRocket::unitGroup(id).getUnit(name))
        {
            return unit;
        }
    }
    return nullptr;
}

/// @p text typed in the unit @p unit, in SI units as Java's Double.toString writes it, through
/// QtRocket's unit (Unit::fromUnit(), as the tool's SimulationQuestions.parse() converts with
/// OpenRocket's); "?" for a text or a unit QtRocket does not read.
[[nodiscard]] std::string siText(std::string_view text, std::string_view unit)
{
    const QtRocket::Unit* const found = analysisUnitNamed(unit);
    const std::optional<double> value =
        QtRocket::Strings::javaParseDouble(QtRocket::Strings::trim(text));
    if (found == nullptr || !value)
    {
        return "?";
    }
    return QtRocket::Strings::javaDoubleToString(found->fromUnit(*value));
}

/// @p text as the record of a typed number in its own unit holds it (Java's Double.toString of
/// the number: "8" is "8.0").
[[nodiscard]] std::string typedText(std::string_view text)
{
    const std::optional<double> value =
        QtRocket::Strings::javaParseDouble(QtRocket::Strings::trim(text));
    return value ? QtRocket::Strings::javaDoubleToString(*value) : std::string("?");
}

/// The field @p field of the configurator's fields @p fields; nullptr for none.
[[nodiscard]] const QtRocket::Test::GuiConfiguratorFieldState* configuratorField(
    std::span<const QtRocket::Test::GuiConfiguratorFieldState> fields, std::string_view field)
{
    const auto found =
        std::ranges::find(fields, field, &QtRocket::Test::GuiConfiguratorFieldState::field);
    return found == fields.end() ? nullptr : &*found;
}

/// Whether the configurator's fields as the answer left them, @p answered, show the edit @p edit:
/// the fin set name its text, a count the integer, a number the typed one in SI units through
/// QtRocket's unit (the unit chosen, or the one the field shows).
[[nodiscard]] bool configuratorShows(
    std::span<const QtRocket::Test::GuiConfiguratorFieldState> answered,
    const QtRocket::Test::GuiConfiguratorEdit&                 edit)
{
    const QtRocket::Test::GuiConfiguratorFieldState* const field =
        configuratorField(answered, edit.field);
    if (field == nullptr)
    {
        return false;
    }
    if (edit.field == "finSetName")
    {
        return field->text == edit.text;
    }
    if (std::ranges::find(QtRocket::Test::kGuiConfiguratorCountFields, edit.field) !=
        QtRocket::Test::kGuiConfiguratorCountFields.end())
    {
        return field->value == std::string(QtRocket::Strings::trim(edit.text));
    }
    const std::string unit = edit.unit.value_or(field->unit.value_or(""));
    return field->unit == unit && field->value == siText(edit.text, unit);
}

/// The problems of the configurators' questions of the settings step @p step in @p record (one
/// per edit of the extensions that answers one, in order): the edits each answered question does
/// not show (configuratorShows()), as "step <n> configurator <k> <field>".
void addConfiguratorProblems(const GuiScenarioStep& step, const GuiStepRecord& record,
                             std::vector<std::string>& problems)
{
    std::vector<const GuiQuestion*> configurators;
    for (const GuiQuestion& question : record.questions)
    {
        if (question.kind == GuiQuestionKind::CONFIGURATOR)
        {
            configurators.push_back(&question);
        }
    }
    std::size_t at = 0;
    for (const QtRocket::Test::GuiSettingsEdit& edit :
         step.settings.value_or(QtRocket::Test::GuiSettingsAnswer{}).edits)
    {
        if (!edit.configurator)
        {
            continue;
        }
        if (at >= configurators.size())
        {
            problems.push_back(std::format("step {} configurator {} missing", step.index, at));
            return;
        }
        for (const QtRocket::Test::GuiConfiguratorEdit& field : edit.configurator->edits)
        {
            if (!configuratorShows(configurators[at]->configuratorAnswered, field))
            {
                problems.push_back(
                    std::format("step {} configurator {} {}", step.index, at, field.field));
            }
        }
        ++at;
    }
}

/// The problems of the Expression Builder's and the selectors' questions of the step @p step in
/// @p record: the builder's fields as answered are the typed name, symbol and unit; each selector
/// opened without a selected row and was answered with the row of its operator or variable,
/// Insert enabled; as "step <n> <what>".
void addBuilderProblems(const GuiScenarioStep& step, const GuiStepRecord& record,
                        std::vector<std::string>& problems)
{
    using QtRocket::Test::GuiExpressionEditKind;
    if (!step.builder || record.questions.empty())
    {
        return;
    }
    const QtRocket::Test::GuiExpressionBuilderState& built =
        record.questions.front().builderAnswered;
    const QtRocket::Test::GuiExpressionBuilderAnswer& answer = *step.builder;
    if ((answer.name && built.name != *answer.name) ||
        (answer.symbol && built.symbol != *answer.symbol) ||
        (answer.unit && built.unit != *answer.unit))
    {
        problems.push_back(std::format("step {} builder fields", step.index));
    }
    std::size_t at = 1;
    for (const QtRocket::Test::GuiExpressionEdit& edit : answer.expression)
    {
        if (edit.kind != GuiExpressionEditKind::OPERATOR &&
            edit.kind != GuiExpressionEditKind::VARIABLE)
        {
            continue;
        }
        const bool right = at < record.questions.size() &&
                           !record.questions[at].selectorShown.selected &&
                           record.questions[at].selectorAnswered.selected == edit.text &&
                           record.questions[at].selectorAnswered.insertEnabled;
        if (!right)
        {
            problems.push_back(std::format("step {} selector {}", step.index, at));
        }
        ++at;
    }
}

/// The problems of the Monte Carlo question of the step @p step in @p record: the dialog as the
/// answer left it shows its run count, seed, distributions and spreads (in the row's unit); as
/// "step <n> <what>".
void addDispersionProblems(const GuiScenarioStep& step, const GuiStepRecord& record,
                           std::vector<std::string>& problems)
{
    if (!step.landingDispersion || record.questions.empty())
    {
        return;
    }
    const QtRocket::Test::GuiLandingDispersionState& dialog =
        record.questions.front().dispersionAnswered;
    const QtRocket::Test::GuiLandingDispersionAnswer& answer = *step.landingDispersion;
    if ((answer.runs && std::to_string(dialog.runs) != *answer.runs) ||
        (answer.seed && dialog.seed != answer.seed))
    {
        problems.push_back(std::format("step {} runs or seed", step.index));
    }
    for (const QtRocket::Test::GuiMonteCarloEdit& edit : answer.edits)
    {
        const auto row   = std::ranges::find(dialog.rows, edit.parameter,
                                             &QtRocket::Test::GuiDispersionRowState::parameter);
        const bool right = row != dialog.rows.end() &&
                           (!edit.distribution || row->distribution == *edit.distribution) &&
                           (!edit.spread || row->spread == typedText(*edit.spread));
        if (!right)
        {
            problems.push_back(std::format("step {} {}", step.index, edit.parameter));
        }
    }
}

/// The problems of the component analysis' question of the step @p step in @p record: the General
/// tab as the answer left it has Worst off and each typed condition in SI units through QtRocket's
/// unit; as "step <n> <what>".
void addConditionProblems(const GuiScenarioStep& step, const GuiStepRecord& record,
                          std::vector<std::string>& problems)
{
    if (!step.componentAnalysis || record.questions.empty())
    {
        return;
    }
    const QtRocket::Test::GuiComponentAnalysisState& tab =
        record.questions.front().conditionsAnswered;
    if (tab.worst)
    {
        problems.push_back(std::format("step {} worst", step.index));
    }
    for (const QtRocket::Test::GuiConditionEdit& edit : step.componentAnalysis->edits)
    {
        if (edit.worst)
        {
            continue;
        }
        const auto field = std::ranges::find(tab.fields, edit.field,
                                             &QtRocket::Test::GuiConditionFieldState::field);
        if (field == tab.fields.end() || field->unit != edit.unit ||
            field->value != siText(edit.text, edit.unit))
        {
            problems.push_back(std::format("step {} {}", step.index, edit.field));
        }
    }
}

/// The questions that do not show what their step's answer typed (addBuilderProblems(),
/// addConfiguratorProblems(), addDispersionProblems(), addConditionProblems()).
[[nodiscard]] std::vector<std::string> questionsNotShowingTheAnswers(const GuiScenario&  scenario,
                                                                     const GuiReference& reference)
{
    std::vector<std::string> problems;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const GuiScenarioStep& step   = scenario.steps[at];
        const GuiStepRecord&   record = reference.steps[at];
        addBuilderProblems(step, record, problems);
        addConfiguratorProblems(step, record, problems);
        addDispersionProblems(step, record, problems);
        addConditionProblems(step, record, problems);
    }
    return problems;
}

/// The Monte Carlo settings the setup dialog as @p dialog shows it stores (closeDialog(): the run
/// count, the seed, and an uncertainty per row of a spread other than zero, in SI units through
/// QtRocket's unit of the row).
[[nodiscard]] GuiDispersionSettingsState settingsOfTheDialog(
    const QtRocket::Test::GuiLandingDispersionState& dialog)
{
    GuiDispersionSettingsState settings{
        .runs          = dialog.runs,
        .seed          = QtRocket::Strings::parseInt(dialog.seed.value_or("")).value_or(0),
        .uncertainties = {}};
    for (const QtRocket::Test::GuiDispersionRowState& row : dialog.rows)
    {
        if (QtRocket::Strings::javaParseDouble(row.spread) == 0.0)
        {
            continue;
        }
        settings.uncertainties.push_back({.parameter    = row.parameter,
                                          .distribution = row.distribution,
                                          .spread       = siText(row.spread, row.unit)});
    }
    return settings;
}

/// The Monte Carlo steps whose simulation's settings are not those its dialog as closed stores
/// (settingsOfTheDialog()), as "step <n>".
[[nodiscard]] std::vector<std::string> dispersionSettingsNotTheDialogs(
    const GuiScenario& scenario, const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiStepRecord& record = reference.steps[at];
        if (scenario.steps[at].kind != GuiStepKind::LANDING_DISPERSION)
        {
            continue;
        }
        const std::optional<std::size_t> row = selectedSimulationOf(reference.steps[at - 1]);
        const AnalysisDispersions settings   = analysisToolsOf(record).landingDispersionSettings;
        const bool                right =
            row && *row < settings.size() && !record.questions.empty() &&
            settings[*row] == settingsOfTheDialog(record.questions.front().dispersionAnswered);
        if (!right)
        {
            wrong.push_back(std::format("step {}", at));
        }
    }
    return wrong;
}

// ============================================================================= the tool's fixes

/// The keys a fix's text names: its list "[a, b, c]", separated by blanks.
[[nodiscard]] std::string analysisFixKeysOf(const std::string& fix)
{
    const std::size_t open  = fix.find('[');
    const std::size_t close = fix.find(']', open);
    if (open == std::string::npos || close == std::string::npos)
    {
        return "(no list)";
    }
    std::string keys = fix.substr(open + 1, close - open - 1);
    std::ranges::replace(keys, ',', ' ');
    std::string single;
    for (const std::string& key : QtRocket::Strings::split(keys, ' '))
    {
        if (!key.empty())
        {
            single += (single.empty() ? "" : " ") + key;
        }
    }
    return single;
}

/// The fixes the reference lists, as "<step> bug <n>" once per fix ("loaded" for the load's).
[[nodiscard]] std::vector<std::string> analysisRecordedToolFixes(const GuiReference& reference)
{
    std::vector<std::string> fixes;
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const QtRocket::Test::GuiRecordedToolFix& fix : record.toolFixes)
        {
            fixes.push_back(std::format("{} bug {}", record.index, fix.bug));
        }
    }
    for (const QtRocket::Test::GuiRecordedToolFix& fix : reference.loadedToolFixes)
    {
        fixes.push_back(std::format("loaded bug {}", fix.bug));
    }
    std::ranges::sort(fixes);
    return fixes;
}

/// The fixes kGuiAnalysisToolsToolFixes lists for the scenario, as analysisRecordedToolFixes().
[[nodiscard]] std::vector<std::string> listedAnalysisToolFixes()
{
    std::vector<std::string> fixes;
    for (const QtRocket::Test::GuiAnalysisToolsToolFix& fix :
         QtRocket::Test::kGuiAnalysisToolsToolFixes)
    {
        if (fix.scenario != kGuiAnalysisToolsScenario)
        {
            continue;
        }
        fixes.insert(
            fixes.end(), fix.times,
            std::format("{} bug {}", fix.loaded ? std::string("loaded") : std::to_string(fix.step),
                        fix.bug));
    }
    std::ranges::sort(fixes);
    return fixes;
}

/// The keys kGuiAnalysisToolsToolFixes lists for the fix of bug 126 of the open step (or the load
/// of the save, @p loaded).
[[nodiscard]] std::string_view listedBug126Keys(bool loaded)
{
    for (const QtRocket::Test::GuiAnalysisToolsToolFix& fix :
         QtRocket::Test::kGuiAnalysisToolsToolFixes)
    {
        if (fix.scenario == kGuiAnalysisToolsScenario && fix.bug == 126 && fix.loaded == loaded)
        {
            return fix.keys;
        }
    }
    return "(none)";
}

/// The keys of @p file's document preferences of the types integer and double (those OpenRocket's
/// loader drops: bug 126), in the file's order, separated by blanks.
[[nodiscard]] std::string analysisNumberPreferencesOf(const std::filesystem::path& file)
{
    pugi::xml_document           document;
    const std::vector<std::byte> bytes = analysisFileBytes(file);
    if (!document.load_buffer(bytes.data(), bytes.size()))
    {
        ADD_FAILURE() << "cannot read " << QtRocket::pathToUtf8(file);
        return {};
    }
    std::string keys;
    for (const pugi::xml_node pref :
         document.child("openrocket").child("docprefs").children("pref"))
    {
        const std::string_view type = pref.attribute("type").as_string();
        if (type == "integer" || type == "double")
        {
            keys += std::format("{}{}", keys.empty() ? "" : " ", pref.attribute("key").as_string());
        }
    }
    return keys;
}

/// The keys the fixes of bug 126 of @p fixes name, one text per fix.
[[nodiscard]] std::vector<std::string> bug126Keys(
    std::span<const QtRocket::Test::GuiRecordedToolFix> fixes)
{
    std::vector<std::string> keys;
    for (const QtRocket::Test::GuiRecordedToolFix& fix : fixes)
    {
        if (fix.bug == 126)
        {
            keys.push_back(analysisFixKeysOf(fix.fix));
        }
    }
    return keys;
}

/// The steps whose number of fixes of bug 136 is not their number of edits of the extensions (the
/// tool tells the simulation of each), as "step <n>: <fixes> fixes, <edits> edits".
[[nodiscard]] std::vector<std::string> extensionFixesNotOnePerEdit(const GuiScenario&  scenario,
                                                                   const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const auto fixes = std::ranges::count(reference.steps[at].toolFixes, 136,
                                              &QtRocket::Test::GuiRecordedToolFix::bug);
        const auto edits = std::ranges::count_if(
            scenario.steps[at].settings.value_or(QtRocket::Test::GuiSettingsAnswer{}).edits,
            QtRocket::Test::isGuiExtensionEdit);
        if (fixes != edits)
        {
            wrong.push_back(std::format("step {}: {} fixes, {} edits", at, fixes, edits));
        }
    }
    return wrong;
}

/// The steps whose change of the custom expressions made the saved design modified (where the
/// fix of bug 151 shows), and those whose record lists the fix, as "change <n>" and "fix <n>".
[[nodiscard]] std::vector<std::string> bug151Places(const GuiReference& reference)
{
    std::vector<std::string> places;
    for (std::size_t at = 1; at < reference.steps.size(); ++at)
    {
        const GuiStepRecord& before = reference.steps[at - 1];
        const GuiStepRecord& after  = reference.steps[at];
        if (before.saved && !after.saved &&
            analysisToolsOf(before).customExpressions != analysisToolsOf(after).customExpressions)
        {
            places.push_back(std::format("change {}", at));
        }
        if (std::ranges::count(after.toolFixes, 151, &QtRocket::Test::GuiRecordedToolFix::bug) > 0)
        {
            places.push_back(std::format("fix {}", at));
        }
    }
    return places;
}

/// The decal images of @p reference's archive ("decals/<name>") whose SHA-256 is not that of
/// their copy next to rocket.ork or that of the fixture of tests/data/decals of their name, as
/// "<entry> <what>".
[[nodiscard]] std::vector<std::string> analysisDecalsNotTheirFiles(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const auto& [entry, sha256] : reference.archiveSha256)
    {
        if (!entry.starts_with("decals/"))
        {
            continue;
        }
        const std::filesystem::path name = QtRocket::pathFromUtf8(entry).filename();
        if (analysisFileSha256(analysisScenarioDir() / "decals" / name) != sha256)
        {
            wrong.push_back(entry + " differs from its copy");
        }
        if (analysisFileSha256(QtRocket::Test::testDataDir() / "decals" / name) != sha256)
        {
            wrong.push_back(entry + " differs from the fixture");
        }
    }
    return wrong;
}

/// The entries of @p reference's archive that state.json gives a SHA-256 of.
[[nodiscard]] std::set<std::string> analysisDigestedEntries(const GuiReference& reference)
{
    std::set<std::string> digested;
    for (const auto& [entry, sha256] : reference.archiveSha256)
    {
        digested.insert(entry);
    }
    return digested;
}

/// The optimization dialog's parameters (the items of "Optimized value:") the scenario chooses,
/// and the one each run (Start) of the reference optimized, as "chosen <item>" and "run <item>".
[[nodiscard]] std::vector<std::string> optimizedParameters(const GuiScenario&  scenario,
                                                           const GuiReference& reference)
{
    std::vector<std::string> parameters;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        for (const QtRocket::Test::GuiOptimizationEdit& edit : scenario.steps[at].optimizationEdits)
        {
            if (edit.kind == QtRocket::Test::GuiOptimizationEditKind::PARAMETER)
            {
                parameters.push_back("chosen " + edit.item);
            }
        }
        const std::optional<QtRocket::Test::GuiOptimizationDialogState> dialog =
            analysisToolsOf(reference.steps[at]).optimizationDialog;
        if (scenario.steps[at].kind == GuiStepKind::START_OPTIMIZATION && dialog)
        {
            parameters.push_back("run " + dialog->parameter);
        }
    }
    return parameters;
}

/// The components whose modifiers the scenario's optimization chooses, by their tree's names as
/// the dialog's rows show them ("Nose Cone: Length"), with their paths.
[[nodiscard]] std::vector<std::pair<std::string, GuiComponentPath>> optimizedComponents(
    const GuiScenario& scenario)
{
    std::vector<std::pair<std::string, GuiComponentPath>> components;
    for (const GuiScenarioStep& step : scenario.steps)
    {
        for (const QtRocket::Test::GuiOptimizationEdit& edit : step.optimizationEdits)
        {
            if (edit.kind == QtRocket::Test::GuiOptimizationEditKind::ADD_MODIFIER &&
                !edit.component.empty())
            {
                components.emplace_back(
                    std::format("{}: {}", edit.component.back().name, edit.modifier),
                    edit.component);
            }
        }
    }
    return components;
}

/// The digests of @p reference's archive but the document's: the decal images and the thrust
/// curves.
[[nodiscard]] AnalysisValues archiveWithoutDocument(const GuiReference& reference)
{
    AnalysisValues entries = reference.archiveSha256;
    entries.erase("rocket.ork");
    return entries;
}

/// The records whose custom expressions dialog does not show the expressions
/// (dialogShowsTheExpressions()), and "none open" when no record has the dialog open.
[[nodiscard]] std::vector<std::string> recordsWithAWrongExpressionsDialog(
    const GuiReference& reference)
{
    std::vector<std::string> wrong;
    bool                     open = false;
    for (const GuiStepRecord& record : reference.steps)
    {
        open = open || analysisToolsOf(record).customExpressionsDialog.has_value();
        if (!dialogShowsTheExpressions(analysisToolsOf(record)))
        {
            wrong.push_back(std::format("step {}", record.index));
        }
    }
    if (!open)
    {
        wrong.emplace_back("none open");
    }
    return wrong;
}

/// The number of simulations of @p tools with extensions and with Monte Carlo settings.
[[nodiscard]] std::pair<std::size_t, std::size_t> simulationsWithAnalyses(
    const GuiAnalysisToolsState& tools)
{
    std::pair<std::size_t, std::size_t> counts{0, 0};
    for (const std::vector<GuiExtensionState>& extensions : tools.simulationExtensions)
    {
        if (!extensions.empty())
        {
            ++counts.first;
        }
    }
    for (const std::optional<GuiDispersionSettingsState>& settings :
         tools.landingDispersionSettings)
    {
        if (settings)
        {
            ++counts.second;
        }
    }
    return counts;
}

// ================================================================================== the files

TEST(AnalysisToolsReferenceGolden, TheScenarioIsWellFormed)
{
    const Result<GuiScenario> loaded = loadAnalysisScenario();
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_EQ(loaded->schemaVersion, 6);
    EXPECT_FALSE(loaded->title.empty());
    ASSERT_FALSE(loaded->steps.empty());
    EXPECT_EQ(loaded->steps.front().kind, GuiStepKind::OPEN);
    EXPECT_TRUE(std::filesystem::is_regular_file(analysisOpenedFile(*loaded)));
    // It ends with the save: the file chooser of Save as, after the design information dialog.
    EXPECT_EQ(loaded->steps.back().kind, GuiStepKind::CHOOSE_FILE);
    // No file chooser: no import, the design it opens holds its decal images.
    EXPECT_EQ(QtRocket::Test::guiScenarioAnswerFiles(*loaded), std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, TheScenarioCoversThePlansList)
{
    // Plan 14.6 "Interop", U-M7-7: the custom expressions (the builder, its selectors, Edit, Up,
    // Down, Delete), the extension menu with the configurators, Copy and Delete, the Monte Carlo
    // settings closed without a run, the component analysis' conditions, an optimizer stability run
    // with Apply, and Save as. Every item is driven (kAnalysisItems).
    EXPECT_EQ(uncoveredAnalysisItems(coveredAnalysisKinds(analysisScenario(), analysisReference())),
              std::vector<std::string_view>{});
}

TEST(AnalysisToolsReferenceGolden, TheReaderRefusesWhatTheScenarioLeavesOut)
{
    // What the tool cannot record or the scenario leaves out (no step of the scenario does it, and
    // the reader refuses it as the tool does): kAnalysisLeftOut.
    EXPECT_EQ(acceptedAnalysisSteps(kAnalysisLeftOut), std::vector<std::string_view>{});
}

TEST(AnalysisToolsReferenceGolden, TheReferenceIsTheRecordOfThisScenario)
{
    const Result<GuiScenario>  loaded    = loadAnalysisScenario();
    const Result<GuiReference> reference = loadAnalysisReferenceOf(kGuiAnalysisToolsScenario);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    EXPECT_EQ(reference->schemaVersion, 6);
    EXPECT_EQ(reference->scenarioFile, "scenario.json");
    EXPECT_EQ(reference->scenarioSha256,
              analysisFileSha256(analysisScenarioDir() / "scenario.json"))
        << "scenario.json changed after the reference was made: run "
           "tools/openrocket-gui-reference/generate.sh analysis-tools";
    EXPECT_EQ(reference->scenarioTitle, loaded->title);
    EXPECT_EQ(reference->scenarioSteps, loaded->steps.size());
    EXPECT_EQ(analysisRecordNames(*reference), analysisStepNames(*loaded));
    ASSERT_FALSE(loaded->steps.empty());
    EXPECT_EQ(reference->inputFile, loaded->steps.front().file);
    EXPECT_EQ(reference->inputSha256, analysisFileSha256(analysisOpenedFile(*loaded)))
        << "the scenario's design file changed after the reference was made";
}

TEST(AnalysisToolsReferenceGolden, TheInputIsTheSaveOfTheDesignView3DReference)
{
    // generate.sh runs the scenario after design-view-3d, whose save it opens: the input is the
    // document of that reference's archive, byte for byte, with the same motors and decal images.
    const GuiReference         reference = analysisReference();
    const Result<GuiReference> input =
        loadAnalysisReferenceOf(QtRocket::Test::kGuiDesignView3DScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    EXPECT_EQ(reference.inputFile, "tests/data/goldens/gui/design-view-3d/rocket.ork");
    const auto document = input->archiveSha256.find("rocket.ork");
    ASSERT_NE(document, input->archiveSha256.end());
    EXPECT_EQ(reference.inputSha256, document->second);
    // The archive's entries but the document: the decal images and the thrust curves.
    EXPECT_EQ(archiveWithoutDocument(reference), archiveWithoutDocument(*input));
}

TEST(AnalysisToolsReferenceGolden, TheReferenceComesFromTheOpenRocketOfTheGoldens)
{
    const GuiReference         reference = analysisReference();
    const Result<GuiReference> input =
        loadAnalysisReferenceOf(QtRocket::Test::kGuiDesignView3DScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    const auto manifest = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    EXPECT_EQ(reference.openRocketCommit, manifest->openrocketCommit);
    EXPECT_EQ(reference.openRocketVersion, manifest->openrocketVersion);
    EXPECT_EQ(reference.presetDatabaseCommit, input->presetDatabaseCommit);
    EXPECT_FALSE(reference.dirty);
    EXPECT_TRUE(reference.javaVersion.starts_with("17."));
    EXPECT_EQ(reference.startup.motorSets, input->startup.motorSets);
    EXPECT_EQ(reference.startup.motors, input->startup.motors);
    EXPECT_EQ(reference.startup.presets, input->startup.presets);
}

TEST(AnalysisToolsReferenceGolden, TheArchiveHoldsTheDesignItsDecalImagesAndItsThrustCurves)
{
    const GuiReference reference = analysisReference();
    EXPECT_EQ(reference.referenceFile, "rocket.ork");
    EXPECT_EQ(reference.savedAs, "rocket.ork");
    EXPECT_EQ(
        analysisDigestedEntries(reference),
        std::set<std::string>(reference.archiveEntries.begin(), reference.archiveEntries.end()));
    ASSERT_EQ(reference.archiveEntries.size(), 5U);
    EXPECT_EQ(reference.archiveEntries[0], "rocket.ork");
    EXPECT_EQ(reference.archiveEntries[1], "decals/pattern.gif");
    EXPECT_EQ(reference.archiveEntries[2], "decals/small.png");
    EXPECT_TRUE(reference.archiveEntries[3].starts_with("thrustcurves/"));
    EXPECT_TRUE(reference.archiveEntries[4].starts_with("thrustcurves/"));
    const auto document = reference.archiveSha256.find("rocket.ork");
    ASSERT_NE(document, reference.archiveSha256.end());
    EXPECT_EQ(document->second, analysisFileSha256(analysisSavedFile()));
    // The decal images are byte for byte the copies next to rocket.ork (which its loaders read) and
    // the fixtures of tests/data/decals the design-tab-edits scenario chose.
    EXPECT_EQ(analysisDecalsNotTheirFiles(reference), std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, EveryRecordHoldsItsTreeAndTheAnalysisTools)
{
    const GuiReference reference = analysisReference();
    ASSERT_FALSE(reference.steps.empty());
    EXPECT_TRUE(reference.steps.front().saved);
    EXPECT_TRUE(reference.steps.back().saved);
    EXPECT_EQ(recordsWithoutTreeOrTools(reference), std::vector<std::string>{});
}

// ================================================================================ the steps

TEST(AnalysisToolsReferenceGolden, EveryStepOfTheAnalysisToolsChangesWhatItIsFor)
{
    // A step that changes nothing would also pass a GUI that does nothing (the tool refuses such a
    // scenario); this guards the committed record: the custom expressions as the builder's answer
    // left them (a cancelled builder nothing), the selected simulation's extensions and Monte Carlo
    // settings, the design view's conditions, the optimization dialog, the design by Apply.
    EXPECT_EQ(wrongAnalysisSteps(analysisScenario(), analysisReference()),
              std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, NoStepChangesWhatItIsNotFor)
{
    // Together with EveryStepOfTheAnalysisToolsChangesWhatItIsFor this guards every record of the
    // analysis tools' members, the tree and the undo history against the one before it.
    EXPECT_EQ(analysisStepsChangingWhatTheyAreNotFor(analysisScenario(), analysisReference()),
              std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, TheCustomExpressionsDialogShowsTheExpressions)
{
    // Every record with the dialog open: a row per expression, in the document's order (Up hidden
    // on the first row, Down on the last).
    EXPECT_EQ(recordsWithAWrongExpressionsDialog(analysisReference()), std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, EveryQuestionBelongsToItsStep)
{
    EXPECT_EQ(wrongAnalysisQuestionOrders(analysisScenario(), analysisReference()),
              std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, TheQuestionsShowWhatTheAnswersTyped)
{
    // The builder's fields and the selectors' rows, the configurators' fields, the Monte Carlo
    // dialog's run count, seed and table, the General tab's conditions; a number typed in a unit
    // is recorded in SI units as QtRocket's unit converts it (the records' values are values
    // QtRocket stores in the same text).
    EXPECT_EQ(questionsNotShowingTheAnswers(analysisScenario(), analysisReference()),
              std::vector<std::string>{});
}

TEST(AnalysisToolsReferenceGolden, TheMonteCarloSettingsAreTheDialogsAsClosed)
{
    // Close stores the dialog's settings (a spread of zero leaves its parameter out), in SI units
    // as QtRocket's units convert the rows' spreads; the second visit opens with the first one's
    // settings, its seed shown.
    const GuiScenario  scenario  = analysisScenario();
    const GuiReference reference = analysisReference();
    EXPECT_EQ(dispersionSettingsNotTheDialogs(scenario, reference), std::vector<std::string>{});
    ASSERT_GT(reference.steps.size(), 19U);
    ASSERT_FALSE(reference.steps[18].questions.empty());
    ASSERT_FALSE(reference.steps[19].questions.empty());
    EXPECT_FALSE(reference.steps[18].questions.front().dispersionShown.seed.has_value());
    EXPECT_EQ(reference.steps[19].questions.front().dispersionShown,
              reference.steps[18].questions.front().dispersionAnswered);
}

TEST(AnalysisToolsReferenceGolden, TheOptimizationSeeksAStability)
{
    // Plan 14.6: no optimization with a flight goal in the records (its flights are not
    // reproducible across the programs): the scenario's one run seeks the stability, whose
    // evaluations fly nothing.
    EXPECT_EQ(optimizedParameters(analysisScenario(), analysisReference()),
              (std::vector<std::string>{"chosen Stability (cal)", "run Stability (cal)"}));
}

// ======================================================================== the input and the save

TEST(AnalysisToolsReferenceGolden, TheOpenStepGivesQtRocketsLoadOfTheInput)
{
    // The exit test opens the input through QtRocket's GUI: its tree, simulations, materials,
    // custom expressions (none), extensions (none) and Monte Carlo settings (none) are those
    // OpenRocket's open step recorded, and its 3D document preferences those of the design-view-3d
    // reference's load, the level of detail kept (the tool's fix of bug 126 in File > Open).
    const GuiScenario  scenario  = analysisScenario();
    const GuiReference reference = analysisReference();
    ASSERT_FALSE(reference.steps.empty());
    const GuiStepRecord& open = reference.steps.front();
    ASSERT_TRUE(open.tree.has_value());
    const Result<GuiReference> input =
        loadAnalysisReferenceOf(QtRocket::Test::kGuiDesignView3DScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    AnalysisLoad load(analysisOpenedFile(scenario));
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::warningLines(load.loaded->warnings), "");
    EXPECT_EQ(load.tree(), open.tree.value_or(std::vector<std::string>{}));
    EXPECT_EQ(load.simulations(), open.simulations);
    EXPECT_EQ(load.documentMaterials(), analysisDesignTabOf(open).documentMaterials);
    EXPECT_EQ(load.background2D(), analysisDesignTabOf(open).documentBackground);
    const GuiAnalysisToolsState tools = analysisToolsOf(open);
    EXPECT_EQ(load.customExpressions(), tools.customExpressions);
    EXPECT_EQ(load.extensions(), tools.simulationExtensions);
    EXPECT_EQ(load.dispersions(), tools.landingDispersionSettings);
    EXPECT_EQ(load.documentPreferences(), input->loadedDocumentPreferences);
    EXPECT_EQ(load.documentPreferences().size(),
              QtRocket::Test::kGuiDesignView3DDocumentKeys.size());
}

TEST(AnalysisToolsReferenceGolden, TheSavedDesignLoadsWithoutWarnings)
{
    AnalysisLoad load(analysisSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::warningLines(load.loaded->warnings), "");
}

TEST(AnalysisToolsReferenceGolden, TheSavedDesignLoadsIntoOpenRocketsState)
{
    // designFileState() with the document preferences: the count of the custom expressions, the
    // extensions with their configurations, the Monte Carlo settings ("dispersion:"), and the
    // document preferences ("docprefs=13", the level of detail through the tool's fix of bug 126).
    const GuiReference             reference = analysisReference();
    GuiReferenceEnvironment        environment(GuiReferenceEnvironment::Databases::BUNDLED);
    const std::vector<std::string> state =
        QtRocket::Test::designFileState(environment.get(), analysisSavedFile(),
                                        QtRocket::Test::StateDetail::WITH_DOCUMENT_PREFERENCES);
    const std::vector<std::string_view> expected(reference.loadedLines.begin(),
                                                 reference.loadedLines.end());
    EXPECT_EQ(QtRocket::Test::firstDifference(expected, state), "");
    EXPECT_FALSE(std::ranges::any_of(
        reference.loadedLines, [](const std::string& line) { return line.starts_with("W "); }));
}

TEST(AnalysisToolsReferenceGolden, TheSavedDesignHasOpenRocketsMassesAndLength)
{
    const GuiReference reference = analysisReference();
    AnalysisLoad       load(analysisSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const std::vector<std::string_view> expected(reference.loadedNumbers.begin(),
                                                 reference.loadedNumbers.end());
    EXPECT_EQ(QtRocket::Test::wrongNumbers(
                  expected, QtRocket::Test::massAndLength(load.loaded->document->getRocket())),
              "");
}

TEST(AnalysisToolsReferenceGolden, TheReloadIsTheSavedRocket)
{
    // kGuiAnalysisToolsReloadChanges: none (the lengths Apply optimization gave are saved and
    // loaded as they are).
    const GuiReference reference = analysisReference();
    ASSERT_FALSE(reference.steps.empty());
    ASSERT_TRUE(reference.steps.back().tree.has_value());
    EXPECT_TRUE(QtRocket::Test::guiReloadChanges(kGuiAnalysisToolsScenario).empty());
    AnalysisLoad load(analysisSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    std::string                    problems;
    const std::vector<std::string> reloaded = QtRocket::Test::guiReloadedTree(
        reference.steps.back().tree.value_or(std::vector<std::string>{}),
        QtRocket::Test::guiReloadChanges(kGuiAnalysisToolsScenario), problems);
    EXPECT_EQ(problems, "");
    EXPECT_EQ(load.tree(), reloaded);
}

TEST(AnalysisToolsReferenceGolden, TheReloadHasTheAnalysisToolsOfTheLastRecord)
{
    // The simulations, the custom expressions, every simulation's extensions (QtRocket's saver
    // writes their numbers in the record's text: the Double 250.0, the Integer 20) and Monte Carlo
    // settings, and the eleven 3D document preferences of the last record, in QtRocket's load as in
    // the load the reference recorded (with the tool's fix of bug 126).
    const GuiReference reference = analysisReference();
    ASSERT_FALSE(reference.steps.empty());
    AnalysisLoad load(analysisSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const GuiStepRecord&        last  = reference.steps.back();
    const GuiAnalysisToolsState tools = analysisToolsOf(last);
    EXPECT_EQ(load.simulations(), last.simulations);
    EXPECT_EQ(load.customExpressions(), tools.customExpressions);
    EXPECT_EQ(load.extensions(), tools.simulationExtensions);
    EXPECT_EQ(load.dispersions(), tools.landingDispersionSettings);
    EXPECT_EQ(load.background2D(), analysisDesignTabOf(last).documentBackground);
    EXPECT_EQ(load.documentPreferences(), reference.loadedDocumentPreferences);
    EXPECT_EQ(reference.loadedDocumentPreferences.size(),
              QtRocket::Test::kGuiDesignView3DDocumentKeys.size());
    // What the save holds: two custom expressions, the extensions of two simulations, the Monte
    // Carlo settings of one.
    EXPECT_EQ(tools.customExpressions.size(), 2U);
    EXPECT_EQ(simulationsWithAnalyses(tools), (std::pair<std::size_t, std::size_t>{2, 1}));
}

/// The chosen modifiers whose row's Current in the optimization dialog of @p record is not the
/// length @p load gives its component, in the row's unit through QtRocket's unit, as "<row>
/// <parameter>".
[[nodiscard]] std::vector<std::string> optimumsNotTheLoadedLengths(const GuiScenario&   scenario,
                                                                   const GuiStepRecord& record,
                                                                   const AnalysisLoad&  load)
{
    std::vector<std::string>                                        wrong;
    const std::optional<QtRocket::Test::GuiOptimizationDialogState> dialog =
        analysisToolsOf(record).optimizationDialog;
    const auto components = optimizedComponents(scenario);
    if (!dialog || dialog->modifiers.size() != components.size())
    {
        return {"no dialog of the chosen modifiers"};
    }
    for (std::size_t at = 0; at < components.size(); ++at)
    {
        const QtRocket::Test::GuiOptimizationModifierState& row  = dialog->modifiers[at];
        const QtRocket::Unit* const                         unit = analysisUnitNamed(row.unit);
        const bool right = row.parameter == components[at].first && unit != nullptr &&
                           QtRocket::Strings::javaDoubleToString(
                               unit->toUnit(load.lengthOf(components[at].second))) == row.current;
        if (!right)
        {
            wrong.push_back(std::format("{} {}", at, row.parameter));
        }
    }
    return wrong;
}

TEST(AnalysisToolsReferenceGolden, TheAppliedDesignHasTheOptimumsLengths)
{
    // Apply optimization gave the design the working copy's optimum: the lengths the dialog's
    // Current showed after the run (in cm) are those QtRocket loads from the save (in m).
    const GuiScenario  scenario  = analysisScenario();
    const GuiReference reference = analysisReference();
    const auto         start =
        std::ranges::find(scenario.steps, GuiStepKind::START_OPTIMIZATION, &GuiScenarioStep::kind);
    ASSERT_NE(start, scenario.steps.end());
    ASSERT_LT(start->index, reference.steps.size());
    AnalysisLoad load(analysisSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(optimumsNotTheLoadedLengths(scenario, reference.steps[start->index], load),
              std::vector<std::string>{});
    EXPECT_EQ(optimizedComponents(scenario).size(), 2U);
}

// ============================================================================= the tool's fixes

TEST(AnalysisToolsReferenceGolden, TheToolsFixesAreThoseTheListNames)
{
    // The records are OpenRocket's with QtRocket's fixes of bugs 126 (File > Open and the reload),
    // 151 (a change of the custom expressions), 136 (each edit of the extensions) and 6 (Apply
    // optimization): kGuiAnalysisToolsToolFixes names every place where one shows.
    EXPECT_EQ(analysisRecordedToolFixes(analysisReference()), listedAnalysisToolFixes());
}

TEST(AnalysisToolsReferenceGolden, TheFixesOfBug126NameTheNumberPreferences)
{
    // OpenRocket's loader drops the document preferences of the types integer and double: the
    // fixes of File > Open and of the reload name those of the input and of the save, the level of
    // detail.
    const GuiScenario  scenario  = analysisScenario();
    const GuiReference reference = analysisReference();
    ASSERT_FALSE(reference.steps.empty());
    const std::string input = analysisNumberPreferencesOf(analysisOpenedFile(scenario));
    const std::string saved = analysisNumberPreferencesOf(analysisSavedFile());
    EXPECT_EQ(input, DocumentPreferences::kPref3DRenderQuality);
    EXPECT_EQ(saved, DocumentPreferences::kPref3DRenderQuality);
    EXPECT_EQ(bug126Keys(reference.steps.front().toolFixes), std::vector<std::string>{input});
    EXPECT_EQ(bug126Keys(reference.loadedToolFixes), std::vector<std::string>{saved});
    EXPECT_EQ(listedBug126Keys(false), input);
    EXPECT_EQ(listedBug126Keys(true), saved);
}

TEST(AnalysisToolsReferenceGolden, TheFixOfBug151IsWhereTheDesignBecameModified)
{
    // The first change of the custom expressions made the saved design modified (as QtRocket's
    // OpenRocketDocument::setCustomExpressions() does), and only that record lists the fix.
    EXPECT_EQ(bug151Places(analysisReference()), (std::vector<std::string>{"change 2", "fix 2"}));
}

/// The default ignitions of the motor mounts of @p tree (describeRocket()'s lines), as their
/// lines' " ign=" fields, in the tree's order.
[[nodiscard]] std::vector<std::string> defaultIgnitionsOf(std::span<const std::string> tree)
{
    std::vector<std::string> ignitions;
    for (const std::string& line : tree)
    {
        const std::size_t at = line.find(" ign=");
        if (at != std::string::npos)
        {
            ignitions.push_back(line.substr(at, line.find(' ', at + 1) - at));
        }
    }
    return ignitions;
}

TEST(AnalysisToolsReferenceGolden, TheFixOfBug6KeepsTheDefaultIgnitionsAtApply)
{
    // OpenRocket's Apply optimization moves the components of a copy of the working copy's rocket
    // into the design, and its copy gives every motor mount a new default ignition (AUTOMATIC
    // without delay): the tool gives the inner tube back its "Launch + 1 s", as QtRocket's copy of
    // the design (OpenRocketDocument::copy(), Rocket::copyRocketWithOriginalId()) keeps it.
    const GuiScenario  scenario  = analysisScenario();
    const GuiReference reference = analysisReference();
    const auto         apply =
        std::ranges::find(scenario.steps, GuiStepKind::APPLY_OPTIMIZATION, &GuiScenarioStep::kind);
    ASSERT_NE(apply, scenario.steps.end());
    ASSERT_LT(apply->index, reference.steps.size());
    const GuiStepRecord&           before = reference.steps[apply->index - 1];
    const GuiStepRecord&           after  = reference.steps[apply->index];
    const std::vector<std::string> kept =
        defaultIgnitionsOf(before.tree.value_or(std::vector<std::string>{}));
    EXPECT_EQ(defaultIgnitionsOf(after.tree.value_or(std::vector<std::string>{})), kept);
    // The body tube's (no motor mount in use) and the inner tube's.
    EXPECT_EQ(kept, (std::vector<std::string>{" ign=AUTOMATIC:0.0:false", " ign=LAUNCH:1.0:true"}));
    EXPECT_EQ(std::ranges::count(after.toolFixes, 6, &QtRocket::Test::GuiRecordedToolFix::bug), 1);
    // QtRocket's copy of the input keeps the mounts' default ignitions.
    AnalysisLoad load(analysisOpenedFile(scenario));
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const std::unique_ptr<QtRocket::Rocket> copy =
        load.loaded->document->getRocket().copyRocketWithOriginalId();
    EXPECT_EQ(defaultIgnitionsOf(QtRocket::Test::describeRocket(
                  *copy, load.environment.get().preferences(), std::set<QtRocket::Uuid>{})),
              kept);
}

TEST(AnalysisToolsReferenceGolden, TheFixesOfBug136AreOnePerEditOfTheExtensions)
{
    EXPECT_EQ(extensionFixesNotOnePerEdit(analysisScenario(), analysisReference()),
              std::vector<std::string>{});
}

// ================================================================================= the reader

/// The step @p at of @p scenario; a test failure and an empty step when it has none.
[[nodiscard]] GuiScenarioStep analysisStepAt(const Result<GuiScenario>& scenario, std::size_t at)
{
    if (!scenario || at >= scenario->steps.size())
    {
        ADD_FAILURE() << "no step " << at;
        return {};
    }
    return scenario->steps[at];
}

TEST(GuiScenarioReaderV6, ReadsTheStepsOfTheAnalysisTools)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(scenarioV6(
        R"j({"step": "customExpressions"},
           {"step": "newExpression", "answer": {"name": "n", "symbol": "s_x", "unit": "m",
            "expression": [{"variable": "h"}, {"operator": "*"}, {"type": "2"}], "button": "ok"}},
           {"step": "editExpression", "row": 0, "answer": {"expression": [{"text": "3*h"}],
            "button": "cancel"}},
           {"step": "moveExpression", "row": 1, "direction": "up"},
           {"step": "deleteExpression", "row": 0},
           {"step": "close"},
           {"step": "tab", "tab": "simulations"},
           {"step": "landingDispersion", "answer": {"runs": "100", "seed": "-5",
            "edits": [{"parameter": "thrust", "distribution": "lognormal"},
                      {"parameter": "cgaxial", "spread": "0"}], "button": "close"}},
           {"step": "componentAnalysis", "answer": {"edits": [{"worst": false},
            {"field": "Theta", "text": "45", "unit": "\u00b0"}], "button": "close"}},
           {"step": "rocketOptimization"},
           {"step": "optimizationSetup", "edits": [
             {"addModifier": {"component": ["Sustainer", "Nose Cone"], "modifier": "Length"}},
             {"range": {"row": 0, "column": "max", "text": "20"}},
             {"simulation": "Simulation 1"}, {"parameter": "Stability (cal)"}, {"goal": "seek"},
             {"seek": {"text": "2.5", "unit": "cal"}},
             {"minimumStability": {"checked": false}},
             {"maximumStability": {"text": "4", "unit": "cal"}}]},
           {"step": "startOptimization"},
           {"step": "applyOptimization"},
           {"step": "close"})j"));
    ASSERT_TRUE(parsed.has_value()) << parsed.error().toString();
    EXPECT_EQ(parsed->schemaVersion, 6);
    const GuiScenarioStep built = analysisStepAt(parsed, 2);
    ASSERT_TRUE(built.builder.has_value());
    const QtRocket::Test::GuiExpressionBuilderAnswer builder =
        built.builder.value_or(QtRocket::Test::GuiExpressionBuilderAnswer{});
    EXPECT_EQ(builder.symbol, "s_x");
    ASSERT_EQ(builder.expression.size(), 3U);
    EXPECT_EQ(builder.expression[0].kind, QtRocket::Test::GuiExpressionEditKind::VARIABLE);
    EXPECT_EQ(builder.expression[1].text, "*");
    EXPECT_EQ(builder.expression[2].kind, QtRocket::Test::GuiExpressionEditKind::TYPE);
    EXPECT_EQ(analysisQuestionKindNames(QtRocket::Test::guiAnalysisStepQuestions(built)),
              (std::vector<std::string_view>{"expressionBuilder", "variableSelector",
                                             "operatorSelector"}));
    EXPECT_EQ(analysisStepAt(parsed, 4).direction, "up");
    EXPECT_EQ(analysisStepAt(parsed, 4).row, 1);
    const GuiScenarioStep dispersion = analysisStepAt(parsed, 8);
    ASSERT_TRUE(dispersion.landingDispersion.has_value());
    EXPECT_EQ(dispersion.landingDispersion.value_or(QtRocket::Test::GuiLandingDispersionAnswer{})
                  .edits.size(),
              2U);
    EXPECT_EQ(analysisQuestionKindNames(QtRocket::Test::guiAnalysisStepQuestions(dispersion)),
              std::vector<std::string_view>{"landingDispersion"});
    const GuiScenarioStep conditions = analysisStepAt(parsed, 9);
    ASSERT_TRUE(conditions.componentAnalysis.has_value());
    EXPECT_EQ(conditions.componentAnalysis.value_or(QtRocket::Test::GuiComponentAnalysisAnswer{})
                  .edits[1]
                  .unit,
              "\u00b0");
    const std::vector<QtRocket::Test::GuiOptimizationEdit> edits =
        analysisStepAt(parsed, 11).optimizationEdits;
    ASSERT_EQ(edits.size(), 8U);
    EXPECT_EQ(edits[0].component.size(), 2U);
    EXPECT_EQ(edits[1].column, "max");
    EXPECT_EQ(edits[4].item, "seek");
    EXPECT_EQ(edits[6].checked, false);
    EXPECT_FALSE(edits[7].checked.has_value());
    EXPECT_EQ(edits[7].unit, "cal");
    EXPECT_TRUE(QtRocket::Test::isGuiOptimizationDialogStep(analysisStepAt(parsed, 13).kind));
}

TEST(GuiScenarioReaderV6, ReadsTheEditsOfTheExtensions)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(scenarioV6(
        R"({"step": "tab", "tab": "simulations"},
           {"step": "selectSimulations", "rows": [{"row": 0}]},
           {"step": "editSimulation", "answer": {"edits": [
             {"extensionMenu": {"path": ["Launch conditions", "Air-start"], "configurator": {
               "edits": [{"field": "LaunchAltitude", "text": "250", "unit": "m"}],
               "button": "close"}}},
             {"extensionMenu": {"path": ["Copy extension", "Simulation 2", "Stop Simulation"]}},
             {"configureExtension": {"row": 0, "configurator": {"edits": [
               {"field": "StopStep", "text": "4000"}, {"field": "finSetName", "text": "F"}],
               "button": "close"}}},
             {"deleteExtension": {"row": 1}}], "button": "ok", "run": {"button": "cancel"}}})"));
    ASSERT_TRUE(parsed.has_value()) << parsed.error().toString();
    const GuiScenarioStep step = analysisStepAt(parsed, 3);
    ASSERT_TRUE(step.settings.has_value());
    const std::vector<QtRocket::Test::GuiSettingsEdit> edits =
        step.settings.value_or(QtRocket::Test::GuiSettingsAnswer{}).edits;
    ASSERT_EQ(edits.size(), 4U);
    EXPECT_EQ(edits[0].kind, QtRocket::Test::GuiSettingsEditKind::EXTENSION_MENU);
    EXPECT_EQ(edits[0].extensionPath, (std::vector<std::string>{"Launch conditions", "Air-start"}));
    EXPECT_EQ(
        edits[0].configurator.value_or(QtRocket::Test::GuiConfiguratorAnswer{}).edits.front().unit,
        "m");
    EXPECT_FALSE(edits[1].configurator.has_value());
    EXPECT_EQ(edits[2].kind, QtRocket::Test::GuiSettingsEditKind::CONFIGURE_EXTENSION);
    EXPECT_EQ(edits[3].extensionRow, 1);
    // The questions: the settings dialog, a configurator per edit that answers one, the run dialog.
    EXPECT_EQ(analysisQuestionKindNames(QtRocket::Test::guiSimulationStepQuestions(step)),
              (std::vector<std::string_view>{"simulation", "configurator", "configurator", "run"}));
}

/// Steps of version 6 that the tool refuses (after the open step): a form its reader refuses (the
/// members of the steps and answers, the lists of the fields, parameters, distributions, goals and
/// operators), the rules of AnalysisTools a scenario shows (a dialog of the Tools menu and its
/// steps, Up on the first row, the Monte Carlo button off the simulations tab, Worst at Close,
/// Start without a modifier, Apply before a run), and bugs 137, 146, 147, 148, 153 and 164 and the
/// settings dialog's Cancel after an edit of the extensions; and the steps of version 5.
constexpr std::array<std::string_view, 44> kRefusedAnalysisSteps{
    R"({"step": "newExpression", "answer": {"button": "cancel"}})",
    R"({"step": "customExpressions"})",
    R"({"step": "customExpressions"}, {"step": "tab", "tab": "simulations"}, {"step": "close"})",
    R"({"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "customExpressions"}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "moveExpression", "row": 0, "direction": "up"}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "moveExpression", "row": 1, "direction": "left"}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "deleteExpression", "row": -1}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "editExpression", "answer": {"button": "cancel"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"name": "n", "symbol": "s", "unit": "u", "expression": [{"variable": "h"}], "button": "ok"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"name": "n", "symbol": "s1", "unit": "u", "expression": [{"type": "h"}], "button": "ok"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"name": "n", "symbol": "ABS", "unit": "u", "expression": [{"type": "h"}], "button": "ok"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"name": "a&b", "symbol": "s", "unit": "u", "expression": [{"type": "h"}], "button": "ok"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"name": "n", "symbol": "s", "unit": "u", "expression": [{"type": "h<2"}], "button": "ok"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"expression": [{"operator": "**"}, {"type": "2"}], "button": "cancel"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"expression": [{"type": ""}], "button": "cancel"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"expression": [{"type": "h", "text": "h"}], "button": "cancel"}}, {"step": "close"})",
    R"({"step": "customExpressions"}, {"step": "newExpression", "answer": {"button": "close"}}, {"step": "close"})",
    R"({"step": "landingDispersion", "answer": {"seed": "1", "button": "close"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "landingDispersion", "answer": {"seed": "1", "edits": [{"parameter": "windspeed", "distribution": "lognormal"}], "button": "close"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "landingDispersion", "answer": {"runs": "1", "button": "close"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "landingDispersion", "answer": {"seed": "x", "button": "close"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "landingDispersion", "answer": {"edits": [{"parameter": "thrust", "spread": "-1"}], "button": "close"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "landingDispersion", "answer": {"edits": [{"parameter": "thrust", "spread": "1", "distribution": "normal"}], "button": "close"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "landingDispersion", "answer": {"edits": [{"parameter": "wind", "spread": "1"}], "button": "close"}})",
    R"({"step": "componentAnalysis", "answer": {"edits": [{"field": "AOA", "text": "5", "unit": "\u00b0"}], "button": "close"}})",
    R"({"step": "componentAnalysis", "answer": {"edits": [{"worst": false}], "button": "close"}})",
    R"({"step": "componentAnalysis", "answer": {"edits": [{"worst": true}, {"field": "Theta", "text": "5", "unit": "\u00b0"}], "button": "close"}})",
    R"({"step": "componentAnalysis", "answer": {"edits": [{"field": "Theta", "text": "5", "unit": "\u00b0"}, {"worst": true}], "button": "close"}})",
    R"({"step": "componentAnalysis", "answer": {"edits": [{"field": "Alpha", "text": "5", "unit": "\u00b0"}], "button": "close"}})",
    R"({"step": "rocketOptimization"}, {"step": "startOptimization"}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "applyOptimization"}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "optimizationSetup", "edits": [{"addModifier": {"component": ["Sustainer"], "modifier": "Length"}}]}, {"step": "startOptimization"}, {"step": "optimizationSetup", "edits": [{"range": {"row": 0, "column": "min", "text": "1"}}]}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "optimizationSetup", "edits": []}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "optimizationSetup", "edits": [{"goal": "seek", "parameter": "x"}]}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "optimizationSetup", "edits": [{"goal": "find"}]}, {"step": "close"})",
    R"({"step": "rocketOptimization"}, {"step": "optimizationSetup", "edits": [{"range": {"row": 0, "column": "mid", "text": "1"}}]}, {"step": "close"})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer": {"edits": [{"deleteExtension": {"row": 0}}], "button": "cancel", "discard": {"button": "yes"}}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer": {"edits": [{"deleteExtension": {"row": 0}}], "button": "ok", "run": {"button": "cancel"}}}, {"step": "undo"})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer": {"edits": [{"extensionMenu": {"path": ["Simulation Conditions", "Stop Simulation"], "configurator": {"edits": [{"field": "StopTime", "text": "20", "unit": "s"}], "button": "close"}}}], "button": "ok"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer": {"edits": [{"extensionMenu": {"path": ["Simulation Conditions", "Stop Simulation"], "configurator": {"edits": [{"field": "StopTime", "text": "2.5"}], "button": "close"}}}], "button": "ok"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer": {"edits": [{"configureExtension": {"row": 0}}], "button": "ok"}})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer": {"edits": [{"extensionMenu": {"path": []}}], "button": "ok"}})",
    R"({"step": "newWindow"})",
};

TEST(GuiScenarioReaderV6, RefusesWhatTheToolRefuses)
{
    EXPECT_EQ(acceptedAnalysisSteps(kRefusedAnalysisSteps), std::vector<std::string_view>{});
}

TEST(GuiScenarioReaderV6, KeepsTheVersionsApart)
{
    // The steps of version 6 in version 5, the edits of the extensions before version 6, View
    // settings' 3D controls in version 6 (it runs on version 4's design view), an unknown version.
    EXPECT_NE(scenarioErrorV6(R"({"schema": "gui-scenario", "schemaVersion": 5, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}, {"step": "customExpressions"},
        {"step": "close"}]})"),
              "");
    EXPECT_NE(scenarioErrorV6(R"({"schema": "gui-scenario", "schemaVersion": 4, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}, {"step": "tab", "tab": "simulations"},
        {"step": "selectSimulations", "rows": [{"row": 0}]}, {"step": "editSimulation", "answer":
        {"edits": [{"deleteExtension": {"row": 0}}], "button": "ok"}}]})"),
              "");
    EXPECT_NE(scenarioErrorV6(scenarioV6(R"({"step": "viewSettings", "answer": {"edits":
        [{"field": "originAxesCheckBox", "checked": true}], "button": "ok"}})")),
              "");
    EXPECT_NE(scenarioErrorV6(R"({"schema": "gui-scenario", "schemaVersion": 7, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}]})"),
              "");
}

TEST(GuiScenarioReaderV6, TakesWhatTheToolTakes)
{
    // An undo before an edit of the extensions, a second component analysis (whose Worst state
    // the retained settings may have kept), Apply after a run, the ranges set before Start, the
    // version 4 steps between the dialogs, and the save.
    EXPECT_EQ(scenarioErrorV6(scenarioV6(
                  R"j({"step": "customExpressions"},
                     {"step": "newExpression", "answer": {"name": "n", "symbol": "s", "unit": "u",
                      "expression": [{"operator": "abs()"}, {"type": "Vz"}], "button": "ok"}},
                     {"step": "moveExpression", "row": 1, "direction": "up"},
                     {"step": "close"},
                     {"step": "undo"},
                     {"step": "tab", "tab": "simulations"},
                     {"step": "selectSimulations", "rows": [{"row": 0}]},
                     {"step": "editSimulation", "answer": {"edits": [{"extensionMenu": {"path":
                      ["Control Enhancements", "Roll Control"], "configurator": {"edits": [
                      {"field": "finSetName", "text": "F"}, {"field": "KP", "text": "0.1"}],
                      "button": "close"}}}], "button": "ok", "run": {"button": "cancel"}}},
                     {"step": "landingDispersion", "answer": {"seed": "7", "button": "close"}},
                     {"step": "componentAnalysis", "answer": {"edits": [{"worst": false},
                      {"field": "Theta", "text": "45", "unit": "\u00b0"}], "button": "close"}},
                     {"step": "componentAnalysis", "answer": {"edits": [
                      {"field": "Theta", "text": "40", "unit": "\u00b0"}], "button": "close"}},
                     {"step": "tab", "tab": "design"},
                     {"step": "rocketOptimization"},
                     {"step": "optimizationSetup", "edits": [{"addModifier": {"component":
                      ["Sustainer", "Body Tube"], "modifier": "Length"}},
                      {"range": {"row": 0, "column": "min", "text": "30"}},
                      {"minimumStability": {"text": "1.5", "unit": "cal"}}]},
                     {"step": "startOptimization"},
                     {"step": "optimizationSetup", "edits": [{"goal": "maximize"}]},
                     {"step": "applyOptimization"},
                     {"step": "close"},
                     {"step": "saveAs"}, {"step": "ok"}, {"step": "chooseFile", "file": "rocket"})j")),
              "");
}

// =================================================================== comparing a GUI's records

/// The record of step @p step of @p reference; a test failure and an empty record when it has
/// none.
[[nodiscard]] GuiStepRecord analysisRecordAt(const GuiReference& reference, std::size_t step)
{
    if (step >= reference.steps.size())
    {
        ADD_FAILURE() << "the reference has no step " << step;
        return {};
    }
    return reference.steps[step];
}

TEST(GuiRecordComparisonV6, ARecordAgreesWithItself)
{
    std::vector<std::size_t> differing;
    for (const GuiStepRecord& record : analysisReference().steps)
    {
        if (!QtRocket::Test::guiRecordDifferences(record, record).empty())
        {
            differing.push_back(record.index);
        }
    }
    EXPECT_EQ(differing, std::vector<std::size_t>{});
}

/// @p record with what the analysis tools leave changed by @p change.
[[nodiscard]] GuiStepRecord withAnalysisTools(
    GuiStepRecord record, const std::function<void(GuiAnalysisToolsState&)>& change)
{
    GuiAnalysisToolsState tools = analysisToolsOf(record);
    change(tools);
    record.analysisTools = std::move(tools);
    return record;
}

// Changes of a record of version 6, each of one member (the record of Start optimization, step
// 24: two custom expressions, the extensions of two simulations, the Monte Carlo settings of one,
// the conditions of the component analysis, the optimization dialog with its results).
[[nodiscard]] GuiStepRecord renameAnExpression(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (!tools.customExpressions.empty())
        {
            tools.customExpressions.back().expression += "+1";
        }
    });
}
[[nodiscard]] GuiStepRecord configureAnExtension(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (!tools.simulationExtensions.empty() && !tools.simulationExtensions.front().empty() &&
            !tools.simulationExtensions.front().front().config.empty())
        {
            tools.simulationExtensions.front().front().config.front().value = "251.0";
        }
    });
}
[[nodiscard]] GuiStepRecord dropAnExtension(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (!tools.simulationExtensions.empty() && !tools.simulationExtensions.front().empty())
        {
            tools.simulationExtensions.front().pop_back();
        }
    });
}
[[nodiscard]] GuiStepRecord changeASpread(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        for (std::optional<GuiDispersionSettingsState>& settings : tools.landingDispersionSettings)
        {
            if (settings && !settings->uncertainties.empty())
            {
                settings->uncertainties.front().spread = "2.5";
            }
        }
    });
}
[[nodiscard]] GuiStepRecord changeTheRunCount(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        for (std::optional<GuiDispersionSettingsState>& settings : tools.landingDispersionSettings)
        {
            if (settings)
            {
                settings->runs += 1;
            }
        }
    });
}
[[nodiscard]] GuiStepRecord changeTheWindDirection(GuiStepRecord record)
{
    return withAnalysisTools(
        std::move(record), [](GuiAnalysisToolsState& tools) { tools.cpConditions.theta = "0.0"; });
}
[[nodiscard]] GuiStepRecord turnTheFigure(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record),
                             [](GuiAnalysisToolsState& tools) { tools.figureRotation = "0.0"; });
}
[[nodiscard]] GuiStepRecord openTheExpressionsDialog(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        tools.customExpressionsDialog = QtRocket::Test::GuiCustomExpressionsDialogState{
            .title = "Custom Expressions", .rows = {}};
    });
}
[[nodiscard]] GuiStepRecord moveTheOptimum(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (tools.optimizationDialog && !tools.optimizationDialog->modifiers.empty())
        {
            tools.optimizationDialog->modifiers.front().current = "18.5";
        }
    });
}
[[nodiscard]] GuiStepRecord changeTheBestValue(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (tools.optimizationDialog)
        {
            tools.optimizationDialog->bestValue = "2.4 cal";
        }
    });
}
[[nodiscard]] GuiStepRecord changeTheGoal(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (tools.optimizationDialog)
        {
            tools.optimizationDialog->goal = "maximize";
        }
    });
}
[[nodiscard]] GuiStepRecord untickTheMaximum(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (tools.optimizationDialog)
        {
            tools.optimizationDialog->maximumStability.checked = false;
        }
    });
}
[[nodiscard]] GuiStepRecord disablePlotPath(GuiStepRecord record)
{
    return withAnalysisTools(std::move(record), [](GuiAnalysisToolsState& tools) {
        if (tools.optimizationDialog)
        {
            tools.optimizationDialog->plotPath = false;
        }
    });
}

/// A change of a record.
using AnalysisRecordChange = GuiStepRecord (*)(GuiStepRecord);

/// The numbers of differences guiRecordDifferences() finds between @p record and its changes by
/// @p changes.
[[nodiscard]] std::vector<std::size_t> analysisDifferenceCounts(
    const GuiStepRecord& record, std::span<const AnalysisRecordChange> changes)
{
    std::vector<std::size_t> counts;
    counts.reserve(changes.size());
    for (const AnalysisRecordChange change : changes)
    {
        counts.push_back(QtRocket::Test::guiRecordDifferences(record, change(record)).size());
    }
    return counts;
}

TEST(GuiRecordComparisonV6, EveryMemberOfTheAnalysisToolsIsCompared)
{
    const GuiStepRecord record = analysisRecordAt(analysisReference(), 24);
    ASSERT_TRUE(analysisToolsOf(record).optimizationDialog.has_value());
    constexpr std::array<AnalysisRecordChange, 13> kChanges{
        renameAnExpression, configureAnExtension,   dropAnExtension, changeASpread,
        changeTheRunCount,  changeTheWindDirection, turnTheFigure,   openTheExpressionsDialog,
        moveTheOptimum,     changeTheBestValue,     changeTheGoal,   untickTheMaximum,
        disablePlotPath};
    EXPECT_EQ(analysisDifferenceCounts(record, kChanges),
              std::vector<std::size_t>(kChanges.size(), 1U));
}

// Changes of the questions of version 6, each of one member of the first question of its kind.
[[nodiscard]] GuiStepRecord changeTheBuiltExpression(GuiStepRecord record)
{
    if (!record.questions.empty())
    {
        record.questions.front().builderAnswered.expression += ' ';
    }
    return record;
}
[[nodiscard]] GuiStepRecord changeTheSelectedRow(GuiStepRecord record)
{
    if (record.questions.size() > 1)
    {
        record.questions[1].selectorAnswered.selected = "t";
    }
    return record;
}
[[nodiscard]] GuiStepRecord changeAConfiguredValue(GuiStepRecord record)
{
    for (GuiQuestion& question : record.questions)
    {
        if (question.kind == GuiQuestionKind::CONFIGURATOR &&
            !question.configuratorAnswered.empty())
        {
            question.configuratorAnswered.front().value = "1.0";
            break;
        }
    }
    return record;
}
[[nodiscard]] GuiStepRecord renameAnExtensionRow(GuiStepRecord record)
{
    if (record.questions.empty())
    {
        return record;
    }
    std::optional<QtRocket::Test::GuiExtensionsPanelState>& extensions =
        record.questions.front().settingsAnswered.extensions;
    if (extensions.has_value() && !extensions->rows.empty())
    {
        extensions->rows.front().name = "Air-start";
    }
    return record;
}
[[nodiscard]] GuiStepRecord changeADispersionRow(GuiStepRecord record)
{
    if (!record.questions.empty() && !record.questions.front().dispersionAnswered.rows.empty())
    {
        record.questions.front().dispersionAnswered.rows.front().distribution = "uniform";
    }
    return record;
}
[[nodiscard]] GuiStepRecord changeACondition(GuiStepRecord record)
{
    if (!record.questions.empty() && !record.questions.front().conditionsAnswered.fields.empty())
    {
        record.questions.front().conditionsAnswered.fields.front().value = "0.0";
    }
    return record;
}

/// The number of differences guiRecordDifferences() finds between the record of step @p step of
/// @p reference and its change by @p change.
[[nodiscard]] std::size_t analysisChangeDifferenceCount(const GuiReference&  reference,
                                                        std::size_t          step,
                                                        AnalysisRecordChange change)
{
    const GuiStepRecord record = analysisRecordAt(reference, step);
    return QtRocket::Test::guiRecordDifferences(record, change(record)).size();
}

TEST(GuiRecordComparisonV6, TheQuestionsOfVersion6AreCompared)
{
    // Step 3: the builder with the Variable and Operator Selectors; step 13: the settings dialog
    // with its extensions and two configurators; step 18: the Monte Carlo dialog; step 21: the
    // component analysis.
    const GuiReference reference = analysisReference();
    EXPECT_EQ(analysisChangeDifferenceCount(reference, 3, changeTheBuiltExpression), 1U);
    EXPECT_EQ(analysisChangeDifferenceCount(reference, 3, changeTheSelectedRow), 1U);
    EXPECT_EQ(analysisChangeDifferenceCount(reference, 13, changeAConfiguredValue), 1U);
    EXPECT_EQ(analysisChangeDifferenceCount(reference, 13, renameAnExtensionRow), 1U);
    EXPECT_EQ(analysisChangeDifferenceCount(reference, 18, changeADispersionRow), 1U);
    EXPECT_EQ(analysisChangeDifferenceCount(reference, 21, changeACondition), 1U);
    // The tool's fixes are not compared: they tell where the record came from.
    GuiStepRecord fixed = analysisRecordAt(reference, 13);
    EXPECT_FALSE(fixed.toolFixes.empty());
    const GuiStepRecord original = fixed;
    fixed.toolFixes.clear();
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(original, fixed), std::vector<std::string>{});
}

}  // namespace
