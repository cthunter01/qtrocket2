#include "goldens/GoldenScaleDialog.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The complete nlohmann::json, whose members the reader calls; the include-cleaner check counts
// only the name, which json_fwd.hpp declares.
// NOLINTNEXTLINE(misc-include-cleaner)
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/motor/MotorDatabase.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenResaves.h"
#include "motor/TestMotorDatabase.h"

namespace QtRocket::Test
{

namespace
{

using nlohmann::json;

/// The texts of the "Scale:" combo (ScaleDialog.lbl.scaleRocket, scaleSubselection,
/// scaleSelection) and their scopes.
constexpr std::array<std::pair<std::string_view, ComponentScaler::Scope>, 3> kScopeItems{{
    {"Entire rocket", ComponentScaler::Scope::ROCKET},
    {"Selection and all subcomponents", ComponentScaler::Scope::SUBSELECTION},
    {"Only selected component(s)", ComponentScaler::Scope::SELECTION},
}};

/// The keys of the steps and their kinds (cases.txt).
constexpr std::array<std::pair<std::string_view, ScaleDialogStepKind>, 9> kStepKeys{{
    {"scope", ScaleDialogStepKind::SCOPE},
    {"mass", ScaleDialogStepKind::MASS},
    {"offsets", ScaleDialogStepKind::OFFSETS},
    {"multiplier", ScaleDialogStepKind::MULTIPLIER},
    {"from", ScaleDialogStepKind::FROM},
    {"to", ScaleDialogStepKind::TO},
    {"slider", ScaleDialogStepKind::SLIDER},
    {"scale", ScaleDialogStepKind::SCALE},
    {"cancel", ScaleDialogStepKind::CANCEL},
}};

/// Reads the document as the generator writes it. Every accessor checks what it reads; for
/// anything else it keeps the first failure and gives an empty value, so that the parse goes on
/// to its end without throwing, and parseScaleDialogPins() returns that failure.
class Reader
{
public:
    /// The first failure, or empty.
    [[nodiscard]] const std::string& failure() const noexcept { return m_failure; }

    /// Keeps @p message unless a failure came first.
    void fail(std::string message)
    {
        if (m_failure.empty())
        {
            m_failure = std::move(message);
        }
    }

    /// The member @p key of @p object, or null.
    [[nodiscard]] const json& member(const json& object, std::string_view key)
    {
        static const json kNull;
        if (!object.is_object())
        {
            fail(std::format(R"(not an object where "{}" is wanted)", key));
            return kNull;
        }
        const auto found = object.find(key);
        if (found == object.end())
        {
            fail(std::format(R"(no member "{}")", key));
            return kNull;
        }
        return *found;
    }

    /// The array @p key of @p object, or an empty one.
    [[nodiscard]] const json& array(const json& object, std::string_view key)
    {
        static const json kEmpty = json::array();
        const json&       value  = member(object, key);
        if (!value.is_array())
        {
            fail(std::format(R"("{}" is not an array)", key));
            return kEmpty;
        }
        return value;
    }

    [[nodiscard]] std::string string(const json& value, std::string_view what)
    {
        if (!value.is_string())
        {
            fail(std::format("{} is not a string", what));
            return {};
        }
        return value.get<std::string>();
    }

    [[nodiscard]] std::string stringMember(const json& object, std::string_view key)
    {
        return string(member(object, key), key);
    }

    /// The member @p key, a string or null.
    [[nodiscard]] std::optional<std::string> optionalString(const json&      object,
                                                            std::string_view key)
    {
        const json& value = member(object, key);
        if (value.is_null())
        {
            return std::nullopt;
        }
        return string(value, key);
    }

    [[nodiscard]] bool boolean(const json& object, std::string_view key)
    {
        const json& value = member(object, key);
        if (!value.is_boolean())
        {
            fail(std::format(R"("{}" is not a boolean)", key));
            return false;
        }
        return value.get<bool>();
    }

    [[nodiscard]] int integer(const json& value, std::string_view what)
    {
        if (!value.is_number_integer())
        {
            fail(std::format("{} is not an integer", what));
            return 0;
        }
        return value.get<int>();
    }

