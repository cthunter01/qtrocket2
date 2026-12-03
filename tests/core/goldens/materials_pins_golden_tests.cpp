// The materials pins (goldens/MaterialsPins.h): the reader against small documents, and the
// committed table of OpenRocket's Materials preference page against QtRocket's core: the built-in
// materials in the page's order, the texts of the cells in the default units, the row sorter's
// orders from the cells (JavaCollator on the texts, Value::compareTo on the densities, ties in
// model order) and its sort keys from the header clicks, the buttons' rules, OpenRocket bug 77's
// wrong colours, and the store's strings of the scenarios' user materials. The GUI's tests compare
// what the GUI does in the scenarios: the custom material dialog, the material combo boxes' actions
// and binding, and the page itself (tests/gui/dialogs/custom_material_dialog_golden_tests.cpp and
// material_edit_panel_golden_tests.cpp, configdialog/material_combo_actions_golden_tests.cpp,
// binding/MaterialBindingTests.cpp); the preferences dialog's Cancel and Reset scenarios
// (preferences-cancel, preferences-reset) come with the dialog's Materials tab (run 3).

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/JavaCollator.h"
#include "goldens/MaterialsPins.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Test
{
namespace
{

/// The OpenRocket commit of the goldens (tests/data/goldens/manifest.json).
constexpr std::string_view kOpenRocketCommit = "5f164fd0e05d6e188857b0185601293b7a6e9eaf";

/// The JDK row sorter's maximum number of sort keys (DefaultRowSorter.maxSortKeys).
constexpr std::size_t kMaxSortKeys = 3;

/// The page's Density column (MaterialEditPanel.java:91).
constexpr std::size_t kDensityColumn = 2;

/// The committed table, or null after reporting why it cannot be read.
[[nodiscard]] const MaterialsPins* committedPins()
{
    const Result<MaterialsPins>& pins = materialsPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The table @p id of the committed pins, or null after reporting that there is none.
[[nodiscard]] const MaterialTablePin* committedTable(std::string_view id)
{
    const MaterialsPins* pins = committedPins();
    if (pins == nullptr)
    {
        return nullptr;
    }
    const MaterialTablePin* table = pins->table(id);
    if (table == nullptr)
    {
        ADD_FAILURE() << "no table " << id;
    }
    return table;
}

/// The texts QtRocket's core gives the six cells of @p material's row (MaterialEditPanel.java:
/// 72-168): the name, the type's display name, the density in the default unit of the type's
/// group, the shear modulus of a bulk material with one in GPa (else nothing), the group's display
/// name and the scope.
[[nodiscard]] std::vector<std::string> coreCellTexts(const MaterialPin& material)
{
    std::vector<std::string> texts;
    texts.push_back(material.name);
    texts.emplace_back(displayName(material.type));
    texts.push_back(unitGroup(unitGroupId(material.type)).toStringUnit(material.density));
    std::string shear;
    if (material.type == Material::Type::BULK && material.shear > 0)
    {
        const Unit* gpa = unitGroup(UnitGroupId::SHEAR_MODULUS).getUnit("GPa");
        shear = gpa == nullptr ? std::string("(no GPa)") : gpa->toStringUnit(material.shear);
    }
    texts.push_back(shear);
    texts.emplace_back(displayName(material.group));
    texts.emplace_back(material.documentMaterial.value_or(false) ? "Document" : "Application");
    return texts;
}

/// Whether two pinned materials are the same, flags included.
[[nodiscard]] bool sameMaterial(const MaterialPin& pinned, const Material& core)
{
    return pinned.type == core.getType() && pinned.name == core.getName() &&
           pinned.density == core.getDensity() && pinned.shear == core.getInPlaneShearModulus() &&
           pinned.group == core.getGroup() && pinned.userDefined == core.isUserDefined() &&
           pinned.documentMaterial.value_or(false) == core.isDocumentMaterial();
}

/// The page's row snapshot of an application and a document storage (MaterialEditPanel.java:
/// 392-401): the application's bulk materials, the document's, then surface and line alike.
[[nodiscard]] std::vector<Material> pageRows(const MaterialStorage& application,
                                             const MaterialStorage& document)
{
    std::vector<Material> rows;
    for (const Material::Type type :
         {Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE})
    {
        for (const MaterialStorage* storage : {&application, &document})
        {
            for (const Material& material : storage->database(type))
            {
                rows.push_back(material);
            }
        }
    }
    return rows;
}

/// Compares @p table's rows with the core's snapshot of the built-in materials and the table's
/// setup.
void expectRowsAreTheCoresSnapshot(const MaterialTablePin& table)
{
    MaterialStorage application;
    addBuiltinMaterials(application);
    for (const MaterialPin& material : table.setupApplication)
    {
        EXPECT_TRUE(application.addMaterial(material.material())) << material.name;
    }
    MaterialStorage document;
    for (const MaterialPin& material : table.setupDocument)
    {
        EXPECT_TRUE(document.addMaterial(material.material())) << material.name;
    }
    const std::vector<Material> rows = pageRows(application, document);
    ASSERT_EQ(rows.size(), table.rows.size()) << table.id;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        EXPECT_TRUE(sameMaterial(table.rows[i].material, rows[i]))
            << table.id << " row " << i << ": OpenRocket " << table.rows[i].material.name
            << ", QtRocket " << rows[i].toString();
    }
}

/// The row sorter's keys after @p clicks (DefaultRowSorter.toggleSortOrder: a column that is the
/// first key toggles, any other becomes the first key, ascending; at most three keys).
[[nodiscard]] std::vector<MaterialSortKeyPin> sortKeysAfter(const std::vector<std::size_t>& clicks)
{
    std::vector<MaterialSortKeyPin> keys;
    for (const std::size_t column : clicks)
    {
        if (!keys.empty() && keys.front().column == column)
        {
            keys.front().ascending = !keys.front().ascending;
            continue;
        }
        std::erase_if(keys,
                      [column](const MaterialSortKeyPin& key) { return key.column == column; });
        keys.insert(keys.begin(), MaterialSortKeyPin{.column = column, .ascending = true});
        if (keys.size() > kMaxSortKeys)
        {
            keys.resize(kMaxSortKeys);
        }
    }
    return keys;
}

/// Compares two rows of @p table by @p column as the row sorter does: a Value column by
/// Value::compareTo of the densities in their default units, any other by the collator on the
/// texts.
[[nodiscard]] int compareCells(const MaterialTablePin& table, std::size_t column, std::size_t a,
                               std::size_t b)
{
    if (table.columnClasses[column] == "Value")
    {
        const MaterialPin& left  = table.rows[a].material;
        const MaterialPin& right = table.rows[b].material;
        const Value        leftValue(left.density, unitGroup(unitGroupId(left.type)));
        const Value        rightValue(right.density, unitGroup(unitGroupId(right.type)));
        return leftValue.compareTo(rightValue);
    }
    return JavaCollator::compare(table.rows[a].texts[column], table.rows[b].texts[column]);
}

/// The view's model rows for @p keys: a stable sort of the model rows (ties keep model order, as
/// DefaultRowSorter compares the model indices last).
[[nodiscard]] std::vector<std::size_t> sortedOrder(const MaterialTablePin&                table,
                                                   const std::vector<MaterialSortKeyPin>& keys)
{
    std::vector<std::size_t> order(table.rows.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::ranges::stable_sort(order, [&table, &keys](std::size_t a, std::size_t b) {
        for (const MaterialSortKeyPin& key : keys)
        {
            const int c = compareCells(table, key.column, a, b);
            if (c != 0)
            {
                return key.ascending ? c < 0 : c > 0;
            }
        }
        return false;
    });
    return order;
}

/// The view rows OpenRocket's renderer draws in the wrong colour for @p order: it reads the
/// material of the view row's index as if it were a model row (bug 77).
[[nodiscard]] std::vector<std::size_t> wrongColours(const MaterialTablePin&         table,
                                                    const std::vector<std::size_t>& order)
{
    std::vector<std::size_t> wrong;
    for (std::size_t view = 0; view < order.size(); ++view)
    {
        const bool drawnGrey = !table.rows[view].material.userDefined;
        if (drawnGrey == table.rows[order[view]].material.userDefined)
        {
            wrong.push_back(view);
        }
    }
    return wrong;
}

/// Every state of a scenario with its name.
[[nodiscard]] std::vector<std::pair<std::string, const MaterialsStatePin*>> statesOf(
    const MaterialScenarioPin& scenario)
{
    std::vector<std::pair<std::string, const MaterialsStatePin*>> states{
        {"before", &scenario.before}, {"openRocket", &scenario.openRocket}};
    for (const auto& [name, state] :
         {std::pair{"qtRocket", &scenario.qtRocket}, std::pair{"afterUndo", &scenario.afterUndo},
          std::pair{"beforeCancel", &scenario.beforeCancel},
          std::pair{"reopened", &scenario.reopened}})
    {
        if (state->has_value())
        {
            states.emplace_back(name, &**state);
        }
    }
    return states;
}

/// The stored strings of a state's application user materials, sorted.
[[nodiscard]] std::vector<std::string> storableStrings(const MaterialsStatePin& state)
{
    std::vector<std::string> strings;
    for (const MaterialPin& material : state.application)
    {
        if (material.userDefined && !material.documentMaterial.value_or(false))
        {
            strings.push_back(material.material().toStorableString());
        }
    }
    std::ranges::sort(strings);
    return strings;
}

/// The values of a state's userMaterials node, sorted.
[[nodiscard]] std::vector<std::string> storedValues(const MaterialsStatePin& state)
{
    std::vector<std::string> values;
    for (const std::string& entry : state.preferences)
    {
        const std::size_t equals = entry.find('=');
        values.push_back(equals == std::string::npos ? entry : entry.substr(equals + 1));
    }
    std::ranges::sort(values);
    return values;
}

// ------------------------------------------------------------------------------ the reader

constexpr std::string_view kSmallDocument = R"({
 "schema": "materials", "schemaVersion": 1, "generator": "test",
 "openrocket": {"commit": "abc"},
 "tables": [{
  "id": "t", "description": "a table",
  "setup": {"application": [], "documentMaterials": []},
  "columns": ["Material"], "columnClasses": ["Object"],
  "rows": [{"material": {"type": "BULK", "name": "Balsa", "density": 170.0, "shear": 2.3e8,
            "group": "Woods", "userDefined": false, "documentMaterial": false},
            "texts": ["Balsa"], "grey": true}],
  "states": {"none": {"new": true, "edit": false, "delete": false, "revertAll": false},
             "rows": [{"new": true, "edit": true, "delete": false, "revertAll": false}],
             "multiple": {"selected": [0], "acting": 0,
                          "buttons": {"new": true, "edit": true, "delete": false, "revertAll": false}}},
  "sorts": [{"clicks": [0], "keys": [[0, "DESCENDING"]], "order": [0], "wrongColour": []}]}],
 "dialogs": [{"dialog": {"id": "d", "from": "New", "shown": {
   "title": "Custom material", "modality": "APPLICATION_MODAL", "heading": "<html><b>Add:",
   "name": "", "typeCombo": "Bulk", "typeItems": ["Bulk", "Surface", "Line"],
   "density": {"value": 0.0, "text": "0", "unit": "g/cm3", "minimum": 0.0, "maximum": "Infinity"},
   "shear": {"value": 0.0, "text": "0", "unit": "GPa", "minimum": 1.0, "maximum": "Infinity"},
   "group": "Custom", "add": true, "defaultButton": "OK", "okEnabled": true}},
  "entries": [{"id": "d/label:x", "kind": "LABEL", "text": "x"}]}],
 "scenarios": [{"id": "s", "description": "a scenario", "setup": {"designs": ["A"], "page": "A"},
  "before": {"application": [], "missingBuiltins": [], "preferences": [], "designs": [
    {"name": "A", "components": [{"name": "Tube", "class": "BodyTube", "materials": {"Material":
      {"type": "BULK", "name": "Cardboard", "density": 680.0, "shear": 4e8,
       "group": "PaperProducts", "userDefined": false}}}],
     "documentMaterials": [], "saved": true, "undoAvailable": false}]},
  "steps": [{"action": "Delete", "target": "X", "dialogs": [{"dialog": "message", "title": "T",
    "messageType": "WARNING", "message": "m", "template": "k", "lines": ["a<br>"],
    "buttons": ["OK"], "pressed": "OK"}]}],
  "openRocket": {"application": [], "missingBuiltins": [], "preferences": [], "designs": []},
  "bugs": [85], "rules": ["bug 85: r"],
  "qtRocket": {"application": [], "missingBuiltins": ["BULK Aluminum"], "preferences": [],
               "designs": []}}]
})";

TEST(MaterialsPinsGolden, ReadsASmallDocument)
{
    const Result<MaterialsPins> pins = parseMaterialsPinsText(kSmallDocument);
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    EXPECT_EQ(pins->schemaVersion, kMaterialsPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, "abc");
    ASSERT_NE(pins->table("t"), nullptr);
    const MaterialTablePin& table = *pins->table("t");
    ASSERT_EQ(table.rows.size(), 1U);
    EXPECT_EQ(table.rows[0].material.group, MaterialGroup::WOODS);
    EXPECT_EQ(table.rows[0].material.documentMaterial, std::optional<bool>(false));
    EXPECT_TRUE(table.rowSelected[0].editEnabled);
    ASSERT_EQ(table.sorts.size(), 1U);
    EXPECT_FALSE(table.sorts[0].keys[0].ascending);
    ASSERT_NE(pins->dialog("d"), nullptr);
    EXPECT_EQ(pins->dialog("d")->shown.shear.minimum, 1.0);
    EXPECT_NE(pins->dialog("d")->find("d/label:x"), nullptr);
    ASSERT_NE(pins->scenario("s"), nullptr);
    const MaterialScenarioPin& scenario = *pins->scenario("s");
    ASSERT_NE(scenario.before.design("A"), nullptr);
    ASSERT_NE(scenario.before.design("A")->component("Tube"), nullptr);
    const MaterialPin* tube = scenario.before.design("A")->component("Tube")->material("Material");
    ASSERT_NE(tube, nullptr);
    EXPECT_FALSE(tube->documentMaterial.has_value());
    ASSERT_EQ(scenario.steps.size(), 1U);
    EXPECT_EQ(scenario.steps[0].dialogs[0].kind, MaterialStepDialogPin::Kind::MESSAGE);
    EXPECT_EQ(scenario.steps[0].dialogs[0].message.lines, std::vector<std::string>{"a<br>"});
    EXPECT_EQ(scenario.bugs, std::vector<int>{85});
    EXPECT_EQ(scenario.expected().missingBuiltins, std::vector<std::string>{"BULK Aluminum"});
}

/// @p document with the first occurrence of @p from replaced by @p to.
[[nodiscard]] std::string replaced(std::string_view document, std::string_view from,
                                   std::string_view to)
{
    std::string       text(document);
    const std::size_t at = text.find(from);
    if (at == std::string::npos)
    {
        ADD_FAILURE() << "no " << from << " in the document";
        return text;
    }
    text.replace(at, from.size(), to);
    return text;
}

TEST(MaterialsPinsGolden, RefusesWhatTheTableMustNotHold)
{
    const std::vector<std::pair<std::string_view, std::string_view>> edits{
        {R"("schema": "materials")", R"("schema": "other")"},
        {R"("schemaVersion": 1)", R"("schemaVersion": 2)"},
        {R"("generator": "test",)", R"("generator": "test", "extra": 1,)"},
        {R"("type": "BULK")", R"("type": "PLASMA")"},
        {R"("group": "Woods")", R"("group": "Cheese")"},
        {R"("texts": ["Balsa"])", R"("texts": [])"},
        {R"("order": [0])", R"("order": [1])"},
        {R"("keys": [[0, "DESCENDING"]])", R"("keys": [[0, "SIDEWAYS"]])"},
        {R"("bugs": [85])", R"("bugs": [55])"},
        {R"("bugs": [85], "rules": ["bug 85: r"],)", ""},
        {R"("id": "s")", R"("id": "t")"},
        {R"("typeCombo": "Bulk",)", ""},
        {R"("pressed": "OK")", R"("pressed": "OK", "colour": 1)"},
        {R"("entries": [{"id": "d/label:x", )", R"("entries": [{)"},
    };
    for (const auto& [from, to] : edits)
    {
        const Result<MaterialsPins> pins =
            parseMaterialsPinsText(replaced(kSmallDocument, from, to));
        ASSERT_FALSE(pins.has_value()) << from << " -> " << to;
        EXPECT_EQ(pins.error().code, ErrorCode::PARSE) << from;
    }
    EXPECT_FALSE(parseMaterialsPinsText("{").has_value());
}

// ------------------------------------------------------------------------------ the checks

/// The ids of the committed tables and dialogs, in order.
[[nodiscard]] std::vector<std::string> tableIds(const MaterialsPins& pins)
{
    std::vector<std::string> ids;
    ids.reserve(pins.tables.size());
    for (const MaterialTablePin& table : pins.tables)
    {
        ids.push_back(table.id);
    }
    return ids;
}

[[nodiscard]] std::vector<std::string> dialogIds(const MaterialsPins& pins)
{
    std::vector<std::string> ids;
    ids.reserve(pins.dialogs.size());
    for (const CustomMaterialDialogPin& dialog : pins.dialogs)
    {
        ids.push_back(dialog.id);
    }
    return ids;
}

/// The bugs the scenarios hold QtRocket's results of.
[[nodiscard]] std::set<int> scenarioBugs(const MaterialsPins& pins)
{
    std::set<int> bugs;
    for (const MaterialScenarioPin& scenario : pins.scenarios)
    {
        bugs.insert(scenario.bugs.begin(), scenario.bugs.end());
    }
    return bugs;
}

/// Every scenario with a bug has a rule for it and QtRocket's result, and no other has one.
void expectScenarioBugsHaveRules(const MaterialsPins& pins)
{
    for (const MaterialScenarioPin& scenario : pins.scenarios)
    {
        EXPECT_EQ(scenario.bugs.size(), scenario.rules.size()) << scenario.id;
        EXPECT_EQ(scenario.qtRocket.has_value(), !scenario.bugs.empty()) << scenario.id;
    }
}

void expectDialogsHaveWalks(const MaterialsPins& pins)
{
    for (const CustomMaterialDialogPin& dialog : pins.dialogs)
    {
        EXPECT_FALSE(dialog.entries.empty()) << dialog.id;
    }
}

/// The rows' texts of @p table are the core's (coreCellTexts()).
void expectTableTexts(const MaterialTablePin& table)
{
    EXPECT_EQ(table.columns, (std::vector<std::string>{"Material", "Type", "Density",
                                                       "Shear Modulus (G)", "Group", "Scope"}));
    for (std::size_t i = 0; i < table.rows.size(); ++i)
    {
        EXPECT_EQ(table.rows[i].texts, coreCellTexts(table.rows[i].material))
            << table.id << " row " << i;
    }
}

/// The page's user rows of a scenario's state show the core's texts.
void expectPageTexts(const std::string& where, const MaterialsStatePin& state)
{
    if (!state.page.has_value())
    {
        return;
    }
    for (const MaterialPageRowPin& row : state.page->userRows)
    {
        EXPECT_EQ(row.texts, coreCellTexts(row.material)) << where << " row " << row.model;
    }
}

void expectScenarioTexts(const MaterialScenarioPin& scenario)
{
    for (const auto& [name, state] : statesOf(scenario))
    {
        expectPageTexts(scenario.id + " " + name, *state);
    }
}

void expectRowsGreyUnlessUserDefined(const MaterialTablePin& table)
{
    for (std::size_t i = 0; i < table.rows.size(); ++i)
    {
        EXPECT_EQ(table.rows[i].grey, !table.rows[i].material.userDefined)
            << table.id << " row " << i;
    }
}

/// Whether any row of @p table is of a user-defined material (Revert all's rule,
/// MaterialEditPanel.java:506-539).
[[nodiscard]] bool anyUserDefined(const MaterialTablePin& table)
{
    return std::ranges::any_of(
        table.rows, [](const MaterialTableRowPin& row) { return row.material.userDefined; });
}

/// The buttons with each row selected: Edit always, Delete for a user-defined material.
void expectSingleSelectionButtons(const MaterialTablePin& table)
{
    ASSERT_EQ(table.rowSelected.size(), table.rows.size()) << table.id;
    const bool revertAll = anyUserDefined(table);
    for (std::size_t i = 0; i < table.rows.size(); ++i)
    {
        EXPECT_EQ(table.rowSelected[i],
                  (MaterialPageButtonsPin{.addEnabled       = true,
                                          .editEnabled      = true,
                                          .deleteEnabled    = table.rows[i].material.userDefined,
                                          .revertAllEnabled = revertAll}))
            << table.id << " row " << i;
    }
}

/// Two rows selected: the lowest acts (JTable.getSelectedRow()).
void expectMultipleSelectionButtons(const MaterialTablePin& table)
{
    ASSERT_FALSE(table.multipleSelected.empty()) << table.id;
    EXPECT_EQ(table.multipleActing, std::ranges::min(table.multipleSelected)) << table.id;
    ASSERT_LT(table.multipleActing, table.rowSelected.size()) << table.id;
    EXPECT_EQ(table.multipleButtons, table.rowSelected[table.multipleActing]) << table.id;
}

void expectTableButtons(const MaterialTablePin& table)
{
    EXPECT_EQ(table.noSelection,
              (MaterialPageButtonsPin{.addEnabled       = true,
                                      .editEnabled      = false,
                                      .deleteEnabled    = false,
                                      .revertAllEnabled = anyUserDefined(table)}))
        << table.id;
    expectSingleSelectionButtons(table);
    expectMultipleSelectionButtons(table);
}

void expectSortKeys(const MaterialTablePin& table)
{
    EXPECT_FALSE(table.sorts.empty()) << table.id;
    for (const MaterialSortPin& sort : table.sorts)
    {
        EXPECT_EQ(sort.keys, sortKeysAfter(sort.clicks)) << table.id;
    }
}

void expectSortOrders(const MaterialTablePin& table)
{
    ASSERT_EQ(table.columnClasses[kDensityColumn], "Value") << table.id;
    for (const MaterialSortPin& sort : table.sorts)
    {
        EXPECT_EQ(sort.order, sortedOrder(table, sort.keys))
            << table.id << " after " << sort.clicks.size() << " clicks";
    }
}

/// Checks @p table's wrong colours; whether any sort has one.
[[nodiscard]] bool expectWrongColours(const MaterialTablePin& table)
{
    bool any = false;
    for (const MaterialSortPin& sort : table.sorts)
    {
        EXPECT_EQ(sort.wrongColour, wrongColours(table, sort.order)) << table.id;
        any = any || !sort.wrongColour.empty();
    }
    return any;
}

/// Every stored value of @p state is a material's storable string, as the core writes it.
void expectStoredValuesRoundTrip(const std::string& where, const MaterialsStatePin& state)
{
    for (const std::string& value : storedValues(state))
    {
        const Result<Material> material = Material::fromStorableString(value, true);
        ASSERT_TRUE(material.has_value()) << where << " " << value;
        EXPECT_EQ(material->toStorableString(), value) << where;
    }
}

/// The scenario's states store their application user materials (but where OpenRocket's store
/// and databases part: bugs 82, 83, Cancel imports an old snapshot, Reset clears the store but
/// not the databases).
void expectScenarioStore(const MaterialScenarioPin& scenario)
{
    const std::set<std::pair<std::string, std::string>> parted{{"preferences-cancel", "openRocket"},
                                                               {"preferences-reset", "openRocket"}};
    for (const auto& [name, state] : statesOf(scenario))
    {
        expectStoredValuesRoundTrip(scenario.id + " " + name, *state);
        if (!parted.contains({scenario.id, name}))
        {
            EXPECT_EQ(storedValues(*state), storableStrings(*state)) << scenario.id << " " << name;
        }
    }
}

/// What every custom material dialog shows.
void expectDialogBasics(const CustomMaterialDialogPin& dialog)
{
    // OpenRocket bug 79: the shear modulus field's minimum is 1 Pa (QtRocket's is 0).
    EXPECT_EQ(dialog.shown.shear.minimum, 1.0) << dialog.id;
    EXPECT_EQ(dialog.shown.density.minimum, 0.0) << dialog.id;
    EXPECT_EQ(dialog.shown.title, "Custom material") << dialog.id;
    EXPECT_EQ(dialog.shown.modality, "APPLICATION_MODAL") << dialog.id;
    // The dialog of a material shows its type as a label, the others a combo of three types.
    const bool fromMaterial = dialog.id.starts_with("page-edit") || dialog.id.starts_with("combo");
    EXPECT_EQ(dialog.shown.typeLabel.has_value(), fromMaterial) << dialog.id;
}

// ------------------------------------------------------------------------------ the committed
// table

TEST(MaterialsPinsGolden, CommittedTableHoldsTheFamilysParts)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->openrocketCommit, kOpenRocketCommit);
    EXPECT_EQ(tableIds(*pins), (std::vector<std::string>{"new", "document-materials"}));
    EXPECT_EQ(dialogIds(*pins),
              (std::vector<std::string>{"page-new", "page-new-surface", "page-new-line",
                                        "page-edit-builtin", "page-edit-application",
                                        "page-edit-document", "combo-bulk", "combo-surface",
                                        "combo-line"}));
    expectDialogsHaveWalks(*pins);
    // Every bug of the materials but 77 (the tables' wrong colours) has a scenario with
    // QtRocket's result.
    EXPECT_EQ(scenarioBugs(*pins), (std::set<int>{73, 74, 75, 76, 78, 79, 80, 81, 82, 83, 84, 85}));
    expectScenarioBugsHaveRules(*pins);
}

