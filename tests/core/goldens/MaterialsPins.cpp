#include "goldens/MaterialsPins.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

/// The bugs a scenario may name: the materials' of plan 12.4.
constexpr int kFirstMaterialBug = 73;
constexpr int kLastMaterialBug  = 85;

[[nodiscard]] Material::Type typeOf(const Json& value, std::string_view what)
{
    const std::string                   name = swingPinString(value, what);
    const std::optional<Material::Type> type = materialTypeFromString(name);
    if (!type.has_value())
    {
        throw SwingPinFormatError(std::format("{}: no material type {}", what, name));
    }
    return *type;
}

[[nodiscard]] MaterialGroup groupOf(const Json& value, std::string_view what)
{
    const std::string                  name  = swingPinString(value, what);
    const std::optional<MaterialGroup> group = materialGroupFromDatabaseString(name);
    if (!group.has_value())
    {
        throw SwingPinFormatError(std::format("{}: no material group {}", what, name));
    }
    return *group;
}

[[nodiscard]] std::optional<std::string> optionalString(const Json& object, std::string_view key,
                                                        std::string_view what)
{
    const Json* value = swingPinOptionalMember(object, key);
    return value == nullptr ? std::nullopt : std::optional(swingPinString(*value, what));
}

[[nodiscard]] std::optional<bool> optionalBool(const Json& object, std::string_view key,
                                               std::string_view what)
{
    const Json* value = swingPinOptionalMember(object, key);
    return value == nullptr ? std::nullopt : std::optional(swingPinBool(*value, what));
}

[[nodiscard]] std::vector<std::size_t> countsOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<std::size_t> counts;
    counts.reserve(value.size());
    for (const Json& element : value)
    {
        counts.push_back(swingPinCount(element, what));
    }
    return counts;
}

[[nodiscard]] MaterialPin materialOf(const Json& value)
{
    requireSwingPinMembers(
        value, {"type", "name", "density", "shear", "group", "userDefined", "documentMaterial"},
        "a material");
    MaterialPin material;
    material.type             = typeOf(swingPinMember(value, "type"), "a material's type");
    material.name             = swingPinString(swingPinMember(value, "name"), "a material's name");
    material.density          = swingPinNumber(swingPinMember(value, "density"), "a density");
    material.shear            = swingPinNumber(swingPinMember(value, "shear"), "a shear modulus");
    material.group            = groupOf(swingPinMember(value, "group"), "a material's group");
    material.userDefined      = swingPinBool(swingPinMember(value, "userDefined"), "userDefined");
    material.documentMaterial = optionalBool(value, "documentMaterial", "documentMaterial");
    return material;
}

[[nodiscard]] std::vector<MaterialPin> materialsOf(const Json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<MaterialPin> materials;
    materials.reserve(value.size());
    for (const Json& element : value)
    {
        materials.push_back(materialOf(element));
    }
    return materials;
}

[[nodiscard]] MaterialPageButtonsPin buttonsOf(const Json& value)
{
    requireSwingPinMembers(value, {"new", "edit", "delete", "revertAll"}, "the buttons");
    MaterialPageButtonsPin buttons;
    buttons.addEnabled       = swingPinBool(swingPinMember(value, "new"), "New");
    buttons.editEnabled      = swingPinBool(swingPinMember(value, "edit"), "Edit");
    buttons.deleteEnabled    = swingPinBool(swingPinMember(value, "delete"), "Delete");
    buttons.revertAllEnabled = swingPinBool(swingPinMember(value, "revertAll"), "Revert all");
    return buttons;
}

[[nodiscard]] std::vector<MaterialSortKeyPin> sortKeysOf(const Json& value, std::size_t columns)
{
    requireSwingPinArray(value, "the sort keys");
    std::vector<MaterialSortKeyPin> keys;
    for (const Json& key : value)
    {
        requireSwingPinArray(key, "a sort key", 2);
        MaterialSortKeyPin sortKey;
        sortKey.column = swingPinCount(key[0], "a sort key's column");
        if (sortKey.column >= columns)
        {
            throw SwingPinFormatError(std::format("a sort key's column {}", sortKey.column));
        }
        const std::string order = swingPinString(key[1], "a sort key's order");
        if (order != "ASCENDING" && order != "DESCENDING")
        {
            throw SwingPinFormatError(std::format("a sort key's order {}", order));
        }
        sortKey.ascending = order == "ASCENDING";
        keys.push_back(sortKey);
    }
    return keys;
}

