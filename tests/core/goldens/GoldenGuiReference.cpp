#include "goldens/GoldenGuiReference.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BigDecimal.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "TestPaths.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "file/openrocket/ConditionsTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using nlohmann::json;

/// The schemas the tool writes, by version (Scenario.SCHEMA_V1 and SCHEMA_V2, GuiReference): the
/// schema names of version 2 are those of versions 3 to 6 too.
constexpr std::string_view kScenarioSchemaV1  = "gui-from-scratch-scenario";
constexpr std::string_view kScenarioSchemaV2  = "gui-scenario";
constexpr std::string_view kReferenceSchemaV1 = "gui-from-scratch-reference";
constexpr std::string_view kReferenceSchemaV2 = "gui-reference";

/// The versions a step kind belongs to (bits).
constexpr unsigned kV1     = 1U;
constexpr unsigned kV2     = 2U;
constexpr unsigned kV3     = 4U;
constexpr unsigned kV4     = 8U;
constexpr unsigned kV5     = 16U;
constexpr unsigned kV6     = 32U;
constexpr unsigned kV2On   = kV2 | kV3 | kV4 | kV5 | kV6;
constexpr unsigned kV3On   = kV3 | kV4 | kV5 | kV6;
constexpr unsigned kV4On   = kV4 | kV5 | kV6;
constexpr unsigned kV1ToV3 = kV1 | kV2 | kV3;
constexpr unsigned kAll    = kV1 | kV2 | kV3 | kV4 | kV5 | kV6;

/// The newest schema version the tool writes.
constexpr int kNewestVersion = 6;

/// The bit of version @p version.
[[nodiscard]] constexpr unsigned versionBit(int version) noexcept
{
    switch (version)
    {
        case 1:
            return kV1;
        case 2:
            return kV2;
        case 3:
            return kV3;
        case 4:
            return kV4;
        case 5:
            return kV5;
        default:
            return kV6;
    }
}

/// A step kind, its name, the members it takes besides "step" and "note" (separated by blanks;
/// every one is required but "unit", New Configuration's "answer", the answer of Delete and Cut
/// of simulations, and click3D's "with", "double" and "answer"), as Scenario.membersOf() of the
/// tool has them, and the versions it belongs to (Scenario.V1_KINDS to V6_KINDS: version 6 takes
/// version 4's steps and the analysis tools', not version 5's).
struct StepSpec
{
    GuiStepKind      kind{GuiStepKind::NEW};
    std::string_view name;
    std::string_view members;
    unsigned         versions{kAll};
};

constexpr std::array kStepSpecs{
    StepSpec{.kind = GuiStepKind::NEW, .name = "new", .members = "", .versions = kV1},
    StepSpec{.kind = GuiStepKind::SELECT, .name = "select", .members = "paths"},
    StepSpec{.kind = GuiStepKind::ADD, .name = "add", .members = "component", .versions = kV1},
    StepSpec{.kind = GuiStepKind::EDIT, .name = "edit", .members = ""},
    StepSpec{.kind = GuiStepKind::TYPE, .name = "type", .members = "field text unit"},
    StepSpec{.kind = GuiStepKind::CHOOSE, .name = "choose", .members = "field item"},
    StepSpec{.kind = GuiStepKind::CHECK, .name = "check", .members = "field checked"},
    StepSpec{.kind     = GuiStepKind::EDIT_POINT,
             .name     = "editPoint",
             .members  = "row column text unit",
             .versions = kV1ToV3},
    StepSpec{.kind     = GuiStepKind::INSERT_POINT,
             .name     = "insertPoint",
             .members  = "row",
             .versions = kV1ToV3},
    StepSpec{
        .kind = GuiStepKind::BUTTON, .name = "button", .members = "button", .versions = kV1ToV3},
    StepSpec{.kind = GuiStepKind::OK, .name = "ok", .members = ""},
    StepSpec{.kind = GuiStepKind::UNDO, .name = "undo", .members = ""},
    StepSpec{.kind = GuiStepKind::REDO, .name = "redo", .members = ""},
    StepSpec{.kind = GuiStepKind::COPY, .name = "copy", .members = "", .versions = kV1},
    StepSpec{.kind = GuiStepKind::PASTE, .name = "paste", .members = "", .versions = kV1},
    StepSpec{.kind = GuiStepKind::SAVE_AS, .name = "saveAs", .members = ""},
    StepSpec{.kind = GuiStepKind::CHOOSE_FILE, .name = "chooseFile", .members = "file"},
    StepSpec{.kind = GuiStepKind::OPEN, .name = "open", .members = "file", .versions = kV2On},
    StepSpec{.kind = GuiStepKind::TAB, .name = "tab", .members = "tab", .versions = kV2On},
    StepSpec{
        .kind = GuiStepKind::CONFIG_TAB, .name = "configTab", .members = "tab", .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::SELECT_CELLS,
             .name     = "selectCells",
             .members  = "cells",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::MOUNT_CHECK,
             .name     = "mountCheck",
             .members  = "mount checked",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::NEW_CONFIGURATION,
             .name     = "newConfiguration",
             .members  = "answer",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::RENAME_CONFIGURATION,
             .name     = "renameConfiguration",
             .members  = "answer",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::DELETE_CONFIGURATION,
             .name     = "deleteConfiguration",
             .members  = "",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::DUPLICATE_CONFIGURATION,
             .name     = "duplicateConfiguration",
             .members  = "",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::SELECT_MOTOR,
             .name     = "selectMotor",
             .members  = "answer",
             .versions = kV2On},
    StepSpec{
        .kind = GuiStepKind::DELETE_MOTOR, .name = "deleteMotor", .members = "", .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::SELECT_IGNITION,
             .name     = "selectIgnition",
             .members  = "answer",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::RESET_IGNITION,
             .name     = "resetIgnition",
             .members  = "",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::SELECT_DEPLOYMENT,
             .name     = "selectDeployment",
             .members  = "answer",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::RESET_DEPLOYMENT,
             .name     = "resetDeployment",
             .members  = "",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::SELECT_SEPARATION,
             .name     = "selectSeparation",
             .members  = "answer",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::RESET_SEPARATION,
             .name     = "resetSeparation",
             .members  = "",
             .versions = kV2On},
    StepSpec{.kind     = GuiStepKind::SELECT_SIMULATIONS,
             .name     = "selectSimulations",
             .members  = "rows",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::NEW_SIMULATION,
             .name     = "newSimulation",
             .members  = "answer",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::EDIT_SIMULATION,
             .name     = "editSimulation",
             .members  = "answer",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::DUPLICATE_SIMULATIONS,
             .name     = "duplicateSimulations",
             .members  = "",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::DELETE_SIMULATIONS,
             .name     = "deleteSimulations",
             .members  = "answer",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::COPY_SIMULATIONS,
             .name     = "copySimulations",
             .members  = "",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::CUT_SIMULATIONS,
             .name     = "cutSimulations",
             .members  = "answer",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::PASTE_SIMULATIONS,
             .name     = "pasteSimulations",
             .members  = "",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::COLUMN_VISIBILITY,
             .name     = "columnVisibility",
             .members  = "column visible",
             .versions = kV3On},
    StepSpec{.kind     = GuiStepKind::APPEARANCE,
             .name     = "appearance",
             .members  = "edit",
             .versions = kV4On},
    StepSpec{.kind     = GuiStepKind::ADD_CUSTOM_MATERIAL,
             .name     = "addCustomMaterial",
             .members  = "field answer",
             .versions = kV4On},
    StepSpec{
        .kind = GuiStepKind::SCALE_FIN, .name = "scaleFin", .members = "answer", .versions = kV4On},
    StepSpec{.kind     = GuiStepKind::SELECT_SAME_COLOR,
             .name     = "selectSameColor",
             .members  = "",
             .versions = kV4On},
    StepSpec{.kind = GuiStepKind::SCALE, .name = "scale", .members = "answer", .versions = kV4On},
    StepSpec{.kind     = GuiStepKind::MATERIALS,
             .name     = "materials",
             .members  = "answer",
             .versions = kV4On},
    StepSpec{.kind     = GuiStepKind::VIEW_SETTINGS,
             .name     = "viewSettings",
             .members  = "answer",
             .versions = kV4On},
    StepSpec{.kind     = GuiStepKind::EXPORT_DECALS,
             .name     = "exportDecals",
             .members  = "answer",
             .versions = kV4On},
    StepSpec{
        .kind = GuiStepKind::SELECT_VIEW, .name = "selectView", .members = "item", .versions = kV5},
    StepSpec{.kind     = GuiStepKind::CLICK_3D,
             .name     = "click3D",
             .members  = "path with double answer",
             .versions = kV5},
    StepSpec{
        .kind = GuiStepKind::ZOOM_LEVEL, .name = "zoomLevel", .members = "item", .versions = kV5},
    StepSpec{.kind = GuiStepKind::ZOOM_TO_FIT, .name = "zoomToFit", .members = "", .versions = kV5},
    StepSpec{
        .kind = GuiStepKind::PAN_VIEW, .name = "panView", .members = "checked", .versions = kV5},
    StepSpec{.kind = GuiStepKind::KEY, .name = "key", .members = "key", .versions = kV5},
    StepSpec{
        .kind = GuiStepKind::GRAPHICS, .name = "graphics", .members = "answer", .versions = kV5},
    StepSpec{.kind = GuiStepKind::NEW_WINDOW, .name = "newWindow", .members = "", .versions = kV5},
    StepSpec{.kind     = GuiStepKind::CUSTOM_EXPRESSIONS,
             .name     = "customExpressions",
             .members  = "",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::NEW_EXPRESSION,
             .name     = "newExpression",
             .members  = "answer",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::EDIT_EXPRESSION,
             .name     = "editExpression",
             .members  = "row answer",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::DELETE_EXPRESSION,
             .name     = "deleteExpression",
             .members  = "row",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::MOVE_EXPRESSION,
             .name     = "moveExpression",
             .members  = "row direction",
             .versions = kV6},
    StepSpec{.kind = GuiStepKind::CLOSE, .name = "close", .members = "", .versions = kV6},
    StepSpec{.kind     = GuiStepKind::LANDING_DISPERSION,
             .name     = "landingDispersion",
             .members  = "answer",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::COMPONENT_ANALYSIS,
             .name     = "componentAnalysis",
             .members  = "answer",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::ROCKET_OPTIMIZATION,
             .name     = "rocketOptimization",
             .members  = "",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::OPTIMIZATION_SETUP,
             .name     = "optimizationSetup",
             .members  = "edits",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::START_OPTIMIZATION,
             .name     = "startOptimization",
             .members  = "",
             .versions = kV6},
    StepSpec{.kind     = GuiStepKind::APPLY_OPTIMIZATION,
             .name     = "applyOptimization",
             .members  = "",
             .versions = kV6},
};

/// The question kinds by name.
struct QuestionSpec
{
    GuiQuestionKind  kind{GuiQuestionKind::MOTOR};
    std::string_view name;
};

constexpr std::array kQuestionSpecs{
    QuestionSpec{.kind = GuiQuestionKind::MOTOR, .name = "motor"},
    QuestionSpec{.kind = GuiQuestionKind::IGNITION, .name = "ignition"},
    QuestionSpec{.kind = GuiQuestionKind::DEPLOYMENT, .name = "deployment"},
    QuestionSpec{.kind = GuiQuestionKind::SEPARATION, .name = "separation"},
    QuestionSpec{.kind = GuiQuestionKind::RENAME, .name = "rename"},
    QuestionSpec{.kind = GuiQuestionKind::MESSAGE, .name = "message"},
    QuestionSpec{.kind = GuiQuestionKind::SIMULATION, .name = "simulation"},
    QuestionSpec{.kind = GuiQuestionKind::RUN, .name = "run"},
    QuestionSpec{.kind = GuiQuestionKind::CONFIRM, .name = "confirm"},
    QuestionSpec{.kind = GuiQuestionKind::WIND_LEVELS, .name = "windLevels"},
    QuestionSpec{.kind = GuiQuestionKind::CSV_IMPORT_SETTINGS, .name = "csvImportSettings"},
    QuestionSpec{.kind = GuiQuestionKind::OPEN_FILE, .name = "openFile"},
    QuestionSpec{.kind = GuiQuestionKind::LOOKUP, .name = "lookup"},
    QuestionSpec{.kind = GuiQuestionKind::COLOR, .name = "color"},
    QuestionSpec{.kind = GuiQuestionKind::SCALE, .name = "scale"},
    QuestionSpec{.kind = GuiQuestionKind::CUSTOM_MATERIAL, .name = "customMaterial"},
    QuestionSpec{.kind = GuiQuestionKind::MATERIALS, .name = "materials"},
    QuestionSpec{.kind = GuiQuestionKind::DISPLAY_SETTINGS, .name = "displaySettings"},
    QuestionSpec{.kind = GuiQuestionKind::EXPORT_DECALS, .name = "exportDecals"},
    QuestionSpec{.kind = GuiQuestionKind::SAVE_FILE, .name = "saveFile"},
    QuestionSpec{.kind = GuiQuestionKind::GRAPHICS, .name = "graphics"},
    QuestionSpec{.kind = GuiQuestionKind::EXPRESSION_BUILDER, .name = "expressionBuilder"},
    QuestionSpec{.kind = GuiQuestionKind::OPERATOR_SELECTOR, .name = "operatorSelector"},
    QuestionSpec{.kind = GuiQuestionKind::VARIABLE_SELECTOR, .name = "variableSelector"},
    QuestionSpec{.kind = GuiQuestionKind::CONFIGURATOR, .name = "configurator"},
    QuestionSpec{.kind = GuiQuestionKind::LANDING_DISPERSION, .name = "landingDispersion"},
    QuestionSpec{.kind = GuiQuestionKind::COMPONENT_ANALYSIS, .name = "componentAnalysis"},
};

/// The members an answer may have (README.md of the tool, "Version 2").
constexpr std::array<std::string_view, 11> kAnswerMembers{
    "button", "scope", "event", "altitude",          "delay", "name", "saveAsDefault",
    "search", "motor", "curve", "nozzleExitDiameter"};

// The tables are searched through spans: an iterator of an array is a pointer with some standard
// libraries and a class with others.

[[nodiscard]] const StepSpec* stepSpecNamed(std::string_view name) noexcept
{
    const std::span<const StepSpec> specs(kStepSpecs);
    const auto                      found =
        std::ranges::find_if(specs, [name](const StepSpec& spec) { return spec.name == name; });
    return found == specs.end() ? nullptr : &*found;
}

[[nodiscard]] std::optional<GuiQuestionKind> questionKindNamed(std::string_view name) noexcept
{
    const std::span<const QuestionSpec> specs(kQuestionSpecs);
    const auto                          found = std::ranges::find(specs, name, &QuestionSpec::name);
    return found == specs.end() ? std::nullopt : std::optional<GuiQuestionKind>{found->kind};
}

[[nodiscard]] bool contains(std::span<const std::string_view> names, std::string_view name)
{
    return std::ranges::find(names, name) != names.end();
}

/// Reads members of JSON values and keeps the first failure: a read that fails gives a
/// default value, so that a parser reads on and reports what was wrong first.
class JsonReader
{
public:
    [[nodiscard]] bool        ok() const noexcept { return !m_error.has_value(); }
    [[nodiscard]] std::string error() const { return m_error.value_or(std::string()); }

    void failure(std::string_view context, std::string_view what)
    {
        if (!m_error)
        {
            m_error = std::format("{}: {}", context, what);
        }
    }

    [[nodiscard]] const json* member(const json& object, std::string_view key,
                                     std::string_view context)
    {
        if (!object.is_object())
        {
            failure(context, "not an object");
            return nullptr;
        }
        const auto found = object.find(key);
        if (found == object.end())
        {
            failure(context, std::format(R"(missing "{}")", key));
            return nullptr;
        }
        return &*found;
    }

    /// The member @p key of @p object, null when it has none (or it is null).
    [[nodiscard]] static const json* optionalMember(const json& object, std::string_view key)
    {
        // contains() and at() rather than find(): GCC's -Wnull-dereference sees a null iterator
        // in nlohmann's find() once inlined at -O3.
        if (!object.is_object() || !object.contains(key))
        {
            return nullptr;
        }
        const json& value = object.at(key);
        return value.is_null() ? nullptr : &value;
    }

    [[nodiscard]] std::string string(const json& object, std::string_view key,
                                     std::string_view context)
    {
        const json* value = member(object, key, context);
        if (value != nullptr && !value->is_string())
        {
            failure(context, std::format(R"("{}" is not a string)", key));
        }
        return value != nullptr && value->is_string() ? value->get<std::string>() : std::string();
    }

    [[nodiscard]] std::optional<std::string> optionalString(const json&      object,
                                                            std::string_view key,
                                                            std::string_view context)
    {
        if (optionalMember(object, key) == nullptr)
        {
            return std::nullopt;
        }
        return string(object, key, context);
    }

    [[nodiscard]] int integer(const json& object, std::string_view key, std::string_view context)
    {
        const json* value = member(object, key, context);
        if (value != nullptr && !value->is_number_integer())
        {
            failure(context, std::format(R"("{}" is not an integer)", key));
        }
        return value != nullptr && value->is_number_integer() ? value->get<int>() : 0;
    }

    [[nodiscard]] bool boolean(const json& object, std::string_view key, std::string_view context)
    {
        const json* value = member(object, key, context);
        if (value != nullptr && !value->is_boolean())
        {
            failure(context, std::format(R"("{}" is not a boolean)", key));
        }
        return value != nullptr && value->is_boolean() && value->get<bool>();
    }

    [[nodiscard]] const json& array(const json& object, std::string_view key,
                                    std::string_view context)
    {
        static const json kEmpty = json::array();
        const json*       value  = member(object, key, context);
        if (value != nullptr && !value->is_array())
        {
            failure(context, std::format(R"("{}" is not an array)", key));
        }
        return value != nullptr && value->is_array() ? *value : kEmpty;
    }

    [[nodiscard]] const json& object(const json& parent, std::string_view key,
                                     std::string_view context)
    {
        static const json kEmpty = json::object();
        const json*       value  = member(parent, key, context);
        if (value != nullptr && !value->is_object())
        {
            failure(context, std::format(R"("{}" is not an object)", key));
        }
        return value != nullptr && value->is_object() ? *value : kEmpty;
    }

    [[nodiscard]] std::vector<std::string> strings(const json& object, std::string_view key,
                                                   std::string_view context)
    {
        std::vector<std::string> values;
        for (const json& value : array(object, key, context))
        {
            if (!value.is_string())
            {
                failure(context, std::format(R"(an element of "{}" is not a string)", key));
                break;
            }
            values.push_back(value.get<std::string>());
        }
        return values;
    }

    [[nodiscard]] std::vector<int> integers(const json& object, std::string_view key,
                                            std::string_view context)
    {
        std::vector<int> values;
        for (const json& value : array(object, key, context))
        {
            if (!value.is_number_integer())
            {
                failure(context, std::format(R"(an element of "{}" is not an integer)", key));
                break;
            }
            values.push_back(value.get<int>());
        }
        return values;
    }

    /// An object of booleans (the buttons' enabled states), by name.
    [[nodiscard]] std::map<std::string, bool, std::less<>> booleans(const json&      parent,
                                                                    std::string_view key,
                                                                    std::string_view context)
    {
        std::map<std::string, bool, std::less<>> values;
        for (const auto& [name, value] : object(parent, key, context).items())
        {
            if (!value.is_boolean())
            {
                failure(context, std::format(R"(a member of "{}" is not a boolean)", key));
                break;
            }
            values.emplace(name, value.get<bool>());
        }
        return values;
    }

    /// A component path: an array of names and {"name", "occurrence"} objects.
    [[nodiscard]] GuiComponentPath path(const json& value, std::string_view context)
    {
        GuiComponentPath path;
        if (!value.is_array())
        {
            failure(context, "a component path is not an array");
            return path;
        }
        for (const json& element : value)
        {
            if (element.is_string())
            {
                path.push_back({.name = element.get<std::string>(), .occurrence = 1});
            }
            else
            {
                path.push_back({.name       = string(element, "name", context),
                                .occurrence = integer(element, "occurrence", context)});
            }
        }
        return path;
    }

    [[nodiscard]] std::vector<GuiComponentPath> paths(const json& object, std::string_view key,
                                                      std::string_view context)
    {
        std::vector<GuiComponentPath> paths;
        for (const json& value : array(object, key, context))
        {
            paths.push_back(path(value, context));
        }
        return paths;
    }

    /// A typed number, {"text", "unit"} and nothing else.
    [[nodiscard]] GuiTypedValue typed(const json& value, std::string_view key,
                                      std::string_view context)
    {
        if (!value.is_object() || value.size() != 2 || !value.contains("text") ||
            !value.contains("unit"))
        {
            failure(context, std::format(R"("{}" is not {{"text", "unit"}})", key));
            return {};
        }
        return {.text = string(value, "text", context), .unit = string(value, "unit", context)};
    }

    [[nodiscard]] std::optional<GuiTypedValue> optionalTyped(const json&      object,
                                                             std::string_view key,
                                                             std::string_view context)
    {
        const json* value = optionalMember(object, key);
        return value == nullptr ? std::nullopt
                                : std::optional<GuiTypedValue>{typed(*value, key, context)};
    }

    /// A number (an integer or not), as a double.
    [[nodiscard]] double number(const json& object, std::string_view key, std::string_view context)
    {
        const json* value = member(object, key, context);
        if (value != nullptr && !value->is_number())
        {
            failure(context, std::format(R"("{}" is not a number)", key));
        }
        return value != nullptr && value->is_number() ? value->get<double>() : 0.0;
    }

    /// Fails unless @p object has the "schema" @p v1 of version 1 or @p v2 of version 2 to
    /// kNewestVersion; the version (0 after a failure).
    int schemaVersion(const json& object, std::string_view v1, std::string_view v2)
    {
        const std::string schema  = string(object, "schema", "the document");
        const int         version = integer(object, "schemaVersion", "the document");
        if ((schema == v1 && version == 1) ||
            (schema == v2 && version >= 2 && version <= kNewestVersion))
        {
            return version;
        }
        failure("the document", std::format("neither a {} of version 1 nor a {} of version 2 to {}",
                                            v1, v2, kNewestVersion));
        return 0;
    }

private:
    std::optional<std::string> m_error;
};

// ------------------------------------------------------------------------------- the answers

/// The question the answer of a step of kind @p kind answers; nullopt for New, whose question
/// is the current sub-tab's (the chooser, the deployment or the separation dialog).
[[nodiscard]] std::optional<GuiQuestionKind> questionOfStep(GuiStepKind kind) noexcept
{
    switch (kind)
    {
        case GuiStepKind::RENAME_CONFIGURATION:
            return GuiQuestionKind::RENAME;
        case GuiStepKind::SELECT_MOTOR:
            return GuiQuestionKind::MOTOR;
        case GuiStepKind::SELECT_IGNITION:
            return GuiQuestionKind::IGNITION;
        case GuiStepKind::SELECT_DEPLOYMENT:
            return GuiQuestionKind::DEPLOYMENT;
        case GuiStepKind::SELECT_SEPARATION:
            return GuiQuestionKind::SEPARATION;
        default:
            return std::nullopt;
    }
}

/// Whether @p event is one whose altitude field the deployment or separation dialog enables
/// (DeploymentSelectionDialog and SeparationSelectionDialog's updateState()).
[[nodiscard]] bool isAltitudeEvent(std::string_view event) noexcept
{
    return event == "ALTITUDE" || event == "ALTITUDE_ASCENDING" || event == "ALTITUDE_DESCENDING";
}

/// The members of @p answer besides "button" that are set, by name.
[[nodiscard]] std::vector<std::string_view> setMembers(const GuiAnswer& answer)
{
    std::vector<std::string_view> set;
    const auto                    add = [&set](bool isSet, std::string_view name) {
        if (isSet)
        {
            set.push_back(name);
        }
    };
    add(answer.scope.has_value(), "scope");
    add(answer.event.has_value(), "event");
    add(answer.altitude.has_value(), "altitude");
    add(answer.delay.has_value(), "delay");
    add(answer.name.has_value(), "name");
    add(answer.saveAsDefault, "saveAsDefault");
    add(answer.search.has_value(), "search");
    add(answer.motor.has_value(), "motor");
    add(answer.curve.has_value(), "curve");
    add(answer.chooserDelay.has_value(), "chooserDelay");
    add(answer.nozzleExitDiameter.has_value(), "nozzleExitDiameter");
    return set;
}

/// Fails unless the members of @p answer besides its button are among @p allowed and its button
/// is one of @p buttons.
void checkMembers(JsonReader& reader, const GuiAnswer& answer,
                  std::span<const std::string_view> allowed,
                  std::span<const std::string_view> buttons, std::string_view context)
{
    for (const std::string_view member : setMembers(answer))
    {
        if (!contains(allowed, member))
        {
            reader.failure(context,
                           std::format(R"(the answer has "{}", which its question has not)",
                                       member == "chooserDelay" ? "delay" : member));
        }
    }
    if (!contains(buttons, answer.button))
    {
        reader.failure(context,
                       std::format(R"(the answer's question has no button "{}")", answer.button));
    }
}

/// The value dialogs' rules (Questions.ignition() and valueDialog() of the tool): Cancel alone,
/// or OK with the scope ("all" or "this"), the event and the delay; the altitude exactly for an
/// altitude event (never for an ignition).
void checkValueAnswer(JsonReader& reader, const GuiAnswer& answer, bool ignition,
                      std::string_view context)
{
    constexpr std::array<std::string_view, 3> kIgnitionMembers{"scope", "event", "delay"};
    constexpr std::array<std::string_view, 4> kValueMembers{"scope", "event", "altitude", "delay"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    if (answer.button == "cancel")
    {
        checkMembers(reader, answer, {}, kButtons, context);
        return;
    }
    checkMembers(reader, answer,
                 ignition ? std::span<const std::string_view>(kIgnitionMembers)
                          : std::span<const std::string_view>(kValueMembers),
                 kButtons, context);
    if (!answer.scope || !answer.event || !answer.delay)
    {
        reader.failure(context,
                       R"(an OK answer of a value dialog has "scope", "event" and "delay")");
        return;
    }
    if (*answer.scope != "all" && *answer.scope != "this")
    {
        reader.failure(context, std::format(R"(no scope "{}": "all" or "this")", *answer.scope));
    }
    const bool altitude = !ignition && isAltitudeEvent(*answer.event);
    if (answer.altitude.has_value() != altitude)
    {
        reader.failure(context, std::format(R"(the event {} {} an altitude)", *answer.event,
                                            altitude ? "needs" : "has no"));
    }
}

/// Checks @p answer against the question @p question (nullopt: New's, the motor chooser's or a
/// value dialog's, told apart by the members).
void checkAnswer(JsonReader& reader, const GuiAnswer& answer,
                 std::optional<GuiQuestionKind> question, std::string_view context)
{
    constexpr std::array<std::string_view, 5> kChooserMembers{"search", "motor", "curve",
                                                              "chooserDelay", "nozzleExitDiameter"};
    constexpr std::array<std::string_view, 2> kRenameMembers{"name", "saveAsDefault"};
    constexpr std::array<std::string_view, 2> kOkCancel{"ok", "cancel"};
    constexpr std::array<std::string_view, 3> kRenameButtons{"ok", "reset", "cancel"};
    const bool valueMembers = answer.scope || answer.event || answer.altitude || answer.delay;
    if (!question)
    {
        // New: a value dialog's answer (deployment or separation) or the chooser's.
        question = valueMembers ? GuiQuestionKind::DEPLOYMENT : GuiQuestionKind::MOTOR;
    }
    switch (*question)
    {
        case GuiQuestionKind::MOTOR:
            checkMembers(reader, answer, kChooserMembers, kOkCancel, context);
            break;
        case GuiQuestionKind::RENAME:
            checkMembers(reader, answer, kRenameMembers, kRenameButtons, context);
            break;
        case GuiQuestionKind::IGNITION:
            checkValueAnswer(reader, answer, true, context);
            break;
        case GuiQuestionKind::DEPLOYMENT:
        case GuiQuestionKind::SEPARATION:
            checkValueAnswer(reader, answer, false, context);
            break;
        case GuiQuestionKind::MESSAGE:
            reader.failure(context, "a message is answered by the rename dialog's answer");
            break;
        case GuiQuestionKind::SIMULATION:
        case GuiQuestionKind::RUN:
        case GuiQuestionKind::CONFIRM:
        case GuiQuestionKind::WIND_LEVELS:
        case GuiQuestionKind::CSV_IMPORT_SETTINGS:
        case GuiQuestionKind::OPEN_FILE:
        case GuiQuestionKind::LOOKUP:
        case GuiQuestionKind::COLOR:
        case GuiQuestionKind::SCALE:
        case GuiQuestionKind::CUSTOM_MATERIAL:
        case GuiQuestionKind::MATERIALS:
        case GuiQuestionKind::DISPLAY_SETTINGS:
        case GuiQuestionKind::EXPORT_DECALS:
        case GuiQuestionKind::SAVE_FILE:
        case GuiQuestionKind::GRAPHICS:
        case GuiQuestionKind::EXPRESSION_BUILDER:
        case GuiQuestionKind::OPERATOR_SELECTOR:
        case GuiQuestionKind::VARIABLE_SELECTOR:
        case GuiQuestionKind::CONFIGURATOR:
        case GuiQuestionKind::LANDING_DISPERSION:
        case GuiQuestionKind::COMPONENT_ANALYSIS:
            reader.failure(context,
                           "a question of the simulations or Design tab, of the Graphics page or "
                           "of the analysis tools has no answer of version 2");
            break;
    }
}

/// The chooser's motor of an answer: {"manufacturer", "designation"} and nothing else.
[[nodiscard]] GuiMotor answeredMotor(JsonReader& reader, const json& value,
                                     std::string_view context)
{
    if (!value.is_object() || value.size() != 2)
    {
        reader.failure(context, R"(the answer's "motor" is not {"manufacturer", "designation"})");
        return {};
    }
    return {.manufacturer = reader.string(value, "manufacturer", context),
            .designation  = reader.string(value, "designation", context),
            .digest       = {}};
}

/// The answer @p object of a step of kind @p kind.
[[nodiscard]] GuiAnswer answerOf(JsonReader& reader, const json& object, GuiStepKind kind,
                                 std::string_view context)
{
    GuiAnswer answer;
    if (!object.is_object())
    {
        reader.failure(context, "the answer is not an object");
        return answer;
    }
    for (const auto& [key, value] : object.items())
    {
        if (!contains(kAnswerMembers, key))
        {
            reader.failure(context, std::format(R"(an answer has no member "{}")", key));
        }
    }
    answer.button   = reader.string(object, "button", context);
    answer.scope    = reader.optionalString(object, "scope", context);
    answer.event    = reader.optionalString(object, "event", context);
    answer.altitude = reader.optionalTyped(object, "altitude", context);
    if (const json* const delay = JsonReader::optionalMember(object, "delay"))
    {
        // The chooser's delay is the delay box's text, a value dialog's a typed number.
        if (delay->is_string())
        {
            answer.chooserDelay = delay->get<std::string>();
        }
        else
        {
            answer.delay = reader.typed(*delay, "delay", context);
        }
    }
    answer.name = reader.optionalString(object, "name", context);
    if (JsonReader::optionalMember(object, "saveAsDefault") != nullptr)
    {
        answer.saveAsDefault = reader.boolean(object, "saveAsDefault", context);
        if (!answer.saveAsDefault)
        {
            reader.failure(context, R"("saveAsDefault" is true or left out)");
        }
    }
    answer.search = reader.optionalString(object, "search", context);
    if (const json* const motor = JsonReader::optionalMember(object, "motor"))
    {
        answer.motor = answeredMotor(reader, *motor, context);
    }
    answer.curve              = reader.optionalString(object, "curve", context);
    answer.nozzleExitDiameter = reader.optionalTyped(object, "nozzleExitDiameter", context);
    checkAnswer(reader, answer, questionOfStep(kind), context);
    return answer;
}

// --------------------------------------------------------------- the answers of version 3
//
// The answers of the dialogs of the simulations tab, as the tool's SimulationQuestions takes them
// (its Questions.members() checks: the required members, and no member its dialog does not take).

/// The names of @p object's members that are not in @p allowed, and those of @p required it does
/// not have, as failures of @p reader ("the <what> has no member ..."); false when @p object is
/// no object.
bool checkObjectMembers(JsonReader& reader, const json& object,
                        std::span<const std::string_view> allowed,
                        std::span<const std::string_view> required, std::string_view what,
                        std::string_view context)
{
    if (!object.is_object())
    {
        reader.failure(context, std::format("the {} is not an object", what));
        return false;
    }
    for (const auto& [key, value] : object.items())
    {
        if (!contains(allowed, key))
        {
            reader.failure(context, std::format(R"(the {} has no member "{}")", what, key));
        }
    }
    for (const std::string_view key : required)
    {
        if (!object.contains(key))
        {
            reader.failure(context, std::format(R"(the {} needs "{}")", what, key));
        }
    }
    return true;
}

/// Fails unless @p value is one of @p values (the member @p member of the @p what).
void checkOneOf(JsonReader& reader, std::string_view value,
                std::span<const std::string_view> values, std::string_view member,
                std::string_view what, std::string_view context)
{
    if (!contains(values, value))
    {
        std::string names;
        for (const std::string_view name : values)
        {
            names += std::format("{}\"{}\"", names.empty() ? "" : ", ", name);
        }
        reader.failure(context, std::format(R"(the {}'s "{}" is one of {}, not "{}")", what, member,
                                            names, value));
    }
}

/// A member that must be true when present ("doNotAskAgain", "addLevel", "refresh", "clear").
[[nodiscard]] bool trueMember(JsonReader& reader, const json& object, std::string_view key,
                              std::string_view context)
{
    const bool value = reader.boolean(object, key, context);
    if (!value)
    {
        reader.failure(context, std::format(R"("{}" is true or left out)", key));
    }
    return value;
}

/// A JOptionPane question's answer: {"button": one of @p buttons, "doNotAskAgain": true (left
/// out: the box is left alone)} (SimulationQuestions.confirm()).
[[nodiscard]] GuiConfirmAnswer confirmAnswer(JsonReader& reader, const json& object,
                                             std::span<const std::string_view> buttons,
                                             std::string_view                  context)
{
    constexpr std::array<std::string_view, 2> kMembers{"button", "doNotAskAgain"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    GuiConfirmAnswer                          answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "confirmation's answer", context))
    {
        return answer;
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, buttons, "button", "confirmation's answer", context);
    if (JsonReader::optionalMember(object, "doNotAskAgain") != nullptr)
    {
        answer.doNotAskAgain = trueMember(reader, object, "doNotAskAgain", context);
    }
    return answer;
}