TEST(MaterialsPinsGolden, NewDesignsRowsAreTheBuiltinMaterialsInThePagesOrder)
{
    const MaterialTablePin* table = committedTable("new");
    ASSERT_NE(table, nullptr);
    EXPECT_TRUE(table->setupApplication.empty());
    EXPECT_TRUE(table->setupDocument.empty());
    expectRowsAreTheCoresSnapshot(*table);
}

TEST(MaterialsPinsGolden, DocumentMaterialsRowsAreTheCoresSnapshot)
{
    const MaterialTablePin* table = committedTable("document-materials");
    ASSERT_NE(table, nullptr);
    EXPECT_FALSE(table->setupApplication.empty());
    EXPECT_FALSE(table->setupDocument.empty());
    expectRowsAreTheCoresSnapshot(*table);
}

TEST(MaterialsPinsGolden, CellTextsAreTheCoresTexts)
{
    const DefaultUnitsGuard units;
    const MaterialsPins*    pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->tables, expectTableTexts);
    // The page's rows of the scenarios' user and document materials.
    std::ranges::for_each(pins->scenarios, expectScenarioTexts);
}

TEST(MaterialsPinsGolden, RowsAreGreyUnlessUserDefined)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->tables, expectRowsGreyUnlessUserDefined);
}