[[nodiscard]] MaterialSortPin sortOf(const Json& value, std::size_t rows, std::size_t columns)
{
    requireSwingPinMembers(value, {"clicks", "keys", "order", "wrongColour"}, "a sort");
    MaterialSortPin sort;
    sort.clicks      = countsOf(swingPinMember(value, "clicks"), "the clicks");
    sort.keys        = sortKeysOf(swingPinMember(value, "keys"), columns);
    sort.order       = countsOf(swingPinMember(value, "order"), "the order");
    sort.wrongColour = countsOf(swingPinMember(value, "wrongColour"), "the wrong colours");
    std::vector<std::size_t> sorted = sort.order;
    std::ranges::sort(sorted);
    for (std::size_t i = 0; i < sorted.size(); ++i)
    {
        if (sorted[i] != i)
        {
            throw SwingPinFormatError("a sort's order is no permutation of the rows");
        }
    }
    if (sorted.size() != rows)
    {
        throw SwingPinFormatError("a sort's order is no permutation of the rows");
    }
    return sort;
}

[[nodiscard]] MaterialTablePin tableOf(const Json& value)
{
    requireSwingPinMembers(
        value,
        {"id", "description", "setup", "columns", "columnClasses", "rows", "states", "sorts"},
        "a table");
    MaterialTablePin table;
    table.id          = swingPinString(swingPinMember(value, "id"), "a table's id");
    table.description = swingPinString(swingPinMember(value, "description"), "a description");
    const Json& setup = swingPinMember(value, "setup");
    requireSwingPinMembers(setup, {"application", "documentMaterials"}, "a table's setup");
    table.setupApplication = materialsOf(swingPinMember(setup, "application"), "the setup");
    table.setupDocument    = materialsOf(swingPinMember(setup, "documentMaterials"), "the setup");
    table.columns          = swingPinStrings(swingPinMember(value, "columns"), "the columns");
    table.columnClasses =
        swingPinStrings(swingPinMember(value, "columnClasses"), "the column classes");
    if (table.columnClasses.size() != table.columns.size())
    {
        throw SwingPinFormatError(std::format("{}: a class for each column", table.id));
    }
    const Json& rows = swingPinMember(value, "rows");
    requireSwingPinArray(rows, "the rows");
    for (const Json& row : rows)
    {
        requireSwingPinMembers(row, {"material", "texts", "grey"}, "a row");
        MaterialTableRowPin pin;
        pin.material = materialOf(swingPinMember(row, "material"));
        pin.texts    = swingPinStrings(swingPinMember(row, "texts"), "a row's texts");
        if (pin.texts.size() != table.columns.size())
        {
            throw SwingPinFormatError(std::format("{}: a text for each column", table.id));
        }
        pin.grey = swingPinBool(swingPinMember(row, "grey"), "grey");
        table.rows.push_back(std::move(pin));
    }
    const Json& states = swingPinMember(value, "states");
    requireSwingPinMembers(states, {"none", "rows", "multiple"}, "the states");
    table.noSelection    = buttonsOf(swingPinMember(states, "none"));
    const Json& selected = swingPinMember(states, "rows");
    requireSwingPinArray(selected, "the rows' states", table.rows.size());
    for (const Json& buttons : selected)
    {
        table.rowSelected.push_back(buttonsOf(buttons));
    }
    const Json& multiple = swingPinMember(states, "multiple");
    requireSwingPinMembers(multiple, {"selected", "acting", "buttons"}, "the multiple selection");
    table.multipleSelected = countsOf(swingPinMember(multiple, "selected"), "the selected rows");
    table.multipleActing   = swingPinCount(swingPinMember(multiple, "acting"), "the acting row");
    table.multipleButtons  = buttonsOf(swingPinMember(multiple, "buttons"));
    const Json& sorts      = swingPinMember(value, "sorts");
    requireSwingPinArray(sorts, "the sorts");
    for (const Json& sort : sorts)
    {
        table.sorts.push_back(sortOf(sort, table.rows.size(), table.columns.size()));
    }
    return table;
}