/// A file chooser's answer: {"file": a path of the repository, "button": "open"} or {"button":
/// "cancel"} (SimulationQuestions.openFile()).
[[nodiscard]] GuiFileAnswer fileAnswer(JsonReader& reader, const json& object,
                                       std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"button", "file"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"open", "cancel"};
    GuiFileAnswer                             answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "file chooser's answer", context))
    {
        return answer;
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "file chooser's answer", context);
    const bool hasFile = object.contains("file");
    if (hasFile != (answer.button == "open"))
    {
        reader.failure(context, R"(a file chooser's "open" has a "file", its "cancel" none)");
    }
    if (hasFile)
    {
        answer.file = reader.string(object, "file", context);
        if (const Result<std::filesystem::path> file = guiRepositoryFile(answer.file); !file)
        {
            reader.failure(context, file.error().message);
        }
    }
    return answer;
}

/// A row of the CSV import settings: {"name", "index", "unit"}, each optional
/// (SimulationQuestions.csvColumn()).
[[nodiscard]] GuiCsvColumnAnswer csvColumnAnswer(JsonReader& reader, const json& object,
                                                 std::string_view row, std::string_view context)
{
    constexpr std::array<std::string_view, 3> kMembers{"name", "index", "unit"};
    GuiCsvColumnAnswer                        answer;
    answer.row = std::string(row);
    if (!checkObjectMembers(reader, object, kMembers, {}, "CSV import's row", context))
    {
        return answer;
    }
    answer.name = reader.optionalString(object, "name", context);
    if (JsonReader::optionalMember(object, "index") != nullptr)
    {
        answer.index = reader.integer(object, "index", context);
    }
    answer.unit = reader.optionalString(object, "unit", context);
    return answer;
}

/// The CSV import settings' answer: {"hasHeader", "columns": {<row>: ...}, "separator",
/// "button": "ok" | "cancel"} (SimulationQuestions.csvSettings()); the rows in the order of
/// kGuiCsvImportRows.
[[nodiscard]] GuiCsvImportAnswer csvImportAnswer(JsonReader& reader, const json& object,
                                                 std::string_view context)
{
    constexpr std::array<std::string_view, 4> kMembers{"hasHeader", "columns", "separator",
                                                       "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    GuiCsvImportAnswer                        answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "CSV import's answer", context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "hasHeader") != nullptr)
    {
        answer.hasHeader = reader.boolean(object, "hasHeader", context);
    }
    if (const json* const columns = JsonReader::optionalMember(object, "columns");
        columns != nullptr && checkObjectMembers(reader, *columns, kGuiCsvImportRows, {},
                                                 "CSV import's columns", context))
    {
        for (const std::string_view row : kGuiCsvImportRows)
        {
            if (columns->contains(row))
            {
                answer.columns.push_back(csvColumnAnswer(reader, columns->at(row), row, context));
            }
        }
    }
    answer.separator = reader.optionalString(object, "separator", context);
    if (answer.separator && answer.separator->empty())
    {
        reader.failure(context, "the CSV import's separator is not empty");
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "CSV import's answer", context);
    return answer;
}

/// Whether the file name of @p path (a path of the repository) has the extension csv, in any
/// case (MultiLevelWindEditDialog.importLevels: OpenRocket appends ".csv" to another, bug 37).
[[nodiscard]] bool hasCsvExtension(std::string_view path)
{
    const std::size_t      slash = path.rfind('/');
    const std::string_view name  = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const std::size_t      dot   = name.rfind('.');
    return dot != std::string_view::npos && dot > 0 &&
           Strings::toLower(name.substr(dot + 1)) == "csv";
}

/// "Import levels": {"settings", "file", "overwrite"} (SimulationQuestions.importLevels()); a
/// chosen file without the extension .csv is refused (bug 37).
[[nodiscard]] GuiWindImportAnswer windImportAnswer(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    constexpr std::array<std::string_view, 3> kMembers{"settings", "file", "overwrite"};
    constexpr std::array<std::string_view, 1> kRequired{"settings"};
    constexpr std::array<std::string_view, 2> kYesNo{"yes", "no"};
    GuiWindImportAnswer                       answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "wind import", context))
    {
        return answer;
    }
    answer.settings = csvImportAnswer(reader, reader.object(object, "settings", context), context);
    if (const json* const file = JsonReader::optionalMember(object, "file"))
    {
        answer.file = fileAnswer(reader, *file, context);
        if (answer.file->button == "open" && !hasCsvExtension(answer.file->file))
        {
            reader.failure(context, std::format("bug 37: OpenRocket appends .csv to the chosen "
                                                "file {}",
                                                answer.file->file));
        }
    }
    if (const json* const overwrite = JsonReader::optionalMember(object, "overwrite"))
    {
        answer.overwrite = confirmAnswer(reader, *overwrite, kYesNo, context);
    }
    return answer;
}

/// The names of an edit of the wind editor by kind (SimulationQuestions.windEdit()).
struct WindEditSpec
{
    GuiWindEditKind  kind{GuiWindEditKind::ADD_LEVEL};
    std::string_view name;
};

constexpr std::array kWindEditSpecs{
    WindEditSpec{.kind = GuiWindEditKind::ALTITUDE_REFERENCE, .name = "altitudeReference"},
    WindEditSpec{.kind = GuiWindEditKind::ADD_LEVEL, .name = "addLevel"},
    WindEditSpec{.kind = GuiWindEditKind::DELETE_LEVEL, .name = "deleteLevel"},
    WindEditSpec{.kind = GuiWindEditKind::DELETE_ROW, .name = "deleteRow"},
    WindEditSpec{.kind = GuiWindEditKind::CELL, .name = "cell"},
    WindEditSpec{.kind = GuiWindEditKind::COLUMN_UNIT, .name = "columnUnit"},
    WindEditSpec{.kind = GuiWindEditKind::RESET_LEVELS, .name = "resetLevels"},
    WindEditSpec{.kind = GuiWindEditKind::IMPORT_LEVELS, .name = "importLevels"},
};

/// The members of a wind edit's "cell" or "columnUnit": {"row", "column", "text"} or {"column",
/// "unit"}, the column one of kGuiWindColumns.
void readWindCell(JsonReader& reader, const json& object, GuiWindEdit& edit,
                  std::string_view context)
{
    constexpr std::array<std::string_view, 3> kCell{"row", "column", "text"};
    constexpr std::array<std::string_view, 2> kUnit{"column", "unit"};
    const bool                                cell = edit.kind == GuiWindEditKind::CELL;
    const std::span<const std::string_view>   members =
        cell ? std::span<const std::string_view>(kCell) : std::span<const std::string_view>(kUnit);
    if (!checkObjectMembers(reader, object, members, members,
                            cell ? "wind table's cell" : "wind table's column unit", context))
    {
        return;
    }
    edit.column = reader.string(object, "column", context);
    checkOneOf(reader, edit.column, kGuiWindColumns, "column", "wind table's edit", context);
    if (cell)
    {
        edit.row  = reader.integer(object, "row", context);
        edit.text = reader.string(object, "text", context);
    }
    else
    {
        edit.unit = reader.string(object, "unit", context);
    }
}

/// An edit of the wind editor: an object with exactly one member, of kWindEditSpecs.
[[nodiscard]] GuiWindEdit windEdit(JsonReader& reader, const json& object, std::string_view context)
{
    constexpr std::array<std::string_view, 2> kReferences{"MSL", "AGL"};
    constexpr std::array<std::string_view, 2> kYesNo{"yes", "no"};
    GuiWindEdit                               edit;
    if (!object.is_object() || object.size() != 1)
    {
        reader.failure(context, "an edit of the wind editor has exactly one member");
        return edit;
    }
    const std::string                   key = object.begin().key();
    const std::span<const WindEditSpec> specs(kWindEditSpecs);
    const auto found = std::ranges::find(specs, std::string_view(key), &WindEditSpec::name);
    if (found == specs.end())
    {
        reader.failure(context, std::format(R"(the wind editor has no edit "{}")", key));
        return edit;
    }
    edit.kind = found->kind;
    switch (edit.kind)
    {
        case GuiWindEditKind::ALTITUDE_REFERENCE:
            edit.altitudeReference = reader.string(object, key, context);
            checkOneOf(reader, edit.altitudeReference, kReferences, key, "wind edit", context);
            break;
        case GuiWindEditKind::ADD_LEVEL:
            static_cast<void>(trueMember(reader, object, key, context));
            break;
        case GuiWindEditKind::DELETE_LEVEL:
        case GuiWindEditKind::DELETE_ROW:
            edit.row = reader.integer(object, key, context);
            break;
        case GuiWindEditKind::CELL:
        case GuiWindEditKind::COLUMN_UNIT:
            readWindCell(reader, object.at(key), edit, context);
            break;
        case GuiWindEditKind::RESET_LEVELS:
            edit.resetQuestion = confirmAnswer(reader, object.at(key), kYesNo, context);
            break;
        case GuiWindEditKind::IMPORT_LEVELS:
            edit.importLevels = windImportAnswer(reader, object.at(key), context);
            break;
    }
    return edit;
}

/// The wind editor's answer: {"edits": [...], "button": "close"}
/// (SimulationQuestions.windEditor()).
[[nodiscard]] GuiWindEditorAnswer windEditorAnswer(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"edits", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 1> kButtons{"close"};
    GuiWindEditorAnswer                       answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "wind editor's answer", context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(windEdit(reader, edit, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "wind editor's answer", context);
    return answer;
}

/// The names of a lookup action by kind (SimulationQuestions.lookupAction()).
struct LookupActionSpec
{
    GuiLookupActionKind kind{GuiLookupActionKind::CLEAR};
    std::string_view    name;
};

constexpr std::array kLookupActionSpecs{
    LookupActionSpec{.kind = GuiLookupActionKind::SEPARATOR, .name = "separator"},
    LookupActionSpec{.kind = GuiLookupActionKind::LOAD, .name = "load"},
    LookupActionSpec{.kind = GuiLookupActionKind::TEXT, .name = "text"},
    LookupActionSpec{.kind = GuiLookupActionKind::REFRESH, .name = "refresh"},
    LookupActionSpec{.kind = GuiLookupActionKind::CLEAR, .name = "clear"},
};

/// An action of a section of the lookup dialog: an object with exactly one member, of
/// kLookupActionSpecs.
[[nodiscard]] GuiLookupAction lookupAction(JsonReader& reader, const json& object,
                                           std::string_view context)
{
    GuiLookupAction action;
    if (!object.is_object() || object.size() != 1)
    {
        reader.failure(context, "a lookup action has exactly one member");
        return action;
    }
    const std::string                       key = object.begin().key();
    const std::span<const LookupActionSpec> specs(kLookupActionSpecs);
    const auto found = std::ranges::find(specs, std::string_view(key), &LookupActionSpec::name);
    if (found == specs.end())
    {
        reader.failure(context, std::format(R"(the lookup dialog has no action "{}")", key));
        return action;
    }
    action.kind = found->kind;
    switch (action.kind)
    {
        case GuiLookupActionKind::SEPARATOR:
        case GuiLookupActionKind::TEXT:
            action.text = reader.string(object, key, context);
            break;
        case GuiLookupActionKind::LOAD:
            action.file = fileAnswer(reader, object.at(key), context);
            break;
        case GuiLookupActionKind::REFRESH:
        case GuiLookupActionKind::CLEAR:
            static_cast<void>(trueMember(reader, object, key, context));
            break;
    }
    return action;
}

/// The lookup dialog's answer: {"drag": [...], "stability": [...], "button": "ok" | "cancel"}
/// (SimulationQuestions.lookup()).
[[nodiscard]] GuiLookupAnswer lookupAnswer(JsonReader& reader, const json& object,
                                           std::string_view context)
{
    constexpr std::array<std::string_view, 3> kMembers{"drag", "stability", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    GuiLookupAnswer                           answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "lookup dialog's answer", context))
    {
        return answer;
    }
    for (const auto& [name, section] :
         {std::pair{std::string_view("drag"), &answer.drag},
          std::pair{std::string_view("stability"), &answer.stability}})
    {
        if (JsonReader::optionalMember(object, name) == nullptr)
        {
            continue;
        }
        std::vector<GuiLookupAction> actions;
        for (const json& action : reader.array(object, name, context))
        {
            actions.push_back(lookupAction(reader, action, context));
        }
        *section = std::move(actions);
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "lookup dialog's answer", context);
    return answer;
}

/// A field edit: {"field": a property of kGuiSettingsFields, and the members of its kind}
/// (SimulationQuestions.fieldEdit()).
void readFieldEdit(JsonReader& reader, const json& object, GuiSettingsEdit& edit,
                   std::string_view context)
{
    edit.field                         = reader.string(object, "field", context);
    const GuiSettingsField* const spec = guiSettingsField(edit.field);
    if (spec == nullptr)
    {
        reader.failure(context, std::format("the settings dialog has no field {}", edit.field));
        return;
    }
    constexpr std::array<std::string_view, 3> kSpinner{"field", "text", "unit"};
    constexpr std::array<std::string_view, 2> kSpinnerRequired{"field", "text"};
    constexpr std::array<std::string_view, 2> kCheckBox{"field", "checked"};
    constexpr std::array<std::string_view, 2> kComboBox{"field", "item"};
    switch (spec->kind)
    {
        case GuiSettingsFieldKind::SPINNER:
            checkObjectMembers(reader, object, kSpinner, kSpinnerRequired, "spinner's edit",
                               context);
            edit.text = reader.string(object, "text", context);
            edit.unit = reader.optionalString(object, "unit", context);
            return;
        case GuiSettingsFieldKind::CHECK_BOX:
            checkObjectMembers(reader, object, kCheckBox, kCheckBox, "check box's edit", context);
            edit.checked = reader.boolean(object, "checked", context);
            return;
        case GuiSettingsFieldKind::COMBO_BOX:
        {
            checkObjectMembers(reader, object, kComboBox, kComboBox, "combo box's edit", context);
            edit.item                            = reader.string(object, "item", context);
            const std::vector<std::string> items = Strings::split(spec->items, ' ');
            if (std::ranges::find(items, *edit.item) == items.end())
            {
                reader.failure(context, std::format("the combo box {} has no item {}", edit.field,
                                                    *edit.item));
            }
            return;
        }
    }
}

/// The edit "randomSeed": {"fixed": true, "text": <an integer>} or {"fixed": false}
/// (SimulationQuestions.randomSeedEdit()).
void readRandomSeed(JsonReader& reader, const json& object, GuiSettingsEdit& edit,
                    std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"fixed", "text"};
    constexpr std::array<std::string_view, 1> kRequired{"fixed"};
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "random seed", context))
    {
        return;
    }
    edit.seedFixed = reader.boolean(object, "fixed", context);
    edit.seedText  = reader.optionalString(object, "text", context);
    if (edit.seedFixed != edit.seedText.has_value())
    {
        reader.failure(context,
                       "a fixed seed has its text (the box draws a random one), one that "
                       "is not fixed none");
    }
    // Integer.parseInt(text.trim()).
    if (edit.seedText && !Strings::parseInt(Strings::trim(*edit.seedText)).has_value())
    {
        reader.failure(context, std::format("the seed '{}' is no integer", *edit.seedText));
    }
}

/// An edit of a configurator (AnalysisTools.configuratorEdit()): {"field": one of
/// kGuiConfiguratorFields, "text"}, and "unit" for a number row with a unit selector (not the fin
/// set name, not a count of Stop Simulation, whose text is an integer: Integer.parseInt()).
[[nodiscard]] GuiConfiguratorEdit configuratorEdit(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    constexpr std::array<std::string_view, 2> kPlain{"field", "text"};
    constexpr std::array<std::string_view, 3> kWithUnit{"field", "text", "unit"};
    GuiConfiguratorEdit                       edit;
    if (!object.is_object())
    {
        reader.failure(context, "an edit of a configurator is not an object");
        return edit;
    }
    edit.field = reader.string(object, "field", context);
    checkOneOf(reader, edit.field, kGuiConfiguratorFields, "field", "configurator's edit", context);
    const bool count = contains(kGuiConfiguratorCountFields, edit.field);
    if (edit.field == "finSetName" || count)
    {
        checkObjectMembers(reader, object, kPlain, kPlain, "configurator's edit", context);
    }
    else
    {
        checkObjectMembers(reader, object, kWithUnit, kPlain, "configurator's edit", context);
    }
    edit.text = reader.string(object, "text", context);
    edit.unit = reader.optionalString(object, "unit", context);
    if (count && !Strings::parseInt(Strings::trim(edit.text)).has_value())
    {
        reader.failure(
            context, std::format("the field {} takes an integer, not '{}'", edit.field, edit.text));
    }
    return edit;
}

/// A configurator's answer: {"edits": [...], "button": "close"} (AnalysisTools.configurator()).
[[nodiscard]] GuiConfiguratorAnswer configuratorAnswer(JsonReader& reader, const json& object,
                                                       std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"edits", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 1> kClose{"close"};
    GuiConfiguratorAnswer                     answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "configurator's answer", context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(configuratorEdit(reader, edit, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kClose, "button", "configurator's answer", context);
    return answer;
}

/// The members of an edit of the simulation extensions (version 6, AnalysisTools.extensionEdit()):
/// "extensionMenu" {"path": [the texts from the menu's top, at least one], "configurator"
/// (optional)}, "configureExtension" {"row", "configurator"}, "deleteExtension" {"row"}.
void readExtensionEdit(JsonReader& reader, const json& object, GuiSettingsEdit& edit,
                       std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMenu{"path", "configurator"};
    constexpr std::array<std::string_view, 1> kMenuRequired{"path"};
    constexpr std::array<std::string_view, 2> kConfigure{"row", "configurator"};
    constexpr std::array<std::string_view, 1> kDelete{"row"};
    switch (edit.kind)
    {
        case GuiSettingsEditKind::EXTENSION_MENU:
            if (checkObjectMembers(reader, object, kMenu, kMenuRequired, "extension menu's item",
                                   context))
            {
                edit.extensionPath = reader.strings(object, "path", context);
                if (edit.extensionPath.empty())
                {
                    reader.failure(context, "an item of Add extension needs its path");
                }
            }
            break;
        case GuiSettingsEditKind::CONFIGURE_EXTENSION:
            checkObjectMembers(reader, object, kConfigure, kConfigure, "extension's Configure",
                               context);
            edit.extensionRow = reader.integer(object, "row", context);
            break;
        default:
            checkObjectMembers(reader, object, kDelete, kDelete, "extension's Delete", context);
            edit.extensionRow = reader.integer(object, "row", context);
            break;
    }
    if (edit.extensionRow < 0)
    {
        reader.failure(context, "an extension's row is a row, from 0");
    }
    if (const json* const configurator = JsonReader::optionalMember(object, "configurator"))
    {
        edit.configurator = configuratorAnswer(reader, *configurator, context);
    }
}

/// The kinds of the settings dialog's edits by the member that names them, in the order the tool
/// tells them apart (SimulationQuestions.settingsEdit(); the extensions' last, version 6's).
struct SettingsEditSpec
{
    GuiSettingsEditKind kind{GuiSettingsEditKind::NAME};
    std::string_view    name;
};

constexpr std::array kSettingsEditSpecs{
    SettingsEditSpec{.kind = GuiSettingsEditKind::FIELD, .name = "field"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::NAME, .name = "name"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::CONFIGURATION, .name = "configuration"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::TAB, .name = "tab"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::WIND_MODEL, .name = "windModel"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::RANDOM_SEED, .name = "randomSeed"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::DEFAULTS, .name = "defaults"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::WIND_LEVELS, .name = "windLevels"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::LOOKUP, .name = "lookup"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::EXTENSION_MENU, .name = "extensionMenu"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::CONFIGURE_EXTENSION,
                     .name = "configureExtension"},
    SettingsEditSpec{.kind = GuiSettingsEditKind::DELETE_EXTENSION, .name = "deleteExtension"},
};

/// The members of an edit that is not a field's, of kind @p edit.kind.
void readSettingsEditMembers(JsonReader& reader, const json& object, GuiSettingsEdit& edit,
                             std::string_view key, std::string_view context)
{
    constexpr std::array<std::string_view, 3> kPages{"launchConditions", "simulationOptions",
                                                     "warnings"};
    constexpr std::array<std::string_view, 2> kWindModels{"AVERAGE", "MULTI_LEVEL"};
    constexpr std::array<std::string_view, 2> kDefaults{"reset", "save"};
    constexpr std::array<std::string_view, 2> kDefaultsMembers{"defaults", "panel"};
    const std::array<std::string_view, 1>     single{key};
    if (edit.kind == GuiSettingsEditKind::DEFAULTS)
    {
        checkObjectMembers(reader, object, kDefaultsMembers, kDefaultsMembers, "defaults edit",
                           context);
    }
    else
    {
        checkObjectMembers(reader, object, single, single, "settings edit", context);
    }
    switch (edit.kind)
    {
        case GuiSettingsEditKind::NAME:
            edit.name = reader.string(object, key, context);
            if (edit.name.empty())
            {
                reader.failure(context, "an empty name leaves the simulation's name as it is");
            }
            break;
        case GuiSettingsEditKind::CONFIGURATION:
            edit.configuration = reader.integer(object, key, context);
            if (edit.configuration < 0)
            {
                reader.failure(context, "the configuration is a row, from 0");
            }
            break;
        case GuiSettingsEditKind::TAB:
            edit.tab = reader.string(object, key, context);
            checkOneOf(reader, edit.tab, kPages, key, "settings edit", context);
            break;
        case GuiSettingsEditKind::WIND_MODEL:
            edit.windModel = reader.string(object, key, context);
            checkOneOf(reader, edit.windModel, kWindModels, key, "settings edit", context);
            break;
        case GuiSettingsEditKind::RANDOM_SEED:
            readRandomSeed(reader, reader.object(object, key, context), edit, context);
            break;
        case GuiSettingsEditKind::DEFAULTS:
            edit.defaults = reader.string(object, "defaults", context);
            checkOneOf(reader, edit.defaults, kDefaults, "defaults", "settings edit", context);
            edit.tab = reader.string(object, "panel", context);
            checkOneOf(reader, edit.tab, kPages, "panel", "settings edit", context);
            break;
        case GuiSettingsEditKind::WIND_LEVELS:
            edit.windLevels =
                windEditorAnswer(reader, reader.object(object, key, context), context);
            break;
        case GuiSettingsEditKind::LOOKUP:
            edit.lookup = lookupAnswer(reader, reader.object(object, key, context), context);
            break;
        case GuiSettingsEditKind::EXTENSION_MENU:
        case GuiSettingsEditKind::CONFIGURE_EXTENSION:
        case GuiSettingsEditKind::DELETE_EXTENSION:
            readExtensionEdit(reader, reader.object(object, key, context), edit, context);
            break;
        case GuiSettingsEditKind::FIELD:
            break;
    }
}

/// An edit of the settings dialog of a scenario of version @p version: exactly one of the members
/// of kSettingsEditSpecs ("field" with the members of its field, "defaults" with "panel"; the edits
/// of the extensions from version 6 on).
[[nodiscard]] GuiSettingsEdit settingsEdit(JsonReader& reader, const json& object, int version,
                                           std::string_view context)
{
    GuiSettingsEdit edit;
    if (!object.is_object())
    {
        reader.failure(context, "an edit of the settings dialog is not an object");
        return edit;
    }
    const std::span<const SettingsEditSpec> specs(kSettingsEditSpecs);
    const auto                              found = std::ranges::find_if(
        specs, [&object](const SettingsEditSpec& spec) { return object.contains(spec.name); });
    if (found == specs.end())
    {
        reader.failure(context, "an edit of the settings dialog the tool does not know");
        return edit;
    }
    edit.kind = found->kind;
    if (isGuiExtensionEdit(edit) && version < 6)
    {
        reader.failure(context,
                       std::format("the settings dialog's edit {} is version 6's", found->name));
    }
    if (edit.kind == GuiSettingsEditKind::FIELD)
    {
        readFieldEdit(reader, object, edit, context);
    }
    else
    {
        readSettingsEditMembers(reader, object, edit, found->name, context);
    }
    return edit;
}

/// The settings dialog's answer: {"edits": [...], "button": "ok" | "cancel", "run": {"button":
/// "cancel"} (OK only), "discard": {"button": "yes", "doNotAskAgain"} (Cancel only)}
/// (SimulationQuestions.settings(), ok(), cancel(), run()), in a scenario of version @p version;
/// an answer that edits the extensions ends with OK (QtRocket's Cancel undoes the edit,
/// SimulationExtensionList; OpenRocket's keeps it).
[[nodiscard]] GuiSettingsAnswer settingsAnswer(JsonReader& reader, const json& object, int version,
                                               std::string_view context)
{
    constexpr std::array<std::string_view, 4> kMembers{"edits", "button", "run", "discard"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    constexpr std::array<std::string_view, 1> kRunMembers{"button"};
    constexpr std::array<std::string_view, 1> kRunButtons{"cancel"};
    constexpr std::array<std::string_view, 1> kYes{"yes"};
    GuiSettingsAnswer                         answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "settings dialog's answer",
                            context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(settingsEdit(reader, edit, version, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "settings dialog's answer", context);
    if (answer.button == "cancel" && std::ranges::any_of(answer.edits, isGuiExtensionEdit))
    {
        reader.failure(context,
                       "an edit of the simulation extensions is followed by OK: QtRocket's "
                       "Cancel undoes it (SimulationExtensionList), OpenRocket's keeps it");
    }
    if (const json* const run = JsonReader::optionalMember(object, "run");
        run != nullptr &&
        checkObjectMembers(reader, *run, kRunMembers, kRunMembers, "run dialog's answer", context))
    {
        answer.run = reader.string(*run, "button", context);
        checkOneOf(reader, *answer.run, kRunButtons, "button", "run dialog's answer", context);
    }
    if (const json* const discard = JsonReader::optionalMember(object, "discard"))
    {
        answer.discard = confirmAnswer(reader, *discard, kYes, context);
    }
    if ((answer.button == "ok" && answer.discard) || (answer.button == "cancel" && answer.run))
    {
        reader.failure(context, R"(OK asks no discard question, and Cancel runs nothing)");
    }
    return answer;
}

/// The answer of the step @p object of kind @p kind of the simulations tab of a scenario of
/// version @p version into @p step: the settings dialog's (New, Edit; required) or the delete
/// confirmation's (Delete, Cut; left out once its "Do not ask me again" was ticked).
void readSimulationAnswer(JsonReader& reader, const json& object, int version,
                          std::string_view context, GuiScenarioStep& step)
{
    constexpr std::array<std::string_view, 2> kOkCancel{"ok", "cancel"};
    if (step.kind == GuiStepKind::NEW_SIMULATION || step.kind == GuiStepKind::EDIT_SIMULATION)
    {
        if (const json* const answer = reader.member(object, "answer", context))
        {
            step.settings = settingsAnswer(reader, *answer, version, context);
        }
        return;
    }
    if (const json* const answer = JsonReader::optionalMember(object, "answer"))
    {
        step.confirm = confirmAnswer(reader, *answer, kOkCancel, context);
    }
}

/// The rows of a selectSimulations step: [{"row", "with"}] (Scenario.simulationRow()).
[[nodiscard]] std::vector<GuiRowClick> rowClicks(JsonReader& reader, const json& object,
                                                 std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"row", "with"};
    constexpr std::array<std::string_view, 1> kRequired{"row"};
    constexpr std::array<std::string_view, 2> kKeys{"ctrl", "shift"};
    std::vector<GuiRowClick>                  rows;
    for (const json& row : reader.array(object, "rows", context))
    {
        if (!checkObjectMembers(reader, row, kMembers, kRequired, "row", context))
        {
            continue;
        }
        GuiRowClick click{.row  = reader.integer(row, "row", context),
                          .with = reader.optionalString(row, "with", context).value_or("")};
        if (!click.with.empty())
        {
            checkOneOf(reader, click.with, kKeys, "with", "row", context);
        }
        rows.push_back(std::move(click));
    }
    return rows;
}

// --------------------------------------------------------------- the answers of version 4
//
// The answers of the Design tab's steps and dialogs, as the tool's AppearanceSteps, DesignTab and
// DesignQuestions take them (README.md of the tool, "Version 4"), with the refusals of OpenRocket
// bugs that need no design to decide (bugs 60, 66, 78, 82 and 99).

/// The unit of the bulk density that OpenRocket gets wrong (bug 99: 1,000,999 kg/m3).
constexpr std::string_view kKilogramsPerCubicCentimetre = "kg/cm\u00b3";

/// A typed value of a dialog of version 4 ({"text", "unit"}), left out or one; refused in
/// kg/cm3 (bug 99: OpenRocket's kg/cm3 is 1,000,999 kg/m3, QtRocket's 1,000,000).
[[nodiscard]] std::optional<GuiTypedValue> designTyped(JsonReader& reader, const json& object,
                                                       std::string_view key,
                                                       std::string_view context)
{
    std::optional<GuiTypedValue> value = reader.optionalTyped(object, key, context);
    if (value && value->unit == kKilogramsPerCubicCentimetre)
    {
        reader.failure(context,
                       "bug 99: OpenRocket's kg/cm3 is 1,000,999 kg/m3 (QtRocket's "
                       "1,000,000): type the value in another unit");
    }
    return value;
}

/// A colour chooser's answer: {"rgb": [r, g, b] (each 0 to 255), "button": "ok" | "cancel"}
/// (DesignQuestions.colorChooser()).
[[nodiscard]] GuiColorAnswer colorAnswer(JsonReader& reader, const json& object,
                                         std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"rgb", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    GuiColorAnswer                            answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "colour chooser's answer",
                            context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "rgb") != nullptr)
    {
        const std::vector<int> rgb = reader.integers(object, "rgb", context);
        if (rgb.size() != 3 ||
            std::ranges::any_of(rgb, [](int value) { return value < 0 || value > 255; }))
        {
            reader.failure(context, R"(a colour is "rgb": [r, g, b], each from 0 to 255)");
        }
        else
        {
            answer.rgb = std::array<int, 3>{rgb[0], rgb[1], rgb[2]};
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "colour chooser's answer", context);
    return answer;
}

/// The name of the value member @p value of an appearance edit.
[[nodiscard]] std::string_view appearanceValueName(GuiAppearanceValue value) noexcept
{
    switch (value)
    {
        case GuiAppearanceValue::CHECKED:
            return "checked";
        case GuiAppearanceValue::ITEM:
            return "item";
        case GuiAppearanceValue::COLOR:
            return "color";
        case GuiAppearanceValue::FILE:
            return "file";
        case GuiAppearanceValue::TEXT:
            return "text";
        case GuiAppearanceValue::CLICK:
            return "click";
    }
    return {};
}

/// The item of an appearance edit of the combo box @p field: a name of its items, for the
/// texture box a decal image's name or null ("<none>"); a null item of another box is refused
/// (bug 57: OpenRocket's "Default style" row of the line style is blank and inert).
void readAppearanceItem(JsonReader& reader, const json& object, const GuiAppearanceField& field,
                        GuiAppearanceEdit& edit, std::string_view context)
{
    const bool texture = field.name == "textureDropDown";
    if (JsonReader::optionalMember(object, "item") == nullptr)
    {
        if (!texture)
        {
            reader.failure(context, std::format("the combo box {} has no item null{}", field.name,
                                                field.name == "LineStyle"
                                                    ? " (bug 57: OpenRocket's \"Default style\" "
                                                      "row is blank and does nothing)"
                                                    : ""));
        }
        return;
    }
    edit.item = reader.string(object, "item", context);
    if (texture)
    {
        if (edit.item->empty())
        {
            reader.failure(context, "the texture box's item is a decal image's name or null");
        }
        return;
    }
    const std::vector<std::string> items = Strings::split(field.items, ' ');
    if (std::ranges::find(items, *edit.item) == items.end())
    {
        reader.failure(context,
                       std::format("the combo box {} has no item {}", field.name, *edit.item));
    }
}

/// An edit of the Appearance tab (an appearance step's "edit"): {"field", "side" (exactly for a
/// widget of a side: "outside" or "inside"), and its value member} (AppearanceSteps.edit()); the
/// inside's "Use default appearance" ticked is refused (bug 60: OpenRocket's clears the outside
/// appearance).
[[nodiscard]] GuiAppearanceEdit appearanceEdit(JsonReader& reader, const json& object,
                                               std::string_view context)
{
    constexpr std::array<std::string_view, 2> kSides{"outside", "inside"};
    GuiAppearanceEdit                         edit;
    if (!object.is_object())
    {
        reader.failure(context, "an appearance edit is not an object");
        return edit;
    }
    edit.field                           = reader.string(object, "field", context);
    const GuiAppearanceField* const spec = guiAppearanceField(edit.field);
    if (spec == nullptr)
    {
        reader.failure(context, std::format("the Appearance tab has no field {}", edit.field));
        return edit;
    }
    const std::string_view        value = appearanceValueName(spec->value);
    std::vector<std::string_view> members{"field", value};
    if (spec->sided)
    {
        members.emplace_back("side");
    }
    std::vector<std::string_view> allowed = members;
    if (spec->value == GuiAppearanceValue::TEXT)
    {
        allowed.emplace_back("unit");
    }
    checkObjectMembers(reader, object, allowed, members, "appearance edit", context);
    if (spec->sided)
    {
        edit.side = reader.string(object, "side", context);
        checkOneOf(reader, edit.side, kSides, "side", "appearance edit", context);
    }
    switch (spec->value)
    {
        case GuiAppearanceValue::CHECKED:
            edit.checked = reader.boolean(object, "checked", context);
            if (edit.field == "materialDefault" && edit.checked && edit.side == "inside")
            {
                reader.failure(context,
                               "bug 60: OpenRocket's \"Use default appearance\" of the "
                               "inside clears the outside appearance");
            }
            break;
        case GuiAppearanceValue::ITEM:
            readAppearanceItem(reader, object, *spec, edit, context);
            break;
        case GuiAppearanceValue::COLOR:
            edit.color = colorAnswer(reader, reader.object(object, "color", context), context);
            break;
        case GuiAppearanceValue::FILE:
            edit.file = fileAnswer(reader, reader.object(object, "file", context), context);
            break;
        case GuiAppearanceValue::TEXT:
            edit.text = reader.string(object, "text", context);
            edit.unit = reader.optionalString(object, "unit", context);
            if (edit.unit == kKilogramsPerCubicCentimetre)
            {
                reader.failure(context, "bug 99: OpenRocket's kg/cm3 is 1,000,999 kg/m3");
            }
            break;
        case GuiAppearanceValue::CLICK:
            static_cast<void>(trueMember(reader, object, "click", context));
            break;
    }
    return edit;
}

/// The scale dialog's answer: {"scope", "multiplier", "from", "to", "scaleMass",
/// "scaleOffsets", "button": "scale" | "cancel"} (DesignQuestions.scaleDialog()).
[[nodiscard]] GuiScaleAnswer scaleAnswer(JsonReader& reader, const json& object,
                                         std::string_view context)
{
    constexpr std::array<std::string_view, 7> kMembers{"scope",     "multiplier",   "from",  "to",
                                                       "scaleMass", "scaleOffsets", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"scale", "cancel"};
    GuiScaleAnswer                            answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "scale dialog's answer", context))
    {
        return answer;
    }
    answer.scope = reader.optionalString(object, "scope", context);
    if (answer.scope)
    {
        checkOneOf(reader, *answer.scope, kGuiScaleScopes, "scope", "scale dialog's answer",
                   context);
    }
    answer.multiplier = designTyped(reader, object, "multiplier", context);
    answer.from       = designTyped(reader, object, "from", context);
    answer.to         = designTyped(reader, object, "to", context);
    if (JsonReader::optionalMember(object, "scaleMass") != nullptr)
    {
        answer.scaleMass = reader.boolean(object, "scaleMass", context);
    }
    if (JsonReader::optionalMember(object, "scaleOffsets") != nullptr)
    {
        answer.scaleOffsets = reader.boolean(object, "scaleOffsets", context);
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "scale dialog's answer", context);
    return answer;
}