TEST(MaterialsPinsGolden, ButtonStatesFollowTheirRules)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->tables, expectTableButtons);
}

TEST(MaterialsPinsGolden, SortKeysFollowTheHeaderClicks)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->tables, expectSortKeys);
}

TEST(MaterialsPinsGolden, SortOrdersFollowTheCollatorAndTheValues)
{
    const DefaultUnitsGuard units;
    const MaterialsPins*    pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->tables, expectSortOrders);
}

TEST(MaterialsPinsGolden, WrongColoursAreTheViewRowsOfOpenRocketBug77)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    const MaterialTablePin* fresh     = pins->table("new");
    const MaterialTablePin* materials = pins->table("document-materials");
    ASSERT_NE(fresh, nullptr);
    ASSERT_NE(materials, nullptr);
    // The new design's rows are all built-in: no wrong colour; the other table shows the bug.
    EXPECT_FALSE(expectWrongColours(*fresh));
    EXPECT_TRUE(expectWrongColours(*materials));
}

TEST(MaterialsPinsGolden, StoredUserMaterialsAreTheirStorableStrings)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->scenarios, expectScenarioStore);
}

TEST(MaterialsPinsGolden, DialogsShowTheirMaterials)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    std::ranges::for_each(pins->dialogs, expectDialogBasics);
    const CustomMaterialDialogPin* birch = pins->dialog("page-edit-builtin");
    ASSERT_NE(birch, nullptr);
    EXPECT_EQ(birch->shown.name, "Birch");
    EXPECT_EQ(birch->shown.note,
              std::optional<std::string>("The built-in materials cannot be modified."));
    EXPECT_EQ(birch->shown.density.value, 670.0);
    const CustomMaterialDialogPin* fresh = pins->dialog("page-new");
    ASSERT_NE(fresh, nullptr);
    EXPECT_EQ(fresh->shown.typeItems, (std::vector<std::string>{"Bulk", "Surface", "Line"}));
    EXPECT_EQ(fresh->shown.add, std::optional<bool>(true));
}