[[nodiscard]] CustomMaterialSpinnerPin spinnerOf(const Json& value)
{
    requireSwingPinMembers(value, {"value", "text", "unit", "minimum", "maximum"}, "a spinner");
    CustomMaterialSpinnerPin spinner;
    spinner.value   = swingPinNumber(swingPinMember(value, "value"), "a spinner's value");
    spinner.text    = swingPinString(swingPinMember(value, "text"), "a spinner's text");
    spinner.unit    = swingPinString(swingPinMember(value, "unit"), "a spinner's unit");
    spinner.minimum = swingPinNumber(swingPinMember(value, "minimum"), "a spinner's minimum");
    spinner.maximum = swingPinNumber(swingPinMember(value, "maximum"), "a spinner's maximum");
    return spinner;
}

[[nodiscard]] CustomMaterialDialogStatePin dialogStateOf(const Json& value)
{
    requireSwingPinMembers(
        value,
        {"title", "modality", "heading", "note", "name", "typeCombo", "typeItems", "typeLabel",
         "density", "shear", "group", "add", "defaultButton", "okEnabled"},
        "a custom material dialog");
    CustomMaterialDialogStatePin state;
    state.title     = swingPinString(swingPinMember(value, "title"), "a dialog's title");
    state.modality  = swingPinString(swingPinMember(value, "modality"), "a modality");
    state.heading   = swingPinString(swingPinMember(value, "heading"), "a heading");
    state.note      = optionalString(value, "note", "a note");
    state.name      = swingPinString(swingPinMember(value, "name"), "a name");
    state.typeCombo = optionalString(value, "typeCombo", "the type combo");
    if (const Json* items = swingPinOptionalMember(value, "typeItems"); items != nullptr)
    {
        state.typeItems = swingPinStrings(*items, "the type items");
    }
    state.typeLabel = optionalString(value, "typeLabel", "the type label");
    if (state.typeCombo.has_value() == state.typeLabel.has_value())
    {
        throw SwingPinFormatError("a dialog with both or neither of a type combo and label");
    }
    state.density       = spinnerOf(swingPinMember(value, "density"));
    state.shear         = spinnerOf(swingPinMember(value, "shear"));
    state.group         = swingPinString(swingPinMember(value, "group"), "a group");
    state.add           = optionalBool(value, "add", "the Add box");
    state.defaultButton = optionalString(value, "defaultButton", "the default button");
    state.okEnabled     = swingPinBool(swingPinMember(value, "okEnabled"), "OK's state");
    return state;
}

[[nodiscard]] CustomMaterialDialogPin dialogOf(const Json& value)
{
    requireSwingPinMembers(value, {"dialog", "entries"}, "a dialog");
    const Json& head = swingPinMember(value, "dialog");
    requireSwingPinMembers(head, {"id", "from", "shown"}, "a dialog's head");
    CustomMaterialDialogPin dialog;
    dialog.id        = swingPinString(swingPinMember(head, "id"), "a dialog's id");
    dialog.from      = swingPinString(swingPinMember(head, "from"), "a dialog's entry point");
    dialog.shown     = dialogStateOf(swingPinMember(head, "shown"));
    const Json& walk = swingPinMember(value, "entries");
    requireSwingPinArray(walk, "a dialog's entries");
    for (const Json& entry : walk)
    {
        try
        {
            dialog.entries.push_back(parseSwingEntryPin(entry, dialog.entries.size()));
        }
        catch (const SwingPinFormatError& error)
        {
            throw SwingPinFormatError(
                std::format("{}, entry {}: {}", dialog.id, dialog.entries.size(), error.what()));
        }
        if (dialog.entries.back().id.empty())
        {
            throw SwingPinFormatError(
                std::format("{}, entry {}: no id", dialog.id, dialog.entries.size() - 1));
        }
    }
    return dialog;
}