    [[nodiscard]] int integerMember(const json& object, std::string_view key)
    {
        return integer(member(object, key), key);
    }

    [[nodiscard]] double number(const json& object, std::string_view key)
    {
        const json& value = member(object, key);
        if (!value.is_number())
        {
            fail(std::format(R"("{}" is not a number)", key));
            return 0.0;
        }
        return value.get<double>();
    }

    /// A component path: an array of names and {"name", "occurrence"} objects (the GUI
    /// reference's form).
    [[nodiscard]] GuiComponentPath path(const json& value)
    {
        GuiComponentPath path;
        if (!value.is_array())
        {
            fail("a component path is not an array");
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
                path.push_back({.name       = stringMember(element, "name"),
                                .occurrence = integerMember(element, "occurrence")});
            }
        }
        return path;
    }

private:
    std::string m_failure;
};

/// The kind of the step key @p key, or nullopt.
[[nodiscard]] std::optional<ScaleDialogStepKind> stepKindOf(std::string_view key)
{
    for (const auto& [name, kind] : kStepKeys)
    {
        if (name == key)
        {
            return kind;
        }
    }
    return std::nullopt;
}

/// The step @p text of cases.txt ("multiplier=200", "scale").
[[nodiscard]] ScaleDialogStep stepOf(Reader& reader, const std::string& text)
{
    const std::size_t                        equals = text.find('=');
    const std::optional<ScaleDialogStepKind> kind   = stepKindOf(text.substr(0, equals));
    const bool button = kind == ScaleDialogStepKind::SCALE || kind == ScaleDialogStepKind::CANCEL;
    if (!kind || button != (equals == std::string::npos))
    {
        reader.fail(std::format("not a step: '{}'", text));
        return {.kind = ScaleDialogStepKind::CANCEL, .value = {}, .text = text};
    }
    return {.kind = *kind, .value = button ? std::string{} : text.substr(equals + 1), .text = text};
}

[[nodiscard]] ScaleDialogCheckBox checkBoxOf(Reader& reader, const json& value)
{
    return {.enabled  = reader.boolean(value, "enabled"),
            .selected = reader.boolean(value, "selected")};
}

[[nodiscard]] ScaleDialogState stateOf(Reader& reader, const json& value)
{
    ScaleDialogState state;
    for (const json& option : reader.array(value, "options"))
    {
        state.options.push_back(reader.string(option, "an option"));
    }
    state.selected       = reader.stringMember(value, "selected");
    state.from           = reader.number(value, "from");
    state.to             = reader.number(value, "to");
    state.multiplier     = reader.number(value, "multiplier");
    state.fromText       = reader.stringMember(value, "fromText");
    state.toText         = reader.stringMember(value, "toText");
    state.multiplierText = reader.stringMember(value, "multiplierText");
    state.fromUnit       = reader.stringMember(value, "fromUnit");
    state.toUnit         = reader.stringMember(value, "toUnit");
    state.multiplierUnit = reader.stringMember(value, "multiplierUnit");
    state.slider         = reader.integerMember(value, "slider");
    state.scaleMass      = checkBoxOf(reader, reader.member(value, "scaleMass"));
    state.scaleOffsets   = checkBoxOf(reader, reader.member(value, "scaleOffsets"));
    return state;
}

[[nodiscard]] ScaleDialogUndoState undoStateOf(Reader& reader, const json& value)
{
    ScaleDialogUndoState undo;
    undo.position = reader.integerMember(value, "position");
    for (const json& description : reader.array(value, "descriptions"))
    {
        undo.descriptions.push_back(
            description.is_null() ? std::nullopt
                                  : std::optional(reader.string(description, "a description")));
    }
    undo.next            = reader.optionalString(value, "next");
    undo.stored          = reader.optionalString(value, "stored");
    undo.clean           = reader.boolean(value, "clean");
    undo.saved           = reader.boolean(value, "saved");
    undo.undoAvailable   = reader.boolean(value, "undoAvailable");
    undo.undoDescription = reader.optionalString(value, "undoDescription");
    undo.redoAvailable   = reader.boolean(value, "redoAvailable");
    undo.redoDescription = reader.optionalString(value, "redoDescription");
    return undo;
}

[[nodiscard]] std::vector<ScaleDialogFinTab> finTabsOf(Reader& reader, const json& value)
{
    std::vector<ScaleDialogFinTab> tabs;
    for (const json& tab : value)
    {
        tabs.push_back({.path            = reader.path(reader.member(tab, "path")),
                        .length          = reader.number(tab, "length"),
                        .tabOffset       = reader.number(tab, "tabOffset"),
                        .tabOffsetMethod = reader.stringMember(tab, "tabOffsetMethod"),
                        .tabFrontEdge    = reader.number(tab, "tabFrontEdge"),
                        .tabTrailingEdge = reader.number(tab, "tabTrailingEdge"),
                        .tabHeight       = reader.number(tab, "tabHeight"),
                        .tabLength       = reader.number(tab, "tabLength"),
                        .thickness       = reader.number(tab, "thickness")});
    }
    return tabs;
}

/// Changes: arrays [sign, line, text].
[[nodiscard]] std::vector<ScaleDialogLineChange> lineChangesOf(Reader& reader, const json& value)
{
    std::vector<ScaleDialogLineChange> changes;
    for (const json& change : value)
    {
        if (!change.is_array() || change.size() != 3)
        {
            reader.fail("a change is not [sign, line, text]");
            continue;
        }
        const std::string sign = reader.string(change[0], "a change's sign");
        if (sign != "-" && sign != "+")
        {
            reader.fail(std::format("not a change's sign: '{}'", sign));
            continue;
        }
        changes.push_back({.sign = sign.front(),
                           .line = reader.integer(change[1], "a change's line"),
                           .text = reader.string(change[2], "a change's text")});
    }
    return changes;
}

/// The steps of a case: the last one SCALE or CANCEL, no other.
void readSteps(Reader& reader, const json& value, ScaleDialogCase& c)
{
    for (const json& step : reader.array(value, "steps"))
    {
        c.steps.push_back(stepOf(reader, reader.string(step, "a step")));
    }
    for (std::size_t i = 0; i < c.steps.size(); ++i)
    {
        const bool button = c.steps[i].kind == ScaleDialogStepKind::SCALE ||
                            c.steps[i].kind == ScaleDialogStepKind::CANCEL;
        if (button != (i + 1 == c.steps.size()))
        {
            reader.fail(std::format("{}: scale or cancel is not the last step alone", c.id));
        }
    }
}

/// The dialog's members of a case: its title and window options, its walk.
void readDialog(Reader& reader, const json& value, const std::vector<std::string>& lines,
                ScaleDialogCase& c)
{
    c.title          = reader.stringMember(value, "title");
    c.modality       = reader.stringMember(value, "modality");
    c.closeOperation = reader.stringMember(value, "closeOperation");
    c.defaultButton  = reader.stringMember(value, "defaultButton");
    c.escape         = reader.stringMember(value, "escape");
    for (const json& index : reader.array(value, "walk"))
    {
        const int i = reader.integer(index, "a walk's line");
        if (i < 0 || std::cmp_greater_equal(i, lines.size()))
        {
            reader.fail(std::format("{}: no walk line {}", c.id, i));
            continue;
        }
        c.walk.push_back(lines[static_cast<std::size_t>(i)]);
    }
}

/// The states of a case, one for each step; the scope of the last one a scope.
void readStates(Reader& reader, const json& value, ScaleDialogCase& c)
{
    for (const json& state : reader.array(value, "states"))
    {
        c.states.push_back(stateOf(reader, state));
    }
    if (c.steps.empty() || c.states.size() != c.steps.size())
    {
        reader.fail(
            std::format("{}: {} states for {} steps", c.id, c.states.size(), c.steps.size()));
    }
    else if (!scaleScopeOf(c.states.back().selected))
    {
        reader.fail(std::format("{}: not a scope: '{}'", c.id, c.states.back().selected));
    }
}

[[nodiscard]] ScaleDialogCase caseOf(Reader& reader, const json& value,
                                     const std::vector<std::string>& lines)
{
    ScaleDialogCase c;
    c.id            = reader.stringMember(value, "id");
    c.kind          = reader.stringMember(value, "kind");
    c.file          = reader.stringMember(value, "file");
    c.onlySelection = reader.boolean(value, "onlySelection");
    readSteps(reader, value, c);
    for (const json& path : reader.array(value, "selection"))
    {
        c.selection.push_back(reader.path(path));
    }
    readDialog(reader, value, lines, c);
    for (const json& diameter : reader.array(value, "diameters"))
    {
        c.diameters.push_back({.path     = reader.path(reader.member(diameter, "path")),
                               .diameter = reader.number(diameter, "diameter")});
    }
    c.fixedInitialSize = reader.number(value, "fixedInitialSize");
    readStates(reader, value, c);
    for (const json& event : reader.array(value, "events"))
    {
        c.events.push_back({.type   = reader.integerMember(event, "type"),
                            .source = reader.stringMember(event, "source")});
    }
    c.undoBefore = undoStateOf(reader, reader.member(value, "undoBefore"));
    c.undoAfter  = undoStateOf(reader, reader.member(value, "undoAfter"));
    c.finsBefore = finTabsOf(reader, reader.array(value, "finsBefore"));
    c.finsAfter  = finTabsOf(reader, reader.array(value, "finsAfter"));
    c.changes    = lineChangesOf(reader, reader.array(value, "changes"));
    if (const json& undone = reader.member(value, "undone"); !undone.is_null())
    {
        c.undone = lineChangesOf(reader, reader.array(value, "undone"));
    }
    return c;
}

/// @p line without the spaces in front.
[[nodiscard]] std::string_view withoutIndentation(std::string_view line)
{
    const std::size_t start = line.find_first_not_of(' ');
    return start == std::string_view::npos ? std::string_view{} : line.substr(start);
}

/// Whether two doubles are the same, bit for bit (0.0 is not -0.0).
[[nodiscard]] bool sameDouble(double a, double b)
{
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

/// The value of an element written on one line, "<tag ...>value</tag>": the text before the
/// value, the value read as a double, the text after it; nullopt for another line.
struct ElementValue
{
    std::string_view head;
    double           value{0.0};
    std::string_view tail;
};

[[nodiscard]] std::optional<ElementValue> elementValueOf(std::string_view line)
{
    const std::size_t open  = line.find('>');
    const std::size_t close = line.find('<', open == std::string_view::npos ? 0 : open);
    if (open == std::string_view::npos || close == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::optional<double> value =
        Strings::javaParseDouble(line.substr(open + 1, close - open - 1));
    if (!value)
    {
        return std::nullopt;
    }
    return ElementValue{
        .head = line.substr(0, open + 1), .value = *value, .tail = line.substr(close)};
}

/// The changes of a list by sign and line.
using ChangeMap = std::map<std::pair<char, int>, std::string>;

[[nodiscard]] ChangeMap changeMapOf(std::span<const ScaleDialogLineChange> changes)
{
    ChangeMap map;
    for (const ScaleDialogLineChange& change : changes)
    {
        map.emplace(std::pair{change.sign, change.line}, change.text);
    }
    return map;
}

/// The text of the line @p line (from 1) of @p text without its indentation, or nullopt.
[[nodiscard]] std::optional<std::string> lineOf(std::string_view text, int line)
{
    const std::vector<std::string_view> lines = lineViewsOf(text);
    if (line < 1 || std::cmp_greater(line, lines.size()))
    {
        return std::nullopt;
    }
    return std::string{withoutIndentation(lines[static_cast<std::size_t>(line - 1)])};
}

/// Applies the difference @p difference of a case to @p ours and @p theirs (the changes by sign
/// and line): what it explains is taken out of both; a difference not found as listed is added to
/// @p report.
void applyDifference(const ScaleSaveDifference& difference, double multiplier,
                     std::string_view before, std::string_view after, ChangeMap& ours,
                     ChangeMap& theirs, std::string& report)
{
    const std::string what =
        std::format("line {} ({})", difference.line, scaleBugName(difference.bug));
    const std::pair removed{'-', difference.line};
    const std::pair added{'+', difference.line};
    if (difference.kind == ScaleDifferenceKind::SCALED)
    {
        const std::optional<std::string> was = lineOf(before, difference.line);
        if (theirs.contains(removed) || theirs.contains(added))
        {
            report += std::format("{}: OpenRocket's scale changes the line\n", what);
        }
        if (!was || ours[removed] != *was || ours[added] != difference.scaled)
        {
            report += std::format("{}: QtRocket's scale gives '{}' -> '{}', not '{}'\n", what,
                                  ours[removed], ours[added], difference.scaled);
        }
        ours.erase(removed);
        ours.erase(added);
        return;
    }
    // TAB_IN_PLACE: OpenRocket's line moved the tab; QtRocket's is the value before times the
    // multiplier.
    const std::optional<ElementValue> was =
        theirs.contains(removed) ? elementValueOf(theirs[removed]) : std::nullopt;
    const std::optional<ElementValue> java =
        theirs.contains(added) ? elementValueOf(theirs[added]) : std::nullopt;
    const std::optional<std::string>  oursLine = lineOf(after, difference.line);
    const std::optional<ElementValue> qt = oursLine ? elementValueOf(*oursLine) : std::nullopt;
    if (!was || !java || !qt)
    {
        report += std::format("{}: not a changed value in both saves\n", what);
    }
    else if (qt->head != java->head || qt->tail != java->tail ||
             std::abs(qt->value - (was->value * multiplier)) > kScaledTabTolerance ||
             std::abs(java->value - (was->value * multiplier)) <= kScaledTabTolerance)
    {
        report += std::format("{}: OpenRocket '{}' -> '{}', QtRocket '{}', not the tab in place\n",
                              what, theirs[removed], theirs[added], oursLine.value_or(""));
    }
    else if (const std::optional<std::string> ourWas = lineOf(before, difference.line);
             ourWas != theirs[removed])
    {
        report += std::format("{}: QtRocket's save before is '{}'\n", what, ourWas.value_or(""));
    }
    for (ChangeMap* map : std::array{&ours, &theirs})
    {
        map->erase(removed);
        map->erase(added);
    }
}

/// Whether the tab of @p tab is the tab of @p was scaled in place by @p multiplier: its offset and
/// its edges those of @p was times the multiplier, within kScaledTabTolerance (the values bug 67
/// changes).
[[nodiscard]] bool scaledInPlace(const ScaleDialogFinTab& tab, const ScaleDialogFinTab& was,
                                 double multiplier)
{
    const auto scaled = [multiplier](double value, double before) {
        return std::abs(value - (before * multiplier)) <= kScaledTabTolerance;
    };
    return scaled(tab.tabOffset, was.tabOffset) && scaled(tab.tabFrontEdge, was.tabFrontEdge) &&
           scaled(tab.tabTrailingEdge, was.tabTrailingEdge);
}

/// Every value of @p ours and @p theirs the same, bit for bit; with @p placeApart the offset and
/// edges are not compared.
[[nodiscard]] bool sameTab(const ScaleDialogFinTab& ours, const ScaleDialogFinTab& theirs,
                           bool placeApart)
{
    const bool place = placeApart || (sameDouble(ours.tabOffset, theirs.tabOffset) &&
                                      sameDouble(ours.tabFrontEdge, theirs.tabFrontEdge) &&
                                      sameDouble(ours.tabTrailingEdge, theirs.tabTrailingEdge));
    return place && ours.path == theirs.path && sameDouble(ours.length, theirs.length) &&
           ours.tabOffsetMethod == theirs.tabOffsetMethod &&
           sameDouble(ours.tabHeight, theirs.tabHeight) &&
           sameDouble(ours.tabLength, theirs.tabLength) &&
           sameDouble(ours.thickness, theirs.thickness);
}

[[nodiscard]] std::string tabText(const ScaleDialogFinTab& tab)
{
    return std::format("{}: length {} tab {} {} {}..{} height {} length {} thickness {}",
                       guiComponentPathText(tab.path), tab.length, tab.tabOffset,
                       tab.tabOffsetMethod, tab.tabFrontEdge, tab.tabTrailingEdge, tab.tabHeight,
                       tab.tabLength, tab.thickness);
}

}  // namespace

// ================================================================================== the file

std::filesystem::path scaleDialogPinsFile()
{
    return goldensDir() / "gui" / "scale-dialog" / "scale-dialog.json";
}

bool ScaleDialogCase::scales() const
{
    return !steps.empty() && steps.back().kind == ScaleDialogStepKind::SCALE;
}

const ScaleDialogState& ScaleDialogCase::finalState() const
{
    QTROCKET_ASSERT(!states.empty());
    return states.back();
}

ComponentScaler::Scope ScaleDialogCase::scope() const
{
    const std::optional<ComponentScaler::Scope> found = scaleScopeOf(finalState().selected);
    QTROCKET_ASSERT(found.has_value());
    return *found;
}

Result<ScaleDialogPins> parseScaleDialogPins(const nlohmann::json& document)
{
    Reader reader;
    if (reader.stringMember(document, "schema") != kScaleDialogSchema ||
        reader.integerMember(document, "schemaVersion") != kScaleDialogSchemaVersion)
    {
        reader.fail(std::format("not the schema {} version {}", kScaleDialogSchema,
                                kScaleDialogSchemaVersion));
    }
    ScaleDialogPins pins;
    pins.commit = reader.stringMember(reader.member(document, "openrocket"), "commit");
    std::vector<std::string> lines;
    for (const json& line : reader.array(document, "lines"))
    {
        lines.push_back(reader.string(line, "a walk line"));
    }
    for (const json& value : reader.array(document, "cases"))
    {
        pins.cases.push_back(caseOf(reader, value, lines));
    }
    if (!reader.failure().empty())
    {
        return fail(ErrorCode::PARSE, std::format("{}: {}", scaleDialogPinsFile().generic_string(),
                                                  reader.failure()));
    }
    return pins;
}

const Result<ScaleDialogPins>& scaleDialogPins()
{
    static const Result<ScaleDialogPins> kPins = [] -> Result<ScaleDialogPins> {
        const Result<nlohmann::json> document = loadGoldenJson(scaleDialogPinsFile());
        if (!document)
        {
            return std::unexpected(document.error());
        }
        return parseScaleDialogPins(*document);
    }();
    return kPins;
}

const ScaleDialogCase* scaleDialogCase(std::string_view id)
{
    const Result<ScaleDialogPins>& pins = scaleDialogPins();
    if (!pins)
    {
        return nullptr;
    }
    const auto found = std::ranges::find(pins->cases, id, &ScaleDialogCase::id);
    return found == pins->cases.end() ? nullptr : &*found;
}

std::optional<ComponentScaler::Scope> scaleScopeOf(std::string_view item)
{
    for (const auto& [text, scope] : kScopeItems)
    {
        if (text == item)
        {
            return scope;
        }
    }
    return std::nullopt;
}

// ========================================================================= a case's design

const MotorDatabase& scaleDialogMotors(std::string_view kind)
{
    if (kind == kTestRocketKind)
    {
        return testRocketMotors();
    }
    return bundledMotorDatabase();
}

Result<LoadedScaleDesign> loadScaleDialogDesign(const ScaleDialogCase& scaleCase)
{
    const Result<std::filesystem::path> file = guiRepositoryFile(scaleCase.file);
    if (!file)
    {
        return std::unexpected(file.error());
    }
    auto environment = std::make_unique<DesignFileEnvironment>(
        DesignFileEnvironment::Presets::EXAMPLES, scaleDialogMotors(scaleCase.kind));
    const GeneralRocketLoader loader(environment->context());
    Result<LoadedDocument>    loaded = loader.load(*file);
    if (!loaded)
    {
        return std::unexpected(loaded.error());
    }
    if (const Result<int> settled = settleAutomaticDimensions(loaded->document->getRocket());
        !settled)
    {
        return std::unexpected(settled.error());
    }
    return LoadedScaleDesign{.environment = std::move(environment), .loaded = std::move(*loaded)};
}

Result<std::vector<RocketComponent*>> scaleDialogSelection(Rocket&                rocket,
                                                           const ScaleDialogCase& scaleCase)
{
    std::vector<RocketComponent*> selection;
    for (const GuiComponentPath& path : scaleCase.selection)
    {
        const Result<const RocketComponent*> found = resolveGuiComponentPath(rocket, path);
        if (!found)
        {
            return std::unexpected(found.error());
        }
        // The path resolves to a const component of @p rocket: the caller scales it, so take it
        // from the rocket's own tree.
        const std::size_t selected = selection.size();
        for (RocketComponent& c : rocket.subtree(true))
        {
            if (&c == *found)
            {
                selection.push_back(&c);
                break;
            }
        }
        QTROCKET_ASSERT(selection.size() == selected + 1);
    }
    return selection;
}

Result<std::string> scaleDialogSave(OpenRocketDocument& document, const Preferences& preferences)
{
    StorageOptions options;
    options.setSaveSimulationData(false);
    WarningSet          warnings;
    ErrorSet            errors;
    Result<std::string> saved =
        OpenRocketSaver::save(document, options, preferences, warnings, errors);
    if (saved && !errors.empty())
    {
        return fail(ErrorCode::UNKNOWN, std::format("the save reports {} errors", errors.size()));
    }
    return saved;
}

Result<std::vector<ScaleDialogLineChange>> scaleDialogChanges(std::string_view before,
                                                              std::string_view after)
{
    const std::string                  placed = placedLineChanges(before, after);
    std::vector<ScaleDialogLineChange> changes;
    for (const std::string_view line : lineViewsOf(placed))
    {
        // "- <n>: <line>" or "+ <n>: <line>"; "<n> lines -> <m> lines" for texts too long.
        const std::size_t colon = line.find(": ");
        if (line.size() < 4 || (line[0] != '-' && line[0] != '+') || line[1] != ' ' ||
            colon == std::string_view::npos)
        {
            return fail(ErrorCode::UNKNOWN, std::format("not a placed change: '{}'", line));
        }
        int number = 0;
        for (const char digit : line.substr(2, colon - 2))
        {
            if (digit < '0' || digit > '9')
            {
                return fail(ErrorCode::UNKNOWN, std::format("not a placed change: '{}'", line));
            }
            number = (number * 10) + (digit - '0');
        }
        changes.push_back({.sign = line[0],
                           .line = number,
                           .text = std::string{withoutIndentation(line.substr(colon + 2))}});
    }
    return changes;
}

std::vector<ScaleDialogFinTab> scaleDialogFinTabs(const Rocket& rocket)
{
    std::vector<ScaleDialogFinTab> tabs;
    for (const RocketComponent& component : rocket.subtree(true))
    {
        if (const auto* fins = dynamic_cast<const FinSet*>(&component))
        {
            tabs.push_back(
                {.path            = guiComponentPathOf(*fins),
                 .length          = fins->getLength(),
                 .tabOffset       = fins->getTabOffset(),
                 .tabOffsetMethod = std::string{axialMethodName(fins->getTabOffsetMethod())},
                 .tabFrontEdge    = fins->getTabFrontEdge(),
                 .tabTrailingEdge = fins->getTabTrailingEdge(),
                 .tabHeight       = fins->getTabHeight(),
                 .tabLength       = fins->getTabLength(),
                 .thickness       = fins->getThickness()});
        }
    }
    return tabs;
}

std::vector<ScaleDialogDiameter> scaleDialogDiameters(const Rocket& rocket)
{
    std::vector<ScaleDialogDiameter> diameters;
    for (const RocketComponent& component : rocket.subtree(true))
    {
        if (const auto* symmetric = dynamic_cast<const SymmetricComponent*>(&component))
        {
            diameters.push_back({.path     = guiComponentPathOf(*symmetric),
                                 .diameter = MathUtil::max(symmetric->getForeRadius() * 2,
                                                           symmetric->getAftRadius() * 2)});
        }
    }
    return diameters;
}

// ============================================================ QtRocket's differences (67, 70, 72)

std::string_view scaleBugName(ScaleBug bug)
{
    switch (bug)
    {
        case ScaleBug::BUG_67:
            return "bug 67";
        case ScaleBug::BUG_70:
            return "bug 70";
        case ScaleBug::BUG_72:
            return "bug 72";
    }
    QTROCKET_UNREACHABLE();
}

ScaleComparison compareScaledSave(const ScaleDialogCase& scaleCase, std::string_view before,
                                  std::string_view after)
{
    ScaleComparison                                  comparison;
    const Result<std::vector<ScaleDialogLineChange>> changes = scaleDialogChanges(before, after);
    if (!changes)
    {
        comparison.report = changes.error().message + "\n";
        return comparison;
    }
    ChangeMap ours          = changeMapOf(*changes);
    ChangeMap theirs        = changeMapOf(scaleCase.changes);
    comparison.lines        = scaleCase.changes.size();
    const double multiplier = scaleCase.finalState().multiplier;
    for (const ScaleSaveDifference& difference : kScaleSaveDifferences)
    {
        if (difference.caseId == scaleCase.id)
        {
            applyDifference(difference, multiplier, before, after, ours, theirs, comparison.report);
            ++comparison.expected;
        }
    }
    for (const auto& [key, text] : theirs)
    {
        const auto found = ours.find(key);
        if (found == ours.end())
        {
            comparison.report += std::format("{} {}: OpenRocket '{}', QtRocket no change\n",
                                             key.first, key.second, text);
        }
        else if (found->second != text)
        {
            if (sameByValue(found->second, text))
            {
                ++comparison.byValue;
            }
            else
            {
                comparison.report += std::format("{} {}: OpenRocket '{}', QtRocket '{}'\n",
                                                 key.first, key.second, text, found->second);
            }
        }
    }
    for (const auto& [key, text] : ours)
    {
        if (!theirs.contains(key))
        {
            comparison.report += std::format("{} {}: QtRocket '{}', OpenRocket no change\n",
                                             key.first, key.second, text);
        }
    }
    return comparison;
}

void compareScaledFinTabs(const ScaleDialogCase&             scaleCase,
                          std::span<const ScaleDialogFinTab> before,
                          std::span<const ScaleDialogFinTab> after,
                          std::span<const GuiComponentPath> scaled, ScaleComparison& comparison)
{
    if (before.size() != scaleCase.finsBefore.size() || after.size() != scaleCase.finsAfter.size())
    {
        comparison.report +=
            std::format("{} and {} fin sets, OpenRocket {} and {}\n", before.size(), after.size(),
                        scaleCase.finsBefore.size(), scaleCase.finsAfter.size());
        return;
    }
    const double multiplier = scaleCase.finalState().multiplier;
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        const ScaleDialogFinTab& was = scaleCase.finsBefore[i];
        if (!sameTab(before[i], was, false))
        {
            comparison.report += std::format("before: QtRocket {}, OpenRocket {}\n",
                                             tabText(before[i]), tabText(was));
        }
        const ScaleDialogFinTab& java     = scaleCase.finsAfter[i];
        const ScaleDialogFinTab& ours     = after[i];
        const bool               isScaled = std::ranges::find(scaled, java.path) != scaled.end();
        const bool               moved    = isScaled && scaleCase.scales() &&
                                            !ComponentScaler::isIdentity(multiplier) &&
                                            !scaledInPlace(java, was, multiplier);
        if (moved)
        {
            ++comparison.movedTabs;
        }
        if (!sameTab(ours, java, moved) || (moved && !scaledInPlace(ours, was, multiplier)))
        {
            comparison.report += std::format("after{}: QtRocket {}, OpenRocket {}\n",
                                             moved ? " (bug 67: the tab in place)" : "",
                                             tabText(ours), tabText(java));
        }
    }
}

}  // namespace QtRocket::Test
