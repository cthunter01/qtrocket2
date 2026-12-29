#include "dialogs/print/PrintDialogPins.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Gui::Test
{

namespace
{

using Json = nlohmann::json;
using QtRocket::Test::parseSwingEntryPin;
using QtRocket::Test::requireSwingPinArray;
using QtRocket::Test::requireSwingPinMembers;
using QtRocket::Test::SwingEntryPin;
using QtRocket::Test::swingPinBool;
using QtRocket::Test::swingPinCount;
using QtRocket::Test::SwingPinFormatError;
using QtRocket::Test::swingPinInt;
using QtRocket::Test::swingPinMember;
using QtRocket::Test::swingPinOptionalMember;
using QtRocket::Test::swingPinString;

[[nodiscard]] std::string stringOf(const Json& object, std::string_view key)
{
    return swingPinString(swingPinMember(object, key), key);
}

[[nodiscard]] bool boolOf(const Json& object, std::string_view key)
{
    return swingPinBool(swingPinMember(object, key), key);
}

[[nodiscard]] int intOf(const Json& object, std::string_view key)
{
    return swingPinInt(swingPinMember(object, key), key);
}

[[nodiscard]] std::size_t countOf(const Json& object, std::string_view key)
{
    return swingPinCount(swingPinMember(object, key), key);
}

/// The elements of the array @p key of @p object, each read by @p read.
template <class Read>
[[nodiscard]] auto listOf(const Json& object, std::string_view key, Read read)
{
    const Json& value = swingPinMember(object, key);
    requireSwingPinArray(value, key);
    std::vector<decltype(read(value.at(0)))> list;
    list.reserve(value.size());
    for (const Json& element : value)
    {
        list.push_back(read(element));
    }
    return list;
}

/// The constant whose Enum.name() is @p name, found by @p fromName.
template <class FromName>
[[nodiscard]] auto constantOf(const std::string& name, std::string_view what, FromName fromName)
{
    const auto constant = fromName(name);
    if (!constant.has_value())
    {
        throw SwingPinFormatError(std::format("{}: no constant {}", what, name));
    }
    return *constant;
}

[[nodiscard]] PrintableKind kindOf(const Json& value)
{
    return constantOf(swingPinString(value, "kind"), "kind", printableKindFromName);
}

/// "staged" or "unstaged".
[[nodiscard]] bool isStaged(const Json& object, std::string_view key)
{
    const std::string shape = stringOf(object, key);
    if (shape != "staged" && shape != "unstaged")
    {
        throw SwingPinFormatError(std::format("{}: no shape {}", key, shape));
    }
    return shape == "staged";
}

[[nodiscard]] PrintDialogFixPin fixOf(const Json& value)
{
    requireSwingPinMembers(value, {"bug", "title"}, "a fix");
    return {.bug = intOf(value, "bug"), .title = stringOf(value, "title")};
}

[[nodiscard]] PrintTreeRowPin rowOf(const Json& value)
{
    requireSwingPinMembers(value, {"depth", "text", "kind", "stage", "ticked"}, "a row");
    PrintTreeRowPin row;
    row.depth        = countOf(value, "depth");
    row.text         = stringOf(value, "text");
    const Json& kind = swingPinMember(value, "kind");
    if (!kind.is_null())
    {
        row.kind = kindOf(kind);
    }
    const Json& stage = swingPinMember(value, "stage");
    if (!stage.is_null())
    {
        row.stage = swingPinInt(stage, "stage");
    }
    row.ticked = boolOf(value, "ticked");
    return row;
}

[[nodiscard]] PrintSelection selectionOf(const Json& value)
{
    requireSwingPinArray(value, "selection");
    PrintSelection selection;
    for (const Json& entry : value)
    {
        requireSwingPinMembers(entry, {"kind", "stages"}, "an entry of a selection");
        const PrintableKind kind = kindOf(swingPinMember(entry, "kind"));
        if (selection.contains(kind))
        {
            throw SwingPinFormatError(
                std::format("a selection with two entries {}", printableKindName(kind)));
        }
        selection.add(std::nullopt, kind);
        for (const int stage : listOf(entry, "stages", [](const Json& number) {
                 return swingPinInt(number, "a stage");
             }))
        {
            selection.add(stage, kind);
        }
    }
    return selection;
}

[[nodiscard]] PrintTreePin treeOf(const Json& value)
{
    requireSwingPinMembers(value, {"rows", "selection"}, "a tree");
    return {.rows      = listOf(value, "rows", rowOf),
            .selection = selectionOf(swingPinMember(value, "selection"))};
}

[[nodiscard]] PrintTreeFormsPin formsOf(const Json& value)
{
    requireSwingPinMembers(value, {"openrocket", "fixed"}, "the forms of a tree");
    return {.openrocket = treeOf(swingPinMember(value, "openrocket")),
            .fixed      = treeOf(swingPinMember(value, "fixed"))};
}

[[nodiscard]] PrintDialogStagePin stageOf(const Json& value)
{
    requireSwingPinMembers(value, {"number", "name", "class"}, "a stage");
    return {.number    = intOf(value, "number"),
            .name      = stringOf(value, "name"),
            .javaClass = stringOf(value, "class")};
}

[[nodiscard]] PrintDialogDesignPin designOf(const Json& value)
{
    requireSwingPinMembers(value, {"file", "rocket", "stageCount", "stages", "trees"}, "a design");
    PrintDialogDesignPin design;
    design.file       = stringOf(value, "file");
    design.rocketName = stringOf(value, "rocket");
    design.stageCount = countOf(value, "stageCount");
    design.stages     = listOf(value, "stages", stageOf);
    const Json& trees = swingPinMember(value, "trees");
    requireSwingPinMembers(trees, {"unstaged", "staged"}, "trees");
    design.unstaged    = formsOf(swingPinMember(trees, "unstaged"));
    const Json& staged = swingPinMember(trees, "staged");
    if (!staged.is_null())
    {
        design.staged = formsOf(staged);
    }
    return design;
}

[[nodiscard]] PrintTreeStepPin stepOf(const Json& value)
{
    requireSwingPinMembers(value, {"row", "action", "ticks", "selection", "unpainted"}, "a step");
    const std::string action = stringOf(value, "action");
    if (action != "tick" && action != "untick")
    {
        throw SwingPinFormatError(std::format("action: {}", action));
    }
    PrintTreeStepPin step;
    step.row   = countOf(value, "row");
    step.ticks = action == "tick";
    step.ticksAfter =
        listOf(value, "ticks", [](const Json& tick) { return swingPinBool(tick, "a tick"); });
    step.selection        = selectionOf(swingPinMember(value, "selection"));
    const Json* unpainted = swingPinOptionalMember(value, "unpainted");
    if (unpainted != nullptr)
    {
        step.unpainted = selectionOf(*unpainted);
    }
    return step;
}

[[nodiscard]] PrintTreeStepsPin stepsOf(const Json& value)
{
    requireSwingPinMembers(value, {"file", "shape", "steps"}, "steps");
    return {.file   = stringOf(value, "file"),
            .staged = isStaged(value, "shape"),
            .steps  = listOf(value, "steps", stepOf)};
}

[[nodiscard]] PrintDialogFactsPin factsOf(const Json& value)
{
    requireSwingPinMembers(value, {"title", "modality", "resizable", "defaultButton", "escape"},
                           "dialog");
    PrintDialogFactsPin facts;
    facts.title               = stringOf(value, "title");
    facts.modality            = stringOf(value, "modality");
    facts.resizable           = boolOf(value, "resizable");
    const Json& defaultButton = swingPinMember(value, "defaultButton");
    if (!defaultButton.is_null())
    {
        facts.defaultButton = swingPinString(defaultButton, "defaultButton");
    }
    facts.escape = boolOf(value, "escape");
    return facts;
}

[[nodiscard]] std::vector<SwingEntryPin> walkOf(const Json& value)
{
    requireSwingPinArray(value, "walk");
    std::vector<SwingEntryPin> walk;
    walk.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        walk.push_back(parseSwingEntryPin(value.at(i), i));
    }
    return walk;
}

[[nodiscard]] PrintDialogOutputPin outputOf(const Json& value)
{
    requireSwingPinMembers(value, {"openrocket", "fixed"}, "an output button");
    return {.openrocket = boolOf(value, "openrocket"), .fixed = boolOf(value, "fixed")};
}

[[nodiscard]] PrintDialogBoxPin boxOf(const Json& value)
{
    requireSwingPinMembers(value, {"enabled", "selected"}, "a check box");
    return {.enabled = boolOf(value, "enabled"), .selected = boolOf(value, "selected")};
}

[[nodiscard]] PrintDialogTreePin shownTreeOf(const Json& value)
{
    requireSwingPinMembers(value, {"rows", "highlighted"}, "the shown tree");
    return {.rows        = listOf(value, "rows", rowOf),
            .highlighted = listOf(value, "highlighted", [](const Json& row) {
                return swingPinCount(row, "a highlighted row");
            })};
}

[[nodiscard]] PrintDialogStatePin stateOf(const Json& value)
{
    requireSwingPinMembers(value,
                           {"when", "shown", "settings", "preview", "save", "updateSimulations",
                            "showByStage", "openrocket", "fixed"},
                           "a state");
    const Json& settings = swingPinMember(value, "settings");
    requireSwingPinMembers(settings, {"enabled"}, "settings");
    return {.when              = stringOf(value, "when"),
            .staged            = isStaged(value, "shown"),
            .settingsEnabled   = boolOf(settings, "enabled"),
            .preview           = outputOf(swingPinMember(value, "preview")),
            .save              = outputOf(swingPinMember(value, "save")),
            .updateSimulations = boxOf(swingPinMember(value, "updateSimulations")),
            .showByStage       = boxOf(swingPinMember(value, "showByStage")),
            .openrocket        = shownTreeOf(swingPinMember(value, "openrocket")),
            .fixed             = shownTreeOf(swingPinMember(value, "fixed"))};
}

[[nodiscard]] PrintDialogCasePin caseOf(const Json& value)
{
    requireSwingPinMembers(value, {"file", "dialog", "walk", "states"}, "a dialog");
    return {.file   = stringOf(value, "file"),
            .dialog = factsOf(swingPinMember(value, "dialog")),
            .walk   = walkOf(swingPinMember(value, "walk")),
            .states = listOf(value, "states", stateOf)};
}

/// A colour of the settings, [red, green, blue].
[[nodiscard]] Color colorOf(const Json& object, std::string_view key)
{
    const std::vector<int> rgb =
        listOf(object, key, [key](const Json& component) { return swingPinInt(component, key); });
    if (rgb.size() != 3 || std::ranges::any_of(rgb, [](int c) { return c < 0 || c > 255; }))
    {
        throw SwingPinFormatError(std::format("{}: no colour", key));
    }
    return {rgb.at(0), rgb.at(1), rgb.at(2)};
}

[[nodiscard]] PrintSettings settingsOf(const Json& value)
{
    requireSwingPinMembers(
        value, {"templateFillColor", "templateBorderColor", "paperSize", "paperOrientation"},
        "settings");
    PrintSettings settings(
        constantOf(stringOf(value, "paperSize"), "paperSize", paperSizeFromName));
    settings.setTemplateFillColor(colorOf(value, "templateFillColor"));
    settings.setTemplateBorderColor(colorOf(value, "templateBorderColor"));
    settings.setPaperOrientation(constantOf(stringOf(value, "paperOrientation"), "paperOrientation",
                                            paperOrientationFromName));
    return settings;
}

[[nodiscard]] PrintSettingsDialogPin settingsDialogOf(const Json& value)
{
    requireSwingPinMembers(value, {"dialog", "paperSizes", "orientations", "opened", "reset"},
                           "settings");
    PrintSettingsDialogPin pin;
    pin.dialog      = factsOf(swingPinMember(value, "dialog"));
    const auto name = [](const Json& item) {
        requireSwingPinMembers(item, {"name", "text"}, "an item");
        return stringOf(item, "name");
    };
    const auto text      = [](const Json& item) { return stringOf(item, "text"); };
    pin.paperSizes       = listOf(value, "paperSizes", [&name](const Json& item) {
        return constantOf(name(item), "paperSizes", paperSizeFromName);
    });
    pin.paperSizeTexts   = listOf(value, "paperSizes", text);
    pin.orientations     = listOf(value, "orientations", [&name](const Json& item) {
        return constantOf(name(item), "orientations", paperOrientationFromName);
    });
    pin.orientationTexts = listOf(value, "orientations", text);
    const Json& opened   = swingPinMember(value, "opened");
    requireSwingPinMembers(opened, {"settings", "walk"}, "opened");
    pin.opened        = settingsOf(swingPinMember(opened, "settings"));
    pin.openedWalk    = walkOf(swingPinMember(opened, "walk"));
    const Json& reset = swingPinMember(value, "reset");
    requireSwingPinMembers(reset, {"settings", "walk"}, "reset");
    pin.reset         = settingsOf(swingPinMember(reset, "settings"));
    const Json& walks = swingPinMember(reset, "walk");
    requireSwingPinMembers(walks, {"openrocket", "fixed"}, "the walks after Reset");
    pin.resetWalkOfOpenRocket = walkOf(swingPinMember(walks, "openrocket"));
    pin.resetWalkFixed        = walkOf(swingPinMember(walks, "fixed"));
    return pin;
}

/// The table @p root (SwingPinFormatError when it is none).
[[nodiscard]] PrintDialogPins pinsOf(const Json& root)
{
    requireSwingPinMembers(root,
                           {"schema", "schemaVersion", "openrocket", "generator", "fixes",
                            "designs", "steps", "dialogs", "settings"},
                           "print-dialog.json");
    if (stringOf(root, "schema") != "print-dialog" ||
        intOf(root, "schemaVersion") != kPrintDialogPinsSchemaVersion)
    {
        throw SwingPinFormatError(std::format("not a table of schema print-dialog version {}",
                                              kPrintDialogPinsSchemaVersion));
    }
    PrintDialogPins pins;
    pins.openrocketCommit = stringOf(swingPinMember(root, "openrocket"), "commit");
    pins.fixes            = listOf(root, "fixes", fixOf);
    pins.designs          = listOf(root, "designs", designOf);
    pins.steps            = listOf(root, "steps", stepsOf);
    pins.dialogs          = listOf(root, "dialogs", caseOf);
    pins.settings         = settingsDialogOf(swingPinMember(root, "settings"));
    return pins;
}

[[nodiscard]] Result<PrintDialogPins> loadPins()
{
    const Result<Json> root = QtRocket::Test::loadGoldenJson(std::filesystem::path("gui") /
                                                             "print-dialog" / "print-dialog.json");
    if (!root.has_value())
    {
        return std::unexpected(root.error());
    }
    try
    {
        return pinsOf(*root);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("print-dialog.json: {}", error.what()));
    }
}

