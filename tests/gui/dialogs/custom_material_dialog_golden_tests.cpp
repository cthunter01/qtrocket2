// The custom material dialog against OpenRocket's (goldens/MaterialsPins.h: the gui-pins family
// "materials", tools/openrocket-gui-pins/materials/probe/MaterialsProbe.java, OpenRocket's
// CustomMaterialDialog of 5f164fd0e run with JDK 17 under xvfb from real BasicFrames): the nine
// dialogs of its entry points (the Materials page's New, with Surface and Line chosen, its Edit
// of a built-in, an application and a document material, and a material combo box's "Add custom
// material" of a bulk, a surface and a line material), each with what it shows (the fields'
// values, texts, units and bounds, OK's state and the default button) and its walk, widget by
// widget in the order of the dialog; and the dialog halves of the scenarios combo-empty-name and
// new-shear-zero: what the dialog shows, the fields the probe filled in, what it shows then and
// what it answers.
//
// The requests are made here as QtRocket's callers make them for those entry points (the
// Materials page, run 2's part M3, and MaterialComboActions, part M2). Where QtRocket fixes an
// OpenRocket bug, the pins hold OpenRocket's state and the test QtRocket's: OK is disabled while
// the trimmed name is empty (bug 78, the pins' qtRocketDialogOkEnabled of combo-empty-name), and
// the shear modulus's least value is 0 (bug 79), so that a shear modulus of 0 stays 0.

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/MaterialsPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using CustomMaterialDialogGolden = Gui::Test::GuiTest;
using QtRocket::Test::CustomMaterialAnswerPin;
using QtRocket::Test::CustomMaterialDialogPin;
using QtRocket::Test::CustomMaterialDialogStatePin;
using QtRocket::Test::CustomMaterialSpinnerPin;
using QtRocket::Test::MaterialPin;
using QtRocket::Test::MaterialScenarioPin;
using QtRocket::Test::MaterialsPins;
using QtRocket::Test::MaterialStepDialogPin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;
using Request = UserPrompts::CustomMaterialRequest;