/// Whether every design of @p state is saved.
[[nodiscard]] bool allDesignsSaved(const MaterialsStatePin& state)
{
    return std::ranges::all_of(state.designs, &MaterialDesignStatePin::saved);
}

/// Whether @p scenario pins OpenRocket bug 85 for one page action on saved designs: its steps are
/// all of one action, its designs saved before, OpenRocket's not all saved after and QtRocket's
/// all saved.
[[nodiscard]] bool pinsBug85(const MaterialScenarioPin& scenario)
{
    if (std::ranges::find(scenario.bugs, 85) == scenario.bugs.end() || scenario.steps.empty() ||
        !scenario.qtRocket.has_value())
    {
        return false;
    }
    const std::string& action = scenario.steps.front().action;
    for (const MaterialStepPin& step : scenario.steps)
    {
        if (step.action != action)
        {
            return false;
        }
    }
    const MaterialsStatePin& fixed = scenario.expected();
    return allDesignsSaved(scenario.before) && !allDesignsSaved(scenario.openRocket) &&
           allDesignsSaved(fixed);
}

/// The page actions of the scenarios that pin bug 85 (pinsBug85()).
[[nodiscard]] std::set<std::string> bug85Actions(const MaterialsPins& pins)
{
    std::set<std::string> actions;
    for (const MaterialScenarioPin& scenario : pins.scenarios)
    {
        if (pinsBug85(scenario))
        {
            actions.insert(scenario.steps.front().action);
        }
    }
    return actions;
}

