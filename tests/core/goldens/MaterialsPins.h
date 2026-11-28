#pragma once

// The materials pins: OpenRocket's Materials preference page (MaterialEditPanel) and its custom
// material dialog (CustomMaterialDialog), which the gui-pins family "materials"
// (tools/openrocket-gui-pins/materials, MaterialsProbe; README.md, "materials") writes into
// tests/data/goldens/gui/materials/materials.json from real, unshown BasicFrames under xvfb.
// Test-only, Qt-free: QtRocket_test_support, for the custom material dialog (Milestone 5, run 2,
// part M1), the material combo boxes' entries (M2), the Materials page and its table model (M3) and
// the preferences dialog's Cancel and Reset (run 3, I1).
//
// The table holds:
// - "tables": the page's table over two designs ("new": a new design, the 82 built-in materials;
//   "document-materials": three document materials and five application user materials added):
//   every row in the page's snapshot order (the application's bulk materials, the document's, then
//   surface and line alike) with the texts its renderer shows, the enabled states of New, Edit,
//   Delete and Revert all with no selection, with each row selected alone and with two rows
//   selected (the lowest acts), and a sequence of header clicks with the row sorter's sort keys and
//   the view's model rows after each (JDK TableRowSorter: a click puts its column first, ascending,
//   or toggles it when it is first; at most three keys; ties in model order), with the view rows
//   OpenRocket's renderer draws in the wrong colour (bug 77, which QtRocket fixes: a row is grey
//   when its own material is not user-defined);
// - "dialogs": the custom material dialog as each of its entry points opens it (the page's New, the
//   type combo's Surface and Line, Edit of a built-in, an application user and a document material,
//   and a material combo box's "Add custom material" for a bulk, a surface and a line material):
//   what it shows (CustomMaterialDialogStatePin) and its walk (SwingEntryPin, each with an id: the
//   dialog's, then "/<kind>:<label>" as the design-tab family gives them);
// - "scenarios": the page's actions (New, Edit, Delete, Revert all), a combo box's Add custom
//   material and the preferences dialog's Cancel and Reset, each from a fresh application (the
//   built-in materials only, no stored user material, no window but the scenario's): the state
//   before, the steps with the dialogs they show and how they were answered, and OpenRocket's state
//   after. Where one of OpenRocket's bugs 73-85 changes the result, "qtRocket" holds the result of
//   QtRocket's fix, computed in the probe by the rule "rules" states for each bug.
//
// A component's material is compared by value (Material::operator== and whether it is
// user-defined): OpenRocket's documentMaterial flag of a component's material follows the
// instance it shares with a database, which QtRocket's values do not share, so the pins leave it
// out there (MaterialPin::documentMaterial is nullopt); the databases' materials carry it. Texts
// are those of the default units (DefaultUnitsGuard): densities in g/cm³, g/m² and g/m, shear
// moduli in GPa. The in-use messages list designs in an order of OpenRocket's that changes from run
// to run (a HashMap keyed by documents): their lines are sorted (MaterialMessagePin::lines), and so
// is the message's list; compare QtRocket's lines as a set.

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{

/// The schema version of the materials pins (gen_materials_pins.py's SCHEMA_VERSION).
inline constexpr int kMaterialsPinsSchemaVersion = 1;

/// A material as the table records it.
struct MaterialPin
{
    Material::Type type{Material::Type::BULK};
    std::string    name;
    /// kg/m³, kg/m² or kg/m by type.
    double density{};
    /// The in-plane shear modulus, Pa.
    double        shear{};
    MaterialGroup group{MaterialGroup::CUSTOM};
    bool          userDefined{};
    /// A database's material: whether it is a document material. nullopt for a component's
    /// material (the header's comment).
    std::optional<bool> documentMaterial;

    /// The core's material of these fields (not a document material when the flag is unset).
    [[nodiscard]] Material material() const;
};

/// The enabled states of the page's New, Edit, Delete and Revert all.
struct MaterialPageButtonsPin
{
    bool addEnabled{};
    bool editEnabled{};
    bool deleteEnabled{};
    bool revertAllEnabled{};

    [[nodiscard]] bool operator==(const MaterialPageButtonsPin&) const = default;
};

/// A row of the page's table: its material, the texts of its six cells, whether OpenRocket's
/// renderer draws it grey (unsorted: grey exactly when the material is not user-defined).
struct MaterialTableRowPin
{
    MaterialPin              material;
    std::vector<std::string> texts;
    bool                     grey{};
};

/// A sort key of the table's row sorter.
struct MaterialSortKeyPin
{
    std::size_t column{};
    bool        ascending{true};

    [[nodiscard]] bool operator==(const MaterialSortKeyPin&) const = default;
};

/// The table after a sequence of header clicks.
struct MaterialSortPin
{
    /// The columns clicked so far, in order.
    std::vector<std::size_t> clicks;
    /// The row sorter's sort keys after them, the first the primary one.
    std::vector<MaterialSortKeyPin> keys;
    /// The model row of each view row.
    std::vector<std::size_t> order;
    /// The view rows OpenRocket's renderer draws in the wrong colour (bug 77).
    std::vector<std::size_t> wrongColour;
};

/// The page's table over one design.
struct MaterialTablePin
{
    std::string id;
    std::string description;
    /// The application user materials and the document materials the probe added (in order).
    std::vector<MaterialPin> setupApplication;
    std::vector<MaterialPin> setupDocument;
    std::vector<std::string> columns;
    /// The classes OpenRocket's model gives the columns ("Object", "Value"): the row sorter
    /// compares a "Value" column by Value.compareTo, any other by Collator.getInstance() on the
    /// text (JavaCollator).
    std::vector<std::string>         columnClasses;
    std::vector<MaterialTableRowPin> rows;
    MaterialPageButtonsPin           noSelection;
    /// The buttons with each row selected alone (by model row: the table is unsorted).
    std::vector<MaterialPageButtonsPin> rowSelected;
    /// Two rows selected (view rows 1 and 3): the one the buttons act on, their states.
    std::vector<std::size_t>     multipleSelected;
    std::size_t                  multipleActing{};
    MaterialPageButtonsPin       multipleButtons;
    std::vector<MaterialSortPin> sorts;
};

/// A spinner of the custom material dialog: its model value (SI), text, unit and bounds.
struct CustomMaterialSpinnerPin
{
    double      value{};
    std::string text;
    std::string unit;
    double      minimum{};
    double      maximum{};
};

/// What the custom material dialog shows.
struct CustomMaterialDialogStatePin
{
    std::string title;
    /// "APPLICATION_MODAL".
    std::string modality;
    /// The bold "<html><b>title:" label.
    std::string heading;
    /// The note below it (Edit of a built-in material).
    std::optional<std::string> note;
    std::string                name;
    /// The type combo (a dialog without a material) with its items, or the type's label.
    std::optional<std::string> typeCombo;
    std::vector<std::string>   typeItems;
    std::optional<std::string> typeLabel;
    CustomMaterialSpinnerPin   density;
    CustomMaterialSpinnerPin   shear;
    /// The group combo's selected group, by its display name.
    std::string group;
    /// "Add material to application database".
    std::optional<bool>        add;
    std::optional<std::string> defaultButton;
    bool                       okEnabled{};
};

/// The custom material dialog as an entry point opens it, with its walk.
struct CustomMaterialDialogPin
{
    /// "page-new", "page-new-surface", "page-new-line", "page-edit-builtin",
    /// "page-edit-application", "page-edit-document", "combo-bulk", "combo-surface", "combo-line".
    std::string                  id;
    std::string                  from;
    CustomMaterialDialogStatePin shown;
    std::vector<SwingEntryPin>   entries;

    /// The entry with the id @p entryId, or null.
    [[nodiscard]] const SwingEntryPin* find(std::string_view entryId) const;
};

/// What a step gave the custom material dialog: the fields it set (in this order: the type, the
/// name, the density and shear modulus as SI values, the group by its database string, the Add
/// box), then the button it pressed ("OK" or "Cancel").
struct CustomMaterialAnswerPin
{
    std::optional<std::string>    name;
    std::optional<Material::Type> type;
    std::optional<double>         density;
    std::optional<double>         shear;
    std::optional<MaterialGroup>  group;
    std::optional<bool>           add;
    std::string                   button;
};

/// A message an option pane shows.
struct MaterialMessagePin
{
    std::string title;
    /// "WARNING", "QUESTION", ...
    std::string messageType;
    /// The text, with an in-use message's design lines sorted.
    std::string message;
    /// An in-use message: its messages.properties key and its design lines
    /// ("<file or &lt;Unsaved&gt;>: name, name<br>"), sorted.
    std::optional<std::string> templateKey;
    std::vector<std::string>   lines;
    std::vector<std::string>   buttons;
    std::string                pressed;
};

/// A dialog a step showed: a custom material dialog (what it showed, the answer, what it showed
/// when the answer had filled it in) or a message.
struct MaterialStepDialogPin
{
    enum class Kind
    {
        CUSTOM_MATERIAL,
        MESSAGE,
    };

    Kind                         kind{Kind::CUSTOM_MATERIAL};
    CustomMaterialDialogStatePin shown;
    CustomMaterialAnswerPin      given;
    CustomMaterialDialogStatePin filled;
    MaterialMessagePin           message;
};

/// A step of a scenario: "New", "Edit", "Delete", "Revert all", "Add custom material", "Cancel",
/// "Reset all preferences", with its target (the material selected, the combo's component and
/// slot) and the dialogs it showed in order.
struct MaterialStepPin
{
    std::string                        action;
    std::optional<std::string>         target;
    std::vector<MaterialStepDialogPin> dialogs;
};

/// A component that has materials, with them by slot ("Material", "LineMaterial",
/// "FilletMaterial").
struct MaterialComponentPin
{
    std::string                                     name;
    std::string                                     className;
    std::map<std::string, MaterialPin, std::less<>> materials;

    /// The material of @p slot, or null.
    [[nodiscard]] const MaterialPin* material(std::string_view slot) const;
};

/// A design of a scenario.
struct MaterialDesignStatePin
{
    /// The scenario's name of it ("A", "1", "2").
    std::string name;
    /// The name of its file (a design saved and opened again), or none.
    std::optional<std::string>        file;
    std::vector<MaterialComponentPin> components;
    std::vector<MaterialPin>          documentMaterials;
    bool                              saved{};
    bool                              undoAvailable{};
    std::optional<std::string>        undoDescription;

    /// The component named @p name, or null.
    [[nodiscard]] const MaterialComponentPin* component(std::string_view componentName) const;
};

/// A row of the page of user-defined or document material, with its model row.
struct MaterialPageRowPin
{
    std::size_t              model{};
    MaterialPin              material;
    std::vector<std::string> texts;
};

/// The page of the scenario's design.
struct MaterialPageStatePin
{
    std::size_t                     rowCount{};
    std::vector<MaterialPageRowPin> userRows;
    MaterialPageButtonsPin          buttons;
    /// Whether a row is selected.
    bool selection{};
};

/// The application's materials, the store and the designs at one point of a scenario.
struct MaterialsStatePin
{
    /// The application's materials that are user-defined or flagged as document materials, the
    /// bulk, then the surface, then the line database, each in its order.
    std::vector<MaterialPin> application;
    /// The built-in materials no longer in the application ("BULK Aluminum").
    std::vector<std::string> missingBuiltins;
    /// The store's userMaterials node, "key=value" sorted.
    std::vector<std::string>            preferences;
    std::vector<MaterialDesignStatePin> designs;
    std::optional<MaterialPageStatePin> page;

    /// The design named @p name, or null.
    [[nodiscard]] const MaterialDesignStatePin* design(std::string_view designName) const;
};

/// The sort keys and the view after a scenario (refresh-keeps-sort-keys).
struct MaterialSortAfterPin
{
    std::vector<MaterialSortKeyPin> keys;
    std::vector<std::size_t>        order;
    /// The selected view row, -1 for none.
    int selectedRow{-1};
};

/// A scenario.
struct MaterialScenarioPin
{
    std::string id;
    std::string description;
    /// The designs' names (each in a BasicFrame of its own), and the one whose page acts (none for
    /// a combo box's scenario).
    std::vector<std::string>         designs;
    std::optional<std::string>       page;
    MaterialsStatePin                before;
    std::vector<MaterialStepPin>     steps;
    MaterialsStatePin                openRocket;
    std::vector<int>                 bugs;
    std::vector<std::string>         rules;
    std::optional<MaterialsStatePin> qtRocket;
    /// edit-document-material: the state after an undo of the step before the edit.
    std::optional<MaterialsStatePin> afterUndo;
    /// preferences-cancel: the state at Cancel (before the snapshot is imported).
    std::optional<MaterialsStatePin> beforeCancel;
    /// combo-empty-name: the design saved and opened again, with the loader's warnings.
    std::optional<MaterialsStatePin> reopened;
    std::vector<std::string>         reopenedWarnings;
    /// The messages QtRocket's fix shows where OpenRocket shows other ones or none (bugs 80, 84).
    std::vector<MaterialMessagePin> qtRocketDialogs;
    /// combo-empty-name: the name typed and OK's enabled state with QtRocket's fix (bug 78).
    std::optional<std::string>          qtRocketDialogName;
    std::optional<bool>                 qtRocketDialogOkEnabled;
    std::optional<MaterialSortAfterPin> sortAfter;

    /// The result QtRocket expects: qtRocket where a bug changes it, else openRocket.
    [[nodiscard]] const MaterialsStatePin& expected() const;
};

/// materials.json.
struct MaterialsPins
{
    int                                  schemaVersion{};
    std::string                          openrocketCommit;
    std::vector<MaterialTablePin>        tables;
    std::vector<CustomMaterialDialogPin> dialogs;
    std::vector<MaterialScenarioPin>     scenarios;

    /// The table, dialog or scenario @p id, or null.
    [[nodiscard]] const MaterialTablePin*        table(std::string_view id) const;
    [[nodiscard]] const CustomMaterialDialogPin* dialog(std::string_view id) const;
    [[nodiscard]] const MaterialScenarioPin*     scenario(std::string_view id) const;
};

/// Interprets parsed materials.json (ErrorCode::PARSE, with the place, when a member is missing,
/// unknown or of the wrong type, a type, group or bug is unknown, an index is out of range, an id
/// is repeated or the schema is another).
[[nodiscard]] Result<MaterialsPins> parseMaterialsPins(const nlohmann::json& document);

/// parseMaterialsPins() of the JSON text @p text (ErrorCode::PARSE also when it is not JSON).
[[nodiscard]] Result<MaterialsPins> parseMaterialsPinsText(std::string_view text);

/// tests/data/goldens/gui/materials/materials.json, read and interpreted once per test process.
[[nodiscard]] const Result<MaterialsPins>& materialsPins();

}  // namespace QtRocket::Test