/// The committed pins (a failure and null when they cannot be read).
[[nodiscard]] const MaterialsPins* pinsOfMaterials()
{
    const Result<MaterialsPins>& pins = QtRocket::Test::materialsPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The built-in material named @p name of @p type.
[[nodiscard]] Material builtinMaterial(Material::Type type, std::string_view name)
{
    MaterialStorage storage;
    addBuiltinMaterials(storage);
    const std::optional<Material> material = storage.findMaterial(type, name);
    if (!material.has_value())
    {
        ADD_FAILURE() << "no built-in material " << name;
        return Material::newMaterial(type, std::string(name), 1.0, false);
    }
    return *material;
}

/// The Materials page's New (MaterialEditPanel: matedtpan.title.Addcustmaterial, no material,
/// Add ticked).
[[nodiscard]] Request pageNewRequest()
{
    return {.title         = QStringLiteral("Add a custom material"),
            .note          = QString(),
            .material      = std::nullopt,
            .copyTypeOnly  = false,
            .addToDatabase = true};
}

/// The Materials page's Edit of @p material: of a built-in one "Add a custom material" with the
/// note matedtpan.title2.Editmaterial, of a user-defined one "Edit material"
/// (matedtpan.title.Editmaterial); Add ticked unless it is a document material.
[[nodiscard]] Request pageEditRequest(const Material& material)
{
    const bool builtin = !material.isUserDefined();
    return {
        .title =
            builtin ? QStringLiteral("Add a custom material") : QStringLiteral("Edit material"),
        .note = builtin ? QStringLiteral("The built-in materials cannot be modified.") : QString(),
        .material      = material,
        .copyTypeOnly  = false,
        .addToDatabase = !material.isDocumentMaterial()};
}

/// A material combo box's "Add custom material" over a component of @p material
/// (MaterialModel.addCustomMaterial(): MaterialModel.title.Defcustmat, the type only, Add not
/// ticked).
[[nodiscard]] Request comboRequest(const Material& material)
{
    return {.title         = QStringLiteral("Define custom material"),
            .note          = QString(),
            .material      = material,
            .copyTypeOnly  = true,
            .addToDatabase = false};
}

/// How the probe opened one of the nine dialogs.
struct DialogEntry
{
    Request request;
    /// The type the probe chose in the type combo box then, if any.
    std::optional<Material::Type> chosenType;
};

/// The entry point of the pins' dialog @p id (a failure and the page's New for an unknown one).
[[nodiscard]] DialogEntry entryOf(std::string_view id)
{
    if (id == "page-new")
    {
        return {.request = pageNewRequest(), .chosenType = std::nullopt};
    }
    if (id == "page-new-surface")
    {
        return {.request = pageNewRequest(), .chosenType = Material::Type::SURFACE};
    }
    if (id == "page-new-line")
    {
        return {.request = pageNewRequest(), .chosenType = Material::Type::LINE};
    }
    if (id == "page-edit-builtin")
    {
        return {.request    = pageEditRequest(builtinMaterial(Material::Type::BULK, "Birch")),
                .chosenType = std::nullopt};
    }
    if (id == "page-edit-application")
    {
        // The probe's application user material.
        return {.request    = pageEditRequest(Material::newMaterial(
                    Material::Type::BULK, "UserMat9", 333, 0, MaterialGroup::METALS, true, false)),
                .chosenType = std::nullopt};
    }
    if (id == "page-edit-document")
    {
        // The probe's document material.
        return {
            .request    = pageEditRequest(Material::newMaterial(
                Material::Type::BULK, "DocMat9", 444, 1.5e9, MaterialGroup::METALS, true, true)),
            .chosenType = std::nullopt};
    }
    // The body tube's (Cardboard), the parachute's canopy (Ripstop nylon) and shroud lines
    // (Elastic cord (round 2 mm, 1/16 in)) of a new component.
    if (id == "combo-bulk")
    {
        return {.request    = comboRequest(builtinMaterial(Material::Type::BULK, "Cardboard")),
                .chosenType = std::nullopt};
    }
    if (id == "combo-surface")
    {
        return {.request = comboRequest(builtinMaterial(Material::Type::SURFACE, "Ripstop nylon")),
                .chosenType = std::nullopt};
    }
    if (id == "combo-line")
    {
        return {.request = comboRequest(
                    builtinMaterial(Material::Type::LINE, "Elastic cord (round 2 mm, 1/16 in)")),
                .chosenType = std::nullopt};
    }
    ADD_FAILURE() << "no entry point for the dialog " << id;
    return {.request = pageNewRequest(), .chosenType = std::nullopt};
}

/// The index of @p type in the type combo box (Bulk, Surface, Line).
[[nodiscard]] int typeIndex(Material::Type type)
{
    switch (type)
    {
        case Material::Type::BULK:
            return 0;
        case Material::Type::SURFACE:
            return 1;
        case Material::Type::LINE:
            return 2;
        case Material::Type::CUSTOM:
            break;
    }
    ADD_FAILURE() << "the type combo box offers no CUSTOM";
    return 0;
}

/// Chooses @p type in @p dialog's type combo box as a user does (offscreen: CLAUDE.md, Traps).
void chooseType(const CustomMaterialDialog& dialog, Material::Type type)
{
    QComboBox* const types = dialog.typeBox();
    ASSERT_NE(types, nullptr);
    const int index = typeIndex(type);
    types->setCurrentIndex(index);
    Q_EMIT types->activated(index);
}

/// A spin box's state in the pins' form.
[[nodiscard]] CustomMaterialSpinnerPin spinnerState(const DoubleBinding& binding,
                                                    const UnitSpinBox&   spinner,
                                                    const UnitSelector&  unit)
{
    return {.value   = binding.value(),
            .text    = QtStrings::toUtf8(spinner.text()),
            .unit    = QtStrings::toUtf8(QtStrings::unitSymbol(unit.getSelectedUnit())),
            .minimum = binding.minimum(),
            .maximum = binding.maximum()};
}

/// What QtRocket's @p dialog shows, in the pins' form.
[[nodiscard]] CustomMaterialDialogStatePin stateOf(const CustomMaterialDialog& dialog)
{
    CustomMaterialDialogStatePin state;
    state.title = QtStrings::toUtf8(dialog.windowTitle());
    state.modality =
        dialog.windowModality() == Qt::ApplicationModal ? "APPLICATION_MODAL" : "another modality";
    if (const QLabel* const heading = dialog.headingLabel(); heading != nullptr)
    {
        state.heading = QtStrings::toUtf8(heading->text());
    }
    if (const StyledLabel* const note = dialog.noteLabel(); note != nullptr)
    {
        state.note = QtStrings::toUtf8(note->text());
    }
    state.name = QtStrings::toUtf8(dialog.nameField().text());
    if (const QComboBox* const types = dialog.typeBox(); types != nullptr)
    {
        state.typeCombo = QtStrings::toUtf8(types->currentText());
        for (int index = 0; index < types->count(); ++index)
        {
            state.typeItems.push_back(QtStrings::toUtf8(types->itemText(index)));
        }
    }
    if (const QLabel* const type = dialog.typeValueLabel(); type != nullptr)
    {
        state.typeLabel = QtStrings::toUtf8(type->text());
    }
    state.density =
        spinnerState(*dialog.densityBinding(), dialog.densitySpinner(), dialog.densityUnit());
    state.shear = spinnerState(*dialog.shearModulusBinding(), dialog.shearModulusSpinner(),
                               dialog.shearModulusUnit());
    state.group = QtStrings::toUtf8(dialog.groupBox().currentText());
    if (const QCheckBox* const add = dialog.addBox(); add != nullptr)
    {
        state.add = add->isChecked();
    }
    if (dialog.okButton().isDefault())
    {
        state.defaultButton = "OK";
    }
    else if (dialog.cancelButton().isDefault())
    {
        state.defaultButton = "Cancel";
    }
    state.okEnabled = dialog.okButton().isEnabled();
    return state;
}

/// What QtRocket's dialog shows where OpenRocket's shows @p shown: the shear modulus's least
/// value is 0 (bug 79), OK is disabled while the trimmed name is empty (bug 78).
[[nodiscard]] CustomMaterialDialogStatePin qtRocketsState(CustomMaterialDialogStatePin shown)
{
    EXPECT_EQ(shown.shear.minimum, 1.0);
    shown.shear.minimum = 0.0;
    EXPECT_TRUE(shown.okEnabled);
    shown.okEnabled = !Strings::trim(shown.name).empty();
    return shown;
}

/// @p items joined by '|'.
[[nodiscard]] std::string joined(const std::vector<std::string>& items)
{
    std::string text;
    for (const std::string& item : items)
    {
        text += (text.empty() ? "" : "|") + item;
    }
    return text;
}

/// @p text, or "none" for a field the dialog does not have.
[[nodiscard]] std::string orNone(const std::optional<std::string>& text)
{
    return text.value_or("none");
}

/// "true", "false", or "none" for a field the dialog does not have.
[[nodiscard]] std::string_view boolText(std::optional<bool> value)
{
    if (!value.has_value())
    {
        return "none";
    }
    return *value ? "true" : "false";
}

/// @p spinner as one line: its value (exact), text, unit and bounds.
[[nodiscard]] std::string spinnerLine(std::string_view                name,
                                      const CustomMaterialSpinnerPin& spinner)
{
    return std::format("{}={} [{}] {} min={} max={}", name, spinner.value, spinner.text,
                       spinner.unit, spinner.minimum, spinner.maximum);
}

/// @p state as lines, one per field.
[[nodiscard]] std::vector<std::string> stateLines(const CustomMaterialDialogStatePin& state)
{
    return {"title=" + state.title,
            "modality=" + state.modality,
            "heading=" + state.heading,
            "note=" + orNone(state.note),
            "name=" + state.name,
            "typeCombo=" + orNone(state.typeCombo),
            "typeItems=" + joined(state.typeItems),
            "typeLabel=" + orNone(state.typeLabel),
            spinnerLine("density", state.density),
            spinnerLine("shear", state.shear),
            "group=" + state.group,
            std::format("add={}", boolText(state.add)),
            "defaultButton=" + orNone(state.defaultButton),
            std::format("okEnabled={}", boolText(state.okEnabled))};
}

/// Expects @p actual to be @p expected in every field.
void expectSameState(const CustomMaterialDialogStatePin& actual,
                     const CustomMaterialDialogStatePin& expected, const std::string& where)
{
    SCOPED_TRACE(where);
    Gui::Test::expectSameLines(stateLines(actual), stateLines(expected));
}

/// The line of @p entry, a widget of OpenRocket's dialog, in the form of dialogWalk()'s (Java's
/// UnitSelector is a label there too).
[[nodiscard]] std::string walkLine(const SwingEntryPin& entry)
{
    const std::string text(entry.textOrEmpty());
    std::string       line;
    switch (entry.kind)
    {
        case SwingEntryKind::LABEL:
        case SwingEntryKind::UNIT:
            line = "LABEL " + text;
            break;
        case SwingEntryKind::FIELD:
            line = "FIELD " + text;
            break;
        case SwingEntryKind::SPINNER:
            line = "SPINNER " + text;
            break;
        case SwingEntryKind::COMBO:
            line = "COMBO selected=" + text + " items=" + joined(entry.items);
            break;
        case SwingEntryKind::CHECK:
            line = "CHECK " + text + (entry.selected ? " selected=true" : " selected=false");
            break;
        case SwingEntryKind::BUTTON:
            line = "BUTTON " + text;
            break;
        default:
            ADD_FAILURE() << "a widget the dialog does not have: " << entry.id;
            return entry.id;
    }
    if (!entry.enabled)
    {
        line += " disabled";
    }
    if (entry.tip.has_value())
    {
        line += " tip=" + *entry.tip;
    }
    return line;
}

/// QtRocket's walk of the dialog OpenRocket shows as @p dialog: OpenRocket's widgets in its
/// order, but OK disabled while the trimmed name is empty (bug 78).
[[nodiscard]] std::vector<std::string> qtRocketsWalk(const CustomMaterialDialogPin& dialog)
{
    std::vector<std::string> lines;
    lines.reserve(dialog.entries.size());
    for (const SwingEntryPin& entry : dialog.entries)
    {
        lines.push_back(walkLine(entry));
    }
    if (Strings::trim(dialog.shown.name).empty())
    {
        lines = Gui::Test::replacedIn(std::move(lines), "BUTTON OK", "BUTTON OK disabled", 1);
    }
    return lines;
}

/// Expects the dialog QtRocket opens for the pins' @p pin to show what the pin shows and its walk,
/// but for QtRocket's fixes.
void expectDialogOfPin(const CustomMaterialDialogPin& pin)
{
    const DialogEntry          entry = entryOf(pin.id);
    const CustomMaterialDialog dialog(entry.request);
    if (entry.chosenType.has_value())
    {
        chooseType(dialog, *entry.chosenType);
    }
    expectSameState(stateOf(dialog), qtRocketsState(pin.shown), pin.id);
    Gui::Test::expectSameLines(Gui::Test::dialogWalk(dialog), qtRocketsWalk(pin));
}

/// The scenario @p id of the pins (a failure and null when there is none).
[[nodiscard]] const MaterialScenarioPin* scenarioOfPins(std::string_view id)
{
    const MaterialsPins* const pins = pinsOfMaterials();
    if (pins == nullptr)
    {
        return nullptr;
    }
    const MaterialScenarioPin* const scenario = pins->scenario(id);
    if (scenario == nullptr)
    {
        ADD_FAILURE() << "no scenario " << id;
    }
    return scenario;
}

/// The one custom material dialog of @p scenario's one step (a failure and null otherwise).
[[nodiscard]] const MaterialStepDialogPin* onlyDialogOf(const MaterialScenarioPin& scenario)
{
    if (scenario.steps.size() != 1 || scenario.steps.front().dialogs.size() != 1 ||
        scenario.steps.front().dialogs.front().kind != MaterialStepDialogPin::Kind::CUSTOM_MATERIAL)
    {
        ADD_FAILURE() << scenario.id << " is not one step with one custom material dialog";
        return nullptr;
    }
    return &scenario.steps.front().dialogs.front();
}

/// Fills @p dialog in as the probe filled OpenRocket's in (MaterialsProbe's Fill: the type, the
/// name, the density, the shear modulus, the group, the Add box, each when given, in this order).
void fill(const CustomMaterialDialog& dialog, const CustomMaterialAnswerPin& given)
{
    if (given.type.has_value())
    {
        chooseType(dialog, *given.type);
    }
    if (given.name.has_value())
    {
        dialog.nameField().setText(QtStrings::fromUtf8(*given.name));
    }
    // DoubleModel.setValue(): the binding's.
    if (given.density.has_value())
    {
        dialog.densityBinding()->setValue(*given.density);
    }
    if (given.shear.has_value())
    {
        dialog.shearModulusBinding()->setValue(*given.shear);
    }
    if (given.group.has_value())
    {
        dialog.groupBox().setCurrentIndex(
            dialog.groupBox().findData(static_cast<int>(*given.group)));
    }
    if (given.add.has_value())
    {
        QCheckBox* const add = dialog.addBox();
        ASSERT_NE(add, nullptr);
        add->setChecked(*given.add);
    }
}

TEST_F(CustomMaterialDialogGolden, EveryEntryPointsDialogShowsOpenRocketsFields)
{
    const MaterialsPins* const pins = pinsOfMaterials();
    ASSERT_NE(pins, nullptr);
    ASSERT_EQ(pins->dialogs.size(), 9U);
    std::ranges::for_each(pins->dialogs, expectDialogOfPin);
}

TEST_F(CustomMaterialDialogGolden, ABlankNameCannotBeOked)
{
    // combo-empty-name: OpenRocket takes the blank name "  " and makes a nameless material, which
    // the design loses when it is saved and opened again; QtRocket's OK stays disabled (bug 78), so
    // that nothing changes (the scenario's qtRocket state is its state before).
    const MaterialScenarioPin* const scenario = scenarioOfPins("combo-empty-name");
    ASSERT_NE(scenario, nullptr);
    const MaterialStepDialogPin* const step = onlyDialogOf(*scenario);
    ASSERT_NE(step, nullptr);
    CustomMaterialDialog dialog(entryOf("combo-bulk").request);
    expectSameState(stateOf(dialog), qtRocketsState(step->shown), "combo-empty-name shown");

    fill(dialog, step->given);
    EXPECT_EQ(scenario->qtRocketDialogName, std::optional<std::string>("  "));
    EXPECT_EQ(QtStrings::toUtf8(dialog.nameField().text()),
              scenario->qtRocketDialogName.value_or(""));
    const CustomMaterialDialogStatePin filled = qtRocketsState(step->filled);
    EXPECT_EQ(scenario->qtRocketDialogOkEnabled, std::optional<bool>(false));
    EXPECT_EQ(filled.okEnabled, scenario->qtRocketDialogOkEnabled.value_or(true));
    expectSameState(stateOf(dialog), filled, "combo-empty-name filled");
    EXPECT_EQ(step->given.button, "OK");
    dialog.okButton().click();
    dialog.ok();
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    EXPECT_EQ(scenario->bugs, std::vector<int>{78});
}

TEST_F(CustomMaterialDialogGolden, AShearModulusOfZeroStaysZero)
{
    // new-shear-zero: OpenRocket's field makes the shear modulus 0 a 1 Pa (bug 79); QtRocket's
    // dialog answers 0, of which the page makes the scenario's qtRocket application material.
    const MaterialScenarioPin* const scenario = scenarioOfPins("new-shear-zero");
    ASSERT_NE(scenario, nullptr);
    const MaterialStepDialogPin* const step = onlyDialogOf(*scenario);
    ASSERT_NE(step, nullptr);
    const CustomMaterialDialog dialog(entryOf("page-new").request);
    expectSameState(stateOf(dialog), qtRocketsState(step->shown), "new-shear-zero shown");

    fill(dialog, step->given);
    CustomMaterialDialogStatePin filled = qtRocketsState(step->filled);
    EXPECT_EQ(filled.shear.value, 1.0);
    filled.shear.value = 0.0;
    expectSameState(stateOf(dialog), filled, "new-shear-zero filled");
    EXPECT_EQ(step->given.button, "OK");
    dialog.okButton().click();
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    const UserPrompts::CustomMaterialAnswer answer = dialog.answer();
    EXPECT_EQ(answer, (UserPrompts::CustomMaterialAnswer{.type    = Material::Type::BULK,
                                                         .name    = QStringLiteral("ShearZero"),
                                                         .density = 500.0,
                                                         .inPlaneShearModulus = 0.0,
                                                         .group         = MaterialGroup::CUSTOM,
                                                         .addToDatabase = true}));

    // The page's New (MaterialEditPanel.java:184-205): findMaterial in the application's
    // materials, setDocumentMaterial(!add): the scenario's one application material.
    MaterialStorage application;
    addBuiltinMaterials(application);
    Material made =
        application.findMaterial(answer.type, QtStrings::toUtf8(answer.name), answer.density,
                                 answer.inPlaneShearModulus, answer.group);
    made.setDocumentMaterial(!answer.addToDatabase);
    const auto& expected = scenario->expected().application;
    ASSERT_EQ(expected.size(), 1U);
    const MaterialPin& pin = expected.front();
    EXPECT_EQ(made.getName(), pin.name);
    EXPECT_EQ(made.getType(), pin.type);
    EXPECT_EQ(made.getDensity(), pin.density);
    EXPECT_EQ(made.getInPlaneShearModulus(), pin.shear);
    EXPECT_EQ(made.getGroup(), pin.group);
    EXPECT_EQ(made.isUserDefined(), pin.userDefined);
    EXPECT_EQ(std::optional<bool>(made.isDocumentMaterial()), pin.documentMaterial);
    EXPECT_EQ(scenario->bugs, std::vector<int>{79});
}

}  // namespace

}  // namespace QtRocket::Gui