/// Adds the rows of @p model below @p parent, which are at the depth @p depth, each with the rows
/// below it.
void collectRows(const PrintTreeModel& model, const QModelIndex& parent, std::size_t depth,
                 PrintTreeRows& tree)
{
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        const QModelIndex index = model.index(row, 0, parent);
        tree.rows.push_back(
            {.depth  = depth,
             .text   = QtStrings::toUtf8(index.data(Qt::DisplayRole).toString()),
             .kind   = model.kindOf(index),
             .stage  = model.stageOf(index),
             .ticked = index.data(Qt::CheckStateRole).toInt() == static_cast<int>(Qt::Checked)});
        tree.indexes.push_back(index);
        collectRows(model, index, depth + 1, tree);
    }
}

}  // namespace

const PrintDialogDesignPin* PrintDialogPins::design(std::string_view file) const
{
    const auto found = std::ranges::find(designs, file, &PrintDialogDesignPin::file);
    return found == designs.end() ? nullptr : &*found;
}

const PrintDialogCasePin* PrintDialogPins::dialog(std::string_view file) const
{
    const auto found = std::ranges::find(dialogs, file, &PrintDialogCasePin::file);
    return found == dialogs.end() ? nullptr : &*found;
}

const Result<PrintDialogPins>& printDialogPins()
{
    static const Result<PrintDialogPins> kPins = loadPins();
    return kPins;
}