[[nodiscard]] CustomMaterialAnswerPin answerOf(const Json& value)
{
    requireSwingPinMembers(value, {"name", "type", "density", "shear", "group", "add", "button"},
                           "an answer");
    CustomMaterialAnswerPin answer;
    answer.name = optionalString(value, "name", "an answer's name");
    if (const Json* type = swingPinOptionalMember(value, "type"); type != nullptr)
    {
        answer.type = typeOf(*type, "an answer's type");
    }
    if (const Json* density = swingPinOptionalMember(value, "density"); density != nullptr)
    {
        answer.density = swingPinNumber(*density, "an answer's density");
    }
    if (const Json* shear = swingPinOptionalMember(value, "shear"); shear != nullptr)
    {
        answer.shear = swingPinNumber(*shear, "an answer's shear modulus");
    }
    if (const Json* group = swingPinOptionalMember(value, "group"); group != nullptr)
    {
        answer.group = groupOf(*group, "an answer's group");
    }
    answer.add    = optionalBool(value, "add", "an answer's Add box");
    answer.button = swingPinString(swingPinMember(value, "button"), "an answer's button");
    if (answer.button != "OK" && answer.button != "Cancel")
    {
        throw SwingPinFormatError(std::format("an answer's button {}", answer.button));
    }
    return answer;
}

[[nodiscard]] MaterialMessagePin messageOf(const Json& value)
{
    requireSwingPinMembers(
        value,
        {"dialog", "title", "messageType", "message", "template", "lines", "buttons", "pressed"},
        "a message");
    MaterialMessagePin message;
    message.title       = swingPinString(swingPinMember(value, "title"), "a message's title");
    message.messageType = swingPinString(swingPinMember(value, "messageType"), "a message type");
    message.message     = swingPinString(swingPinMember(value, "message"), "a message");
    message.templateKey = optionalString(value, "template", "a message's template");
    if (const Json* lines = swingPinOptionalMember(value, "lines"); lines != nullptr)
    {
        message.lines = swingPinStrings(*lines, "a message's lines");
    }
    message.buttons = swingPinStrings(swingPinMember(value, "buttons"), "a message's buttons");
    message.pressed = swingPinString(swingPinMember(value, "pressed"), "the button pressed");
    return message;
}

[[nodiscard]] MaterialStepDialogPin stepDialogOf(const Json& value)
{
    const std::string     kind = swingPinString(swingPinMember(value, "dialog"), "a dialog's kind");
    MaterialStepDialogPin dialog;
    if (kind == "message")
    {
        dialog.kind    = MaterialStepDialogPin::Kind::MESSAGE;
        dialog.message = messageOf(value);
    }
    else if (kind == "custom-material")
    {
        requireSwingPinMembers(value, {"dialog", "shown", "given", "filled"},
                               "a custom material dialog's step");
        dialog.kind   = MaterialStepDialogPin::Kind::CUSTOM_MATERIAL;
        dialog.shown  = dialogStateOf(swingPinMember(value, "shown"));
        dialog.given  = answerOf(swingPinMember(value, "given"));
        dialog.filled = dialogStateOf(swingPinMember(value, "filled"));
    }
    else
    {
        throw SwingPinFormatError(std::format("no dialog kind {}", kind));
    }
    return dialog;
}

[[nodiscard]] MaterialStepPin stepOf(const Json& value)
{
    requireSwingPinMembers(value, {"action", "target", "dialogs"}, "a step");
    MaterialStepPin step;
    step.action         = swingPinString(swingPinMember(value, "action"), "a step's action");
    step.target         = optionalString(value, "target", "a step's target");
    const Json& dialogs = swingPinMember(value, "dialogs");
    requireSwingPinArray(dialogs, "a step's dialogs");
    for (const Json& dialog : dialogs)
    {
        step.dialogs.push_back(stepDialogOf(dialog));
    }
    return step;
}