/// The material types of the custom material dialog's type box and of the Materials page's rows.
constexpr std::array<std::string_view, 3> kMaterialTypes{"BULK", "SURFACE", "LINE"};

/// The custom material dialog's answer: {"name", "type", "density", "shearModulus", "group",
/// "addToDatabase", "button": "ok" | "cancel"} (DesignQuestions.customMaterial()). OK without a
/// name is refused (bug 78: OpenRocket takes a material without a name): a name that is blank,
/// and for a dialog that opens with an empty name (@p opensEmpty: a combo's "Add custom
/// material", the Materials page's New) none at all.
[[nodiscard]] GuiCustomMaterialAnswer customMaterialAnswer(JsonReader& reader, const json& object,
                                                           bool             opensEmpty,
                                                           std::string_view context)
{
    constexpr std::array<std::string_view, 7> kMembers{
        "name", "type", "density", "shearModulus", "group", "addToDatabase", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    GuiCustomMaterialAnswer                   answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "custom material's answer",
                            context))
    {
        return answer;
    }
    answer.name = reader.optionalString(object, "name", context);
    answer.type = reader.optionalString(object, "type", context);
    if (answer.type)
    {
        checkOneOf(reader, *answer.type, kMaterialTypes, "type", "custom material's answer",
                   context);
    }
    answer.density      = designTyped(reader, object, "density", context);
    answer.shearModulus = designTyped(reader, object, "shearModulus", context);
    answer.group        = reader.optionalString(object, "group", context);
    if (JsonReader::optionalMember(object, "addToDatabase") != nullptr)
    {
        answer.addToDatabase = reader.boolean(object, "addToDatabase", context);
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "custom material's answer", context);
    const bool blank = answer.name ? Strings::trim(*answer.name).empty() : opensEmpty;
    if (answer.button == "ok" && blank)
    {
        reader.failure(context,
                       "bug 78: OpenRocket takes a material without a name (QtRocket's "
                       "OK is disabled)");
    }
    return answer;
}

/// The names of the Materials page's actions by kind (DesignTab.materialsAction()).
struct MaterialsActionSpec
{
    GuiMaterialsActionKind kind{GuiMaterialsActionKind::SELECT_ROW};
    std::string_view       name;
};

constexpr std::array kMaterialsActionSpecs{
    MaterialsActionSpec{.kind = GuiMaterialsActionKind::SELECT_ROW, .name = "select"},
    MaterialsActionSpec{.kind = GuiMaterialsActionKind::NEW_MATERIAL, .name = "new"},
    MaterialsActionSpec{.kind = GuiMaterialsActionKind::EDIT_MATERIAL, .name = "edit"},
    MaterialsActionSpec{.kind = GuiMaterialsActionKind::DELETE_MATERIAL, .name = "delete"},
    MaterialsActionSpec{.kind = GuiMaterialsActionKind::REVERT_ALL, .name = "revertAll"},
};

/// The members of a Materials page action of kind @p action.kind, the value @p value of its one
/// member.
void readMaterialsActionValue(JsonReader& reader, const json& value, GuiMaterialsAction& action,
                              std::string_view context)
{
    constexpr std::array<std::string_view, 2> kRow{"material", "type"};
    constexpr std::array<std::string_view, 1> kDelete{"message"};
    constexpr std::array<std::string_view, 1> kOk{"ok"};
    constexpr std::array<std::string_view, 2> kYesNo{"yes", "no"};
    switch (action.kind)
    {
        case GuiMaterialsActionKind::SELECT_ROW:
            if (checkObjectMembers(reader, value, kRow, kRow, "Materials page's row", context))
            {
                action.material = reader.string(value, "material", context);
                action.type     = reader.string(value, "type", context);
                checkOneOf(reader, action.type, kMaterialTypes, "type", "Materials page's row",
                           context);
            }
            return;
        case GuiMaterialsActionKind::NEW_MATERIAL:
            action.custom = customMaterialAnswer(reader, value, true, context);
            return;
        case GuiMaterialsActionKind::EDIT_MATERIAL:
            action.custom = customMaterialAnswer(reader, value, false, context);
            return;
        case GuiMaterialsActionKind::DELETE_MATERIAL:
            if (checkObjectMembers(reader, value, kDelete, {}, "Materials page's Delete",
                                   context) &&
                value.contains("message"))
            {
                action.message = confirmAnswer(reader, value.at("message"), kOk, context);
            }
            return;
        case GuiMaterialsActionKind::REVERT_ALL:
            action.revertAll = confirmAnswer(reader, value, kYesNo, context);
            return;
    }
}

/// An action of the Materials page: an object with exactly one member, of
/// kMaterialsActionSpecs.
[[nodiscard]] GuiMaterialsAction materialsAction(JsonReader& reader, const json& object,
                                                 std::string_view context)
{
    GuiMaterialsAction action;
    if (!object.is_object() || object.size() != 1)
    {
        reader.failure(context, "a Materials page action has exactly one member");
        return action;
    }
    const std::string                          key = object.begin().key();
    const std::span<const MaterialsActionSpec> specs(kMaterialsActionSpecs);
    const auto found = std::ranges::find(specs, std::string_view(key), &MaterialsActionSpec::name);
    if (found == specs.end())
    {
        reader.failure(context, std::format(R"(the Materials page has no action "{}")", key));
        return action;
    }
    action.kind = found->kind;
    readMaterialsActionValue(reader, object.at(key), action, context);
    return action;
}