// OpenRocket bug 85: every action of the page marks the current design modified
// (MaterialEditPanel.java:381-385, a MASS_CHANGE). The table pins QtRocket's fix for each of
// them, New, Edit, Delete and Revert all, on a saved design that only the application's materials
// change: OpenRocket's is no longer saved, QtRocket's is.
TEST(MaterialsPinsGolden, Bug85IsPinnedForEveryPageAction)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(bug85Actions(*pins), (std::set<std::string>{"Delete", "Edit", "New", "Revert all"}));
    // Revert all answered No changes nothing, and OpenRocket fires no change: the design stays
    // saved in both.
    const MaterialScenarioPin* no = pins->scenario("revert-all-no");
    ASSERT_NE(no, nullptr);
    EXPECT_TRUE(allDesignsSaved(no->before));
    EXPECT_TRUE(allDesignsSaved(no->openRocket));
    EXPECT_FALSE(no->qtRocket.has_value());
}

/// The saved state and the undo of the one design of @p state: "saved=<true|false>
/// undo=<available|none>" (a failure and "" for another number of designs).
[[nodiscard]] std::string savedAndUndo(const MaterialsStatePin& state)
{
    if (state.designs.size() != 1)
    {
        ADD_FAILURE() << state.designs.size() << " designs";
        return {};
    }
    const MaterialDesignStatePin& design = state.designs.front();
    return std::string("saved=") + (design.saved ? "true" : "false") +
           " undo=" + (design.undoAvailable ? "available" : "none");
}

// OpenRocket bug 85 for the Delete the page refuses (a document material in use, bug 84's escaped
// message): it changes nothing of the design, so QtRocket's design opened from its file stays as
// it was (saved, nothing to undo), where OpenRocket's MASS_CHANGE leaves it modified with a step
// to undo. Regenerated in Milestone 5's run 3 (before, the scenario held bug 84 alone and
// OpenRocket's design state, and the GUI test corrected it).
TEST(MaterialsPinsGolden, ARefusedDeleteLeavesTheDesignAsItWas)
{
    const MaterialsPins* pins = committedPins();
    ASSERT_NE(pins, nullptr);
    const MaterialScenarioPin* refused = pins->scenario("delete-document-material-in-use");
    ASSERT_NE(refused, nullptr);
    EXPECT_EQ(refused->bugs, (std::vector<int>{84, 85}));
    EXPECT_EQ(savedAndUndo(refused->before), "saved=true undo=none");
    EXPECT_EQ(savedAndUndo(refused->openRocket), "saved=false undo=available");
    EXPECT_EQ(savedAndUndo(refused->expected()), "saved=true undo=none");
    EXPECT_EQ(refused->qtRocketDialogs.size(), 1U);
}

}  // namespace
}  // namespace QtRocket::Test