[[nodiscard]] MaterialDesignStatePin designOf(const Json& value)
{
    requireSwingPinMembers(value,
                           {"name", "file", "components", "documentMaterials", "saved",
                            "undoAvailable", "undoDescription"},
                           "a design");
    MaterialDesignStatePin design;
    design.name            = swingPinString(swingPinMember(value, "name"), "a design's name");
    design.file            = optionalString(value, "file", "a design's file");
    const Json& components = swingPinMember(value, "components");
    requireSwingPinArray(components, "a design's components");
    for (const Json& component : components)
    {
        requireSwingPinMembers(component, {"name", "class", "materials"}, "a component");
        MaterialComponentPin pin;
        pin.name      = swingPinString(swingPinMember(component, "name"), "a component's name");
        pin.className = swingPinString(swingPinMember(component, "class"), "a component's class");
        const Json& materials = swingPinMember(component, "materials");
        requireSwingPinMembers(materials, {"Material", "LineMaterial", "FilletMaterial"},
                               "a component's materials");
        for (const auto& [slot, material] : materials.items())
        {
            pin.materials.emplace(slot, materialOf(material));
        }
        design.components.push_back(std::move(pin));
    }
    design.documentMaterials =
        materialsOf(swingPinMember(value, "documentMaterials"), "a design's materials");
    design.saved           = swingPinBool(swingPinMember(value, "saved"), "saved");
    design.undoAvailable   = swingPinBool(swingPinMember(value, "undoAvailable"), "undo");
    design.undoDescription = optionalString(value, "undoDescription", "an undo description");
    return design;
}

[[nodiscard]] MaterialPageStatePin pageOf(const Json& value)
{
    requireSwingPinMembers(value, {"rowCount", "userRows", "buttons", "selection"}, "a page");
    MaterialPageStatePin page;
    page.rowCount    = swingPinCount(swingPinMember(value, "rowCount"), "the row count");
    const Json& rows = swingPinMember(value, "userRows");
    requireSwingPinArray(rows, "the page's user rows");
    for (const Json& row : rows)
    {
        requireSwingPinMembers(row, {"model", "material", "texts"}, "a page's row");
        MaterialPageRowPin pin;
        pin.model    = swingPinCount(swingPinMember(row, "model"), "a row's model index");
        pin.material = materialOf(swingPinMember(row, "material"));
        pin.texts    = swingPinStrings(swingPinMember(row, "texts"), "a row's texts");
        if (pin.model >= page.rowCount)
        {
            throw SwingPinFormatError(std::format("a page's row {} out of range", pin.model));
        }
        page.userRows.push_back(std::move(pin));
    }
    page.buttons   = buttonsOf(swingPinMember(value, "buttons"));
    page.selection = swingPinBool(swingPinMember(value, "selection"), "the selection");
    return page;
}

[[nodiscard]] MaterialsStatePin stateOf(const Json& value)
{
    requireSwingPinMembers(
        value, {"application", "missingBuiltins", "preferences", "designs", "page"}, "a state");
    MaterialsStatePin state;
    state.application = materialsOf(swingPinMember(value, "application"), "the application");
    state.missingBuiltins =
        swingPinStrings(swingPinMember(value, "missingBuiltins"), "the missing built-ins");
    state.preferences   = swingPinStrings(swingPinMember(value, "preferences"), "the store");
    const Json& designs = swingPinMember(value, "designs");
    requireSwingPinArray(designs, "the designs");
    for (const Json& design : designs)
    {
        state.designs.push_back(designOf(design));
    }
    if (const Json* page = swingPinOptionalMember(value, "page"); page != nullptr)
    {
        state.page = pageOf(*page);
    }
    return state;
}

[[nodiscard]] MaterialSortAfterPin sortAfterOf(const Json& value)
{
    requireSwingPinMembers(value, {"keys", "order", "selectedRow"}, "the sort after");
    MaterialSortAfterPin sort;
    sort.keys        = sortKeysOf(swingPinMember(value, "keys"), 6);
    sort.order       = countsOf(swingPinMember(value, "order"), "the order");
    sort.selectedRow = swingPinInt(swingPinMember(value, "selectedRow"), "the selected row");
    return sort;
}