/// The Materials page's answer: {"actions": [...], "button": "ok"} (DesignTab.materials());
/// Cancel is refused (bug 82: OpenRocket's re-imports the preferences' snapshot and loses a user
/// material).
[[nodiscard]] GuiMaterialsAnswer materialsAnswer(JsonReader& reader, const json& object,
                                                 std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"actions", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    GuiMaterialsAnswer                        answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "Materials page's answer",
                            context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "actions") != nullptr)
    {
        for (const json& action : reader.array(object, "actions", context))
        {
            answer.actions.push_back(materialsAction(reader, action, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    if (answer.button != "ok")
    {
        reader.failure(context,
                       "the Preferences dialog is closed with ok (bug 82: OpenRocket's "
                       "Cancel re-imports the preferences' snapshot)");
    }
    return answer;
}

/// Whether @p field is a 3D control of View settings (version 5: the 3D rows' colour and reset
/// buttons, the level of detail and the check boxes of "3D Rendering" and the Advanced tab; the
/// tool's DesignTab.DISPLAY_3D_FIELDS).
[[nodiscard]] bool isDisplay3DField(std::string_view field) noexcept
{
    return field == "color3DButton" || field == "textColor3DButton" || field == "reset3DBgButton" ||
           field == "reset3DTextButton" || field == "renderQualityCombo" ||
           contains(kGuiDisplay3DCheckBoxes, field);
}

/// A 3D edit of the display settings dialog (version 5, DesignTab.displayEdit3D()) into @p edit:
/// {"field": "renderQualityCombo", "item": one of kGuiRenderQualities} or {"field": a check box of
/// kGuiDisplay3DCheckBoxes, "checked"}; false for another field (a colour or a reset button, read
/// as the 2D rows' are).
[[nodiscard]] bool readDisplay3DEdit(JsonReader& reader, const json& object, GuiDisplayEdit& edit,
                                     std::string_view context)
{
    constexpr std::array<std::string_view, 2> kItem{"field", "item"};
    constexpr std::array<std::string_view, 2> kChecked{"field", "checked"};
    if (edit.field == "renderQualityCombo")
    {
        edit.kind = GuiDisplayEditKind::ITEM;
        checkObjectMembers(reader, object, kItem, kItem, "display settings' edit", context);
        edit.item = reader.string(object, "item", context);
        checkOneOf(reader, edit.item, kGuiRenderQualities, "item", "level of detail", context);
        return true;
    }
    if (contains(kGuiDisplay3DCheckBoxes, edit.field))
    {
        edit.kind = GuiDisplayEditKind::CHECK;
        checkObjectMembers(reader, object, kChecked, kChecked, "display settings' edit", context);
        edit.checked = reader.boolean(object, "checked", context);
        return true;
    }
    return false;
}

/// An edit of the display settings dialog (DesignTab.displayEdit()): {"field": "color2DButton" |
/// "textColor2DButton", "color"}, {"field": "reset2DBgButton" | "reset2DTextButton", "click":
/// true} or {"field": "saveAsDefault", "confirm": yes or no, "message": ok (exactly after yes)};
/// in a scenario of version @p version 5 also the 3D controls (isDisplay3DField(): the 3D rows'
/// colour and reset buttons as the 2D rows', readDisplay3DEdit()).
[[nodiscard]] GuiDisplayEdit displayEdit(JsonReader& reader, const json& object, int version,
                                         std::string_view context)
{
    constexpr std::array<std::string_view, 2> kColor{"field", "color"};
    constexpr std::array<std::string_view, 2> kReset{"field", "click"};
    constexpr std::array<std::string_view, 3> kSave{"field", "confirm", "message"};
    constexpr std::array<std::string_view, 2> kSaveRequired{"field", "confirm"};
    constexpr std::array<std::string_view, 2> kYesNo{"yes", "no"};
    constexpr std::array<std::string_view, 1> kOk{"ok"};
    GuiDisplayEdit                            edit;
    if (!object.is_object())
    {
        reader.failure(context, "an edit of the display settings is not an object");
        return edit;
    }
    edit.field = reader.string(object, "field", context);
    if (isDisplay3DField(edit.field) && version != 5)
    {
        reader.failure(
            context, std::format("the display settings' 3D control {} is version 5's", edit.field));
        return edit;
    }
    if (readDisplay3DEdit(reader, object, edit, context))
    {
        return edit;
    }
    if (edit.field == "color2DButton" || edit.field == "textColor2DButton" ||
        edit.field == "color3DButton" || edit.field == "textColor3DButton")
    {
        edit.kind = GuiDisplayEditKind::COLOR;
        checkObjectMembers(reader, object, kColor, kColor, "display settings' edit", context);
        edit.color = colorAnswer(reader, reader.object(object, "color", context), context);
    }
    else if (edit.field == "reset2DBgButton" || edit.field == "reset2DTextButton" ||
             edit.field == "reset3DBgButton" || edit.field == "reset3DTextButton")
    {
        edit.kind = GuiDisplayEditKind::RESET;
        checkObjectMembers(reader, object, kReset, kReset, "display settings' edit", context);
        static_cast<void>(trueMember(reader, object, "click", context));
    }
    else if (edit.field == "saveAsDefault")
    {
        edit.kind = GuiDisplayEditKind::SAVE_AS_DEFAULT;
        checkObjectMembers(reader, object, kSave, kSaveRequired, "display settings' edit", context);
        edit.confirm =
            confirmAnswer(reader, reader.object(object, "confirm", context), kYesNo, context);
        if (const json* const message = JsonReader::optionalMember(object, "message"))
        {
            edit.message = confirmAnswer(reader, *message, kOk, context);
        }
        if (edit.message.has_value() != (edit.confirm.button == "yes"))
        {
            reader.failure(context, "Save as Default's message is answered exactly after yes");
        }
    }
    else
    {
        reader.failure(context, std::format("the display settings have no edit {}", edit.field));
    }
    return edit;
}

/// The display settings dialog's answer: {"edits": [...], "button": "ok" | "cancel"}
/// (DesignTab.viewSettings()), in a scenario of version @p version.
[[nodiscard]] GuiDisplaySettingsAnswer displaySettingsAnswer(JsonReader& reader, const json& object,
                                                             int version, std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"edits", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    GuiDisplaySettingsAnswer                  answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "display settings' answer",
                            context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(displayEdit(reader, edit, version, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "display settings' answer", context);
    return answer;
}

/// Whether @p name is a name in a directory: not empty, no separator, not "." or "..".
[[nodiscard]] bool isPlainName(std::string_view name) noexcept
{
    return !name.empty() && !name.contains('/') && !name.contains('\\') && name != "." &&
           name != "..";
}

/// The save chooser's answer of Save decal images...: {"file": a name, "button": "save"},
/// {"directory": "." or a name, "button": "open"} or {"button": "cancel"}
/// (DesignQuestions.saveChooser()).
[[nodiscard]] GuiSaveChooserAnswer saveChooserAnswer(JsonReader& reader, const json& object,
                                                     std::string_view context)
{
    constexpr std::array<std::string_view, 3> kMembers{"button", "file", "directory"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 3> kButtons{"save", "open", "cancel"};
    GuiSaveChooserAnswer                      answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "save chooser's answer", context))
    {
        return answer;
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "save chooser's answer", context);
    const bool file      = object.contains("file");
    const bool directory = object.contains("directory");
    if (file != (answer.button == "save") || directory != (answer.button == "open"))
    {
        reader.failure(context, R"(the save chooser's "save" has a "file", its "open" a )"
                                R"("directory", its "cancel" neither)");
        return answer;
    }
    if (file)
    {
        answer.file = reader.string(object, "file", context);
        if (!isPlainName(answer.file))
        {
            reader.failure(context, std::format("the save chooser's file is a name in the "
                                                "export directory, not '{}'",
                                                answer.file));
        }
    }
    if (directory)
    {
        answer.directory = reader.string(object, "directory", context);
        if (answer.directory != "." && !isPlainName(answer.directory))
        {
            reader.failure(context, std::format("the save chooser's directory is \".\" or a "
                                                "name in the export directory, not '{}'",
                                                answer.directory));
        }
    }
    return answer;
}

/// The file name of @p name, a decal image's name ("decals/small.png" gives "small.png").
[[nodiscard]] std::string_view baseNameOf(std::string_view name) noexcept
{
    const std::size_t slash = name.find_last_of("/\\");
    return slash == std::string_view::npos ? name : name.substr(slash + 1);
}

/// The images of an export answer: refused when two share a base name (bug 66: OpenRocket writes
/// them to one file).
void checkExportedNames(JsonReader& reader, std::span<const std::string> decals,
                        std::string_view context)
{
    std::vector<std::string_view> bases;
    for (const std::string& name : decals)
    {
        const std::string_view base = baseNameOf(name);
        if (decals.size() > 1 && std::ranges::find(bases, base) != bases.end())
        {
            reader.failure(context, std::format("bug 66: OpenRocket writes the images of the base "
                                                "name {} to one file",
                                                base));
        }
        bases.push_back(base);
    }
}

/// The answers of File > Save decal images...: {"decals": [...], "button": "ok" | "cancel",
/// "chooser" (exactly after ok), "overwrite": [...] (not after cancel)}
/// (DesignTab.exportDecals()); the overwrite questions' buttons are FileHelper's ("yes", "no")
/// for one image, OverwritePrompter's ("overwrite", "overwriteAll", "cancel") for several, and
/// either when "decals" is left out (every image of the document, whose number the scenario does
/// not tell).
[[nodiscard]] GuiExportDecalsAnswer exportDecalsAnswer(JsonReader& reader, const json& object,
                                                       std::string_view context)
{
    constexpr std::array<std::string_view, 4> kMembers{"decals", "button", "chooser", "overwrite"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    constexpr std::array<std::string_view, 2> kOneImage{"yes", "no"};
    constexpr std::array<std::string_view, 3> kSeveral{"overwrite", "overwriteAll", "cancel"};
    constexpr std::array<std::string_view, 5> kEither{"yes", "no", "overwrite", "overwriteAll",
                                                      "cancel"};
    GuiExportDecalsAnswer                     answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "decal export's answer", context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "decals") != nullptr)
    {
        answer.decals = reader.strings(object, "decals", context);
        checkExportedNames(reader, *answer.decals, context);
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "decal export's answer", context);
    const json* const chooser = JsonReader::optionalMember(object, "chooser");
    if ((chooser != nullptr) != (answer.button == "ok"))
    {
        reader.failure(context, "the save chooser is answered exactly after ok");
    }
    if (chooser != nullptr)
    {
        answer.chooser = saveChooserAnswer(reader, *chooser, context);
    }
    if (JsonReader::optionalMember(object, "overwrite") == nullptr)
    {
        return answer;
    }
    if (answer.button != "ok")
    {
        reader.failure(context, "a cancelled selection asks no overwrite question");
    }
    std::span<const std::string_view> buttons(kEither);
    if (answer.decals)
    {
        buttons = answer.decals->size() == 1 ? std::span<const std::string_view>(kOneImage)
                                             : std::span<const std::string_view>(kSeveral);
    }
    for (const json& overwrite : reader.array(object, "overwrite", context))
    {
        answer.overwrite.push_back(confirmAnswer(reader, overwrite, buttons, context));
    }
    return answer;
}

/// The answer of the step @p object of kind @p step.kind of the Design tab of a scenario of
/// version @p version into @p step.
void readDesignAnswer(JsonReader& reader, const json& object, int version, std::string_view context,
                      GuiScenarioStep& step)
{
    const json* const answer = reader.member(object, "answer", context);
    if (answer == nullptr)
    {
        return;
    }
    switch (step.kind)
    {
        case GuiStepKind::SCALE:
        case GuiStepKind::SCALE_FIN:
            step.scale = scaleAnswer(reader, *answer, context);
            break;
        case GuiStepKind::ADD_CUSTOM_MATERIAL:
            step.customMaterial = customMaterialAnswer(reader, *answer, true, context);
            break;
        case GuiStepKind::MATERIALS:
            step.materials = materialsAnswer(reader, *answer, context);
            break;
        case GuiStepKind::VIEW_SETTINGS:
            step.viewSettings = displaySettingsAnswer(reader, *answer, version, context);
            break;
        case GuiStepKind::EXPORT_DECALS:
            step.exportDecals = exportDecalsAnswer(reader, *answer, context);
            break;
        default:
            reader.failure(context, "the step takes no answer of the Design tab");
            break;
    }
}

/// The material combos whose "Add custom material" a step names by property
/// (DesignTab.addCustomMaterial()).
constexpr std::array<std::string_view, 3> kMaterialComboFields{"Material", "LineMaterial",
                                                               "FilletMaterial"};

// --------------------------------------------------------------- the steps of version 5
//
// The steps of the design view's 3D view, as the tool's Scenario (click3D()) and DesignView3D and
// DesignTab (the Graphics page) take them (README.md of the tool, "Version 5").

/// The keys of a key step (Scenario.step(): F on the 3D view, Escape in the design view).
constexpr std::array<std::string_view, 2> kViewKeys{"F", "Escape"};

/// An edit of the Graphics page (DesignTab.graphicsEdit()): {"field": a check box of
/// kGuiGraphicsBoxes, "checked"}, {"field": "renderQualityCombo", "item": one of
/// kGuiRenderQualities} or {"field": "dragSensitivitySpinner", "text": a number its spinner takes,
/// kGuiDragSensitivityMinimum to kGuiDragSensitivityMaximum (bug 124: a stored value above 5 stops
/// OpenRocket's Preferences from opening)}.
[[nodiscard]] GuiGraphicsEdit graphicsEdit(JsonReader& reader, const json& object,
                                           std::string_view context)
{
    constexpr std::array<std::string_view, 2> kChecked{"field", "checked"};
    constexpr std::array<std::string_view, 2> kItem{"field", "item"};
    constexpr std::array<std::string_view, 2> kText{"field", "text"};
    GuiGraphicsEdit                           edit;
    if (!object.is_object())
    {
        reader.failure(context, "an edit of the Graphics page is not an object");
        return edit;
    }
    edit.field = reader.string(object, "field", context);
    if (contains(kGuiGraphicsBoxes, edit.field))
    {
        checkObjectMembers(reader, object, kChecked, kChecked, "Graphics page's edit", context);
        edit.checked = reader.boolean(object, "checked", context);
    }
    else if (edit.field == "renderQualityCombo")
    {
        checkObjectMembers(reader, object, kItem, kItem, "Graphics page's edit", context);
        edit.item = reader.string(object, "item", context);
        checkOneOf(reader, edit.item, kGuiRenderQualities, "item", "level of detail", context);
    }
    else if (edit.field == "dragSensitivitySpinner")
    {
        checkObjectMembers(reader, object, kText, kText, "Graphics page's edit", context);
        edit.text                         = reader.string(object, "text", context);
        const std::optional<double> value = Strings::javaParseDouble(edit.text);
        // A NaN is no number the spinner takes either.
        const bool taken = value.has_value() && *value >= kGuiDragSensitivityMinimum &&
                           *value <= kGuiDragSensitivityMaximum;
        if (!taken)
        {
            reader.failure(context,
                           std::format("the drag sensitivity takes 0.05 to 5, not '{}' (a stored "
                                       "value above 5 stops OpenRocket's Preferences from "
                                       "opening: bug 124)",
                                       edit.text));
        }
    }
    else
    {
        reader.failure(context, std::format("the Graphics page has no edit {}", edit.field));
    }
    return edit;
}

/// The Graphics page's answer: {"edits": [...], "button": "ok"} (DesignTab.graphics(); bug 123:
/// OpenRocket's Cancel leaves the open 3D views with the discarded live settings).
[[nodiscard]] GuiGraphicsAnswer graphicsAnswer(JsonReader& reader, const json& object,
                                               std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"edits", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    GuiGraphicsAnswer                         answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "Graphics page's answer", context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(graphicsEdit(reader, edit, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    if (answer.button != "ok")
    {
        reader.failure(context,
                       "the Preferences dialog is closed with ok (bug 123: OpenRocket's Cancel "
                       "leaves the open 3D views with the discarded live settings)");
    }
    return answer;
}

/// The configuration dialog's answer of a double click: {"button": "ok"}
/// (DesignView3D.answerDoubleClickDialog()); its button.
[[nodiscard]] std::string doubleClickAnswer(JsonReader& reader, const json& object,
                                            std::string_view context)
{
    constexpr std::array<std::string_view, 1> kMembers{"button"};
    constexpr std::array<std::string_view, 1> kOk{"ok"};
    if (!checkObjectMembers(reader, object, kMembers, kMembers, "configuration dialog's answer",
                            context))
    {
        return {};
    }
    std::string button = reader.string(object, "button", context);
    checkOneOf(reader, button, kOk, "button", "configuration dialog's answer", context);
    return button;
}

/// A click on the 3D view (Scenario.click3D()): "path" a component path or null (a click on
/// nothing), "with" "shift" or "ctrl" (left out: none), "double" true (left out: a single click),
/// "answer" exactly for a double click; a double click is made on a component without a key
/// held, and a click on nothing holds no key.
[[nodiscard]] GuiClick3D click3DOf(JsonReader& reader, const json& object, std::string_view context)
{
    constexpr std::array<std::string_view, 2> kModifiers{"shift", "ctrl"};
    GuiClick3D                                click;
    const json* const                         path = reader.member(object, "path", context);
    if (path != nullptr && !path->is_null())
    {
        click.path = reader.path(*path, context);
    }
    if (JsonReader::optionalMember(object, "with") != nullptr)
    {
        click.with = reader.string(object, "with", context);
        checkOneOf(reader, click.with, kModifiers, "with", "click", context);
    }
    if (JsonReader::optionalMember(object, "double") != nullptr)
    {
        click.doubleClick = trueMember(reader, object, "double", context);
    }
    const json* const answer = JsonReader::optionalMember(object, "answer");
    if (answer != nullptr)
    {
        click.dialogButton = doubleClickAnswer(reader, *answer, context);
    }
    if (click.doubleClick != (answer != nullptr))
    {
        reader.failure(context,
                       "a double click, and only one, takes the answer that closes the "
                       "configuration dialog it opens");
    }
    if (click.doubleClick && (!click.with.empty() || !click.path))
    {
        reader.failure(context, "a double click is made on a component without a key held");
    }
    if (!click.path && !click.with.empty())
    {
        reader.failure(context,
                       std::format("a click on nothing holds no key ({}: OpenRocket's Shift+click "
                                   "on nothing leaves its click pending, its Ctrl+click clears the "
                                   "selection where QtRocket's changes nothing)",
                                   click.with));
    }
    return click;
}

// --------------------------------------------------------------- the answers of version 6
//
// The answers of the analysis tools' dialogs, as the tool's AnalysisTools, MonteCarloSetup,
// ComponentAnalysisConditions and RocketOptimization take them (README.md of the tool, "Version
// 6"), with the refusals of OpenRocket bugs that need no design to decide (bugs 146, 147, 148 and
// 153 at the Expression Builder's OK).

/// Whether @p text holds a character OpenRocket's saver writes unescaped into a custom
/// expression's <name>, <unit> or <expression> ('&', '<', '>': bug 153).
[[nodiscard]] bool holdsUnescapedCharacter(std::string_view text) noexcept
{
    return text.find_first_of("&<>") != std::string_view::npos;
}

/// The refusals of bugs 146 and 147 for the symbol @p symbol of an OK of the Expression Builder
/// (AnalysisTools.requireQtRocketsExpression()): a symbol named like a function, ignoring case
/// (the operators' texts before their '('), or of other than the ASCII letters and '_'.
void checkBuilderSymbol(JsonReader& reader, std::string_view symbol, std::string_view context)
{
    const std::string_view trimmed = Strings::trim(symbol);
    for (const CustomExpressionFunctions::Operator& op :
         CustomExpressionFunctions::availableOperators())
    {
        const std::size_t bracket = op.text.find('(');
        if (bracket != std::string_view::npos && bracket > 0 &&
            Strings::javaEqualsIgnoreCase(Strings::trim(op.text.substr(0, bracket)), trimmed))
        {
            reader.failure(context, std::format("bug 146: the symbol {} is named like the function "
                                                "{}",
                                                trimmed, op.text));
        }
    }
    const bool plain = std::ranges::all_of(trimmed, [](char c) {
        return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    });
    if (!plain)
    {
        reader.failure(context,
                       std::format("bug 147: the symbol {} holds other characters than the ASCII "
                                   "letters and '_'",
                                   trimmed));
    }
}

/// An edit of the Expression Builder's expression field (AnalysisTools.expressionEdit()): exactly
/// one of {"text"} (not the empty text), {"type"} (not the empty text), {"operator": one of the
/// Operator Selector's texts} and {"variable"}.
[[nodiscard]] GuiExpressionEdit expressionEdit(JsonReader& reader, const json& object,
                                               std::string_view context)
{
    struct Kind
    {
        GuiExpressionEditKind kind;
        std::string_view      name;
    };
    constexpr std::array kKinds{Kind{.kind = GuiExpressionEditKind::TEXT, .name = "text"},
                                Kind{.kind = GuiExpressionEditKind::TYPE, .name = "type"},
                                Kind{.kind = GuiExpressionEditKind::OPERATOR, .name = "operator"},
                                Kind{.kind = GuiExpressionEditKind::VARIABLE, .name = "variable"}};
    GuiExpressionEdit    edit;
    if (!object.is_object() || object.size() != 1)
    {
        reader.failure(context,
                       "an edit of the expression has exactly one of text, type, operator and "
                       "variable");
        return edit;
    }
    const std::span<const Kind> kinds(kKinds);
    const auto                  found = std::ranges::find_if(
        kinds, [&object](const Kind& kind) { return object.contains(kind.name); });
    if (found == kinds.end())
    {
        reader.failure(context, "an edit of the expression the tool does not know");
        return edit;
    }
    edit.kind = found->kind;
    edit.text = reader.string(object, found->name, context);
    if (edit.kind == GuiExpressionEditKind::TYPE && edit.text.empty())
    {
        reader.failure(context, "nothing to type");
    }
    if (edit.kind == GuiExpressionEditKind::OPERATOR &&
        std::ranges::none_of(CustomExpressionFunctions::availableOperators(),
                             [&edit](const CustomExpressionFunctions::Operator& op) {
                                 return op.text == edit.text;
                             }))
    {
        reader.failure(context, std::format("the Operator Selector has no row of {}", edit.text));
    }
    return edit;
}

/// The refusals of an OK of the Expression Builder that need no design
/// (AnalysisTools.requireQtRocketsExpression()): an insertion of a selector as the last edit of the
/// expression (bug 148: OpenRocket's OK keeps the expression of the last key release, without the
/// insertion), a symbol of bugs 146 and 147, and a name, unit or typed text with '&', '<' or '>'
/// (bug 153).
void checkBuilderOk(JsonReader& reader, const GuiExpressionBuilderAnswer& answer,
                    std::string_view context)
{
    if (!answer.expression.empty() &&
        (answer.expression.back().kind == GuiExpressionEditKind::OPERATOR ||
         answer.expression.back().kind == GuiExpressionEditKind::VARIABLE))
    {
        reader.failure(context,
                       "bug 148: OpenRocket's OK loses an insertion not followed by a typed "
                       "character (QtRocket's builder keeps what the field shows)");
    }
    if (answer.symbol)
    {
        checkBuilderSymbol(reader, *answer.symbol, context);
    }
    std::vector<std::string_view> texts;
    for (const std::optional<std::string>* const text : {&answer.name, &answer.unit})
    {
        if (text->has_value())
        {
            texts.emplace_back(**text);
        }
    }
    for (const GuiExpressionEdit& edit : answer.expression)
    {
        texts.emplace_back(edit.text);
    }
    if (std::ranges::any_of(texts, holdsUnescapedCharacter))
    {
        reader.failure(context,
                       "bug 153: a name, unit or expression holds '&', '<' or '>', which "
                       "OpenRocket's saver writes unescaped");
    }
}

/// The Expression Builder's answer: {"name", "symbol", "unit", "expression": [...], "button": "ok"
/// | "cancel"}, every member but "button" optional (AnalysisTools.builder()).
[[nodiscard]] GuiExpressionBuilderAnswer builderAnswer(JsonReader& reader, const json& object,
                                                       std::string_view context)
{
    constexpr std::array<std::string_view, 5> kMembers{"name", "symbol", "unit", "expression",
                                                       "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 2> kButtons{"ok", "cancel"};
    GuiExpressionBuilderAnswer                answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "Expression Builder's answer",
                            context))
    {
        return answer;
    }
    answer.name   = reader.optionalString(object, "name", context);
    answer.symbol = reader.optionalString(object, "symbol", context);
    answer.unit   = reader.optionalString(object, "unit", context);
    if (JsonReader::optionalMember(object, "expression") != nullptr)
    {
        for (const json& edit : reader.array(object, "expression", context))
        {
            answer.expression.push_back(expressionEdit(reader, edit, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kButtons, "button", "Expression Builder's answer", context);
    if (answer.button == "ok")
    {
        checkBuilderOk(reader, answer, context);
    }
    return answer;
}

/// The saver's names of the relative parameters (MonteCarloParameter's isRelative()), the only
/// ones a log-normal distribution may apply to.
[[nodiscard]] bool isRelativeParameter(std::string_view parameter) noexcept
{
    return std::ranges::any_of(kAllMonteCarloParameters, [parameter](MonteCarloParameter p) {
        return orkName(p) == parameter && isRelative(p);
    });
}

/// An edit of the Monte Carlo setup dialog's table (MonteCarloSetup.edit()): {"parameter",
/// "distribution"} (log-normal on a relative parameter only: the cell's DistributionComboBox
/// refuses it on another) or {"parameter", "spread": a finite text not below 0}.
[[nodiscard]] GuiMonteCarloEdit monteCarloEdit(JsonReader& reader, const json& object,
                                               std::string_view context)
{
    constexpr std::array<std::string_view, 3> kMembers{"parameter", "distribution", "spread"};
    constexpr std::array<std::string_view, 1> kRequired{"parameter"};
    GuiMonteCarloEdit                         edit;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "Monte Carlo edit", context))
    {
        return edit;
    }
    if (object.size() != 2)
    {
        reader.failure(context,
                       "an edit of the parameter table has the parameter and exactly one of "
                       "distribution and spread");
    }
    edit.parameter = reader.string(object, "parameter", context);
    checkOneOf(reader, edit.parameter, kGuiMonteCarloParameters, "parameter", "Monte Carlo edit",
               context);
    edit.distribution = reader.optionalString(object, "distribution", context);
    edit.spread       = reader.optionalString(object, "spread", context);
    if (edit.distribution)
    {
        checkOneOf(reader, *edit.distribution, kGuiMonteCarloDistributions, "distribution",
                   "Monte Carlo edit", context);
        if (*edit.distribution == "lognormal" && !isRelativeParameter(edit.parameter))
        {
            reader.failure(context, std::format("a log-normal distribution is for a relative "
                                                "parameter only, not {}",
                                                edit.parameter));
        }
    }
    if (edit.spread)
    {
        const std::optional<double> spread = Strings::javaParseDouble(*edit.spread);
        if (!spread || !std::isfinite(*spread) || !(*spread >= 0.0))
        {
            reader.failure(context, std::format("a spread is finite and not negative, not '{}' "
                                                "(the dialog would refuse the settings)",
                                                *edit.spread));
        }
    }
    return edit;
}

/// The Monte Carlo setup dialog's answer: {"runs" (an integer the spinner takes, 2 to 100000),
/// "seed" (an int: Integer.parseInt()), "edits": [...], "button": "close"}, every member but
/// "button" optional (MonteCarloSetup.answer(); Run, which would start an analysis, is no answer).
[[nodiscard]] GuiLandingDispersionAnswer landingDispersionAnswer(JsonReader&      reader,
                                                                 const json&      object,
                                                                 std::string_view context)
{
    constexpr std::array<std::string_view, 4> kMembers{"runs", "seed", "edits", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    GuiLandingDispersionAnswer                answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "Monte Carlo answer", context))
    {
        return answer;
    }
    answer.runs = reader.optionalString(object, "runs", context);
    if (answer.runs)
    {
        const std::optional<int> runs = Strings::parseInt(Strings::trim(*answer.runs));
        if (!runs || !MonteCarloSettings::isValidRunCount(*runs))
        {
            reader.failure(context,
                           std::format("the run count {} is refused (2 to 100000)", *answer.runs));
        }
    }
    answer.seed = reader.optionalString(object, "seed", context);
    if (answer.seed && !Strings::parseInt(Strings::trim(*answer.seed)).has_value())
    {
        reader.failure(context, std::format("a seed is an int, not '{}'", *answer.seed));
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(monteCarloEdit(reader, edit, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    if (answer.button != "close")
    {
        reader.failure(context,
                       "the Monte Carlo dialog is closed with close: no analysis runs (its "
                       "samples are QtRocket's own, U-M7-2, and its flights not reproducible "
                       "across the programs)");
    }
    return answer;
}

/// An edit of the component analysis dialog's General tab
/// (ComponentAnalysisConditions.edit()): {"worst"} or {"field": one of kGuiConditionFields,
/// "text", "unit": the unit chosen in its unit selector first}.
[[nodiscard]] GuiConditionEdit conditionEdit(JsonReader& reader, const json& object,
                                             std::string_view context)
{
    constexpr std::array<std::string_view, 1> kWorst{"worst"};
    constexpr std::array<std::string_view, 3> kField{"field", "text", "unit"};
    GuiConditionEdit                          edit;
    if (!object.is_object())
    {
        reader.failure(context, "an edit of the General tab is not an object");
        return edit;
    }
    if (object.contains("worst"))
    {
        checkObjectMembers(reader, object, kWorst, kWorst, "General tab's edit", context);
        edit.worst = reader.boolean(object, "worst", context);
        return edit;
    }
    checkObjectMembers(reader, object, kField, kField, "General tab's edit", context);
    edit.field = reader.string(object, "field", context);
    checkOneOf(reader, edit.field, kGuiConditionFields, "field", "General tab's edit", context);
    edit.text = reader.string(object, "text", context);
    edit.unit = reader.string(object, "unit", context);
    return edit;
}

/// The component analysis' answer: {"edits": [...], "button": "close"}
/// (ComponentAnalysisConditions.run()).
[[nodiscard]] GuiComponentAnalysisAnswer componentAnalysisAnswer(JsonReader&      reader,
                                                                 const json&      object,
                                                                 std::string_view context)
{
    constexpr std::array<std::string_view, 2> kMembers{"edits", "button"};
    constexpr std::array<std::string_view, 1> kRequired{"button"};
    constexpr std::array<std::string_view, 1> kClose{"close"};
    GuiComponentAnalysisAnswer                answer;
    if (!checkObjectMembers(reader, object, kMembers, kRequired, "component analysis' answer",
                            context))
    {
        return answer;
    }
    if (JsonReader::optionalMember(object, "edits") != nullptr)
    {
        for (const json& edit : reader.array(object, "edits", context))
        {
            answer.edits.push_back(conditionEdit(reader, edit, context));
        }
    }
    answer.button = reader.string(object, "button", context);
    checkOneOf(reader, answer.button, kClose, "button", "component analysis' answer", context);
    return answer;
}

/// The members of an optimization edit of kind @p edit.kind from its member's value @p value
/// (RocketOptimization.setup()).
void readOptimizationEditValue(JsonReader& reader, const json& value, GuiOptimizationEdit& edit,
                               std::string_view context)
{
    constexpr std::array<std::string_view, 2> kModifier{"component", "modifier"};
    constexpr std::array<std::string_view, 3> kRange{"row", "column", "text"};
    constexpr std::array<std::string_view, 2> kColumns{"min", "max"};
    constexpr std::array<std::string_view, 2> kTyped{"text", "unit"};
    constexpr std::array<std::string_view, 1> kChecked{"checked"};
    switch (edit.kind)
    {
        case GuiOptimizationEditKind::ADD_MODIFIER:
            if (checkObjectMembers(reader, value, kModifier, kModifier, "modifier", context))
            {
                edit.component = reader.path(value.at("component"), context);
                edit.modifier  = reader.string(value, "modifier", context);
            }
            return;
        case GuiOptimizationEditKind::RANGE:
            if (checkObjectMembers(reader, value, kRange, kRange, "range", context))
            {
                edit.row    = reader.integer(value, "row", context);
                edit.column = reader.string(value, "column", context);
                edit.text   = reader.string(value, "text", context);
                checkOneOf(reader, edit.column, kColumns, "column", "range", context);
            }
            return;
        case GuiOptimizationEditKind::SIMULATION:
        case GuiOptimizationEditKind::PARAMETER:
        case GuiOptimizationEditKind::GOAL:
            edit.item = value.is_string() ? value.get<std::string>() : std::string();
            if (!value.is_string())
            {
                reader.failure(context, "a box's item is a string");
            }
            if (edit.kind == GuiOptimizationEditKind::GOAL)
            {
                checkOneOf(reader, edit.item, kGuiOptimizationGoals, "goal", "optimization edit",
                           context);
            }
            return;
        case GuiOptimizationEditKind::SEEK:
            if (checkObjectMembers(reader, value, kTyped, kTyped, "sought value", context))
            {
                edit.text = reader.string(value, "text", context);
                edit.unit = reader.string(value, "unit", context);
            }
            return;
        case GuiOptimizationEditKind::MINIMUM_STABILITY:
        case GuiOptimizationEditKind::MAXIMUM_STABILITY:
            if (value.is_object() && value.contains("checked"))
            {
                checkObjectMembers(reader, value, kChecked, kChecked, "stability limit", context);
                edit.checked = reader.boolean(value, "checked", context);
            }
            else if (checkObjectMembers(reader, value, kTyped, kTyped, "stability limit", context))
            {
                edit.text = reader.string(value, "text", context);
                edit.unit = reader.string(value, "unit", context);
            }
            return;
    }
}

/// An edit of the Rocket optimization dialog: exactly one member, "addModifier", "range",
/// "simulation", "parameter", "goal", "seek", "minimumStability" or "maximumStability".
[[nodiscard]] GuiOptimizationEdit optimizationEdit(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    struct Kind
    {
        GuiOptimizationEditKind kind;
        std::string_view        name;
    };
    constexpr std::array kKinds{
        Kind{.kind = GuiOptimizationEditKind::ADD_MODIFIER, .name = "addModifier"},
        Kind{.kind = GuiOptimizationEditKind::RANGE, .name = "range"},
        Kind{.kind = GuiOptimizationEditKind::SIMULATION, .name = "simulation"},
        Kind{.kind = GuiOptimizationEditKind::PARAMETER, .name = "parameter"},
        Kind{.kind = GuiOptimizationEditKind::GOAL, .name = "goal"},
        Kind{.kind = GuiOptimizationEditKind::SEEK, .name = "seek"},
        Kind{.kind = GuiOptimizationEditKind::MINIMUM_STABILITY, .name = "minimumStability"},
        Kind{.kind = GuiOptimizationEditKind::MAXIMUM_STABILITY, .name = "maximumStability"}};
    GuiOptimizationEdit edit;
    if (!object.is_object() || object.size() != 1)
    {
        reader.failure(context, "an edit of the Rocket optimization dialog has exactly one member");
        return edit;
    }
    const std::span<const Kind> kinds(kKinds);
    const auto                  found = std::ranges::find_if(
        kinds, [&object](const Kind& kind) { return object.contains(kind.name); });
    if (found == kinds.end())
    {
        reader.failure(context, "an edit of the Rocket optimization dialog the tool does not know");
        return edit;
    }
    edit.kind = found->kind;
    readOptimizationEditValue(reader, object.at(found->name), edit, context);
    return edit;
}

/// The edits of an optimizationSetup step (at least one).
[[nodiscard]] std::vector<GuiOptimizationEdit> optimizationEdits(JsonReader&      reader,
                                                                 const json&      object,
                                                                 std::string_view context)
{
    std::vector<GuiOptimizationEdit> edits;
    for (const json& edit : reader.array(object, "edits", context))
    {
        edits.push_back(optimizationEdit(reader, edit, context));
    }
    if (edits.empty())
    {
        reader.failure(context, "'edits' is a list of edits, not empty");
    }
    return edits;
}

// --------------------------------------------------------------------------------- the steps

/// The members of the step @p object that its kind does not take.
[[nodiscard]] std::vector<std::string> unknownMembers(const json& object, const StepSpec& spec)
{
    const std::vector<std::string> allowed = Strings::split(spec.members, ' ');
    std::vector<std::string>       unknown;
    for (const auto& [key, value] : object.items())
    {
        if (key != "step" && key != "note" && std::ranges::find(allowed, key) == allowed.end())
        {
            unknown.push_back(key);
        }
    }
    return unknown;
}

/// The members of a step that are strings, by name.
struct StringMember
{
    std::string_view name;
    std::string GuiScenarioStep::* member{nullptr};
};

constexpr std::array kStringMembers{
    StringMember{.name = "component", .member = &GuiScenarioStep::component},
    StringMember{.name = "field", .member = &GuiScenarioStep::field},
    StringMember{.name = "text", .member = &GuiScenarioStep::text},
    StringMember{.name = "item", .member = &GuiScenarioStep::item},
    StringMember{.name = "column", .member = &GuiScenarioStep::column},
    StringMember{.name = "button", .member = &GuiScenarioStep::button},
    StringMember{.name = "file", .member = &GuiScenarioStep::file},
    StringMember{.name = "key", .member = &GuiScenarioStep::key},
    StringMember{.name = "direction", .member = &GuiScenarioStep::direction},
};

/// A cell of selectCells: {"row", "column" (left out: column 0), "with" ("ctrl" or "shift", left
/// out: a plain click)} (Scenario.cell() of the tool).
[[nodiscard]] GuiCell cellOf(JsonReader& reader, const json& object, std::string_view context)
{
    GuiCell cell;
    if (!object.is_object())
    {
        reader.failure(context, "a cell is not an object");
        return cell;
    }
    for (const auto& [key, value] : object.items())
    {
        if (key != "row" && key != "column" && key != "with")
        {
            reader.failure(context, std::format(R"(a cell has no member "{}")", key));
        }
    }
    cell.row = reader.integer(object, "row", context);
    if (const json* const column = JsonReader::optionalMember(object, "column"))
    {
        cell.column = reader.path(*column, context);
    }
    cell.with = reader.optionalString(object, "with", context).value_or("");
    if (!cell.with.empty() && cell.with != "ctrl" && cell.with != "shift")
    {
        reader.failure(context, std::format(R"(a cell is clicked with "ctrl" or "shift", not "{}")",
                                            cell.with));
    }
    return cell;
}

/// The cells of a selectCells step (at least one).
[[nodiscard]] std::vector<GuiCell> cellsOf(JsonReader& reader, const json& object,
                                           std::string_view context)
{
    std::vector<GuiCell> cells;
    for (const json& cell : reader.array(object, "cells", context))
    {
        cells.push_back(cellOf(reader, cell, context));
    }
    if (cells.empty())
    {
        reader.failure(context, "selectCells clicks no cell");
    }
    return cells;
}

/// The window's tabs of a scenario of version @p version (2, 3 or 4).
[[nodiscard]] std::span<const std::string_view> windowTabs(int version) noexcept
{
    static constexpr std::array<std::string_view, 3> kWindowTabs{"design", "flightConfiguration",
                                                                 "simulations"};
    return std::span<const std::string_view>(kWindowTabs).first(version >= 3 ? 3 : 2);
}

/// The tab of a tab or configTab step of version @p version, one of its tabs.
[[nodiscard]] std::string tabOf(JsonReader& reader, const json& object, GuiStepKind kind,
                                int version, std::string_view context)
{
    constexpr std::array<std::string_view, 3> kConfigTabs{"motors", "recovery", "stages"};
    std::string                               tab = reader.string(object, "tab", context);
    const std::span<const std::string_view>   tabs =
        kind == GuiStepKind::TAB ? windowTabs(version)
                                 : std::span<const std::string_view>(kConfigTabs);
    if (!contains(tabs, tab))
    {
        reader.failure(context, std::format(R"(no tab "{}")", tab));
    }
    return tab;
}

/// Reads the answer of the step @p object of the analysis tools (version 6) into @p step: the
/// Expression Builder's (New expression, Edit), the Monte Carlo setup dialog's or the component
/// analysis dialog's.
void readAnalysisAnswer(JsonReader& reader, const json& object, std::string_view context,
                        GuiScenarioStep& step)
{
    const json* const answer = reader.member(object, "answer", context);
    if (answer == nullptr)
    {
        return;
    }
    switch (step.kind)
    {
        case GuiStepKind::NEW_EXPRESSION:
        case GuiStepKind::EDIT_EXPRESSION:
            step.builder = builderAnswer(reader, *answer, context);
            return;
        case GuiStepKind::LANDING_DISPERSION:
            step.landingDispersion = landingDispersionAnswer(reader, *answer, context);
            return;
        case GuiStepKind::COMPONENT_ANALYSIS:
            step.componentAnalysis = componentAnalysisAnswer(reader, *answer, context);
            return;
        default:
            reader.failure(context, "the step takes no answer");
            return;
    }
}

/// Reads the member @p member, "answer" or "edit" (an appearance step's), of the step @p object
/// of a scenario of version @p version into @p step: the answer of a step of the simulations tab,
/// of the Design tab, of the Graphics page, of the analysis tools or of the Motors &
/// Configuration tab.
void readAnswerMember(JsonReader& reader, const json& object, std::string_view member, int version,
                      std::string_view context, GuiScenarioStep& step)
{
    if (member == "edit")
    {
        if (const json* const edit = reader.member(object, member, context))
        {
            step.appearance = appearanceEdit(reader, *edit, context);
        }
        return;
    }
    if (isGuiSimulationStep(step.kind))
    {
        readSimulationAnswer(reader, object, version, context, step);
        return;
    }
    if (isGuiDesignStep(step.kind))
    {
        readDesignAnswer(reader, object, version, context, step);
        return;
    }
    if (step.kind == GuiStepKind::GRAPHICS)
    {
        if (const json* const answer = reader.member(object, member, context))
        {
            step.graphics = graphicsAnswer(reader, *answer, context);
        }
        return;
    }
    if (isGuiAnalysisStep(step.kind))
    {
        readAnalysisAnswer(reader, object, context, step);
        return;
    }
    // New asks nothing on a design without the sub-tab's columns: its answer may be left out.
    const json* const answer = step.kind == GuiStepKind::NEW_CONFIGURATION
                                   ? JsonReader::optionalMember(object, member)
                                   : reader.member(object, member, context);
    if (answer != nullptr)
    {
        step.answer = answerOf(reader, *answer, step.kind, context);
    }
}

/// Fails unless the string member @p member of a step of the 3D view is one of its list: a view
/// combo's entry (kGuiViewTypes), a zoom level (kGuiZoomLevels), a key (F or Escape).
void checkViewStepMember(JsonReader& reader, const GuiScenarioStep& step, std::string_view member,
                         std::string_view context)
{
    if (step.kind == GuiStepKind::SELECT_VIEW && member == "item")
    {
        checkOneOf(reader, step.item, kGuiViewTypes, member, "view combo", context);
    }
    if (step.kind == GuiStepKind::ZOOM_LEVEL && member == "item")
    {
        checkOneOf(reader, step.item, kGuiZoomLevels, member, "zoom selector", context);
    }
    if (step.kind == GuiStepKind::KEY && member == "key")
    {
        checkOneOf(reader, step.key, kViewKeys, member, "key step", context);
    }
}

/// The member "row" of the step @p object of kind @p kind: a row of the fin point table, or of the
/// custom expressions dialog (version 6: from 0).
[[nodiscard]] int rowOf(JsonReader& reader, const json& object, GuiStepKind kind,
                        std::string_view context)
{
    const int row = reader.integer(object, "row", context);
    if (isGuiAnalysisStep(kind) && row < 0)
    {
        reader.failure(context, "the custom expressions dialog's row is a row, from 0");
    }
    return row;
}

/// Fails unless the string member @p member of @p step is one of its list: a column of the
/// simulations table, a material combo's property, a member of a step of the 3D view
/// (checkViewStepMember()), a direction of moveExpression ("up" or "down").
void checkStringStepMember(JsonReader& reader, const GuiScenarioStep& step, std::string_view member,
                           std::string_view context)
{
    constexpr std::array<std::string_view, 2> kDirections{"up", "down"};
    if (step.kind == GuiStepKind::COLUMN_VISIBILITY && member == "column")
    {
        checkOneOf(reader, step.column, kGuiSimulationColumns, member, "column visibility",
                   context);
    }
    if (step.kind == GuiStepKind::ADD_CUSTOM_MATERIAL && member == "field")
    {
        checkOneOf(reader, step.field, kMaterialComboFields, member, "custom material step",
                   context);
    }
    checkViewStepMember(reader, step, member, context);
    if (step.kind == GuiStepKind::MOVE_EXPRESSION && member == "direction")
    {
        checkOneOf(reader, step.direction, kDirections, member, "moveExpression step", context);
    }
}

/// Reads the member @p member of the step @p object of a scenario of version @p version into
/// @p step.
void readStepMember(JsonReader& reader, const json& object, std::string_view member, int version,
                    std::string_view context, GuiScenarioStep& step)
{
    if (step.kind == GuiStepKind::CLICK_3D)
    {
        // Its members are read together: "with", "double" and "answer" are optional.
        if (member == "path")
        {
            step.click3D = click3DOf(reader, object, context);
        }
        return;
    }
    if (member == "paths")
    {
        step.paths = reader.paths(object, member, context);
    }
    else if (member == "checked")
    {
        step.checked = reader.boolean(object, member, context);
    }
    else if (member == "row")
    {
        step.row = rowOf(reader, object, step.kind, context);
    }
    else if (member == "unit")
    {
        step.unit = reader.optionalString(object, member, context);
    }
    else if (member == "tab")
    {
        step.tab = tabOf(reader, object, step.kind, version, context);
    }
    else if (member == "rows")
    {
        step.rows = rowClicks(reader, object, context);
    }
    else if (member == "visible")
    {
        step.visible = reader.boolean(object, member, context);
    }
    else if (member == "answer" || member == "edit")
    {
        readAnswerMember(reader, object, member, version, context, step);
    }
    else if (member == "cells")
    {
        step.cells = cellsOf(reader, object, context);
    }
    else if (member == "edits")
    {
        step.optimizationEdits = optimizationEdits(reader, object, context);
    }
    else if (member == "mount")
    {
        if (const json* const mount = reader.member(object, member, context))
        {
            step.mount = reader.path(*mount, context);
        }
    }
    else
    {
        const std::span<const StringMember> members(kStringMembers);
        const auto found = std::ranges::find(members, member, &StringMember::name);
        if (found == members.end())
        {
            reader.failure(context, std::format(R"(the tool knows no member "{}")", member));
            return;
        }
        step.*found->member = reader.string(object, member, context);
        checkStringStepMember(reader, step, member, context);
    }
}

/// Step @p index of a scenario of version @p version.
[[nodiscard]] GuiScenarioStep scenarioStep(JsonReader& reader, const json& object,
                                           std::size_t index, int version)
{
    const std::string context = std::format("step {}", index);
    GuiScenarioStep   step;
    step.index                 = index;
    const StepSpec* const spec = stepSpecNamed(reader.string(object, "step", context));
    if (spec == nullptr)
    {
        reader.failure(context, "an unknown step");
        return step;
    }
    step.kind = spec->kind;
    if ((spec->versions & versionBit(version)) == 0U)
    {
        reader.failure(context,
                       std::format(R"("{}" is no step of version {})", spec->name, version));
    }
    for (const std::string& member : unknownMembers(object, *spec))
    {
        reader.failure(
            context, std::format(R"(the member "{}" does not belong to "{}")", member, spec->name));
    }
    step.note = reader.optionalString(object, "note", context).value_or("");
    for (const std::string& member : Strings::split(spec->members, ' '))
    {
        // A kind without members has the one empty name.
        if (!member.empty())
        {
            readStepMember(reader, object, member, version, context, step);
        }
    }
    return step;
}

/// Fails unless the scenario starts with File > New (version 1) or File > Open (from version 2
/// on, and only there).
void checkFirstStep(JsonReader& reader, const GuiScenario& scenario)
{
    const GuiStepKind first = scenario.schemaVersion == 1 ? GuiStepKind::NEW : GuiStepKind::OPEN;
    if (scenario.steps.empty() || scenario.steps.front().kind != first)
    {
        reader.failure("the document",
                       std::format("the scenario does not start with {}",
                                   first == GuiStepKind::NEW ? "File > New" : "File > Open"));
    }
    for (const GuiScenarioStep& step : scenario.steps)
    {
        if (step.index > 0 && step.kind == first)
        {
            reader.failure(std::format("step {}", step.index),
                           std::format(R"(only the first step is "{}")", guiStepName(first)));
        }
    }
}

/// What is open in the window of a scenario of version 4 or 5 (the tool's Session): nothing, Edit's
/// configuration dialog, Save as's design information dialog, or Save as's file chooser.
enum class OpenWindow
{
    NONE,
    CONFIG_DIALOG,
    DESIGN_INFORMATION,
    FILE_CHOOSER,
};

/// What step @p step of a scenario of version 4 or 5 leaves open after @p open, and on which tab
/// of the window (@p tab); a step its window does not take is a failure of @p reader (the tool's
/// Session.runStep()): the steps of the configuration dialog (isGuiConfigDialogStep()) only in
/// Edit's dialog, type, choose and check only in Save as's design information dialog, OK in
/// either, chooseFile only in Save as's file chooser, every other step with nothing open (a double
/// click on the 3D view closes the dialog it opens in the same step); Select same colour and Scale
/// on the design tab.
[[nodiscard]] OpenWindow afterVersion4Step(JsonReader& reader, const GuiScenarioStep& step,
                                           OpenWindow open, std::string& tab)
{
    const std::string context = std::format("step {}", step.index);
    const auto        require = [&](bool right, std::string_view what) {
        if (!right)
        {
            reader.failure(context, std::format(R"("{}" {})", guiStepName(step.kind), what));
        }
    };
    switch (step.kind)
    {
        case GuiStepKind::TYPE:
        case GuiStepKind::CHOOSE:
        case GuiStepKind::CHECK:
            require(open == OpenWindow::DESIGN_INFORMATION,
                    "sets a field of Save as's design information dialog only (version 4's "
                    "configuration dialog is OpenRocket's real one)");
            return open;
        case GuiStepKind::OK:
            require(open == OpenWindow::CONFIG_DIALOG || open == OpenWindow::DESIGN_INFORMATION,
                    "needs an open dialog");
            return open == OpenWindow::DESIGN_INFORMATION ? OpenWindow::FILE_CHOOSER
                                                          : OpenWindow::NONE;
        case GuiStepKind::CHOOSE_FILE:
            require(open == OpenWindow::FILE_CHOOSER, "needs Save as's file chooser");
            return OpenWindow::NONE;
        default:
            break;
    }
    if (isGuiConfigDialogStep(step.kind))
    {
        require(open == OpenWindow::CONFIG_DIALOG, "needs Edit's configuration dialog");
        return open;
    }
    require(open == OpenWindow::NONE, "comes while a dialog is open");
    if (step.kind == GuiStepKind::TAB)
    {
        tab = step.tab;
    }
    if (step.kind == GuiStepKind::SELECT_SAME_COLOR || step.kind == GuiStepKind::SCALE)
    {
        require(tab == "design", "acts on the design tab's selection");
    }
    if (step.kind == GuiStepKind::EDIT)
    {
        return OpenWindow::CONFIG_DIALOG;
    }
    return step.kind == GuiStepKind::SAVE_AS ? OpenWindow::DESIGN_INFORMATION : OpenWindow::NONE;
}

/// The number of components selected after @p step, where @p selected were selected before it:
/// a select step's paths; 0 (unknown) after a step that may select others (Select same colour, an
/// undo, an added or pasted component, ...); unchanged by the steps that keep the selection.
[[nodiscard]] std::size_t selectedAfterVersion4Step(const GuiScenarioStep& step,
                                                    std::size_t            selected) noexcept
{
    switch (step.kind)
    {
        case GuiStepKind::SELECT:
            return step.paths.size();
        case GuiStepKind::EDIT:
        case GuiStepKind::OK:
        case GuiStepKind::SCALE:
        case GuiStepKind::MATERIALS:
        case GuiStepKind::VIEW_SETTINGS:
        case GuiStepKind::EXPORT_DECALS:
        case GuiStepKind::TAB:
            return selected;
        case GuiStepKind::CLICK_3D:
            // A double click selects its component alone; another click's result depends on the
            // selection before it (guiSelectionAfterClick()).
            return step.click3D.has_value() && step.click3D->doubleClick ? 1 : 0;
        default:
            return isGuiConfigDialogStep(step.kind) || isGuiViewStep(step.kind) ? selected : 0;
    }
}

/// The rules of the tool's session for a scenario of version 4 or 5 (afterVersion4Step()); it
/// ends with nothing open. An edit of the Appearance tab in the dialog that Edit opened for a
/// selection of several paths is refused, as the tool refuses it (AppearanceSteps: QtRocket's
/// multi-component edit keeps each component's own values, the user's decision U3, where
/// OpenRocket's gives the others the main component's, bug 59 among them).
void checkVersion4Session(JsonReader& reader, const GuiScenario& scenario)
{
    OpenWindow  open = OpenWindow::NONE;
    std::string tab  = "design";
    std::size_t selected{0};
    std::size_t edited{0};
    for (const GuiScenarioStep& step : scenario.steps)
    {
        if (step.kind == GuiStepKind::EDIT)
        {
            edited = selected;
        }
        if (step.kind == GuiStepKind::APPEARANCE && open == OpenWindow::CONFIG_DIALOG && edited > 1)
        {
            reader.failure(std::format("step {}", step.index),
                           "an edit of the Appearance tab in a dialog of several components: "
                           "QtRocket's multi-component edit keeps each component's own values "
                           "(the user's decision U3, bug 59 among them), OpenRocket's gives the "
                           "others the main component's");
        }
        open     = afterVersion4Step(reader, step, open, tab);
        selected = selectedAfterVersion4Step(step, selected);
    }
    if (open != OpenWindow::NONE)
    {
        reader.failure("the document", "the scenario ends with a dialog open");
    }
}

/// What a scenario of version 5 shows of the design view as its steps go (checkVersion5View()):
/// the view combo's entry, whether the pan mode is on, and the selection (nullopt where the
/// scenario does not tell it: after a step that may select other components), with whether one
/// component is selected whose path the scenario does not tell (the first stage File > Open
/// selects: BasicFrame.java:363-372).
struct ViewSession
{
    std::string                                  view{kGuiInitialView};
    bool                                         pan{false};
    std::optional<std::vector<GuiComponentPath>> selection;
    bool                                         oneSelected{false};
};

/// The view and pan rules of step @p step (the tool's DesignView3D at run time): a view that
/// shows already is refused (it would check nothing), a 2D view turns the pan mode off
/// (RocketPanel.go2D()); a click, a zoom step, a key and the pan toggle need a 3D view shown (the
/// toggle is enabled in a 3D view only), the toggle must change its state, and Escape needs the pan
/// mode on (it would change nothing) and turns it off.
void checkViewRules(JsonReader& reader, const GuiScenarioStep& step, ViewSession& session,
                    std::string_view context)
{
    const bool shows3D  = isGuiView3D(session.view);
    const auto require3 = [&reader, &step, shows3D, context] {
        if (!shows3D)
        {
            reader.failure(context, std::format(R"("{}" needs a 3D view shown (selectView))",
                                                guiStepName(step.kind)));
        }
    };
    switch (step.kind)
    {
        case GuiStepKind::SELECT_VIEW:
            if (step.item == session.view)
            {
                reader.failure(context, std::format("the view combo shows {} already: it would "
                                                    "check nothing",
                                                    step.item));
            }
            session.view = step.item;
            session.pan  = session.pan && isGuiView3D(session.view);
            return;
        case GuiStepKind::CLICK_3D:
        case GuiStepKind::ZOOM_LEVEL:
        case GuiStepKind::ZOOM_TO_FIT:
            require3();
            return;
        case GuiStepKind::KEY:
            require3();
            if (step.key == "Escape" && !session.pan)
            {
                reader.failure(context, "Escape changes nothing while the pan mode is off");
            }
            session.pan = session.pan && step.key != "Escape";
            return;
        case GuiStepKind::PAN_VIEW:
            require3();
            if (step.checked == session.pan)
            {
                reader.failure(context, std::format("the pan toggle is {} already",
                                                    step.checked ? "on" : "off"));
            }
            session.pan = step.checked;
            return;
        default:
            return;
    }
}

/// The selection after the click @p click of step @p step, after @p session's, into @p session,
/// with the refusal of bug 119 (a Shift+click on a selected component of a selection of several:
/// OpenRocket hands RocketPanel's rules the scene's whole selection and takes another component
/// out of the tree): guiSelectionAfterClick(), which for a plain click on a component after one
/// component whose path is not told is that component alone; unknown after another click when the
/// selection before it is.
void clickSelection(JsonReader& reader, const GuiClick3D& click, ViewSession& session,
                    std::string_view context)
{
    const std::optional<std::vector<GuiComponentPath>>& before = session.selection;
    if (click.with == "shift" && click.path && before && before->size() > 1 &&
        std::ranges::find(*before, *click.path) != before->end())
    {
        reader.failure(context,
                       "bug 119: OpenRocket's Shift+click on a selected component of a "
                       "multi-selection takes another component out of the tree");
    }
    const bool alone =
        click.doubleClick || !click.path || (session.oneSelected && click.with.empty());
    if (before || alone)
    {
        session.selection =
            guiSelectionAfterClick(before.value_or(std::vector<GuiComponentPath>{}), click);
    }
    session.oneSelected = false;
}

/// The selection after step @p step into @p session (checkVersion5View()): File > Open selects one
/// component whose path the scenario does not tell, a select step its paths, a click by
/// clickSelection(); the steps that keep the selection (those of the 3D view, the dialogs of the
/// Design tab, Edit and OK) keep it; after any other it is unknown.
void selectionAfterVersion5Step(JsonReader& reader, const GuiScenarioStep& step,
                                ViewSession& session, std::string_view context)
{
    switch (step.kind)
    {
        case GuiStepKind::OPEN:
            session.selection.reset();
            session.oneSelected = true;
            return;
        case GuiStepKind::SELECT:
            session.selection   = step.paths;
            session.oneSelected = false;
            return;
        case GuiStepKind::CLICK_3D:
            clickSelection(reader, step.click3D.value_or(GuiClick3D{}), session, context);
            return;
        case GuiStepKind::EDIT:
        case GuiStepKind::OK:
        case GuiStepKind::SCALE:
        case GuiStepKind::MATERIALS:
        case GuiStepKind::VIEW_SETTINGS:
        case GuiStepKind::EXPORT_DECALS:
        case GuiStepKind::TAB:
            return;
        default:
            if (!isGuiConfigDialogStep(step.kind) && !isGuiViewStep(step.kind))
            {
                session.selection.reset();
                session.oneSelected = false;
            }
            return;
    }
}

/// The rules of the design view's 3D view for a scenario of version 5 that the scenario shows
/// without OpenRocket (checkViewRules(), selectionAfterVersion5Step()); the tool checks the rest
/// at run time.
void checkVersion5View(JsonReader& reader, const GuiScenario& scenario)
{
    ViewSession session;
    for (const GuiScenarioStep& step : scenario.steps)
    {
        const std::string context = std::format("step {}", step.index);
        checkViewRules(reader, step, session, context);
        selectionAfterVersion5Step(reader, step, session, context);
    }
}

/// What a scenario of version 6 shows of the window's analysis tools as its steps go
/// (checkVersion6Tools()): the window's tab, the open dialog of the Tools menu, whether an edit of
/// the extensions came before, whether the next component analysis dialog opens with Worst on (the
/// first one does: ComponentAnalysisGeneralPanel.java:156-157; a later one may keep the retained
/// settings), and in the open Rocket optimization dialog whether a modifier is chosen and a run
/// went.
struct AnalysisSession
{
    std::string tab{"design"};
    GuiStepKind open{GuiStepKind::CLOSE};
    bool        extensionsEdited{false};
    bool        firstComponentAnalysis{true};
    bool        modifierChosen{false};
    bool        optimized{false};
};

/// Whether @p kind is a step done in the open dialog @p open of the Tools menu
/// (CUSTOM_EXPRESSIONS or ROCKET_OPTIMIZATION; CLOSE for none) (AnalysisTools' ToolDialog steps).
[[nodiscard]] bool isStepOfDialog(GuiStepKind kind, GuiStepKind open) noexcept
{
    if (open == GuiStepKind::CUSTOM_EXPRESSIONS)
    {
        return kind == GuiStepKind::CLOSE || isGuiCustomExpressionsDialogStep(kind);
    }
    if (open == GuiStepKind::ROCKET_OPTIMIZATION)
    {
        return kind == GuiStepKind::CLOSE || isGuiOptimizationDialogStep(kind);
    }
    return false;
}

/// The rules of the component analysis' answer @p answer (ComponentAnalysisConditions): a click on
/// Worst changes it (where its state is known: @p worstOn, the first dialog opens with Worst on),
/// a typed wind direction turns it off (the slider's listener), and at Close Worst is off and the
/// wind direction was typed (else the design view would keep the worst one, last-bit noise).
void checkConditionEdits(JsonReader& reader, const GuiComponentAnalysisAnswer& answer,
                         std::optional<bool> worstOn, std::string_view context)
{
    bool thetaTyped = false;
    for (const GuiConditionEdit& edit : answer.edits)
    {
        if (edit.worst)
        {
            if (worstOn == *edit.worst)
            {
                reader.failure(context,
                               std::format("Worst is {} already", *edit.worst ? "on" : "off"));
            }
            worstOn = edit.worst;
        }
        else if (edit.field == "Theta")
        {
            thetaTyped = true;
            worstOn    = false;
        }
    }
    if (worstOn.value_or(true))
    {
        reader.failure(context,
                       "Worst is on at Close: the design view would keep the worst wind "
                       "direction, last-bit noise (turn Worst off and type the wind direction)");
    }
    if (!thetaTyped)
    {
        reader.failure(context,
                       "the wind direction was not typed: the design view would keep the worst "
                       "one, last-bit noise");
    }
}

/// The rules of the Rocket optimization dialog's step @p step in @p session (RocketOptimization):
/// a range or a stability limit changed after a run (bug 164: QtRocket clears the run's results,
/// OpenRocket keeps them), Start without a chosen modifier, Apply before a run (it would change
/// nothing: the working copy is the design until a run writes its points).
void checkOptimizationStep(JsonReader& reader, const GuiScenarioStep& step,
                           AnalysisSession& session, std::string_view context)
{
    switch (step.kind)
    {
        case GuiStepKind::OPTIMIZATION_SETUP:
            for (const GuiOptimizationEdit& edit : step.optimizationEdits)
            {
                session.modifierChosen =
                    session.modifierChosen || edit.kind == GuiOptimizationEditKind::ADD_MODIFIER;
                const bool limit = edit.kind == GuiOptimizationEditKind::RANGE ||
                                   edit.kind == GuiOptimizationEditKind::MINIMUM_STABILITY ||
                                   edit.kind == GuiOptimizationEditKind::MAXIMUM_STABILITY;
                if (limit && session.optimized)
                {
                    reader.failure(context,
                                   "bug 164: a change of a range or a stability limit after a run "
                                   "(QtRocket clears the run's results, OpenRocket keeps them)");
                }
            }
            return;
        case GuiStepKind::START_OPTIMIZATION:
            if (!session.modifierChosen)
            {
                reader.failure(context, "no parameter is chosen: Start would show its message");
            }
            session.optimized = true;
            return;
        case GuiStepKind::APPLY_OPTIMIZATION:
            if (!session.optimized)
            {
                reader.failure(context,
                               "Apply optimization before a run would leave the design as it was");
            }
            return;
        default:
            return;
    }
}

/// The rules of the analysis tools' step @p step after @p session (AnalysisTools.run() and the
/// session's at run time): the open dialog's own steps only, and those only in it; Up on the first
/// row (hidden); the Monte Carlo button on the simulations tab; the component analysis' answer.
void checkAnalysisStep(JsonReader& reader, const GuiScenarioStep& step, AnalysisSession& session,
                       std::string_view context)
{
    switch (step.kind)
    {
        case GuiStepKind::CUSTOM_EXPRESSIONS:
        case GuiStepKind::ROCKET_OPTIMIZATION:
            session.open           = step.kind;
            session.modifierChosen = false;
            session.optimized      = false;
            return;
        case GuiStepKind::CLOSE:
            session.open = GuiStepKind::CLOSE;
            return;
        case GuiStepKind::MOVE_EXPRESSION:
            if (step.row == 0 && step.direction == "up")
            {
                reader.failure(context, "the button Up of the row 0 is hidden");
            }
            return;
        case GuiStepKind::LANDING_DISPERSION:
            if (session.tab != "simulations")
            {
                reader.failure(context, "the Monte Carlo button needs the tab simulations");
            }
            return;
        case GuiStepKind::COMPONENT_ANALYSIS:
            checkConditionEdits(
                reader, step.componentAnalysis.value_or(GuiComponentAnalysisAnswer{}),
                session.firstComponentAnalysis ? std::optional<bool>{true} : std::nullopt, context);
            session.firstComponentAnalysis = false;
            return;
        default:
            checkOptimizationStep(reader, step, session, context);
            return;
    }
}

/// The rules of the analysis tools for a scenario of version 6 that the scenario shows without
/// OpenRocket (checkAnalysisStep()), and those of the steps around them: while a dialog of the
/// Tools menu is open, only its own steps (and they need it open); an undo or a redo after an edit
/// of the simulation extensions (bug 137: OpenRocket's undo shares the extension objects with its
/// history, QtRocket's clones them). The scenario ends with no dialog of the Tools menu open.
void checkVersion6Tools(JsonReader& reader, const GuiScenario& scenario)
{
    AnalysisSession session;
    for (const GuiScenarioStep& step : scenario.steps)
    {
        const std::string context = std::format("step {}", step.index);
        if (session.open != GuiStepKind::CLOSE && !isStepOfDialog(step.kind, session.open))
        {
            reader.failure(context,
                           std::format(R"("{}" is no step of the open dialog of "{}": close it)",
                                       guiStepName(step.kind), guiStepName(session.open)));
        }
        if (session.open == GuiStepKind::CLOSE &&
            (step.kind == GuiStepKind::CLOSE || isGuiCustomExpressionsDialogStep(step.kind) ||
             isGuiOptimizationDialogStep(step.kind)))
        {
            reader.failure(context, std::format(R"("{}" needs an open dialog of the Tools menu)",
                                                guiStepName(step.kind)));
        }
        if ((step.kind == GuiStepKind::UNDO || step.kind == GuiStepKind::REDO) &&
            session.extensionsEdited)
        {
            reader.failure(context,
                           "bug 137: an undo or a redo after an edit of the simulation extensions "
                           "(OpenRocket's undo shares the extension objects with its history, "
                           "QtRocket's clones them)");
        }
        if (step.kind == GuiStepKind::TAB)
        {
            session.tab = step.tab;
        }
        if (step.settings && std::ranges::any_of(step.settings->edits, isGuiExtensionEdit))
        {
            session.extensionsEdited = true;
        }
        if (isGuiAnalysisStep(step.kind))
        {
            checkAnalysisStep(reader, step, session, context);
        }
    }
    if (session.open != GuiStepKind::CLOSE)
    {
        reader.failure("the document",
                       std::format(R"(the scenario ends with the dialog of "{}" open)",
                                   guiStepName(session.open)));
    }
}

// ------------------------------------------------------------------------------- the records

[[nodiscard]] GuiActionState actionState(JsonReader& reader, const json& object,
                                         std::string_view key, std::string_view context)
{
    const json* const action = reader.member(object, key, context);
    if (action == nullptr)
    {
        return {};
    }
    return {.text    = reader.string(*action, "text", context),
            .enabled = reader.boolean(*action, "enabled", context)};
}

/// A motor of a record: {"manufacturer", "designation", "digest"}.
[[nodiscard]] GuiMotor recordedMotor(JsonReader& reader, const json& value,
                                     std::string_view context)
{
    return {.manufacturer = reader.string(value, "manufacturer", context),
            .designation  = reader.string(value, "designation", context),
            .digest       = reader.string(value, "digest", context)};
}

/// What the motor chooser showed (the tool's chooserState(); the motor and the delay text are
/// left out when there are none).
[[nodiscard]] GuiChooserState chooserState(JsonReader& reader, const json& object,
                                           std::string_view context)
{
    GuiChooserState state;
    state.search = reader.string(object, "search", context);
    state.rows   = reader.integer(object, "rows", context);
    if (const json* const motor = JsonReader::optionalMember(object, "motor"))
    {
        state.motor = recordedMotor(reader, *motor, context);
    }
    state.delayText          = reader.optionalString(object, "delayText", context);
    state.delay              = reader.string(object, "delay", context);
    state.nozzleExitDiameter = reader.string(object, "nozzleExitDiameter", context);
    return state;
}

/// The members of a value dialog's question.
void readValueQuestion(JsonReader& reader, const json& object, std::string_view context,
                       GuiQuestion& question)
{
    question.scope        = reader.string(object, "scope", context);
    question.defaultText  = reader.string(object, "default", context);
    question.overrideText = reader.string(object, "override", context);
    question.event        = reader.string(object, "event", context);
    question.delay        = reader.string(object, "delay", context);
    if (question.kind != GuiQuestionKind::IGNITION)
    {
        question.altitude        = reader.string(object, "altitude", context);
        question.altitudeEnabled = reader.boolean(object, "altitudeEnabled", context);
        question.events          = reader.strings(object, "events", context);
    }
}

/// A tab of a record ({"tab", "title", "enabled"}): a sub-tab of the Motors & Configuration tab,
/// or a tab of the settings dialog.
[[nodiscard]] GuiConfigTabState tabState(JsonReader& reader, const json& object,
                                         std::string_view context)
{
    return {.tab     = reader.string(object, "tab", context),
            .title   = reader.string(object, "title", context),
            .enabled = reader.boolean(object, "enabled", context)};
}

/// What the simulation options tab showed of the extensions (version 6,
/// AnalysisTools.extensionsState()): "empty" left out with rows, "copyMenu" while no simulation has
/// an extension.
[[nodiscard]] GuiExtensionsPanelState extensionsPanelState(JsonReader& reader, const json& object,
                                                           std::string_view context)
{
    GuiExtensionsPanelState state;
    for (const json& row : reader.array(object, "rows", context))
    {
        state.rows.push_back({.name    = reader.string(row, "name", context),
                              .buttons = reader.strings(row, "buttons", context)});
    }
    state.empty = reader.optionalString(object, "empty", context);
    if (JsonReader::optionalMember(object, "copyMenu") != nullptr)
    {
        std::vector<GuiCopyMenuState> menu;
        for (const json& entry : reader.array(object, "copyMenu", context))
        {
            menu.push_back({.simulation = reader.string(entry, "simulation", context),
                            .extensions = reader.strings(entry, "extensions", context)});
        }
        state.copyMenu = std::move(menu);
    }
    return state;
}

/// What the settings dialog showed (SimulationQuestions.settingsState()) in a record of version
/// @p version: "multiSimEdit" left out (null) in a single edit; from version 6 on the extensions.
[[nodiscard]] GuiSettingsDialogState settingsDialogState(JsonReader& reader, const json& object,
                                                         int version, std::string_view context)
{
    GuiSettingsDialogState state;
    state.title         = reader.string(object, "title", context);
    state.name          = reader.string(object, "name", context);
    state.configuration = reader.string(object, "configuration", context);
    state.status        = reader.string(object, "status", context);
    state.tab           = reader.string(object, "tab", context);
    for (const json& tab : reader.array(object, "tabs", context))
    {
        state.tabs.push_back(tabState(reader, tab, context));
    }
    state.multiSimEdit = reader.optionalString(object, "multiSimEdit", context);
    if (version >= 6)
    {
        state.extensions =
            extensionsPanelState(reader, reader.object(object, "extensions", context), context);
    }
    return state;
}

/// What the wind editor showed (SimulationQuestions.windState()).
[[nodiscard]] GuiWindEditorState windEditorState(JsonReader& reader, const json& object,
                                                 std::string_view context)
{
    return {.title             = reader.string(object, "title", context),
            .altitudeReference = reader.string(object, "altitudeReference", context),
            .lines             = reader.strings(object, "lines", context)};
}

/// What the CSV import settings showed (SimulationQuestions.csvState()).
[[nodiscard]] GuiCsvImportState csvImportState(JsonReader& reader, const json& object,
                                               std::string_view context)
{
    GuiCsvImportState state;
    state.title         = reader.string(object, "title", context);
    state.hasHeader     = reader.boolean(object, "hasHeader", context);
    const json& columns = reader.object(object, "columns", context);
    for (std::size_t at = 0; at < kGuiCsvImportRows.size(); ++at)
    {
        const json& column   = reader.object(columns, kGuiCsvImportRows.at(at), context);
        state.columns.at(at) = {.name  = reader.string(column, "name", context),
                                .index = reader.integer(column, "index", context),
                                .unit  = reader.string(column, "unit", context)};
    }
    state.separator = reader.string(object, "separator", context);
    return state;
}

/// A section of the lookup dialog (SimulationQuestions.lookupState()): "summaryToolTip" left out
/// (null) without a tool tip.
[[nodiscard]] GuiLookupSectionState lookupSectionState(JsonReader& reader, const json& object,
                                                       std::string_view context)
{
    return {.summary        = reader.string(object, "summary", context),
            .summaryToolTip = reader.optionalString(object, "summaryToolTip", context),
            .border         = reader.string(object, "border", context),
            .text           = reader.string(object, "text", context),
            .editable       = reader.boolean(object, "editable", context),
            .separator      = reader.string(object, "separator", context),
            .clearEnabled   = reader.boolean(object, "clearEnabled", context),
            .refreshEnabled = reader.boolean(object, "refreshEnabled", context)};
}

/// What the lookup dialog showed.
[[nodiscard]] GuiLookupState lookupState(JsonReader& reader, const json& object,
                                         std::string_view context)
{
    return {.title = reader.string(object, "title", context),
            .tab   = reader.string(object, "tab", context),
            .drag  = lookupSectionState(reader, reader.object(object, "drag", context), context),
            .stability =
                lookupSectionState(reader, reader.object(object, "stability", context), context)};
}

/// The members of a question of the simulations tab (version 3), of kind @p question.kind, in a
/// record of version @p version.
void readSimulationQuestion(JsonReader& reader, const json& object, int version,
                            std::string_view context, GuiQuestion& question)
{
    switch (question.kind)
    {
        case GuiQuestionKind::SIMULATION:
            question.settingsShown    = settingsDialogState(reader, object, version, context);
            question.settingsAnswered = settingsDialogState(
                reader, reader.object(object, "answered", context), version, context);
            break;
        case GuiQuestionKind::RUN:
            question.simulations = reader.strings(object, "simulations", context);
            break;
        case GuiQuestionKind::CONFIRM:
            question.message    = reader.strings(object, "message", context);
            question.checkBoxes = reader.strings(object, "checkBoxes", context);
            question.buttons    = reader.strings(object, "buttons", context);
            break;
        case GuiQuestionKind::WIND_LEVELS:
            question.windShown = windEditorState(reader, object, context);
            question.windAnswered =
                windEditorState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::CSV_IMPORT_SETTINGS:
            question.csvShown = csvImportState(reader, object, context);
            question.csvAnswered =
                csvImportState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::OPEN_FILE:
            question.file = reader.optionalString(object, "file", context);
            break;
        case GuiQuestionKind::LOOKUP:
            question.lookupShown = lookupState(reader, object, context);
            question.lookupAnswered =
                lookupState(reader, reader.object(object, "answered", context), context);
            break;
        default:
            break;
    }
}

/// Whether @p kind is a question of the simulations tab (version 3; CONFIRM and OPEN_FILE are the
/// Design tab's too).
[[nodiscard]] bool isSimulationQuestion(GuiQuestionKind kind) noexcept
{
    return kind >= GuiQuestionKind::SIMULATION && kind <= GuiQuestionKind::LOOKUP;
}

/// Whether @p kind is a question of the Design tab only (version 4; the Graphics page's, version
/// 5).
[[nodiscard]] bool isDesignQuestion(GuiQuestionKind kind) noexcept
{
    return kind >= GuiQuestionKind::COLOR && kind <= GuiQuestionKind::GRAPHICS;
}

/// Whether @p kind is a question of the analysis tools (version 6).
[[nodiscard]] bool isAnalysisQuestion(GuiQuestionKind kind) noexcept
{
    return kind >= GuiQuestionKind::EXPRESSION_BUILDER;
}

/// A row of the simulations table (SimulationsTab.row()): its cells' nulls are no value.
[[nodiscard]] GuiSimulationTableRow simulationTableRow(JsonReader& reader, const json& object,
                                                       std::string_view context)
{
    GuiSimulationTableRow row;
    row.status                    = reader.string(object, "status", context);
    row.statusSortText            = reader.string(object, "statusSortText", context);
    row.description               = reader.string(object, "description", context);
    row.warnings                  = reader.string(object, "warnings", context);
    const std::vector<int> counts = reader.integers(object, "warningCounts", context);
    if (counts.size() != row.warningCounts.size())
    {
        reader.failure(context, R"("warningCounts" has three counts)");
    }
    for (std::size_t at = 0; at < counts.size() && at < row.warningCounts.size(); ++at)
    {
        row.warningCounts.at(at) = counts[at];
    }
    row.warningsToolTip = reader.string(object, "warningsToolTip", context);
    for (const json& cell : reader.array(object, "cells", context))
    {
        if (cell.is_null())
        {
            row.cells.emplace_back(std::nullopt);
        }
        else if (cell.is_string())
        {
            row.cells.emplace_back(cell.get<std::string>());
        }
        else
        {
            reader.failure(context, "a cell is a string or null");
        }
    }
    return row;
}

/// What the simulations tab showed (SimulationsTab.record()).
[[nodiscard]] GuiSimulationsTabState simulationsTabState(JsonReader& reader, const json& object,
                                                         std::string_view context)
{
    GuiSimulationsTabState state;
    state.showsHelp = reader.boolean(object, "showsHelp", context);
    for (const json& column : reader.array(object, "columns", context))
    {
        state.columns.push_back({.id     = reader.string(column, "id", context),
                                 .header = reader.string(column, "header", context)});
    }
    for (const json& row : reader.array(object, "rows", context))
    {
        state.rows.push_back(simulationTableRow(reader, row, context));
    }
    state.selectedRows         = reader.integers(object, "selectedRows", context);
    state.actions              = reader.booleans(object, "actions", context);
    state.clipboardSimulations = reader.strings(object, "clipboardSimulations", context);
    state.hiddenColumnsPreference =
        reader.optionalString(object, "hiddenColumnsPreference", context);
    return state;
}

/// The tool's fixes of @p object's member "toolFixes" (left out: none), each {"bug" (left out: a
/// fix without a number), "fix"}.
[[nodiscard]] std::vector<GuiRecordedToolFix> recordedToolFixes(JsonReader&      reader,
                                                                const json&      object,
                                                                std::string_view context)
{
    std::vector<GuiRecordedToolFix> fixes;
    if (JsonReader::optionalMember(object, "toolFixes") == nullptr)
    {
        return fixes;
    }
    for (const json& fix : reader.array(object, "toolFixes", context))
    {
        GuiRecordedToolFix recorded;
        if (JsonReader::optionalMember(fix, "bug") != nullptr)
        {
            recorded.bug = reader.integer(fix, "bug", context);
        }
        recorded.fix = reader.string(fix, "fix", context);
        fixes.push_back(std::move(recorded));
    }
    return fixes;
}

/// The members of a record of version 3 (and 4): the simulations tab, the simulations, the tool's
/// fixes and the clipboard's text (the last two left out when there are none).
void readSimulationsRecord(JsonReader& reader, const json& object, std::string_view context,
                           GuiStepRecord& record)
{
    record.simulationsTab =
        simulationsTabState(reader, reader.object(object, "simulationsTab", context), context);
    for (const json& simulation : reader.array(object, "simulations", context))
    {
        record.simulations.push_back(
            {.name          = reader.string(simulation, "name", context),
             .configuration = reader.integer(simulation, "configuration", context),
             .status        = reader.string(simulation, "status", context),
             .options       = reader.strings(simulation, "options", context),
             .extensions    = reader.strings(simulation, "extensions", context)});
    }
    record.toolFixes     = recordedToolFixes(reader, object, context);
    record.clipboardText = reader.optionalString(object, "clipboardText", context);
}

/// What the scale dialog showed (DesignQuestions.scaleState()).
[[nodiscard]] GuiScaleDialogState scaleDialogState(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    return {.scopes       = reader.strings(object, "scopes", context),
            .scope        = reader.string(object, "scope", context),
            .multiplier   = reader.string(object, "multiplier", context),
            .from         = reader.string(object, "from", context),
            .to           = reader.string(object, "to", context),
            .massEnabled  = reader.boolean(object, "massEnabled", context),
            .scaleMass    = reader.boolean(object, "scaleMass", context),
            .scaleOffsets = reader.boolean(object, "scaleOffsets", context)};
}

/// What the custom material dialog showed (DesignQuestions.customMaterialState()): "types" only
/// with the type box, "addToDatabase" left out (null) without its box.
[[nodiscard]] GuiCustomMaterialState customMaterialState(JsonReader& reader, const json& object,
                                                         std::string_view context)
{
    GuiCustomMaterialState state;
    state.name = reader.string(object, "name", context);
    state.type = reader.string(object, "type", context);
    if (JsonReader::optionalMember(object, "types") != nullptr)
    {
        state.types = reader.strings(object, "types", context);
    }
    state.density          = reader.string(object, "density", context);
    state.densityUnit      = reader.string(object, "densityUnit", context);
    state.shearModulus     = reader.string(object, "shearModulus", context);
    state.shearModulusUnit = reader.string(object, "shearModulusUnit", context);
    state.group            = reader.string(object, "group", context);
    if (JsonReader::optionalMember(object, "addToDatabase") != nullptr)
    {
        state.addToDatabase = reader.boolean(object, "addToDatabase", context);
    }
    return state;
}

/// What the Materials page showed (DesignTab.pageState()): "selected" left out (null) without a
/// selected row.
[[nodiscard]] GuiMaterialsPageState materialsPageState(JsonReader& reader, const json& object,
                                                       std::string_view context)
{
    GuiMaterialsPageState state;
    for (const json& row : reader.array(object, "userRows", context))
    {
        std::vector<std::string> cells;
        if (!row.is_array())
        {
            reader.failure(context, "a row of the Materials page is not an array");
            break;
        }
        for (const json& cell : row)
        {
            if (!cell.is_string())
            {
                reader.failure(context, "a cell of the Materials page is not a string");
                break;
            }
            cells.push_back(cell.get<std::string>());
        }
        state.userRows.push_back(std::move(cells));
    }
    state.selected = reader.optionalString(object, "selected", context);
    state.buttons  = reader.booleans(object, "buttons", context);
    return state;
}

/// What the display settings dialog showed of its 3D controls (version 5, DesignTab.displayState():
/// "background3D", "text3D", "resetBackground3D", "resetText3D", "rendering" and "advanced").
[[nodiscard]] GuiDisplay3DState display3DState(JsonReader& reader, const json& object,
                                               std::string_view context)
{
    const json& rendering = reader.object(object, "rendering", context);
    const json& advanced  = reader.object(object, "advanced", context);
    return {.background3D          = reader.integers(object, "background3D", context),
            .text3D                = reader.integers(object, "text3D", context),
            .resetBackground3D     = reader.boolean(object, "resetBackground3D", context),
            .resetText3D           = reader.boolean(object, "resetText3D", context),
            .renderingEnabled      = reader.boolean(rendering, "enabled", context),
            .quality               = reader.string(rendering, "quality", context),
            .shadows               = reader.boolean(rendering, "shadows", context),
            .ambientOcclusion      = reader.boolean(rendering, "ambientOcclusion", context),
            .roughness             = reader.boolean(rendering, "roughness", context),
            .advancedEnabled       = reader.boolean(advanced, "enabled", context),
            .originAxes            = reader.boolean(advanced, "originAxes", context),
            .lightVisualizers      = reader.boolean(advanced, "lightVisualizers", context),
            .cameraPointOfInterest = reader.boolean(advanced, "cameraPointOfInterest", context),
            .rotateRocketOnDrag    = reader.boolean(advanced, "rotateRocketOnDrag", context),
            .scaleCarets           = reader.boolean(advanced, "scaleCarets", context)};
}

/// What the display settings dialog showed (DesignTab.displayState()), in a record of version
/// @p version (its 3D controls from version 5 on).
[[nodiscard]] GuiDisplaySettingsState displaySettingsState(JsonReader& reader, const json& object,
                                                           int version, std::string_view context)
{
    GuiDisplaySettingsState state{
        .background      = reader.integers(object, "background", context),
        .text            = reader.integers(object, "text", context),
        .resetBackground = reader.boolean(object, "resetBackground", context),
        .resetText       = reader.boolean(object, "resetText", context),
        .view3D          = std::nullopt};
    if (version == 5)
    {
        state.view3D = display3DState(reader, object, context);
    }
    return state;
}

/// What the Graphics page's 3D group showed (version 5, DesignTab.graphicsState()): each check box
/// of kGuiGraphicsBoxes as {"checked", "enabled"}, "renderQualityCombo" {"item", "enabled"},
/// "dragSensitivitySpinner" {"value", "enabled"}.
[[nodiscard]] GuiGraphicsPageState graphicsPageState(JsonReader& reader, const json& object,
                                                     std::string_view context)
{
    GuiGraphicsPageState state;
    for (const std::string_view box : kGuiGraphicsBoxes)
    {
        const json& value = reader.object(object, box, context);
        state.boxes.emplace(std::string(box),
                            GuiCheckBoxState{.checked = reader.boolean(value, "checked", context),
                                             .enabled = reader.boolean(value, "enabled", context)});
    }
    const json& quality      = reader.object(object, "renderQualityCombo", context);
    state.quality            = reader.string(quality, "item", context);
    state.qualityEnabled     = reader.boolean(quality, "enabled", context);
    const json& sensitivity  = reader.object(object, "dragSensitivitySpinner", context);
    state.sensitivity        = reader.string(sensitivity, "value", context);
    state.sensitivityEnabled = reader.boolean(sensitivity, "enabled", context);
    return state;
}

/// The members of a question of the Design tab (version 4; the Graphics page's, version 5), of
/// kind @p question.kind, in a record of version @p version.
void readDesignQuestion(JsonReader& reader, const json& object, int version,
                        std::string_view context, GuiQuestion& question)
{
    switch (question.kind)
    {
        case GuiQuestionKind::COLOR:
            question.colorShown = reader.integers(object, "color", context);
            question.colorAnswered =
                reader.integers(reader.object(object, "answered", context), "color", context);
            break;
        case GuiQuestionKind::SCALE:
            question.scaleShown = scaleDialogState(reader, object, context);
            question.scaleAnswered =
                scaleDialogState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::CUSTOM_MATERIAL:
            question.headings      = reader.strings(object, "headings", context);
            question.materialShown = customMaterialState(reader, object, context);
            question.materialAnswered =
                customMaterialState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::MATERIALS:
            question.pageShown =
                materialsPageState(reader, reader.object(object, "page", context), context);
            question.pageAnswered =
                materialsPageState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::DISPLAY_SETTINGS:
            question.displayShown    = displaySettingsState(reader, object, version, context);
            question.displayAnswered = displaySettingsState(
                reader, reader.object(object, "answered", context), version, context);
            break;
        case GuiQuestionKind::GRAPHICS:
            if (version != 5)
            {
                reader.failure(context, "a question of the Graphics page before version 5");
            }
            question.graphicsShown =
                graphicsPageState(reader, reader.object(object, "page", context), context);
            question.graphicsAnswered =
                graphicsPageState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::EXPORT_DECALS:
            question.decals         = reader.strings(object, "decals", context);
            question.decalsSelected = reader.strings(object, "selected", context);
            question.decalsAnswered =
                reader.strings(reader.object(object, "answered", context), "selected", context);
            break;
        case GuiQuestionKind::SAVE_FILE:
            question.saveMode  = reader.string(object, "mode", context);
            question.proposed  = reader.optionalString(object, "proposed", context);
            question.file      = reader.optionalString(object, "file", context);
            question.directory = reader.optionalString(object, "directory", context);
            break;
        default:
            break;
    }
}

/// An object of strings (a preference node's values), by name.
[[nodiscard]] std::map<std::string, std::string, std::less<>> stringMembers(
    JsonReader& reader, const json& parent, std::string_view key, std::string_view context)
{
    std::map<std::string, std::string, std::less<>> values;
    for (const auto& [name, value] : reader.object(parent, key, context).items())
    {
        if (!value.is_string())
        {
            reader.failure(context, std::format(R"(a member of "{}" is not a string)", key));
            break;
        }
        values.emplace(name, value.get<std::string>());
    }
    return values;
}

/// The members of a record of version 4 only (DesignTab.record()): the materials, the default
/// styles, the display settings ("r,g,b" each, left out when not set) and the decal export.
void readDesignRecord(JsonReader& reader, const json& object, std::string_view context,
                      GuiStepRecord& record)
{
    GuiDesignTabState state;
    const json&       materials = reader.object(object, "materials", context);
    state.documentMaterials     = reader.strings(materials, "document", context);
    state.userMaterials         = reader.strings(materials, "user", context);
    const json& styles          = reader.object(object, "defaultStyles", context);
    state.componentColors       = stringMembers(reader, styles, "componentColors", context);
    state.componentStyle        = stringMembers(reader, styles, "componentStyle", context);
    const json& display         = reader.object(object, "display", context);
    const json& document        = reader.object(display, "document", context);
    state.documentBackground    = reader.optionalString(document, "background", context);
    state.documentText          = reader.optionalString(document, "text", context);
    const json& application     = reader.object(display, "application", context);
    state.applicationBackground = reader.optionalString(application, "background", context);
    state.applicationText       = reader.optionalString(application, "text", context);
    const json& exportDecals    = reader.object(object, "exportDecals", context);
    state.exportDecalsEnabled   = reader.boolean(exportDecals, "enabled", context);
    for (const json& file : reader.array(exportDecals, "files", context))
    {
        const int size = reader.integer(file, "size", context);
        state.exportedFiles.push_back(
            {.file   = reader.string(file, "file", context),
             .size   = size < 0 ? std::size_t{0} : static_cast<std::size_t>(size),
             .sha256 = reader.string(file, "sha256", context)});
    }
    record.designTab = std::move(state);
}

/// A preference's value of a record of version 5 as text (GuiDesignViewState): a flag "true" or
/// "false", a string as it is, an integral number in decimal, another number in guiFloatText() of
/// the float it reads as (the tool writes floats only: DesignView3D.f32).
[[nodiscard]] std::string preferenceText(JsonReader& reader, const json& value,
                                         std::string_view context)
{
    if (value.is_boolean())
    {
        return value.get<bool>() ? "true" : "false";
    }
    if (value.is_string())
    {
        return value.get<std::string>();
    }
    if (value.is_number_integer())
    {
        return std::to_string(value.get<long long>());
    }
    if (value.is_number())
    {
        return guiFloatText(static_cast<float>(value.get<double>()));
    }
    reader.failure(context, "a preference's value is neither a flag, a text nor a number");
    return {};
}

/// The preferences of the member @p key of @p parent by key, each value as preferenceText(); a key
/// outside @p keys is a failure.
[[nodiscard]] std::map<std::string, std::string, std::less<>> preferenceTexts(
    JsonReader& reader, const json& parent, std::string_view key,
    std::span<const std::string_view> keys, std::string_view context)
{
    std::map<std::string, std::string, std::less<>> values;
    for (const auto& [name, value] : reader.object(parent, key, context).items())
    {
        if (!contains(keys, name))
        {
            reader.failure(context, std::format(R"("{}" holds no 3D preference "{}")", key, name));
        }
        values.emplace(name, preferenceText(reader, value, context));
    }
    return values;
}

/// The design view's ribbon (DesignView3D.record()): {"panView": {"enabled", "selected"},
/// "rotation": {"enabled"}, "calipers": {"visible", "enabled", "selected"}, "zoom"}.
[[nodiscard]] GuiDesignViewRibbon designViewRibbon(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    const json& pan      = reader.object(object, "panView", context);
    const json& rotation = reader.object(object, "rotation", context);
    const json& calipers = reader.object(object, "calipers", context);
    return {.panEnabled       = reader.boolean(pan, "enabled", context),
            .panSelected      = reader.boolean(pan, "selected", context),
            .rotationEnabled  = reader.boolean(rotation, "enabled", context),
            .calipersVisible  = reader.boolean(calipers, "visible", context),
            .calipersEnabled  = reader.boolean(calipers, "enabled", context),
            .calipersSelected = reader.boolean(calipers, "selected", context),
            .zoom             = reader.string(object, "zoom", context)};
}

/// The 3D view's camera (DesignView3D.cameraOf()): {"viewport": [4 integers], "angleX", "angleY",
/// "distance", "fov", "lookAt": [3 numbers], "zoomScale", "fitting"}.
[[nodiscard]] GuiDesignViewCamera designViewCamera(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    GuiDesignViewCamera    camera;
    const std::vector<int> viewport = reader.integers(object, "viewport", context);
    if (viewport.size() == camera.viewport.size())
    {
        std::ranges::copy(viewport, camera.viewport.begin());
    }
    else
    {
        reader.failure(context, "the camera's viewport has four sizes");
    }
    camera.angleX    = reader.number(object, "angleX", context);
    camera.angleY    = reader.number(object, "angleY", context);
    camera.distance  = reader.number(object, "distance", context);
    camera.fov       = reader.number(object, "fov", context);
    const json& look = reader.array(object, "lookAt", context);
    if (look.size() != camera.lookAt.size() ||
        !std::ranges::all_of(look, [](const json& value) { return value.is_number(); }))
    {
        reader.failure(context, "the camera's look-at is three numbers");
    }
    else
    {
        for (std::size_t at = 0; at < camera.lookAt.size(); ++at)
        {
            camera.lookAt.at(at) = look.at(at).get<double>();
        }
    }
    camera.zoomScale = reader.number(object, "zoomScale", context);
    camera.fitting   = reader.boolean(object, "fitting", context);
    return camera;
}

/// The member "designView" of a record of version 5 (DesignView3D.record()).
void readDesignViewRecord(JsonReader& reader, const json& object, std::string_view context,
                          GuiStepRecord& record)
{
    const json&        view = reader.object(object, "designView", context);
    GuiDesignViewState state;
    state.view   = reader.string(view, "view", context);
    state.views  = reader.strings(view, "views", context);
    state.ribbon = designViewRibbon(reader, reader.object(view, "ribbon", context), context);
    const std::vector<int> canvas = reader.integers(view, "canvas", context);
    if (canvas.size() == state.canvas.size())
    {
        std::ranges::copy(canvas, state.canvas.begin());
    }
    else
    {
        reader.failure(context, "the 3D view's size is [width, height]");
    }
    if (const json* const camera = JsonReader::optionalMember(view, "camera"))
    {
        state.camera = designViewCamera(reader, *camera, context);
    }
    if (const json* const opened = JsonReader::optionalMember(view, "doubleClick"))
    {
        state.doubleClickWindow = reader.string(*opened, "window", context);
        if (const json* const component = reader.member(*opened, "component", context))
        {
            state.doubleClickComponent = reader.path(*component, context);
        }
    }
    if (const json* const window = JsonReader::optionalMember(view, "newWindow"))
    {
        state.newWindowViews = reader.strings(*window, "views", context);
    }
    state.documentPreferences =
        preferenceTexts(reader, view, "documentPreferences", kGuiDesignView3DDocumentKeys, context);
    state.applicationPreferences = preferenceTexts(reader, view, "applicationPreferences",
                                                   kGuiDesignView3DApplicationKeys, context);
    record.designView            = std::move(state);
}

/// What the Expression Builder showed (AnalysisTools.builderState()).
[[nodiscard]] GuiExpressionBuilderState builderState(JsonReader& reader, const json& object,
                                                     std::string_view context)
{
    const json& fields = reader.object(object, "fields", context);
    const json& leds   = reader.object(object, "leds", context);
    return {.name          = reader.string(fields, "name", context),
            .symbol        = reader.string(fields, "symbol", context),
            .unit          = reader.string(fields, "unit", context),
            .expression    = reader.string(fields, "expression", context),
            .nameLed       = reader.string(leds, "name", context),
            .unitLed       = reader.string(leds, "unit", context),
            .expressionLed = reader.string(leds, "expression", context),
            .ok            = reader.boolean(object, "ok", context)};
}

/// What a selector showed (AnalysisTools.selectorState(): "selected" left out while none is).
[[nodiscard]] GuiSelectorState selectorState(JsonReader& reader, const json& object,
                                             std::string_view context)
{
    return {.rows          = reader.integer(object, "rows", context),
            .selected      = reader.optionalString(object, "selected", context),
            .insertEnabled = reader.boolean(object, "insertEnabled", context)};
}

/// A configurator's fields (AnalysisTools.configuratorState()).
[[nodiscard]] std::vector<GuiConfiguratorFieldState> configuratorState(JsonReader&      reader,
                                                                       const json&      object,
                                                                       std::string_view context)
{
    std::vector<GuiConfiguratorFieldState> fields;
    for (const json& field : reader.array(object, "fields", context))
    {
        fields.push_back({.field = reader.string(field, "field", context),
                          .value = reader.optionalString(field, "value", context),
                          .unit  = reader.optionalString(field, "unit", context),
                          .text  = reader.optionalString(field, "text", context)});
    }
    return fields;
}

/// What the Monte Carlo setup dialog showed (MonteCarloSetup.state(): "seed" left out of the
/// dialog as it opened over a simulation without settings).
[[nodiscard]] GuiLandingDispersionState landingDispersionState(JsonReader&      reader,
                                                               const json&      object,
                                                               std::string_view context)
{
    GuiLandingDispersionState state;
    state.runs = reader.integer(object, "runs", context);
    state.seed = reader.optionalString(object, "seed", context);
    for (const json& row : reader.array(object, "rows", context))
    {
        state.rows.push_back({.parameter    = reader.string(row, "parameter", context),
                              .distribution = reader.string(row, "distribution", context),
                              .spread       = reader.string(row, "spread", context),
                              .unit         = reader.string(row, "unit", context)});
    }
    return state;
}

/// What the component analysis dialog's General tab showed (ComponentAnalysisConditions.state()).
[[nodiscard]] GuiComponentAnalysisState componentAnalysisState(JsonReader&      reader,
                                                               const json&      object,
                                                               std::string_view context)
{
    GuiComponentAnalysisState state;
    state.worst = reader.boolean(object, "worst", context);
    for (const json& field : reader.array(object, "fields", context))
    {
        state.fields.push_back({.field = reader.string(field, "field", context),
                                .value = reader.string(field, "value", context),
                                .unit  = reader.string(field, "unit", context)});
    }
    return state;
}

/// The members of a question of the analysis tools (version 6), of kind @p question.kind: each as
/// it opened and as its answer left it ("answered").
void readAnalysisQuestion(JsonReader& reader, const json& object, std::string_view context,
                          GuiQuestion& question)
{
    const json& answered = reader.object(object, "answered", context);
    switch (question.kind)
    {
        case GuiQuestionKind::EXPRESSION_BUILDER:
            question.builderShown    = builderState(reader, object, context);
            question.builderAnswered = builderState(reader, answered, context);
            return;
        case GuiQuestionKind::OPERATOR_SELECTOR:
        case GuiQuestionKind::VARIABLE_SELECTOR:
            question.selectorShown    = selectorState(reader, object, context);
            question.selectorAnswered = selectorState(reader, answered, context);
            return;
        case GuiQuestionKind::CONFIGURATOR:
            question.configuratorShown    = configuratorState(reader, object, context);
            question.configuratorAnswered = configuratorState(reader, answered, context);
            return;
        case GuiQuestionKind::LANDING_DISPERSION:
            question.dispersionShown    = landingDispersionState(reader, object, context);
            question.dispersionAnswered = landingDispersionState(reader, answered, context);
            return;
        case GuiQuestionKind::COMPONENT_ANALYSIS:
            question.conditionsShown    = componentAnalysisState(reader, object, context);
            question.conditionsAnswered = componentAnalysisState(reader, answered, context);
            return;
        default:
            return;
    }
}

/// An entry of an extension's configuration (AnalysisTools.configEntry()): {"key" (absent in a
/// list), "type", "value": its text, or for a list its elements}.
[[nodiscard]] GuiConfigEntryState configEntryState(JsonReader& reader, const json& object,
                                                   std::string_view context)
{
    GuiConfigEntryState entry;
    entry.key  = reader.optionalString(object, "key", context).value_or("");
    entry.type = reader.string(object, "type", context);
    if (entry.type == "list")
    {
        for (const json& element : reader.array(object, "value", context))
        {
            entry.elements.push_back(configEntryState(reader, element, context));
        }
        return entry;
    }
    entry.value = reader.string(object, "value", context);
    return entry;
}

/// The member "simulationExtensions" of a record (AnalysisTools.simulationExtensions()).
[[nodiscard]] std::vector<std::vector<GuiExtensionState>> simulationExtensionsState(
    JsonReader& reader, const json& object, std::string_view context)
{
    std::vector<std::vector<GuiExtensionState>> simulations;
    for (const json& simulation : reader.array(object, "simulationExtensions", context))
    {
        if (!simulation.is_array())
        {
            reader.failure(context, "a simulation's extensions are not an array");
            break;
        }
        std::vector<GuiExtensionState> extensions;
        for (const json& extension : simulation)
        {
            GuiExtensionState state{.id = reader.string(extension, "id", context), .config = {}};
            for (const json& entry : reader.array(extension, "config", context))
            {
                state.config.push_back(configEntryState(reader, entry, context));
            }
            extensions.push_back(std::move(state));
        }
        simulations.push_back(std::move(extensions));
    }
    return simulations;
}

/// The member "landingDispersionSettings" of a record (MonteCarloSetup.settings(): null for a
/// simulation without settings).
[[nodiscard]] std::vector<std::optional<GuiDispersionSettingsState>> dispersionSettingsState(
    JsonReader& reader, const json& object, std::string_view context)
{
    std::vector<std::optional<GuiDispersionSettingsState>> simulations;
    for (const json& settings : reader.array(object, "landingDispersionSettings", context))
    {
        if (settings.is_null())
        {
            simulations.emplace_back(std::nullopt);
            continue;
        }
        GuiDispersionSettingsState state;
        state.runs = reader.integer(settings, "runs", context);
        state.seed = reader.integer(settings, "seed", context);
        for (const json& uncertainty : reader.array(settings, "uncertainties", context))
        {
            state.uncertainties.push_back(
                {.parameter    = reader.string(uncertainty, "parameter", context),
                 .distribution = reader.string(uncertainty, "distribution", context),
                 .spread       = reader.string(uncertainty, "spread", context)});
        }
        simulations.emplace_back(std::move(state));
    }
    return simulations;
}

/// A value of the Rocket optimization dialog: {"checked" (a stability limit's box), "value",
/// "unit"}.
[[nodiscard]] GuiOptimizationValueState optimizationValueState(JsonReader& reader,
                                                               const json& object, bool checked,
                                                               std::string_view context)
{
    return {.checked = checked && reader.boolean(object, "checked", context),
            .value   = reader.string(object, "value", context),
            .unit    = reader.string(object, "unit", context)};
}

/// What the Rocket optimization dialog showed (RocketOptimization.state()).
[[nodiscard]] GuiOptimizationDialogState optimizationDialogState(JsonReader&      reader,
                                                                 const json&      object,
                                                                 std::string_view context)
{
    GuiOptimizationDialogState state;
    state.title = reader.string(object, "title", context);
    for (const json& row : reader.array(object, "modifiers", context))
    {
        state.modifiers.push_back({.parameter = reader.string(row, "parameter", context),
                                   .current   = reader.string(row, "current", context),
                                   .min       = reader.string(row, "min", context),
                                   .max       = reader.string(row, "max", context),
                                   .unit      = reader.string(row, "unit", context)});
    }
    state.simulation = reader.string(object, "simulation", context);
    state.parameter  = reader.string(object, "parameter", context);
    state.goal       = reader.string(object, "goal", context);
    if (const json* const seek = JsonReader::optionalMember(object, "seek"))
    {
        state.seek = optimizationValueState(reader, *seek, false, context);
    }
    state.minimumStability = optimizationValueState(
        reader, reader.object(object, "minimumStability", context), true, context);
    state.maximumStability = optimizationValueState(
        reader, reader.object(object, "maximumStability", context), true, context);
    state.bestValue     = reader.string(object, "bestValue", context);
    state.stepCount     = reader.string(object, "stepCount", context);
    state.stepSize      = reader.string(object, "stepSize", context);
    const json& start   = reader.object(object, "start", context);
    state.startText     = reader.string(start, "text", context);
    state.startSelected = reader.boolean(start, "selected", context);
    state.plotPath      = reader.boolean(object, "plotPath", context);
    state.savePath      = reader.boolean(object, "savePath", context);
    return state;
}

/// The members of a record of version 6 (AnalysisTools.record()): the custom expressions, the
/// simulations' extensions and Monte Carlo settings, the design view's conditions of the CP and
/// its figure's rotation in every record, the open dialog of the Tools menu while it is open.
void readAnalysisToolsRecord(JsonReader& reader, const json& object, std::string_view context,
                             GuiStepRecord& record)
{
    GuiAnalysisToolsState state;
    for (const json& expression : reader.array(object, "customExpressions", context))
    {
        state.customExpressions.push_back(
            {.name       = reader.string(expression, "name", context),
             .symbol     = reader.string(expression, "symbol", context),
             .unit       = reader.string(expression, "unit", context),
             .expression = reader.string(expression, "expression", context)});
    }
    state.simulationExtensions      = simulationExtensionsState(reader, object, context);
    state.landingDispersionSettings = dispersionSettingsState(reader, object, context);
    const json& conditions          = reader.object(object, "cpConditions", context);
    state.cpConditions              = {.aoa      = reader.string(conditions, "aoa", context),
                                       .theta    = reader.string(conditions, "theta", context),
                                       .mach     = reader.string(conditions, "mach", context),
                                       .rollRate = reader.string(conditions, "rollRate", context)};
    state.figureRotation            = reader.string(object, "figureRotation", context);
    if (const json* const dialog = JsonReader::optionalMember(object, "customExpressionsDialog"))
    {
        GuiCustomExpressionsDialogState shown;
        shown.title = reader.string(*dialog, "title", context);
        for (const json& row : reader.array(*dialog, "rows", context))
        {
            shown.rows.push_back({.name   = reader.string(row, "name", context),
                                  .symbol = reader.string(row, "symbol", context),
                                  .unit   = reader.string(row, "unit", context),
                                  .up     = reader.boolean(row, "up", context),
                                  .down   = reader.boolean(row, "down", context)});
        }
        state.customExpressionsDialog = std::move(shown);
    }
    if (const json* const dialog = JsonReader::optionalMember(object, "optimizationDialog"))
    {
        state.optimizationDialog = optimizationDialogState(reader, *dialog, context);
    }
    record.analysisTools = std::move(state);
}

/// A question of a record of version @p version.
[[nodiscard]] GuiQuestion questionOf(JsonReader& reader, const json& object, int version,
                                     std::string_view context)
{
    GuiQuestion                          question;
    const std::optional<GuiQuestionKind> kind =
        questionKindNamed(reader.string(object, "question", context));
    if (!kind)
    {
        reader.failure(context, "an unknown question");
        return question;
    }
    question.kind  = *kind;
    question.title = reader.string(object, "title", context);
    if (isDesignQuestion(question.kind))
    {
        if (version < 4)
        {
            reader.failure(context, "a question of the Design tab before version 4");
        }
        readDesignQuestion(reader, object, version, context, question);
        return question;
    }
    if (isSimulationQuestion(question.kind))
    {
        if (version < 3)
        {
            reader.failure(context, "a question of the simulations tab before version 3");
        }
        readSimulationQuestion(reader, object, version, context, question);
        return question;
    }
    if (isAnalysisQuestion(question.kind))
    {
        if (version < 6)
        {
            reader.failure(context, "a question of the analysis tools before version 6");
        }
        readAnalysisQuestion(reader, object, context, question);
        return question;
    }
    switch (question.kind)
    {
        case GuiQuestionKind::MOTOR:
            question.shown = chooserState(reader, object, context);
            question.answered =
                chooserState(reader, reader.object(object, "answered", context), context);
            break;
        case GuiQuestionKind::IGNITION:
        case GuiQuestionKind::DEPLOYMENT:
        case GuiQuestionKind::SEPARATION:
            readValueQuestion(reader, object, context, question);
            break;
        case GuiQuestionKind::RENAME:
            question.name = reader.string(object, "name", context);
            break;
        case GuiQuestionKind::MESSAGE:
            question.text = reader.string(object, "text", context);
            break;
        default:
            break;
    }
    return question;
}

/// A row of a table: {"configuration", "cells"}, a cell of the Motors table {"motor",
/// "ignition", "ignitionDefault"}, of the others {"text", "shaded", "override"}.
[[nodiscard]] GuiTableRow tableRow(JsonReader& reader, const json& object, bool motors,
                                   std::string_view context)
{
    GuiTableRow row;
    row.configuration = reader.string(object, "configuration", context);
    for (const json& cell : reader.array(object, "cells", context))
    {
        if (motors)
        {
            row.motorCells.push_back(
                {.motor           = reader.string(cell, "motor", context),
                 .ignition        = reader.string(cell, "ignition", context),
                 .ignitionDefault = reader.boolean(cell, "ignitionDefault", context)});
        }
        else
        {
            row.cells.push_back({.text     = reader.string(cell, "text", context),
                                 .shaded   = reader.boolean(cell, "shaded", context),
                                 .override = reader.boolean(cell, "override", context)});
        }
    }
    return row;
}

/// One of the three sub-panels; @p motors for the Motors sub-panel, which also has its help and
/// the motor mount table.
[[nodiscard]] GuiConfigurationTable configurationTable(JsonReader& reader, const json& object,
                                                       bool motors, std::string_view context)
{
    GuiConfigurationTable table;
    table.buttons = reader.booleans(object, "buttons", context);
    table.header  = reader.strings(object, "header", context);
    for (const json& row : reader.array(object, "rows", context))
    {
        table.rows.push_back(tableRow(reader, row, motors, context));
    }
    table.selectedRows    = reader.integers(object, "selectedRows", context);
    table.selectedColumns = reader.integers(object, "selectedColumns", context);
    if (motors)
    {
        table.showsHelp = reader.boolean(object, "showsHelp", context);
        for (const json& mount : reader.array(object, "mounts", context))
        {
            const json* const component = reader.member(mount, "component", context);
            table.mounts.push_back({.component  = component == nullptr
                                                      ? GuiComponentPath{}
                                                      : reader.path(*component, context),
                                    .text       = reader.string(mount, "text", context),
                                    .motorMount = reader.boolean(mount, "motorMount", context)});
        }
    }
    return table;
}

[[nodiscard]] GuiFlightConfigurationState flightConfigurationState(JsonReader&      reader,
                                                                   const json&      object,
                                                                   std::string_view context)
{
    GuiFlightConfigurationState state;
    state.configTab = reader.string(object, "configTab", context);
    for (const json& tab : reader.array(object, "configTabs", context))
    {
        state.configTabs.push_back({.tab     = reader.string(tab, "tab", context),
                                    .title   = reader.string(tab, "title", context),
                                    .enabled = reader.boolean(tab, "enabled", context)});
    }
    state.buttons               = reader.booleans(object, "buttons", context);
    state.selectedConfiguration = reader.integer(object, "selectedConfiguration", context);
    for (const json& simulation : reader.array(object, "simulations", context))
    {
        state.simulations.push_back(
            {.name          = reader.string(simulation, "name", context),
             .configuration = reader.integer(simulation, "configuration", context)});
    }
    state.motors =
        configurationTable(reader, reader.object(object, "motors", context), true, context);
    state.recovery =
        configurationTable(reader, reader.object(object, "recovery", context), false, context);
    state.stages =
        configurationTable(reader, reader.object(object, "stages", context), false, context);
    return state;
}

/// The members of a record of version 2, 3 or 4 (@p version): the tab, the questions, what the
/// Motors & Configuration tab showed.
void readTabRecord(JsonReader& reader, const json& object, int version, std::string_view context,
                   GuiStepRecord& record)
{
    record.tab = reader.string(object, "tab", context);
    if (!contains(windowTabs(version), record.tab))
    {
        reader.failure(context, std::format(R"(no tab "{}")", record.tab));
    }
    if (JsonReader::optionalMember(object, "questions") != nullptr)
    {
        for (const json& question : reader.array(object, "questions", context))
        {
            record.questions.push_back(questionOf(reader, question, version, context));
        }
    }
    record.flightConfiguration = flightConfigurationState(
        reader, reader.object(object, "flightConfiguration", context), context);
}

[[nodiscard]] GuiStepRecord stepRecord(JsonReader& reader, const json& object, std::size_t at,
                                       int version)
{
    const std::string context = std::format("record {}", at);
    GuiStepRecord     record;
    const int         index    = reader.integer(object, "index", context);
    record.index               = index < 0 ? 0 : static_cast<std::size_t>(index);
    const StepSpec* const spec = stepSpecNamed(reader.string(object, "step", context));
    if (spec == nullptr)
    {
        reader.failure(context, "an unknown step");
        return record;
    }
    record.kind      = spec->kind;
    record.undo      = actionState(reader, object, "undo", context);
    record.redo      = actionState(reader, object, "redo", context);
    record.saved     = reader.boolean(object, "saved", context);
    record.selection = reader.paths(object, "selection", context);
    if (object.contains("open"))
    {
        const json& open = object.at("open");
        record.window    = reader.string(open, "window", context);
        if (open.contains("component"))
        {
            record.windowComponent = reader.path(open.at("component"), context);
        }
    }
    record.treeSha256 = reader.string(object, "treeSha256", context);
    if (object.contains("tree"))
    {
        record.tree = reader.strings(object, "tree", context);
    }
    if (version >= 2)
    {
        readTabRecord(reader, object, version, context, record);
    }
    if (version >= 3)
    {
        readSimulationsRecord(reader, object, context, record);
    }
    if (version >= 4)
    {
        readDesignRecord(reader, object, context, record);
    }
    if (version == 5)
    {
        readDesignViewRecord(reader, object, context, record);
    }
    if (version >= 6)
    {
        readAnalysisToolsRecord(reader, object, context, record);
    }
    return record;
}

/// The members of the references of versions 2 to 4 only: the preset commit, the start-up, the
/// input and the archive's digests.
void readTabReference(JsonReader& reader, const json& document, GuiReference& reference)
{
    reference.presetDatabaseCommit =
        reader.string(reader.object(document, "openrocket", "the document"), "presetDatabaseCommit",
                      "openrocket");
    const json& startup         = reader.object(document, "startup", "the document");
    reference.startup.motorSets = reader.integer(startup, "motorSets", "startup");
    reference.startup.motors    = reader.integer(startup, "motors", "startup");
    reference.startup.presets   = reader.integer(startup, "presets", "startup");
    const json& input           = reader.object(document, "input", "the document");
    reference.inputFile         = reader.string(input, "file", "input");
    reference.inputSha256       = reader.string(input, "sha256", "input");
    const json& archive = reader.object(reader.object(document, "reference", "the document"),
                                        "archiveSha256", "reference");
    for (const auto& [entry, sha256] : archive.items())
    {
        if (!sha256.is_string())
        {
            reader.failure("reference", "a member of \"archiveSha256\" is not a string");
            break;
        }
        reference.archiveSha256.emplace(entry, sha256.get<std::string>());
    }
}

[[nodiscard]] Result<json> parsed(std::string_view text)
{
    Result<json> document = parseGoldenJson(text);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return document;
}

}  // namespace

std::filesystem::path guiFromScratchDir()
{
    return guiScenarioDir("from-scratch");
}

std::filesystem::path guiScenarioDir(std::string_view scenario)
{
    return goldensDir() / "gui" / pathFromUtf8(scenario);
}

Result<std::filesystem::path> guiRepositoryFile(std::string_view path)
{
    if (path.empty() || path.front() == '/' || path.contains('\\') || path.contains(':'))
    {
        return fail(ErrorCode::PARSE, std::format("'{}' is no path of the repository", path));
    }
    // data/ is a directory of the repository's root.
    std::filesystem::path file = dataDir().parent_path();
    for (const std::string& name : Strings::split(path, '/'))
    {
        if (name.empty() || name == "." || name == "..")
        {
            return fail(ErrorCode::PARSE, std::format("'{}' is no path of the repository", path));
        }
        file /= pathFromUtf8(name);
    }
    return file;
}

std::string guiComponentPathText(const GuiComponentPath& path)
{
    if (path.empty())
    {
        return "(rocket)";
    }
    std::string text;
    for (const GuiPathElement& element : path)
    {
        text += (text.empty() ? "" : "/") + element.name;
        if (element.occurrence != 1)
        {
            text += std::format("#{}", element.occurrence);
        }
    }
    return text;
}

Result<const RocketComponent*> resolveGuiComponentPath(const Rocket&           rocket,
                                                       const GuiComponentPath& path)
{
    const RocketComponent* component = &rocket;
    for (const GuiPathElement& element : path)
    {
        const RocketComponent* found = nullptr;
        int                    seen  = 0;
        for (const RocketComponent* child : component->getChildren())
        {
            if (child->getName() == element.name && ++seen == element.occurrence)
            {
                found = child;
                break;
            }
        }
        if (found == nullptr)
        {
            return fail(ErrorCode::NOT_FOUND,
                        std::format("no component {} (occurrence {}) under '{}'", element.name,
                                    element.occurrence, component->getName()));
        }
        component = found;
    }
    return component;
}

GuiComponentPath guiComponentPathOf(const RocketComponent& component)
{
    GuiComponentPath path;
    for (const RocketComponent* c = &component; c->getParent() != nullptr; c = c->getParent())
    {
        int occurrence = 0;
        for (const RocketComponent* sibling : c->getParent()->getChildren())
        {
            if (sibling->getName() == c->getName())
            {
                occurrence++;
            }
            if (sibling == c)
            {
                break;
            }
        }
        path.push_back({.name = c->getName(), .occurrence = occurrence});
    }
    std::ranges::reverse(path);
    return path;
}

std::string_view guiStepName(GuiStepKind kind) noexcept
{
    const std::span<const StepSpec> specs(kStepSpecs);
    const auto                      found =
        std::ranges::find_if(specs, [kind](const StepSpec& spec) { return spec.kind == kind; });
    return found == specs.end() ? std::string_view() : found->name;
}

bool isGuiTabStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::CONFIG_TAB && kind <= GuiStepKind::RESET_SEPARATION;
}

bool isGuiTabOperation(GuiStepKind kind) noexcept
{
    return isGuiTabStep(kind) && kind != GuiStepKind::CONFIG_TAB &&
           kind != GuiStepKind::SELECT_CELLS;
}

bool isGuiSimulationStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::SELECT_SIMULATIONS && kind <= GuiStepKind::COLUMN_VISIBILITY;
}

bool isGuiDesignStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::APPEARANCE && kind <= GuiStepKind::EXPORT_DECALS;
}

bool isGuiConfigDialogStep(GuiStepKind kind) noexcept
{
    return kind == GuiStepKind::APPEARANCE || kind == GuiStepKind::ADD_CUSTOM_MATERIAL ||
           kind == GuiStepKind::SCALE_FIN;
}

bool isGuiViewStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::SELECT_VIEW && kind <= GuiStepKind::NEW_WINDOW;
}

bool isGuiAnalysisStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::CUSTOM_EXPRESSIONS && kind <= GuiStepKind::APPLY_OPTIMIZATION;
}

bool isGuiCustomExpressionsDialogStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::NEW_EXPRESSION && kind <= GuiStepKind::MOVE_EXPRESSION;
}

bool isGuiOptimizationDialogStep(GuiStepKind kind) noexcept
{
    return kind >= GuiStepKind::OPTIMIZATION_SETUP && kind <= GuiStepKind::APPLY_OPTIMIZATION;
}

bool isGuiExtensionEdit(const GuiSettingsEdit& edit) noexcept
{
    return edit.kind == GuiSettingsEditKind::EXTENSION_MENU ||
           edit.kind == GuiSettingsEditKind::CONFIGURE_EXTENSION ||
           edit.kind == GuiSettingsEditKind::DELETE_EXTENSION;
}

bool isGuiView3D(std::string_view view) noexcept
{
    return view.starts_with("3D ");
}

std::vector<GuiComponentPath> guiSelectionAfterClick(const std::vector<GuiComponentPath>& before,
                                                     const GuiClick3D&                    click)
{
    if (!click.path)
    {
        return {};
    }
    if (click.doubleClick)
    {
        return {*click.path};
    }
    std::vector<GuiComponentPath> after = before;
    const auto                    found = std::ranges::find(after, *click.path);
    if (click.with.empty())
    {
        return found != after.end() ? after : std::vector<GuiComponentPath>{*click.path};
    }
    if (found != after.end())
    {
        after.erase(found);
    }
    else
    {
        after.push_back(*click.path);
    }
    return after;
}