const PrintDialogPins* printDialogPinsOrFail()
{
    const Result<PrintDialogPins>& loaded = printDialogPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return nullptr;
    }
    return &*loaded;
}

PrintTreeRows printTreeRowsOf(const PrintTreeModel& model)
{
    PrintTreeRows tree;
    collectRows(model, {}, 0, tree);
    return tree;
}

std::string printTreeRowLine(const PrintTreeRowPin& row)
{
    std::string line(row.depth * 2, ' ');
    line += std::format("[{}] {}", row.ticked ? 'x' : ' ', row.text);
    if (row.kind.has_value())
    {
        line += std::format(" ({})", printableKindName(*row.kind));
    }
    if (row.stage.has_value())
    {
        line += std::format(" of stage {}", *row.stage);
    }
    return line;
}

std::vector<std::string> printTreeRowLines(const std::vector<PrintTreeRowPin>& rows)
{
    std::vector<std::string> lines;
    lines.reserve(rows.size());
    std::ranges::transform(rows, std::back_inserter(lines), printTreeRowLine);
    return lines;
}

std::vector<std::string> printSelectionLines(const PrintSelection& selection)
{
    std::vector<std::string> lines;
    for (const PrintSelection::Entry& entry : selection.entries())
    {
        std::string line(printableKindName(entry.kind));
        line += entry.stages.empty() ? "" : " of";
        for (const int stage : entry.stages)
        {
            line += std::format(" {}", stage);
        }
        lines.push_back(line);
    }
    return lines;
}

std::string printSettingsLine(const PrintSettings& settings)
{
    const Color& fill   = settings.getTemplateFillColor();
    const Color& border = settings.getTemplateBorderColor();
    return std::format("fill {},{},{},{} border {},{},{},{} {} {}", fill.red(), fill.green(),
                       fill.blue(), fill.alpha(), border.red(), border.green(), border.blue(),
                       border.alpha(), paperSizeName(settings.getPaperSize()),
                       paperOrientationName(settings.getPaperOrientation()));
}

}  // namespace QtRocket::Gui::Test