void readScenarioExtras(const Json& value, MaterialScenarioPin& scenario)
{
    if (const Json* undo = swingPinOptionalMember(value, "afterUndo"); undo != nullptr)
    {
        scenario.afterUndo = stateOf(*undo);
    }
    if (const Json* cancel = swingPinOptionalMember(value, "beforeCancel"); cancel != nullptr)
    {
        scenario.beforeCancel = stateOf(*cancel);
    }
    if (const Json* reopened = swingPinOptionalMember(value, "reopened"); reopened != nullptr)
    {
        requireSwingPinMembers(*reopened, {"warnings", "state"}, "the reopened design");
        scenario.reopenedWarnings =
            swingPinStrings(swingPinMember(*reopened, "warnings"), "the warnings");
        scenario.reopened = stateOf(swingPinMember(*reopened, "state"));
    }
    if (const Json* dialogs = swingPinOptionalMember(value, "qtRocketDialogs"); dialogs != nullptr)
    {
        requireSwingPinArray(*dialogs, "QtRocket's dialogs");
        for (const Json& dialog : *dialogs)
        {
            scenario.qtRocketDialogs.push_back(messageOf(dialog));
        }
    }
    if (const Json* dialog = swingPinOptionalMember(value, "qtRocketDialog"); dialog != nullptr)
    {
        requireSwingPinMembers(*dialog, {"name", "okEnabled"}, "QtRocket's dialog");
        scenario.qtRocketDialogName = swingPinString(swingPinMember(*dialog, "name"), "a name");
        scenario.qtRocketDialogOkEnabled =
            swingPinBool(swingPinMember(*dialog, "okEnabled"), "OK's state");
    }
    if (const Json* sort = swingPinOptionalMember(value, "sortAfter"); sort != nullptr)
    {
        scenario.sortAfter = sortAfterOf(*sort);
    }
}

[[nodiscard]] MaterialScenarioPin scenarioOf(const Json& value)
{
    requireSwingPinMembers(
        value,
        {"id", "description", "setup", "before", "steps", "openRocket", "bugs", "rules", "qtRocket",
         "afterUndo", "beforeCancel", "reopened", "qtRocketDialogs", "qtRocketDialog", "sortAfter"},
        "a scenario");
    MaterialScenarioPin scenario;
    scenario.id          = swingPinString(swingPinMember(value, "id"), "a scenario's id");
    scenario.description = swingPinString(swingPinMember(value, "description"), "a description");
    const Json& setup    = swingPinMember(value, "setup");
    requireSwingPinMembers(setup, {"designs", "page"}, "a scenario's setup");
    scenario.designs  = swingPinStrings(swingPinMember(setup, "designs"), "the designs");
    scenario.page     = optionalString(setup, "page", "the page's design");
    scenario.before   = stateOf(swingPinMember(value, "before"));
    const Json& steps = swingPinMember(value, "steps");
    requireSwingPinArray(steps, "the steps");
    for (const Json& step : steps)
    {
        scenario.steps.push_back(stepOf(step));
    }
    scenario.openRocket = stateOf(swingPinMember(value, "openRocket"));
    if (const Json* bugs = swingPinOptionalMember(value, "bugs"); bugs != nullptr)
    {
        requireSwingPinArray(*bugs, "the bugs");
        for (const Json& bug : *bugs)
        {
            const int number = swingPinInt(bug, "a bug");
            if (number < kFirstMaterialBug || number > kLastMaterialBug)
            {
                throw SwingPinFormatError(
                    std::format("{}: bug {} is not one of 73-85", scenario.id, number));
            }
            scenario.bugs.push_back(number);
        }
        scenario.rules    = swingPinStrings(swingPinMember(value, "rules"), "the rules");
        scenario.qtRocket = stateOf(swingPinMember(value, "qtRocket"));
    }
    else if (swingPinOptionalMember(value, "qtRocket") != nullptr)
    {
        throw SwingPinFormatError(std::format("{}: a QtRocket result without a bug", scenario.id));
    }
    readScenarioExtras(value, scenario);
    return scenario;
}