std::string guiFloatText(float value)
{
    if (value == 0.0F)
    {
        return "0";
    }
    std::array<char, 64> buffer{};
    const auto [end, error] = std::to_chars(
        buffer.data(), std::next(buffer.data(), static_cast<std::ptrdiff_t>(buffer.size())), value,
        std::chars_format::fixed);
    if (error != std::errc{})
    {
        return "?";
    }
    return {buffer.data(), end};
}

std::map<std::string, std::string, std::less<>> guiDesignViewDocumentPreferences(
    const DocumentPreferences& preferences)
{
    std::map<std::string, std::string, std::less<>> values;
    for (const std::string_view key : kGuiDesignView3DDocumentKeys)
    {
        const DocumentPreferences::DocumentPreference* const stored = preferences.find(key);
        if (stored == nullptr)
        {
            continue;
        }
        std::string text = std::visit(
            [](const auto& value) -> std::string {
                using Value = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<Value, bool>)
                {
                    return value ? "true" : "false";
                }
                else if constexpr (std::is_same_v<Value, int>)
                {
                    return std::to_string(value);
                }
                else if constexpr (std::is_same_v<Value, double>)
                {
                    return guiFloatText(static_cast<float>(value));
                }
                else
                {
                    return value;
                }
            },
            stored->value());
        values.emplace(std::string(key), std::move(text));
    }
    return values;
}

const GuiAppearanceField* guiAppearanceField(std::string_view name) noexcept
{
    const std::span<const GuiAppearanceField> fields(kGuiAppearanceFields);
    const auto found = std::ranges::find(fields, name, &GuiAppearanceField::name);
    return found == fields.end() ? nullptr : &*found;
}

const GuiSettingsField* guiSettingsField(std::string_view property) noexcept
{
    const std::span<const GuiSettingsField> fields(kGuiSettingsFields);
    const auto found = std::ranges::find(fields, property, &GuiSettingsField::property);
    return found == fields.end() ? nullptr : &*found;
}

namespace
{

/// The file of @p answer when it opens one.
void addAnsweredFile(const GuiFileAnswer& answer, std::vector<std::string>& files)
{
    if (answer.button == "open")
    {
        files.push_back(answer.file);
    }
}

/// The files the edits of @p answer name.
void addSettingsFiles(const GuiSettingsAnswer& answer, std::vector<std::string>& files)
{
    for (const GuiSettingsEdit& edit : answer.edits)
    {
        for (const GuiWindEdit& wind : edit.windLevels.edits)
        {
            if (wind.kind == GuiWindEditKind::IMPORT_LEVELS && wind.importLevels.file)
            {
                addAnsweredFile(*wind.importLevels.file, files);
            }
        }
        for (const std::optional<std::vector<GuiLookupAction>>* const section :
             {&edit.lookup.drag, &edit.lookup.stability})
        {
            for (const GuiLookupAction& action : section->value_or(std::vector<GuiLookupAction>{}))
            {
                if (action.kind == GuiLookupActionKind::LOAD)
                {
                    addAnsweredFile(action.file, files);
                }
            }
        }
    }
}

/// The questions the wind editor's answer @p answer asks, after the editor's own.
void addWindQuestions(const GuiWindEditorAnswer& answer, std::vector<GuiQuestionKind>& questions)
{
    for (const GuiWindEdit& edit : answer.edits)
    {
        if (edit.kind == GuiWindEditKind::RESET_LEVELS)
        {
            questions.push_back(GuiQuestionKind::CONFIRM);
        }
        else if (edit.kind == GuiWindEditKind::IMPORT_LEVELS)
        {
            questions.push_back(GuiQuestionKind::CSV_IMPORT_SETTINGS);
            if (edit.importLevels.file)
            {
                questions.push_back(GuiQuestionKind::OPEN_FILE);
            }
            if (edit.importLevels.overwrite)
            {
                questions.push_back(GuiQuestionKind::CONFIRM);
            }
        }
    }
}

/// The questions the lookup dialog's answer @p answer asks, after the dialog's own: a file
/// chooser per "Load from file...".
void addLookupQuestions(const GuiLookupAnswer& answer, std::vector<GuiQuestionKind>& questions)
{
    for (const std::optional<std::vector<GuiLookupAction>>* const section :
         {&answer.drag, &answer.stability})
    {
        for (const GuiLookupAction& action : section->value_or(std::vector<GuiLookupAction>{}))
        {
            if (action.kind == GuiLookupActionKind::LOAD)
            {
                questions.push_back(GuiQuestionKind::OPEN_FILE);
            }
        }
    }
}

/// The questions the Materials page's answer @p answer asks: the page, then per action the custom
/// material dialog of New and Edit, the in-use message of Delete, Revert all's question.
void addMaterialsQuestions(const GuiMaterialsAnswer&     answer,
                           std::vector<GuiQuestionKind>& questions)
{
    questions.push_back(GuiQuestionKind::MATERIALS);
    for (const GuiMaterialsAction& action : answer.actions)
    {
        switch (action.kind)
        {
            case GuiMaterialsActionKind::NEW_MATERIAL:
            case GuiMaterialsActionKind::EDIT_MATERIAL:
                questions.push_back(GuiQuestionKind::CUSTOM_MATERIAL);
                break;
            case GuiMaterialsActionKind::DELETE_MATERIAL:
                if (action.message)
                {
                    questions.push_back(GuiQuestionKind::CONFIRM);
                }
                break;
            case GuiMaterialsActionKind::REVERT_ALL:
                questions.push_back(GuiQuestionKind::CONFIRM);
                break;
            case GuiMaterialsActionKind::SELECT_ROW:
                break;
        }
    }
}

/// The questions the display settings' answer @p answer asks: the dialog, then per edit the
/// colour chooser, Save as Default's question and its message.
void addDisplaySettingsQuestions(const GuiDisplaySettingsAnswer& answer,
                                 std::vector<GuiQuestionKind>&   questions)
{
    questions.push_back(GuiQuestionKind::DISPLAY_SETTINGS);
    for (const GuiDisplayEdit& edit : answer.edits)
    {
        if (edit.kind == GuiDisplayEditKind::COLOR)
        {
            questions.push_back(GuiQuestionKind::COLOR);
        }
        else if (edit.kind == GuiDisplayEditKind::SAVE_AS_DEFAULT)
        {
            questions.push_back(GuiQuestionKind::CONFIRM);
            if (edit.message)
            {
                questions.push_back(GuiQuestionKind::CONFIRM);
            }
        }
    }
}

/// Java's @p text.split(", "): the parts between the separators ", ", without the empty parts at
/// the end ("" gives one empty part).
[[nodiscard]] std::vector<std::string> javaSplitAtCommaSpace(std::string_view text)
{
    constexpr std::string_view kSeparator = ", ";
    std::vector<std::string>   parts;
    std::size_t                from = 0;
    for (std::size_t at = text.find(kSeparator); at != std::string_view::npos;
         at             = text.find(kSeparator, from))
    {
        parts.emplace_back(text.substr(from, at - from));
        from = at + kSeparator.size();
    }
    if (parts.empty())
    {
        return {std::string(text)};
    }
    parts.emplace_back(text.substr(from));
    while (!parts.empty() && parts.back().empty())
    {
        parts.pop_back();
    }
    return parts;
}

}  // namespace

std::vector<std::string> guiScenarioAnswerFiles(const GuiScenario& scenario)
{
    std::vector<std::string> files;
    for (const GuiScenarioStep& step : scenario.steps)
    {
        if (step.settings)
        {
            addSettingsFiles(*step.settings, files);
        }
        if (step.appearance && step.appearance->field == "chooseTextureBtn")
        {
            addAnsweredFile(step.appearance->file, files);
        }
    }
    return files;
}

std::vector<GuiQuestionKind> guiSimulationStepQuestions(const GuiScenarioStep& step)
{
    std::vector<GuiQuestionKind> questions;
    if (step.confirm)
    {
        questions.push_back(GuiQuestionKind::CONFIRM);
    }
    if (!step.settings)
    {
        return questions;
    }
    questions.push_back(GuiQuestionKind::SIMULATION);
    for (const GuiSettingsEdit& edit : step.settings->edits)
    {
        if (edit.kind == GuiSettingsEditKind::WIND_LEVELS)
        {
            questions.push_back(GuiQuestionKind::WIND_LEVELS);
            addWindQuestions(edit.windLevels, questions);
        }
        else if (edit.kind == GuiSettingsEditKind::LOOKUP)
        {
            questions.push_back(GuiQuestionKind::LOOKUP);
            addLookupQuestions(edit.lookup, questions);
        }
        else if (edit.configurator)
        {
            questions.push_back(GuiQuestionKind::CONFIGURATOR);
        }
    }
    if (step.settings->run)
    {
        questions.push_back(GuiQuestionKind::RUN);
    }
    if (step.settings->discard)
    {
        questions.push_back(GuiQuestionKind::CONFIRM);
    }
    return questions;
}

std::vector<GuiQuestionKind> guiDesignStepQuestions(const GuiScenarioStep& step)
{
    std::vector<GuiQuestionKind> questions;
    if (step.appearance)
    {
        const GuiAppearanceField* const field = guiAppearanceField(step.appearance->field);
        if (field != nullptr && field->value == GuiAppearanceValue::COLOR)
        {
            questions.push_back(GuiQuestionKind::COLOR);
        }
        if (field != nullptr && field->value == GuiAppearanceValue::FILE)
        {
            questions.push_back(GuiQuestionKind::OPEN_FILE);
        }
    }
    if (step.customMaterial)
    {
        questions.push_back(GuiQuestionKind::CUSTOM_MATERIAL);
    }
    if (step.scale)
    {
        questions.push_back(GuiQuestionKind::SCALE);
    }
    if (step.materials)
    {
        addMaterialsQuestions(*step.materials, questions);
    }
    if (step.viewSettings)
    {
        addDisplaySettingsQuestions(*step.viewSettings, questions);
    }
    if (step.exportDecals)
    {
        questions.push_back(GuiQuestionKind::EXPORT_DECALS);
        if (step.exportDecals->chooser)
        {
            questions.push_back(GuiQuestionKind::SAVE_FILE);
        }
        questions.insert(questions.end(), step.exportDecals->overwrite.size(),
                         GuiQuestionKind::CONFIRM);
    }
    if (step.graphics)
    {
        questions.push_back(GuiQuestionKind::GRAPHICS);
    }
    return questions;
}

std::vector<GuiQuestionKind> guiAnalysisStepQuestions(const GuiScenarioStep& step)
{
    std::vector<GuiQuestionKind> questions;
    if (step.builder)
    {
        questions.push_back(GuiQuestionKind::EXPRESSION_BUILDER);
        for (const GuiExpressionEdit& edit : step.builder->expression)
        {
            if (edit.kind == GuiExpressionEditKind::OPERATOR)
            {
                questions.push_back(GuiQuestionKind::OPERATOR_SELECTOR);
            }
            else if (edit.kind == GuiExpressionEditKind::VARIABLE)
            {
                questions.push_back(GuiQuestionKind::VARIABLE_SELECTOR);
            }
        }
    }
    if (step.landingDispersion)
    {
        questions.push_back(GuiQuestionKind::LANDING_DISPERSION);
    }
    if (step.componentAnalysis)
    {
        questions.push_back(GuiQuestionKind::COMPONENT_ANALYSIS);
    }
    return questions;
}

std::vector<std::string> guiRelativeLookupPaths(std::vector<std::string> lines)
{
    // data/ is a directory of the repository's root (guiRepositoryFile()).
    const std::u8string root   = dataDir().parent_path().generic_u8string();
    const std::string   prefix = "path:" + std::string(root.begin(), root.end()) + "/";
    for (std::string& line : lines)
    {
        for (std::size_t at = line.find(prefix); at != std::string::npos;
             at             = line.find(prefix, at + 1))
        {
            line.replace(at, prefix.size(), "path:");
        }
    }
    return lines;
}

std::vector<GuiSimulationState> guiSimulationStates(OpenRocketDocument& document)
{
    std::vector<GuiSimulationState>          states;
    const std::vector<FlightConfigurationId> ids = document.getRocket().getIds();
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        const auto         id = std::ranges::find(ids, simulation->getFlightConfigurationId());
        GuiSimulationState state;
        state.name          = simulation->getName();
        state.configuration = id == ids.end() ? -1 : static_cast<int>(id - ids.begin());
        state.status        = std::string(name(simulation->getStatus()));
        state.options       = guiRelativeLookupPaths(describeConditions(simulation->getOptions()));
        for (const std::shared_ptr<SimulationExtension>& extension :
             simulation->getSimulationExtensions())
        {
            state.extensions.push_back(extension->getName());
        }
        states.push_back(std::move(state));
    }
    return states;
}

namespace
{

/// The entry of @p value as OpenRocket's saver writes it without explicit number types
/// (OpenRocketSaver.writeEntry(), QtRocket's OrkWriter::entry()): its type and its text (Java's
/// toString of the number, the string unescaped), or a list's elements.
[[nodiscard]] GuiConfigEntryState configEntryOf(const Config::Value& value)
{
    GuiConfigEntryState entry;
    std::visit(
        [&entry](const auto& data) {
            using Type = std::decay_t<decltype(data)>;
            if constexpr (std::is_same_v<Type, bool>)
            {
                entry.type  = "boolean";
                entry.value = data ? "true" : "false";
            }
            else if constexpr (std::is_same_v<Type, std::string>)
            {
                entry.type  = "string";
                entry.value = data;
            }
            else if constexpr (std::is_same_v<Type, Config::List>)
            {
                entry.type = "list";
                for (const Config::Value& element : data)
                {
                    entry.elements.push_back(configEntryOf(element));
                }
            }
            else if constexpr (std::is_same_v<Type, double>)
            {
                entry.type  = "number";
                entry.value = Strings::javaDoubleToString(data);
            }
            else if constexpr (std::is_same_v<Type, float>)
            {
                entry.type  = "number";
                entry.value = Strings::javaFloatToString(data);
            }
            else if constexpr (std::is_same_v<Type, BigDecimal>)
            {
                entry.type  = "number";
                entry.value = data.toString();
            }
            else
            {
                // Byte, Short, Integer, Long: the decimal digits (an int8_t widened, which
                // std::format would print as a character).
                entry.type  = "number";
                entry.value = std::format("{}", static_cast<std::int64_t>(data));
            }
        },
        value.variant());
    return entry;
}

}  // namespace

std::vector<GuiCustomExpressionState> guiCustomExpressions(const OpenRocketDocument& document)
{
    std::vector<GuiCustomExpressionState> expressions;
    for (const CustomExpression& expression : document.getCustomExpressions())
    {
        expressions.push_back({.name       = expression.getName(),
                               .symbol     = expression.getSymbol(),
                               .unit       = expression.getUnit(),
                               .expression = expression.getExpressionString()});
    }
    return expressions;
}

std::vector<std::vector<GuiExtensionState>> guiSimulationExtensions(
    const OpenRocketDocument& document)
{
    std::vector<std::vector<GuiExtensionState>> simulations;
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        std::vector<GuiExtensionState> extensions;
        for (const std::shared_ptr<SimulationExtension>& extension :
             simulation->getSimulationExtensions())
        {
            const Config      config = extension->getConfig();
            GuiExtensionState state{.id = extension->getId(), .config = {}};
            for (const std::string& key : config.keySet())
            {
                if (const std::optional<Config::Value> value = config.get(key))
                {
                    GuiConfigEntryState entry = configEntryOf(*value);
                    entry.key                 = key;
                    state.config.push_back(std::move(entry));
                }
            }
            extensions.push_back(std::move(state));
        }
        simulations.push_back(std::move(extensions));
    }
    return simulations;
}

std::vector<std::optional<GuiDispersionSettingsState>> guiLandingDispersionSettings(
    const OpenRocketDocument& document)
{
    std::vector<std::optional<GuiDispersionSettingsState>> simulations;
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        const std::optional<MonteCarloSettings>& settings =
            simulation->getLandingDispersionSettings();
        if (!settings)
        {
            simulations.emplace_back(std::nullopt);
            continue;
        }
        const MonteCarloSettings&                             value = *settings;
        const std::map<MonteCarloParameter, UncertaintySpec>& uncertainties =
            value.getUncertainties();
        GuiDispersionSettingsState state{
            .runs = value.getRunCount(), .seed = value.getSeed(), .uncertainties = {}};
        for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
        {
            const auto found = uncertainties.find(parameter);
            if (found == uncertainties.end())
            {
                continue;
            }
            state.uncertainties.push_back(
                {.parameter    = std::string(orkName(parameter)),
                 .distribution = std::string(orkName(found->second.distribution())),
                 .spread       = Strings::javaDoubleToString(found->second.spread())});
        }
        simulations.emplace_back(std::move(state));
    }
    return simulations;
}

std::string guiWithSortedDocumentPreferences(std::string_view text)
{
    std::vector<std::string> lines        = linesOf(text);
    const auto               isPreference = [](const std::string& line) {
        const std::size_t start = line.find_first_not_of(' ');
        return start != std::string::npos &&
               std::string_view(line).substr(start).starts_with("<pref ");
    };
    const auto docprefs = std::ranges::find_if(
        lines, [](const std::string& line) { return line.contains("<docprefs>"); });
    if (docprefs != lines.end())
    {
        const auto first = std::next(docprefs);
        std::sort(first, std::find_if_not(first, lines.end(), isPreference));
    }
    std::string sorted;
    for (const std::string& line : lines)
    {
        sorted += line + "\n";
    }
    return sorted;
}

std::string guiSortedLookupColumns(std::string_view text)
{
    // SimulationQuestions.SUMMARY_COLUMNS: "columns: ([^<(]*?)(?= <i>\(modified\)</i>|
    // \(modified\)|</html>|$)", its first match; a list ends where one of the endings starts, and
    // a '<' or '(' before an ending makes that start fail (the search goes on after it).
    static constexpr std::string_view                kStart = "columns: ";
    static constexpr std::array<std::string_view, 3> kEndings{" <i>(modified)</i>", " (modified)",
                                                              "</html>"};
    for (std::size_t start = text.find(kStart); start != std::string_view::npos;
         start             = text.find(kStart, start + 1))
    {
        const std::size_t first    = start + kStart.size();
        std::size_t       end      = first;
        const auto        endsHere = [&text](std::size_t at) {
            return at == text.size() ||
                   std::ranges::any_of(kEndings, [&text, at](std::string_view ending) {
                       return text.substr(at).starts_with(ending);
                   });
        };
        while (!endsHere(end) && text[end] != '<' && text[end] != '(')
        {
            ++end;
        }
        if (!endsHere(end))
        {
            continue;
        }
        std::vector<std::string> columns = javaSplitAtCommaSpace(text.substr(first, end - first));
        std::ranges::sort(columns, [](const std::string& a, const std::string& b) {
            return Strings::javaCompareTo(a, b) < 0;
        });
        return std::string(text.substr(0, first)) + Strings::join(", ", columns) +
               std::string(text.substr(end));
    }
    return std::string(text);
}

std::string_view guiQuestionName(GuiQuestionKind kind) noexcept
{
    const std::span<const QuestionSpec> specs(kQuestionSpecs);
    const auto                          found = std::ranges::find(specs, kind, &QuestionSpec::kind);
    return found == specs.end() ? std::string_view() : found->name;
}

Result<GuiScenario> parseGuiScenario(std::string_view text)
{
    const Result<json> document = parsed(text);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    JsonReader  reader;
    GuiScenario scenario;
    scenario.schemaVersion = reader.schemaVersion(*document, kScenarioSchemaV1, kScenarioSchemaV2);
    scenario.title         = reader.string(*document, "title", "the document");
    const json& steps      = reader.array(*document, "steps", "the document");
    for (std::size_t index = 0; index < steps.size(); index++)
    {
        scenario.steps.push_back(
            scenarioStep(reader, steps.at(index), index, scenario.schemaVersion));
    }
    checkFirstStep(reader, scenario);
    if (scenario.schemaVersion >= 4)
    {
        checkVersion4Session(reader, scenario);
    }
    if (scenario.schemaVersion == 5)
    {
        checkVersion5View(reader, scenario);
    }
    if (scenario.schemaVersion >= 6)
    {
        checkVersion6Tools(reader, scenario);
    }
    if (!reader.ok())
    {
        return fail(ErrorCode::PARSE, reader.error());
    }
    return scenario;
}

Result<GuiReference> parseGuiReference(std::string_view text)
{
    const Result<json> document = parsed(text);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    JsonReader   reader;
    GuiReference reference;
    reference.schemaVersion =
        reader.schemaVersion(*document, kReferenceSchemaV1, kReferenceSchemaV2);
    if (const json* const openrocket = reader.member(*document, "openrocket", "the document"))
    {
        reference.openRocketCommit  = reader.string(*openrocket, "commit", "openrocket");
        reference.openRocketVersion = reader.string(*openrocket, "version", "openrocket");
        reference.javaVersion       = reader.string(*openrocket, "javaVersion", "openrocket");
        reference.dirty             = reader.boolean(*openrocket, "dirty", "openrocket");
    }
    if (const json* const scenario = reader.member(*document, "scenario", "the document"))
    {
        reference.scenarioFile   = reader.string(*scenario, "file", "scenario");
        reference.scenarioSha256 = reader.string(*scenario, "sha256", "scenario");
        reference.scenarioTitle  = reader.string(*scenario, "title", "scenario");
        const int steps          = reader.integer(*scenario, "steps", "scenario");
        reference.scenarioSteps  = steps < 0 ? 0 : static_cast<std::size_t>(steps);
    }
    if (const json* const saved = reader.member(*document, "reference", "the document"))
    {
        reference.referenceFile  = reader.string(*saved, "file", "reference");
        reference.savedAs        = reader.string(*saved, "savedAs", "reference");
        reference.archiveEntries = reader.strings(*saved, "archiveEntries", "reference");
    }
    if (reference.schemaVersion >= 2)
    {
        readTabReference(reader, *document, reference);
    }
    const json& steps = reader.array(*document, "steps", "the document");
    for (std::size_t at = 0; at < steps.size(); at++)
    {
        reference.steps.push_back(stepRecord(reader, steps.at(at), at, reference.schemaVersion));
    }
    if (const json* const loaded = reader.member(*document, "loaded", "the document"))
    {
        reference.loadedLines   = reader.strings(*loaded, "lines", "loaded");
        reference.loadedNumbers = reader.strings(*loaded, "numbers", "loaded");
        if (reference.schemaVersion >= 5)
        {
            reference.loadedDocumentPreferences = preferenceTexts(
                reader, *loaded, "documentPreferences", kGuiDesignView3DDocumentKeys, "loaded");
            reference.loadedToolFixes = recordedToolFixes(reader, *loaded, "loaded");
        }
    }
    if (!reader.ok())
    {
        return fail(ErrorCode::PARSE, reader.error());
    }
    return reference;
}

std::string guiTreeSha256(std::span<const std::string> lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += line;
        text += '\n';
    }
    return sha256Hex(stringToBytes(text));
}

std::span<const GuiReloadChange> guiReloadChanges(std::string_view scenario) noexcept
{
    if (scenario == "from-scratch")
    {
        return kGuiSaveAndReloadChanges;
    }
    if (scenario == "flight-configurations")
    {
        return kGuiFlightConfigurationsReloadChanges;
    }
    if (scenario == kGuiSimulationsScenario)
    {
        return kGuiSimulationsReloadChanges;
    }
    if (scenario == kGuiDesignTabScenario)
    {
        return kGuiDesignTabReloadChanges;
    }
    if (scenario == kGuiDesignView3DScenario)
    {
        return kGuiDesignView3DReloadChanges;
    }
    if (scenario == kGuiAnalysisToolsScenario)
    {
        return kGuiAnalysisToolsReloadChanges;
    }
    return kGuiMultiStageReloadChanges;
}

std::vector<std::string> guiReloadedTree(std::vector<std::string>         tree,
                                         std::span<const GuiReloadChange> changes,
                                         std::string&                     problems)
{
    for (const GuiReloadChange& change : changes)
    {
        std::size_t made = 0;
        for (std::string& line : tree)
        {
            const std::size_t at = line.find(change.saved);
            if (line.starts_with(change.line) && at != std::string::npos)
            {
                line.replace(at, change.saved.size(), change.reloaded);
                made++;
            }
        }
        if (made != change.times)
        {
            problems += std::format("the saved tree has {} lines {}...{}, not {}\n", made,
                                    change.line, change.saved, change.times);
        }
    }
    return tree;
}

std::vector<std::string> guiReloadedTree(std::vector<std::string> tree, std::string& problems)
{
    return guiReloadedTree(std::move(tree), kGuiSaveAndReloadChanges, problems);
}