[[nodiscard]] MaterialsPins pinsOf(const Json& document)
{
    requireSwingPinMembers(
        document,
        {"schema", "schemaVersion", "generator", "openrocket", "tables", "dialogs", "scenarios"},
        "materials.json");
    if (swingPinString(swingPinMember(document, "schema"), "the schema") != "materials")
    {
        throw SwingPinFormatError("not the schema \"materials\"");
    }
    MaterialsPins pins;
    pins.schemaVersion =
        swingPinInt(swingPinMember(document, "schemaVersion"), "the schema version");
    if (pins.schemaVersion != kMaterialsPinsSchemaVersion)
    {
        throw SwingPinFormatError(std::format("schema version {}, not {}", pins.schemaVersion,
                                              kMaterialsPinsSchemaVersion));
    }
    pins.openrocketCommit = swingPinString(
        swingPinMember(swingPinMember(document, "openrocket"), "commit"), "the commit");
    std::set<std::string, std::less<>> ids;
    const auto                         unique = [&ids](const std::string& id) {
        if (!ids.insert(id).second)
        {
            throw SwingPinFormatError(std::format("the id {} twice", id));
        }
    };
    const Json& tables = swingPinMember(document, "tables");
    requireSwingPinArray(tables, "the tables");
    for (const Json& table : tables)
    {
        pins.tables.push_back(tableOf(table));
        unique(pins.tables.back().id);
    }
    const Json& dialogs = swingPinMember(document, "dialogs");
    requireSwingPinArray(dialogs, "the dialogs");
    for (const Json& dialog : dialogs)
    {
        pins.dialogs.push_back(dialogOf(dialog));
        unique(pins.dialogs.back().id);
    }
    const Json& scenarios = swingPinMember(document, "scenarios");
    requireSwingPinArray(scenarios, "the scenarios");
    for (const Json& scenario : scenarios)
    {
        pins.scenarios.push_back(scenarioOf(scenario));
        unique(pins.scenarios.back().id);
    }
    return pins;
}

/// tests/data/goldens/gui/materials/materials.json, read and interpreted.
[[nodiscard]] Result<MaterialsPins> loadMaterialsPins()
{
    const Result<Json> document =
        loadGoldenJson(std::filesystem::path("gui") / "materials" / "materials.json");
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseMaterialsPins(*document);
}

template <typename T>
[[nodiscard]] const T* findById(const std::vector<T>& elements, std::string_view id)
{
    const auto found = std::ranges::find(elements, id, &T::id);
    return found == elements.end() ? nullptr : &*found;
}

}  // namespace

Material MaterialPin::material() const
{
    return {type, name, density, shear, group, userDefined, documentMaterial.value_or(false)};
}

const SwingEntryPin* CustomMaterialDialogPin::find(std::string_view entryId) const
{
    return findById(entries, entryId);
}

const MaterialPin* MaterialComponentPin::material(std::string_view slot) const
{
    const auto found = materials.find(slot);
    return found == materials.end() ? nullptr : &found->second;
}

const MaterialComponentPin* MaterialDesignStatePin::component(std::string_view componentName) const
{
    const auto found = std::ranges::find(components, componentName, &MaterialComponentPin::name);
    return found == components.end() ? nullptr : &*found;
}

const MaterialDesignStatePin* MaterialsStatePin::design(std::string_view designName) const
{
    const auto found = std::ranges::find(designs, designName, &MaterialDesignStatePin::name);
    return found == designs.end() ? nullptr : &*found;
}

const MaterialsStatePin& MaterialScenarioPin::expected() const
{
    return qtRocket.has_value() ? *qtRocket : openRocket;
}

const MaterialTablePin* MaterialsPins::table(std::string_view id) const
{
    return findById(tables, id);
}

const CustomMaterialDialogPin* MaterialsPins::dialog(std::string_view id) const
{
    return findById(dialogs, id);
}

const MaterialScenarioPin* MaterialsPins::scenario(std::string_view id) const
{
    return findById(scenarios, id);
}

Result<MaterialsPins> parseMaterialsPins(const nlohmann::json& document)
{
    try
    {
        return pinsOf(document);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("materials.json: {}", error.what()));
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, std::format("materials.json: {}", error.what()));
    }
}

Result<MaterialsPins> parseMaterialsPinsText(std::string_view text)
{
    const Result<Json> document = parseGoldenJson(text);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    return parseMaterialsPins(*document);
}

const Result<MaterialsPins>& materialsPins()
{
    static const Result<MaterialsPins> kPins = loadMaterialsPins();
    return kPins;
}

}  // namespace QtRocket::Test