namespace
{

/// The text member of GuiQuestion named @p member (guiQuestionMember()); null for another name.
[[nodiscard]] std::string GuiQuestion::* questionMemberNamed(std::string_view member) noexcept
{
    struct Member
    {
        std::string_view name;
        std::string GuiQuestion::* member{nullptr};
    };
    constexpr std::array kMembers{
        Member{.name = "title", .member = &GuiQuestion::title},
        Member{.name = "scope", .member = &GuiQuestion::scope},
        Member{.name = "defaultText", .member = &GuiQuestion::defaultText},
        Member{.name = "overrideText", .member = &GuiQuestion::overrideText},
        Member{.name = "event", .member = &GuiQuestion::event},
        Member{.name = "delay", .member = &GuiQuestion::delay},
        Member{.name = "altitude", .member = &GuiQuestion::altitude},
        Member{.name = "name", .member = &GuiQuestion::name},
        Member{.name = "text", .member = &GuiQuestion::text},
    };
    const std::span<const Member> members(kMembers);
    const auto                    found = std::ranges::find(members, member, &Member::name);
    return found == members.end() ? nullptr : found->member;
}

/// @p values joined by @p separator.
[[nodiscard]] std::string joinedTexts(std::span<const std::string> values,
                                      std::string_view             separator)
{
    std::string text;
    for (const std::string& value : values)
    {
        text += (text.empty() ? "" : std::string(separator)) + value;
    }
    return text;
}

/// @p values as "[1, 2]".
[[nodiscard]] std::string integersText(std::span<const int> values)
{
    std::string text;
    for (const int value : values)
    {
        text += (text.empty() ? "" : ", ") + std::to_string(value);
    }
    return "[" + text + "]";
}

/// @p buttons as "a=true b=false" (in the map's order).
[[nodiscard]] std::string buttonsText(const std::map<std::string, bool, std::less<>>& buttons)
{
    std::string text;
    for (const auto& [name, enabled] : buttons)
    {
        text += std::format("{}{}={}", text.empty() ? "" : " ", name, enabled);
    }
    return text;
}

/// What a motor chooser showed, in one line.
[[nodiscard]] std::string chooserText(const GuiChooserState& state)
{
    return std::format(
        "search='{}' rows={} motor={} delayText={} delay={} nozzleExitDiameter={}", state.search,
        state.rows,
        state.motor.has_value() ? std::format("{} {} {}", state.motor->manufacturer,
                                              state.motor->designation, state.motor->digest)
                                : std::string("none"),
        state.delayText.has_value() ? "'" + *state.delayText + "'" : std::string("none"),
        state.delay, state.nozzleExitDiameter);
}

/// @p text with its backslashes, line feeds and tabs written as \\, \n and \t, so that a text is
/// one line.
[[nodiscard]] std::string escapedText(std::string_view text)
{
    std::string escaped;
    escaped.reserve(text.size());
    for (const char c : text)
    {
        switch (c)
        {
            case '\\':
                escaped += "\\\\";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += c;
                break;
        }
    }
    return escaped;
}

/// @p text quoted and escaped, or "(none)".
[[nodiscard]] std::string optionalText(const std::optional<std::string>& text)
{
    return text.has_value() ? "'" + escapedText(*text) + "'" : std::string("(none)");
}

/// What the settings dialog showed, in one line.
[[nodiscard]] std::string settingsDialogText(const GuiSettingsDialogState& state)
{
    std::vector<std::string> tabs;
    tabs.reserve(state.tabs.size());
    for (const GuiConfigTabState& tab : state.tabs)
    {
        tabs.push_back(
            std::format("{} '{}' {}", tab.tab, tab.title, tab.enabled ? "enabled" : "disabled"));
    }
    return std::format(
        "title='{}' name='{}' configuration='{}' status='{}' tab={} tabs=[{}] "
        "multiSimEdit={}",
        state.title, state.name, state.configuration, state.status, state.tab,
        joinedTexts(tabs, ", "), optionalText(state.multiSimEdit));
}

/// The lines of what the wind editor showed: its title and reference, then its probe lines.
void addWindEditorLines(std::string_view prefix, const GuiWindEditorState& state,
                        std::vector<std::string>& lines)
{
    lines.push_back(
        std::format("{}: title='{}' reference={}", prefix, state.title, state.altitudeReference));
    for (const std::string& line : state.lines)
    {
        lines.push_back(std::format("{} line: {}", prefix, escapedText(line)));
    }
}

/// What the CSV import settings showed, in one line.
[[nodiscard]] std::string csvImportText(const GuiCsvImportState& state)
{
    std::string columns;
    for (std::size_t at = 0; at < state.columns.size(); ++at)
    {
        const GuiCsvColumnState& column = state.columns.at(at);
        columns += std::format("{}{}='{}'/{}/{}", columns.empty() ? "" : " ",
                               kGuiCsvImportRows.at(at), column.name, column.index, column.unit);
    }
    return std::format("title='{}' hasHeader={} {} separator='{}'", state.title, state.hasHeader,
                       columns, escapedText(state.separator));
}

/// The lines of what the lookup dialog showed: its title and section, then per section its
/// summary and states, and its text.
void addLookupLines(std::string_view prefix, const GuiLookupState& state,
                    std::vector<std::string>& lines)
{
    lines.push_back(std::format("{}: title='{}' tab={}", prefix, state.title, state.tab));
    for (const auto& [name, section] : {std::pair{std::string_view("drag"), &state.drag},
                                        std::pair{std::string_view("stability"), &state.stability}})
    {
        lines.push_back(std::format(
            "{} {}: summary='{}' toolTip={} border='{}' editable={} separator='{}' clear={} "
            "refresh={}",
            prefix, name, escapedText(section->summary), optionalText(section->summaryToolTip),
            section->border, section->editable, escapedText(section->separator),
            section->clearEnabled, section->refreshEnabled));
        lines.push_back(std::format("{} {} text: {}", prefix, name, escapedText(section->text)));
    }
}

/// What the simulation options tab showed of the extensions (version 6), in one line.
[[nodiscard]] std::string extensionsPanelText(const GuiExtensionsPanelState& state)
{
    std::vector<std::string> rows;
    rows.reserve(state.rows.size());
    for (const GuiExtensionRowState& row : state.rows)
    {
        rows.push_back(std::format("'{}' {}", row.name, joinedTexts(row.buttons, "/")));
    }
    std::string menu = "(none)";
    if (state.copyMenu)
    {
        std::vector<std::string> entries;
        entries.reserve(state.copyMenu->size());
        for (const GuiCopyMenuState& entry : *state.copyMenu)
        {
            entries.push_back(
                std::format("'{}': {}", entry.simulation, joinedTexts(entry.extensions, " | ")));
        }
        menu = "[" + joinedTexts(entries, "; ") + "]";
    }
    return std::format("rows=[{}] empty={} copyMenu={}", joinedTexts(rows, ", "),
                       optionalText(state.empty), menu);
}

/// The lines of a question of the simulations tab (version 3), after its first line.
void addSimulationQuestionLines(const std::string& prefix, const GuiQuestion& question,
                                std::vector<std::string>& lines)
{
    switch (question.kind)
    {
        case GuiQuestionKind::SIMULATION:
            lines.push_back(prefix + " shown: " + settingsDialogText(question.settingsShown));
            lines.push_back(prefix + " answered: " + settingsDialogText(question.settingsAnswered));
            // Version 6: the simulation options tab's extensions.
            if (question.settingsShown.extensions)
            {
                lines.push_back(prefix + " shown extensions: " +
                                extensionsPanelText(*question.settingsShown.extensions));
            }
            if (question.settingsAnswered.extensions)
            {
                lines.push_back(prefix + " answered extensions: " +
                                extensionsPanelText(*question.settingsAnswered.extensions));
            }
            return;
        case GuiQuestionKind::RUN:
            lines.push_back(std::format("{} simulations: {}", prefix,
                                        joinedTexts(question.simulations, " | ")));
            return;
        case GuiQuestionKind::CONFIRM:
        {
            std::vector<std::string> message;
            message.reserve(question.message.size());
            for (const std::string& part : question.message)
            {
                message.push_back(escapedText(part));
            }
            lines.push_back(std::format("{} message: {}", prefix, joinedTexts(message, " | ")));
            lines.push_back(
                std::format("{} checkBoxes: {}", prefix, joinedTexts(question.checkBoxes, " | ")));
            lines.push_back(
                std::format("{} buttons: {}", prefix, joinedTexts(question.buttons, " | ")));
            return;
        }
        case GuiQuestionKind::WIND_LEVELS:
            addWindEditorLines(prefix + " shown", question.windShown, lines);
            addWindEditorLines(prefix + " answered", question.windAnswered, lines);
            return;
        case GuiQuestionKind::CSV_IMPORT_SETTINGS:
            lines.push_back(prefix + " shown: " + csvImportText(question.csvShown));
            lines.push_back(prefix + " answered: " + csvImportText(question.csvAnswered));
            return;
        case GuiQuestionKind::OPEN_FILE:
            lines.push_back(std::format("{} file: {}", prefix, optionalText(question.file)));
            return;
        case GuiQuestionKind::LOOKUP:
            addLookupLines(prefix + " shown", question.lookupShown, lines);
            addLookupLines(prefix + " answered", question.lookupAnswered, lines);
            return;
        default:
            return;
    }
}

/// The lines of what the simulations tab showed (version 3).
void addSimulationsTabLines(const GuiSimulationsTabState& state, std::vector<std::string>& lines)
{
    lines.push_back(std::format("simulationsTab help: {}", state.showsHelp));
    std::vector<std::string> columns;
    columns.reserve(state.columns.size());
    for (const GuiSimulationTableColumn& column : state.columns)
    {
        columns.push_back(std::format("{} '{}'", column.id, column.header));
    }
    lines.push_back("simulationsTab columns: " + joinedTexts(columns, ", "));
    for (std::size_t at = 0; at < state.rows.size(); ++at)
    {
        const GuiSimulationTableRow& row = state.rows[at];
        std::vector<std::string>     cells;
        cells.reserve(row.cells.size());
        for (const std::optional<std::string>& cell : row.cells)
        {
            cells.push_back(optionalText(cell));
        }
        lines.push_back(std::format(
            "simulationsTab row {}: status={} sortText='{}' description='{}' warnings='{}' "
            "counts={} toolTip='{}' cells=[{}]",
            at, row.status, row.statusSortText, row.description, row.warnings,
            integersText(row.warningCounts), escapedText(row.warningsToolTip),
            joinedTexts(cells, " | ")));
    }
    lines.push_back("simulationsTab selection: " + integersText(state.selectedRows));
    lines.push_back("simulationsTab actions: " + buttonsText(state.actions));
    lines.push_back("simulationsTab clipboard: " + joinedTexts(state.clipboardSimulations, " | "));
    lines.push_back("simulationsTab hiddenColumns: " + optionalText(state.hiddenColumnsPreference));
}

/// The lines of the document's simulations (version 3): each one's name, configuration, status
/// and extensions, then its options.
void addSimulationLines(std::span<const GuiSimulationState> simulations,
                        std::vector<std::string>&           lines)
{
    for (std::size_t at = 0; at < simulations.size(); ++at)
    {
        const GuiSimulationState& simulation = simulations[at];
        lines.push_back(
            std::format("simulation {}: '{}' configuration={} status={} "
                        "extensions=[{}]",
                        at, simulation.name, simulation.configuration, simulation.status,
                        joinedTexts(simulation.extensions, ", ")));
        for (const std::string& option : simulation.options)
        {
            lines.push_back(std::format("simulation {} option: {}", at, escapedText(option)));
        }
    }
}

/// What the scale dialog showed, in one line.
[[nodiscard]] std::string scaleDialogText(const GuiScaleDialogState& state)
{
    return std::format(
        "scopes=[{}] scope={} multiplier={} from={} to={} massEnabled={} "
        "scaleMass={} scaleOffsets={}",
        joinedTexts(state.scopes, ", "), state.scope, state.multiplier, state.from, state.to,
        state.massEnabled, state.scaleMass, state.scaleOffsets);
}

/// What the custom material dialog showed, in one line.
[[nodiscard]] std::string customMaterialText(const GuiCustomMaterialState& state)
{
    std::string addToDatabase = "(none)";
    if (state.addToDatabase.has_value())
    {
        addToDatabase = *state.addToDatabase ? "true" : "false";
    }
    return std::format(
        "name='{}' type={} types=[{}] density={} {} shearModulus={} {} group={} "
        "addToDatabase={}",
        escapedText(state.name), state.type, joinedTexts(state.types, ", "), state.density,
        state.densityUnit, state.shearModulus, state.shearModulusUnit, state.group, addToDatabase);
}

/// The lines of what the Materials page showed: its selection and buttons, then a line per row.
void addMaterialsPageLines(std::string_view prefix, const GuiMaterialsPageState& state,
                           std::vector<std::string>& lines)
{
    lines.push_back(std::format("{}: selected={} buttons: {}", prefix, optionalText(state.selected),
                                buttonsText(state.buttons)));
    for (std::size_t at = 0; at < state.userRows.size(); ++at)
    {
        std::vector<std::string> cells;
        cells.reserve(state.userRows[at].size());
        for (const std::string& cell : state.userRows[at])
        {
            cells.push_back(escapedText(cell));
        }
        lines.push_back(std::format("{} row {}: {}", prefix, at, joinedTexts(cells, " | ")));
    }
}

/// What the display settings dialog showed of its 3D controls (version 5), in one line.
[[nodiscard]] std::string display3DText(const GuiDisplay3DState& state)
{
    return std::format(
        "background3D={} text3D={} resetBackground3D={} resetText3D={} rendering: enabled={} "
        "quality={} shadows={} ambientOcclusion={} roughness={} advanced: enabled={} "
        "originAxes={} lightVisualizers={} cameraPointOfInterest={} rotateRocketOnDrag={} "
        "scaleCarets={}",
        integersText(state.background3D), integersText(state.text3D), state.resetBackground3D,
        state.resetText3D, state.renderingEnabled, state.quality, state.shadows,
        state.ambientOcclusion, state.roughness, state.advancedEnabled, state.originAxes,
        state.lightVisualizers, state.cameraPointOfInterest, state.rotateRocketOnDrag,
        state.scaleCarets);
}

/// What the display settings dialog showed, in one line (version 5: with its 3D controls).
[[nodiscard]] std::string displaySettingsText(const GuiDisplaySettingsState& state)
{
    return std::format(
        "background={} text={} resetBackground={} resetText={}{}", integersText(state.background),
        integersText(state.text), state.resetBackground, state.resetText,
        state.view3D.has_value() ? " " + display3DText(*state.view3D) : std::string());
}

/// What the Graphics page showed (version 5), in one line: each check box as
/// "<field>=<checked>/<enabled>", then the level of detail and the drag sensitivity likewise.
[[nodiscard]] std::string graphicsPageText(const GuiGraphicsPageState& state)
{
    std::string text;
    for (const auto& [field, box] : state.boxes)
    {
        text += std::format("{}={}/{} ", field, box.checked, box.enabled);
    }
    return text + std::format("renderQualityCombo={}/{} dragSensitivitySpinner={}/{}",
                              state.quality, state.qualityEnabled, state.sensitivity,
                              state.sensitivityEnabled);
}

/// The lines of a question of the Design tab (version 4), after its first line.
void addDesignQuestionLines(const std::string& prefix, const GuiQuestion& question,
                            std::vector<std::string>& lines)
{
    switch (question.kind)
    {
        case GuiQuestionKind::COLOR:
            lines.push_back(prefix + " shown: " + integersText(question.colorShown));
            lines.push_back(prefix + " answered: " + integersText(question.colorAnswered));
            return;
        case GuiQuestionKind::SCALE:
            lines.push_back(prefix + " shown: " + scaleDialogText(question.scaleShown));
            lines.push_back(prefix + " answered: " + scaleDialogText(question.scaleAnswered));
            return;
        case GuiQuestionKind::CUSTOM_MATERIAL:
            lines.push_back(
                std::format("{} headings: {}", prefix, joinedTexts(question.headings, " | ")));
            lines.push_back(prefix + " shown: " + customMaterialText(question.materialShown));
            lines.push_back(prefix + " answered: " + customMaterialText(question.materialAnswered));
            return;
        case GuiQuestionKind::MATERIALS:
            addMaterialsPageLines(prefix + " shown", question.pageShown, lines);
            addMaterialsPageLines(prefix + " answered", question.pageAnswered, lines);
            return;
        case GuiQuestionKind::DISPLAY_SETTINGS:
            lines.push_back(prefix + " shown: " + displaySettingsText(question.displayShown));
            lines.push_back(prefix + " answered: " + displaySettingsText(question.displayAnswered));
            return;
        case GuiQuestionKind::EXPORT_DECALS:
            lines.push_back(
                std::format("{} decals: {}", prefix, joinedTexts(question.decals, " | ")));
            lines.push_back(std::format("{} selected: {}", prefix,
                                        joinedTexts(question.decalsSelected, " | ")));
            lines.push_back(std::format("{} answered: {}", prefix,
                                        joinedTexts(question.decalsAnswered, " | ")));
            return;
        case GuiQuestionKind::SAVE_FILE:
            lines.push_back(std::format("{} mode={} proposed={} file={} directory={}", prefix,
                                        question.saveMode, optionalText(question.proposed),
                                        optionalText(question.file),
                                        optionalText(question.directory)));
            return;
        case GuiQuestionKind::GRAPHICS:
            lines.push_back(prefix + " shown: " + graphicsPageText(question.graphicsShown));
            lines.push_back(prefix + " answered: " + graphicsPageText(question.graphicsAnswered));
            return;
        default:
            return;
    }
}

/// @p values as "a=x b=y" (in the map's order).
[[nodiscard]] std::string valuesText(const std::map<std::string, std::string, std::less<>>& values)
{
    std::string text;
    for (const auto& [name, value] : values)
    {
        text += std::format("{}{}={}", text.empty() ? "" : " ", name, value);
    }
    return text;
}

/// The lines of the Design tab's state after a step (version 4): a line per material, the default
/// styles, the display settings, and the decal export with a line per exported file.
void addDesignTabLines(const GuiDesignTabState& state, std::vector<std::string>& lines)
{
    for (std::size_t at = 0; at < state.documentMaterials.size(); ++at)
    {
        lines.push_back(
            std::format("materials document {}: {}", at, escapedText(state.documentMaterials[at])));
    }
    for (std::size_t at = 0; at < state.userMaterials.size(); ++at)
    {
        lines.push_back(
            std::format("materials user {}: {}", at, escapedText(state.userMaterials[at])));
    }
    lines.push_back("defaultStyles componentColors: " + valuesText(state.componentColors));
    lines.push_back("defaultStyles componentStyle: " + valuesText(state.componentStyle));
    lines.push_back(std::format("display document: background={} text={}",
                                optionalText(state.documentBackground),
                                optionalText(state.documentText)));
    lines.push_back(std::format("display application: background={} text={}",
                                optionalText(state.applicationBackground),
                                optionalText(state.applicationText)));
    lines.push_back(
        std::format("exportDecals: {}", state.exportDecalsEnabled ? "enabled" : "disabled"));
    for (const GuiExportedFile& file : state.exportedFiles)
    {
        lines.push_back(std::format("exportDecals file: {} size={} sha256={}", file.file, file.size,
                                    file.sha256));
    }
}

/// What the Expression Builder showed (version 6), in one line.
[[nodiscard]] std::string builderText(const GuiExpressionBuilderState& state)
{
    return std::format("name='{}' symbol='{}' unit='{}' expression='{}' leds={}/{}/{} ok={}",
                       escapedText(state.name), escapedText(state.symbol), escapedText(state.unit),
                       escapedText(state.expression), state.nameLed, state.unitLed,
                       state.expressionLed, state.ok);
}

/// What a selector showed (version 6), in one line.
[[nodiscard]] std::string selectorText(const GuiSelectorState& state)
{
    return std::format("rows={} selected={} insert={}", state.rows, optionalText(state.selected),
                       state.insertEnabled ? "enabled" : "disabled");
}

/// A configurator's fields (version 6), in one line.
[[nodiscard]] std::string configuratorText(std::span<const GuiConfiguratorFieldState> fields)
{
    std::vector<std::string> texts;
    texts.reserve(fields.size());
    for (const GuiConfiguratorFieldState& field : fields)
    {
        texts.push_back(field.text
                            ? std::format("{}='{}'", field.field, escapedText(*field.text))
                            : std::format("{}={} {}", field.field, field.value.value_or("(none)"),
                                          optionalText(field.unit)));
    }
    return joinedTexts(texts, ", ");
}

/// The lines of what the Monte Carlo setup dialog showed (version 6): the run count and the seed,
/// then a line per row.
void addLandingDispersionLines(std::string_view prefix, const GuiLandingDispersionState& state,
                               std::vector<std::string>& lines)
{
    lines.push_back(
        std::format("{}: runs={} seed={}", prefix, state.runs, optionalText(state.seed)));
    for (const GuiDispersionRowState& row : state.rows)
    {
        lines.push_back(std::format("{} row {}: {} {} {}", prefix, row.parameter, row.distribution,
                                    row.spread, row.unit));
    }
}

/// What the component analysis dialog's General tab showed (version 6), in one line.
[[nodiscard]] std::string componentAnalysisText(const GuiComponentAnalysisState& state)
{
    std::vector<std::string> fields;
    fields.reserve(state.fields.size());
    for (const GuiConditionFieldState& field : state.fields)
    {
        fields.push_back(std::format("{}={} {}", field.field, field.value, field.unit));
    }
    return std::format("worst={} {}", state.worst, joinedTexts(fields, ", "));
}

/// The lines of a question of the analysis tools (version 6), after its first line.
void addAnalysisQuestionLines(const std::string& prefix, const GuiQuestion& question,
                              std::vector<std::string>& lines)
{
    switch (question.kind)
    {
        case GuiQuestionKind::EXPRESSION_BUILDER:
            lines.push_back(prefix + " shown: " + builderText(question.builderShown));
            lines.push_back(prefix + " answered: " + builderText(question.builderAnswered));
            return;
        case GuiQuestionKind::OPERATOR_SELECTOR:
        case GuiQuestionKind::VARIABLE_SELECTOR:
            lines.push_back(prefix + " shown: " + selectorText(question.selectorShown));
            lines.push_back(prefix + " answered: " + selectorText(question.selectorAnswered));
            return;
        case GuiQuestionKind::CONFIGURATOR:
            lines.push_back(prefix + " shown: " + configuratorText(question.configuratorShown));
            lines.push_back(prefix +
                            " answered: " + configuratorText(question.configuratorAnswered));
            return;
        case GuiQuestionKind::LANDING_DISPERSION:
            addLandingDispersionLines(prefix + " shown", question.dispersionShown, lines);
            addLandingDispersionLines(prefix + " answered", question.dispersionAnswered, lines);
            return;
        case GuiQuestionKind::COMPONENT_ANALYSIS:
            lines.push_back(prefix + " shown: " + componentAnalysisText(question.conditionsShown));
            lines.push_back(prefix +
                            " answered: " + componentAnalysisText(question.conditionsAnswered));
            return;
        default:
            return;
    }
}

/// An entry of an extension's configuration (version 6) as text: "<key>=<type>:'<value>'", a
/// list's elements in brackets.
[[nodiscard]] std::string configEntryText(const GuiConfigEntryState& entry)
{
    std::string value;
    if (entry.type == "list")
    {
        std::vector<std::string> elements;
        elements.reserve(entry.elements.size());
        for (const GuiConfigEntryState& element : entry.elements)
        {
            elements.push_back(configEntryText(element));
        }
        value = "[" + joinedTexts(elements, ", ") + "]";
    }
    else
    {
        value = "'" + escapedText(entry.value) + "'";
    }
    return std::format("{}{}{}:{}", entry.key, entry.key.empty() ? "" : "=", entry.type, value);
}

/// The lines of the Rocket optimization dialog (version 6): its title, a line per chosen modifier,
/// its settings, its results and its buttons.
void addOptimizationDialogLines(const GuiOptimizationDialogState& state,
                                std::vector<std::string>&         lines)
{
    lines.push_back(std::format("optimizationDialog: '{}'", state.title));
    for (std::size_t at = 0; at < state.modifiers.size(); ++at)
    {
        const GuiOptimizationModifierState& row = state.modifiers[at];
        lines.push_back(
            std::format("optimizationDialog modifier {}: '{}' current={} min={} max={} "
                        "{}",
                        at, row.parameter, row.current, row.min, row.max, row.unit));
    }
    const auto value = [](const GuiOptimizationValueState& limit) {
        return std::format("{} {}", limit.value, limit.unit);
    };
    lines.push_back(
        std::format("optimizationDialog settings: simulation='{}' parameter='{}' "
                    "goal={} seek={}",
                    state.simulation, state.parameter, state.goal,
                    state.seek ? value(*state.seek) : std::string("(none)")));
    lines.push_back(std::format("optimizationDialog stability: minimum={} {} maximum={} {}",
                                state.minimumStability.checked, value(state.minimumStability),
                                state.maximumStability.checked, value(state.maximumStability)));
    lines.push_back(std::format("optimizationDialog results: best='{}' steps='{}' stepSize='{}'",
                                state.bestValue, state.stepCount, state.stepSize));
    lines.push_back(
        std::format("optimizationDialog buttons: start='{}' selected={} plotPath={} "
                    "savePath={}",
                    state.startText, state.startSelected, state.plotPath, state.savePath));
}

/// The lines of what the analysis tools leave after a step (version 6): a line per custom
/// expression, per simulation's extensions and per simulation's Monte Carlo settings, the
/// conditions of the CP and the figure's rotation, and the open dialog of the Tools menu.
void addAnalysisToolsLines(const GuiAnalysisToolsState& state, std::vector<std::string>& lines)
{
    for (std::size_t at = 0; at < state.customExpressions.size(); ++at)
    {
        const GuiCustomExpressionState& expression = state.customExpressions[at];
        lines.push_back(
            std::format("customExpression {}: name='{}' symbol='{}' unit='{}' "
                        "expression='{}'",
                        at, escapedText(expression.name), escapedText(expression.symbol),
                        escapedText(expression.unit), escapedText(expression.expression)));
    }
    for (std::size_t at = 0; at < state.simulationExtensions.size(); ++at)
    {
        std::vector<std::string> extensions;
        for (const GuiExtensionState& extension : state.simulationExtensions[at])
        {
            std::vector<std::string> entries;
            entries.reserve(extension.config.size());
            for (const GuiConfigEntryState& entry : extension.config)
            {
                entries.push_back(configEntryText(entry));
            }
            extensions.push_back(
                std::format("{} {{{}}}", extension.id, joinedTexts(entries, ", ")));
        }
        lines.push_back(
            std::format("simulationExtensions {}: [{}]", at, joinedTexts(extensions, " | ")));
    }
    for (std::size_t at = 0; at < state.landingDispersionSettings.size(); ++at)
    {
        const std::optional<GuiDispersionSettingsState>& settings =
            state.landingDispersionSettings[at];
        if (!settings)
        {
            lines.push_back(std::format("landingDispersionSettings {}: none", at));
            continue;
        }
        std::vector<std::string> uncertainties;
        uncertainties.reserve(settings->uncertainties.size());
        for (const GuiUncertaintyState& uncertainty : settings->uncertainties)
        {
            uncertainties.push_back(std::format("{} {} {}", uncertainty.parameter,
                                                uncertainty.distribution, uncertainty.spread));
        }
        lines.push_back(std::format("landingDispersionSettings {}: runs={} seed={} [{}]", at,
                                    settings->runs, settings->seed,
                                    joinedTexts(uncertainties, ", ")));
    }
    lines.push_back(std::format("cpConditions: aoa={} theta={} mach={} rollRate={}",
                                state.cpConditions.aoa, state.cpConditions.theta,
                                state.cpConditions.mach, state.cpConditions.rollRate));
    lines.push_back("figureRotation: " + state.figureRotation);
    if (state.customExpressionsDialog)
    {
        lines.push_back(
            std::format("customExpressionsDialog: '{}'", state.customExpressionsDialog->title));
        for (std::size_t at = 0; at < state.customExpressionsDialog->rows.size(); ++at)
        {
            const GuiCustomExpressionRowState& row = state.customExpressionsDialog->rows[at];
            lines.push_back(
                std::format("customExpressionsDialog row {}: name='{}' symbol='{}' "
                            "unit='{}' up={} down={}",
                            at, escapedText(row.name), escapedText(row.symbol),
                            escapedText(row.unit), row.up, row.down));
        }
    }
    else
    {
        lines.emplace_back("customExpressionsDialog: none");
    }
    if (state.optimizationDialog)
    {
        addOptimizationDialogLines(*state.optimizationDialog, lines);
    }
    else
    {
        lines.emplace_back("optimizationDialog: none");
    }
}

/// The lines of the question @p question, the step's question @p at.
void addQuestionLines(std::size_t at, const GuiQuestion& question, std::vector<std::string>& lines)
{
    const std::string prefix = std::format("question {}", at);
    lines.push_back(
        std::format("{}: {} '{}'", prefix, guiQuestionName(question.kind), question.title));
    switch (question.kind)
    {
        case GuiQuestionKind::MOTOR:
            lines.push_back(prefix + " shown: " + chooserText(question.shown));
            lines.push_back(prefix + " answered: " + chooserText(question.answered));
            return;
        case GuiQuestionKind::IGNITION:
        case GuiQuestionKind::DEPLOYMENT:
        case GuiQuestionKind::SEPARATION:
            lines.push_back(std::format("{} scope: {}", prefix, question.scope));
            lines.push_back(std::format("{} default: {}", prefix, question.defaultText));
            lines.push_back(std::format("{} override: {}", prefix, question.overrideText));
            lines.push_back(
                std::format("{} event: {} delay: {}", prefix, question.event, question.delay));
            if (question.kind != GuiQuestionKind::IGNITION)
            {
                lines.push_back(std::format("{} altitude: {} enabled: {}", prefix,
                                            question.altitude, question.altitudeEnabled));
                lines.push_back(
                    std::format("{} events: {}", prefix, joinedTexts(question.events, " ")));
            }
            return;
        case GuiQuestionKind::RENAME:
            lines.push_back(std::format("{} name: {}", prefix, question.name));
            return;
        case GuiQuestionKind::MESSAGE:
            lines.push_back(std::format("{} text: {}", prefix, question.text));
            return;
        case GuiQuestionKind::SIMULATION:
        case GuiQuestionKind::RUN:
        case GuiQuestionKind::CONFIRM:
        case GuiQuestionKind::WIND_LEVELS:
        case GuiQuestionKind::CSV_IMPORT_SETTINGS:
        case GuiQuestionKind::OPEN_FILE:
        case GuiQuestionKind::LOOKUP:
            addSimulationQuestionLines(prefix, question, lines);
            return;
        case GuiQuestionKind::COLOR:
        case GuiQuestionKind::SCALE:
        case GuiQuestionKind::CUSTOM_MATERIAL:
        case GuiQuestionKind::MATERIALS:
        case GuiQuestionKind::DISPLAY_SETTINGS:
        case GuiQuestionKind::EXPORT_DECALS:
        case GuiQuestionKind::SAVE_FILE:
        case GuiQuestionKind::GRAPHICS:
            addDesignQuestionLines(prefix, question, lines);
            return;
        case GuiQuestionKind::EXPRESSION_BUILDER:
        case GuiQuestionKind::OPERATOR_SELECTOR:
        case GuiQuestionKind::VARIABLE_SELECTOR:
        case GuiQuestionKind::CONFIGURATOR:
        case GuiQuestionKind::LANDING_DISPERSION:
        case GuiQuestionKind::COMPONENT_ANALYSIS:
            addAnalysisQuestionLines(prefix, question, lines);
            return;
    }
}

/// The design view's ribbon (version 5), in one line.
[[nodiscard]] std::string designViewRibbonText(const GuiDesignViewRibbon& ribbon)
{
    return std::format(
        "panView enabled={} selected={} rotation enabled={} calipers visible={} "
        "enabled={} selected={} zoom={}",
        ribbon.panEnabled, ribbon.panSelected, ribbon.rotationEnabled, ribbon.calipersVisible,
        ribbon.calipersEnabled, ribbon.calipersSelected, ribbon.zoom);
}

/// The lines of the design view and its 3D view after a step (version 5): the view, the combo's
/// items, the ribbon, the 3D view's size, the camera's viewport and fitting (its floats are
/// compared with a tolerance: cameraDifferences()), the double click's dialog, the new window's
/// combo, and the 3D preferences.
void addDesignViewLines(const GuiDesignViewState& state, std::vector<std::string>& lines)
{
    lines.push_back("designView view: " + state.view);
    lines.push_back("designView views: " + joinedTexts(state.views, " | "));
    lines.push_back("designView ribbon: " + designViewRibbonText(state.ribbon));
    lines.push_back(std::format("designView canvas: {}x{}", state.canvas[0], state.canvas[1]));
    lines.push_back(state.camera.has_value()
                        ? std::format("designView camera: viewport={} fitting={}",
                                      integersText(state.camera->viewport), state.camera->fitting)
                        : std::string("designView camera: none"));
    lines.push_back(std::format(
        "designView doubleClick: {} {}", optionalText(state.doubleClickWindow),
        state.doubleClickComponent.has_value() ? guiComponentPathText(*state.doubleClickComponent)
                                               : std::string("(none)")));
    lines.push_back(state.newWindowViews.has_value()
                        ? "designView newWindow: " + joinedTexts(*state.newWindowViews, " | ")
                        : std::string("designView newWindow: none"));
    lines.push_back("designView documentPreferences: " + valuesText(state.documentPreferences));
    lines.push_back("designView applicationPreferences: " +
                    valuesText(state.applicationPreferences));
}

/// The lines of the table @p table named @p name ("motors").
void addTableLines(std::string_view name, const GuiConfigurationTable& table, bool motors,
                   std::vector<std::string>& lines)
{
    lines.push_back(std::format("{} buttons: {}", name, buttonsText(table.buttons)));
    lines.push_back(std::format("{} header: {}", name, joinedTexts(table.header, " | ")));
    for (std::size_t row = 0; row < table.rows.size(); ++row)
    {
        const GuiTableRow& cells = table.rows[row];
        std::string        text  = cells.configuration;
        for (const GuiValueCell& cell : cells.cells)
        {
            text += std::format(" | {}{}{}", cell.text, cell.shaded ? " (shaded)" : "",
                                cell.override ? " [override]" : "");
        }
        for (const GuiMotorCell& cell : cells.motorCells)
        {
            text += std::format(" | {} / {}{}", cell.motor, cell.ignition,
                                cell.ignitionDefault ? " (shaded)" : "");
        }
        lines.push_back(std::format("{} row {}: {}", name, row, text));
    }
    lines.push_back(std::format("{} selection: rows {} columns {}", name,
                                integersText(table.selectedRows),
                                integersText(table.selectedColumns)));
    if (motors)
    {
        lines.push_back(std::format("{} help: {}", name, table.showsHelp));
        std::vector<std::string> mounts;
        mounts.reserve(table.mounts.size());
        for (const GuiMountRow& mount : table.mounts)
        {
            mounts.push_back(std::format("{} '{}' {}", guiComponentPathText(mount.component),
                                         mount.text, mount.motorMount ? "[x]" : "[ ]"));
        }
        lines.push_back(std::format("{} mounts: {}", name, joinedTexts(mounts, ", ")));
    }
}

/// The lines of what the tab showed.
void addTabLines(const GuiFlightConfigurationState& state, std::vector<std::string>& lines)
{
    lines.push_back("configTab: " + state.configTab);
    std::vector<std::string> tabs;
    tabs.reserve(state.configTabs.size());
    for (const GuiConfigTabState& tab : state.configTabs)
    {
        tabs.push_back(
            std::format("{} '{}' {}", tab.tab, tab.title, tab.enabled ? "enabled" : "disabled"));
    }
    lines.push_back("configTabs: " + joinedTexts(tabs, ", "));
    lines.push_back("buttons: " + buttonsText(state.buttons));
    lines.push_back(std::format("selectedConfiguration: {}", state.selectedConfiguration));
    std::vector<std::string> simulations;
    simulations.reserve(state.simulations.size());
    for (const GuiSimulationRow& simulation : state.simulations)
    {
        simulations.push_back(std::format("'{}'={}", simulation.name, simulation.configuration));
    }
    lines.push_back("simulations: " + joinedTexts(simulations, ", "));
    addTableLines("motors", state.motors, true, lines);
    addTableLines("recovery", state.recovery, false, lines);
    addTableLines("stages", state.stages, false, lines);
}

/// @p paths as text, "[Sustainer/Body Tube, (rocket)]".
[[nodiscard]] std::string pathsText(const std::vector<GuiComponentPath>& paths)
{
    std::string text = "[";
    for (const GuiComponentPath& path : paths)
    {
        text += (text.size() > 1 ? ", " : "") + guiComponentPathText(path);
    }
    return text + "]";
}

/// The open window of @p record as text: "<window> <component>", or "none".
[[nodiscard]] std::string windowText(const GuiStepRecord& record)
{
    if (!record.window.has_value())
    {
        return "none";
    }
    return *record.window + (record.windowComponent.has_value()
                                 ? " " + guiComponentPathText(*record.windowComponent)
                                 : std::string());
}

/// An action's state as text: "'Undo (Add Nose Cone)' enabled".
[[nodiscard]] std::string actionText(const GuiActionState& action)
{
    return std::format("'{}' {}", action.text, action.enabled ? "enabled" : "disabled");
}

/// The tree's difference between @p expected and @p found, whose digests differ: the first line
/// that differs where @p expected has the lines, else @p found's tree.
[[nodiscard]] std::string treeDifference(const GuiStepRecord& expected, const GuiStepRecord& found)
{
    const std::vector<std::string>& lines = found.tree.value_or(std::vector<std::string>{});
    if (expected.tree.has_value())
    {
        const std::vector<std::string_view> wanted(expected.tree->begin(), expected.tree->end());
        return "tree: " + firstDifference(wanted, lines);
    }
    std::string tree = "tree (digest differs; QtRocket's):";
    for (const std::string& line : lines)
    {
        tree += "\n  " + line;
    }
    return tree;
}

/// The floats of the 3D view's camera in @p found (version 5) outside kSceneValueTolerance
/// max(1, |v|) of @p expected's, as lines of @p differences ("camera distance: OpenRocket ...,
/// QtRocket ..."); nothing when either has no camera (the record's line "designView camera" tells
/// that apart).
void addCameraDifferences(const GuiStepRecord& expected, const GuiStepRecord& found,
                          std::vector<std::string>& differences)
{
    if (!expected.designView || !found.designView || !expected.designView->camera ||
        !found.designView->camera)
    {
        return;
    }
    const GuiDesignViewCamera& wanted = *expected.designView->camera;
    const GuiDesignViewCamera& got    = *found.designView->camera;
    const auto compare = [&differences](std::string_view what, double openRocket, double qtRocket) {
        if (!(std::abs(qtRocket - openRocket) <=
              kSceneValueTolerance * std::max(1.0, std::abs(openRocket))))
        {
            differences.push_back(
                std::format("camera {}: OpenRocket {}, QtRocket {}", what, openRocket, qtRocket));
        }
    };
    compare("angleX", wanted.angleX, got.angleX);
    compare("angleY", wanted.angleY, got.angleY);
    compare("distance", wanted.distance, got.distance);
    compare("fov", wanted.fov, got.fov);
    compare("lookAt x", wanted.lookAt[0], got.lookAt[0]);
    compare("lookAt y", wanted.lookAt[1], got.lookAt[1]);
    compare("lookAt z", wanted.lookAt[2], got.lookAt[2]);
    compare("zoomScale", wanted.zoomScale, got.zoomScale);
}

}  // namespace

std::optional<std::string> guiQuestionMember(const GuiQuestion& question, std::string_view member)
{
    std::string GuiQuestion::* const found = questionMemberNamed(member);
    return found == nullptr ? std::nullopt : std::optional<std::string>{question.*found};
}

namespace
{

/// The rule of bug 1 for the cells of @p table, the table @p name of the record of step @p step:
/// a cell is shaded exactly when its configuration has no override of its own, as QtRocket's
/// table shades it; a cell OpenRocket shaded (which its renderer never does) is a line of
/// @p problems and stays.
void shadeValueCellsAsQtRocket(std::size_t step, std::string_view name,
                               GuiConfigurationTable& table, std::string& problems)
{
    for (std::size_t row = 0; row < table.rows.size(); ++row)
    {
        for (std::size_t column = 0; column < table.rows[row].cells.size(); ++column)
        {
            GuiValueCell& cell = table.rows[row].cells[column];
            if (cell.shaded)
            {
                problems += std::format(
                    "step {}: OpenRocket shaded the {} cell of row {}, column {} (bug 1: its "
                    "renderer shades none)\n",
                    step, name, row, column + 1);
                continue;
            }
            cell.shaded = !cell.override;
        }
    }
}

/// The rules of the simulations tab for the record of step @p step (guiExpectedRecord()):
/// QtRocket's Paste (bug 27). The Monte Carlo action ("landingDispersion") stays as OpenRocket
/// recorded it: Milestone 7 brought it, with OpenRocket's rule.
void applySimulationsTabRules(std::size_t step, GuiSimulationsTabState& state,
                              std::string& problems)
{
    const auto paste = state.actions.find("pasteSimulation");
    if (paste == state.actions.end())
    {
        problems += std::format("step {}: the simulations tab has no Paste\n", step);
        return;
    }
    const bool clipboard = !state.clipboardSimulations.empty();
    const bool selected  = !state.selectedRows.empty();
    // SimulationPanel.PasteSimulationAction.updateEnabledState(): simulations on the clipboard and
    // a selected row.
    if (paste->second != (clipboard && selected))
    {
        problems += std::format(
            "step {}: OpenRocket's Paste is {} with {} simulations on the clipboard and {} "
            "selected rows (bug 27: it needs both)\n",
            step, paste->second ? "enabled" : "disabled", state.clipboardSimulations.size(),
            state.selectedRows.size());
        return;
    }
    // OpenRocket bug 27, fixed in QtRocket: no selected row needed while the table is shown.
    paste->second = clipboard && (selected || !state.showsHelp);
}

}  // namespace

GuiStepRecord guiExpectedRecord(std::string_view scenario, GuiStepRecord record,
                                std::string& problems)
{
    if (record.simulationsTab.has_value())
    {
        applySimulationsTabRules(record.index, *record.simulationsTab, problems);
    }
    if (record.flightConfiguration.has_value())
    {
        shadeValueCellsAsQtRocket(record.index, "recovery", record.flightConfiguration->recovery,
                                  problems);
        shadeValueCellsAsQtRocket(record.index, "stages", record.flightConfiguration->stages,
                                  problems);
    }
    for (const GuiExpectedDifference& difference : kGuiExpectedDifferences)
    {
        if (difference.scenario != scenario || difference.step != record.index)
        {
            continue;
        }
        std::string GuiQuestion::* const member = questionMemberNamed(difference.member);
        if (difference.question >= record.questions.size() || member == nullptr ||
            record.questions[difference.question].*member != difference.openRocket)
        {
            problems += std::format(
                "the expected difference of step {} (bug {}) names no question {} with {} {}\n",
                difference.step, difference.bug, difference.question, difference.member,
                difference.openRocket);
            continue;
        }
        record.questions[difference.question].*member = std::string(difference.qtRocket);
    }
    return record;
}

std::vector<std::string> guiRecordLines(const GuiStepRecord& record)
{
    std::vector<std::string> lines;
    if (!record.tab.empty())
    {
        lines.push_back("tab: " + record.tab);
    }
    for (std::size_t at = 0; at < record.questions.size(); ++at)
    {
        addQuestionLines(at, record.questions[at], lines);
    }
    if (record.flightConfiguration.has_value())
    {
        addTabLines(*record.flightConfiguration, lines);
    }
    if (record.simulationsTab.has_value())
    {
        addSimulationsTabLines(*record.simulationsTab, lines);
        addSimulationLines(record.simulations, lines);
    }
    if (record.clipboardText.has_value())
    {
        lines.push_back("clipboard text: " + escapedText(*record.clipboardText));
    }
    if (record.designTab.has_value())
    {
        addDesignTabLines(*record.designTab, lines);
    }
    if (record.designView.has_value())
    {
        addDesignViewLines(*record.designView, lines);
    }
    if (record.analysisTools.has_value())
    {
        addAnalysisToolsLines(*record.analysisTools, lines);
    }
    return lines;
}

std::vector<std::string> guiRecordDifferences(const GuiStepRecord& expected,
                                              const GuiStepRecord& found)
{
    std::vector<std::string> differences;
    const auto compare = [&differences](std::string_view what, const std::string& wanted,
                                        const std::string& got) {
        if (wanted != got)
        {
            differences.push_back(std::format("{}: OpenRocket {}, QtRocket {}", what, wanted, got));
        }
    };
    compare("undo", actionText(expected.undo), actionText(found.undo));
    compare("redo", actionText(expected.redo), actionText(found.redo));
    compare("saved", expected.saved ? "true" : "false", found.saved ? "true" : "false");
    compare("selection", pathsText(expected.selection), pathsText(found.selection));
    compare("window", windowText(expected), windowText(found));
    if (expected.treeSha256 != found.treeSha256)
    {
        differences.push_back(treeDifference(expected, found));
    }
    addCameraDifferences(expected, found, differences);
    // The members of versions 2 and 3, line for line.
    const std::vector<std::string> wanted = guiRecordLines(expected);
    const std::vector<std::string> got    = guiRecordLines(found);
    std::size_t                    named  = 0;
    std::size_t                    more   = 0;
    for (std::size_t at = 0; at < std::max(wanted.size(), got.size()); ++at)
    {
        const std::string  none  = "(no line)";
        const std::string& left  = at < wanted.size() ? wanted[at] : none;
        const std::string& right = at < got.size() ? got[at] : none;
        if (left == right)
        {
            continue;
        }
        if (named == kGuiRecordDifferenceLines)
        {
            ++more;
            continue;
        }
        ++named;
        differences.push_back(std::format("OpenRocket: {}\n    QtRocket: {}", left, right));
    }
    if (more > 0)
    {
        differences.push_back(std::format("... and {} more lines that differ", more));
    }
    return differences;
}

}  // namespace QtRocket::Test
