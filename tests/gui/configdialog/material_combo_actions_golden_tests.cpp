// The material combo boxes' "Add custom material" and "Edit materials" against OpenRocket's:
// - the design-tab pins (goldens/DesignTabPins.h: the configuration dialog of every kind of a new
//   design, walked in a real BasicFrame): each material combo box of each panel, with what it
//   shows and its two buttons in their order;
// - the materials pins (goldens/MaterialsPins.h, MaterialsProbe from real BasicFrames): the
//   scenario combo-add-custom-material through the buttons of the body tube's and the parachute's
//   panels (the dialog answered as the probe filled it in, through ScriptedUserPrompts), and the
//   widget half of combo-empty-name, whose dialog half custom_material_dialog_golden_tests.cpp
//   pins: from the body tube's panel through QtRocket's own custom material dialog, where a blank
//   name leaves OK disabled (OpenRocket bug 78), so that Cancel is the way out and nothing changes
//   (the scenario's qtRocket state).

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QCoreApplication>
#include <QDialog>
#include <QLineEdit>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ConfigDialogTestSupport.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/MaterialBinding.h"
#include "QtRocket/gui/configdialog/ConfigPanelFactory.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/GroupedSearchPopup.h"
#include "QtRocket/gui/widgets/MaterialComboBox.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Error.h"
#include "goldens/DesignTabPins.h"
#include "goldens/MaterialsPinChecks.h"
#include "goldens/MaterialsPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using MaterialComboActionsGolden = Gui::Test::GuiTest;
using Gui::Test::ConfigDialogServices;
using Gui::Test::EveryKindDesign;
using QtRocket::Test::CustomMaterialDialogStatePin;
using QtRocket::Test::DesignTabPins;
using QtRocket::Test::DesignTabSurfacePin;
using QtRocket::Test::MaterialScenarioPin;
using QtRocket::Test::MaterialsScenarioDesign;
using QtRocket::Test::MaterialsStatePin;
using QtRocket::Test::MaterialStepPin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;

// ------------------------------------------------------------------------ the design-tab pins

/// The kind whose Java class is @p className, or nullopt.
[[nodiscard]] std::optional<ComponentKind> kindOfClass(std::string_view javaClass)
{
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (className(kind) == javaClass)
        {
            return kind;
        }
    }
    return std::nullopt;
}

/// Whether @p entry is one of a material combo box's buttons (MaterialPanel.but.*).
[[nodiscard]] bool isMaterialButton(const SwingEntryPin& entry)
{
    if (entry.kind != SwingEntryKind::BUTTON)
    {
        return false;
    }
    return std::ranges::any_of(entry.keys, [](const std::string& key) {
        return key == "MaterialPanel.but.AddCustomMaterial" ||
               key == "MaterialPanel.but.EditMaterials";
    });
}

/// The texts of @p surface's material buttons under its entry @p combo, " | " between them.
[[nodiscard]] std::string pinnedButtons(const DesignTabSurfacePin& surface, std::size_t combo)
{
    std::string buttons;
    for (const SwingEntryPin& entry : surface.entries)
    {
        if (entry.parent == combo && isMaterialButton(entry))
        {
            buttons += (buttons.empty() ? "" : " | ") + entry.text.value_or("");
        }
    }
    return buttons;
}

/// Each material combo box of the pins' configuration dialog @p surface, in the walk's order:
/// "<what it shows>: <its buttons' texts>".
[[nodiscard]] std::vector<std::string> pinnedComboLines(const DesignTabSurfacePin& surface)
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < surface.entries.size(); ++index)
    {
        const SwingEntryPin& entry = surface.entries.at(index);
        if (entry.kind != SwingEntryKind::COMBO)
        {
            continue;
        }
        if (const std::string buttons = pinnedButtons(surface, index); !buttons.empty())
        {
            lines.push_back(entry.text.value_or("") + ": " + buttons);
        }
    }
    return lines;
}

/// Each material combo box of @p panel, in the order of its children: what it shows and its
/// popup's buttons' texts, as pinnedComboLines() writes them.
[[nodiscard]] std::vector<std::string> comboLines(const RocketComponentConfig& panel)
{
    std::vector<std::string> lines;
    for (const MaterialComboBox* combo : panel.findChildren<MaterialComboBox*>())
    {
        std::string buttons;
        for (const QPushButton* button : combo->popupMenu().buttons())
        {
            buttons += (buttons.empty() ? "" : " | ") + QtStrings::toUtf8(button->text());
        }
        lines.push_back(QtStrings::toUtf8(combo->shownText()) + ": " + buttons);
    }
    return lines;
}

/// Expects the panel of @p kind's first component in @p design to have the material combo boxes
/// of the pins' @p surface.
void expectComboBoxesOf(const DesignTabSurfacePin& surface, ComponentKind kind,
                        const EveryKindDesign& design, const ConfigDialogServices& services)
{
    QWidget                            host;
    const RocketComponentConfig* const panel = ConfigPanelFactory::create(
        *design.document, services.services(),
        std::make_shared<ComponentSelection>(design.component(kind)), &host);
    EXPECT_EQ(comboLines(*panel), pinnedComboLines(surface)) << surface.id;
}

/// The pins' configuration dialogs of single components of the new design (each kind once).
[[nodiscard]] std::vector<const DesignTabSurfacePin*> newDesignConfigurations(
    const DesignTabPins& pins)
{
    std::vector<const DesignTabSurfacePin*> surfaces;
    for (const DesignTabSurfacePin* surface : pins.ofKind("config-dialog"))
    {
        if (surface->design == "new" && surface->with.empty())
        {
            surfaces.push_back(surface);
        }
    }
    return surfaces;
}

/// expectComboBoxesOf() of each of @p surfaces; the number of combo boxes the pins have.
[[nodiscard]] std::size_t expectEveryConfiguration(
    const std::vector<const DesignTabSurfacePin*>& surfaces)
{
    const ConfigDialogServices services;
    const EveryKindDesign      design;
    std::size_t                comboBoxes = 0;
    for (const DesignTabSurfacePin* surface : surfaces)
    {
        const std::optional<ComponentKind> kind = kindOfClass(surface->component);
        if (!kind.has_value())
        {
            ADD_FAILURE() << "no kind of the class " << surface->component;
            continue;
        }
        expectComboBoxesOf(*surface, *kind, design, services);
        comboBoxes += pinnedComboLines(*surface).size();
    }
    return comboBoxes;
}

TEST_F(MaterialComboActionsGolden, EveryConfigurationsComboBoxesAsOpenRocket)
{
    // The configuration dialog of every kind (the Rocket's, the stages', the mass component's
    // and the pod set's have none): 21 material combo boxes, each with "Add custom material" and
    // "Edit materials" in that order.
    const Result<DesignTabPins>& pins = QtRocket::Test::designTabPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const std::vector<const DesignTabSurfacePin*> surfaces = newDesignConfigurations(*pins);
    EXPECT_EQ(surfaces.size(), kAllComponentKinds.size());
    EXPECT_EQ(expectEveryConfiguration(surfaces), 21U);
}

// ------------------------------------------------------------------------- the materials pins

/// The materials pins' scenario @p id (a failure and null when the pins cannot be read or have
/// none).
[[nodiscard]] const MaterialScenarioPin* materialsScenario(std::string_view id)
{
    const Result<QtRocket::Test::MaterialsPins>& pins = QtRocket::Test::materialsPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    const MaterialScenarioPin* const scenario = pins->scenario(id);
    if (scenario == nullptr)
    {
        ADD_FAILURE() << "no scenario " << id;
    }
    return scenario;
}

/// Expects @p request to make the dialog the pins' @p shown state was opened as: its bold title,
/// its note, the type shown of the material (not chosen), only the type taken (an empty name)
/// and the Add box. CustomMaterialDialogGolden compares the whole dialog of such a request.
void expectRequestOfShown(const UserPrompts::CustomMaterialRequest& request,
                          const CustomMaterialDialogStatePin&       shown)
{
    EXPECT_EQ("<html><b>" + QtStrings::toUtf8(request.title) + ":", shown.heading);
    EXPECT_EQ(request.note.isEmpty(), !shown.note.has_value());
    EXPECT_TRUE(request.copyTypeOnly);
    EXPECT_EQ(shown.name, "");
    EXPECT_EQ(request.addToDatabase, shown.add);
}

/// Expects the material of @p request to be one whose type the pins' @p shown dialog shows as a
/// label (no type combo box).
void expectTypeOfShown(const UserPrompts::CustomMaterialRequest& request,
                       const CustomMaterialDialogStatePin&       shown)
{
    if (!request.material.has_value())
    {
        ADD_FAILURE() << "a combo box's request without the component's material";
        return;
    }
    EXPECT_FALSE(shown.typeCombo.has_value());
    EXPECT_EQ(std::optional(QtStrings::toUtf8(enumText(request.material->getType()))),
              shown.typeLabel);
}

/// The panels of the scenario's tube and parachute over @p services.
struct ScenarioPanels
{
    QWidget                host;
    RocketComponentConfig* tube{nullptr};
    RocketComponentConfig* chute{nullptr};

    ScenarioPanels(const MaterialsScenarioDesign& design, const GuiServices& services)
    {
        tube = ConfigPanelFactory::create(
            *design.document, services, std::make_shared<ComponentSelection>(*design.tube), &host);
        chute = ConfigPanelFactory::create(
            *design.document, services, std::make_shared<ComponentSelection>(*design.chute), &host);
    }

    /// The material combo box of the probe's @p target ("<component> <slot>", the slot its
    /// objectName); a failure and null for none.
    [[nodiscard]] MaterialComboBox* comboOf(std::string_view target) const
    {
        const RocketComponentConfig* const panel = target.starts_with("Tube ") ? tube : chute;
        const std::string_view             slot  = target.substr(target.find(' ') + 1);
        auto* const combo = panel->findChild<MaterialComboBox*>(QtStrings::fromUtf8(slot));
        if (combo == nullptr)
        {
            ADD_FAILURE() << "no combo box " << target;
        }
        return combo;
    }
};

/// The answer of the probe's step @p step: the fields of its filled dialog after OK, nullopt
/// after Cancel.
[[nodiscard]] std::optional<UserPrompts::CustomMaterialAnswer> answerOfStep(
    const MaterialStepPin& step, Material::Type type)
{
    const auto& dialog = step.dialogs.front();
    if (dialog.given.button != "OK")
    {
        return std::nullopt;
    }
    const CustomMaterialDialogStatePin& filled = dialog.filled;
    return UserPrompts::CustomMaterialAnswer{
        .type                = type,
        .name                = QtStrings::fromUtf8(filled.name),
        .density             = filled.density.value,
        .inPlaneShearModulus = filled.shear.value,
        .group               = QtRocket::Test::materialGroupNamed(filled.group),
        .addToDatabase       = filled.add.value_or(false)};
}

/// Takes @p step through its combo box's "Add custom material" in @p panels, the dialog answered
/// on @p services' script as the probe filled it in; expects the request of the pins' dialog.
void takeStep(const ScenarioPanels& panels, ConfigDialogServices& services,
              const MaterialStepPin& step)
{
    ASSERT_EQ(step.action, "Add custom material");
    ASSERT_EQ(step.dialogs.size(), 1U);
    const MaterialComboBox* const combo = panels.comboOf(step.target.value_or(""));
    ASSERT_NE(combo, nullptr);
    const std::size_t asked = services.prompts().customMaterialRequests().size();
    services.prompts().answerCustomMaterial(answerOfStep(step, combo->binding()->getType()));
    combo->addCustomMaterialButton().click();
    QCoreApplication::processEvents();
    ASSERT_EQ(services.prompts().customMaterialRequests().size(), asked + 1);
    expectRequestOfShown(services.prompts().customMaterialRequests().back(),
                         step.dialogs.front().shown);
    expectTypeOfShown(services.prompts().customMaterialRequests().back(),
                      step.dialogs.front().shown);
}

/// takeStep() of each of @p steps, in order.
void takeSteps(const ScenarioPanels& panels, ConfigDialogServices& services,
               const std::vector<MaterialStepPin>& steps)
{
    for (const MaterialStepPin& step : steps)
    {
        takeStep(panels, services, step);
    }
}

/// Expects @p design and @p application to be in the pins' @p state.
void expectState(const MaterialsScenarioDesign& design, const MaterialStorage& application,
                 const MaterialsStatePin& state)
{
    EXPECT_EQ(QtRocket::Test::applicationMaterialLines(application),
              QtRocket::Test::materialPinLines(state.application));
    ASSERT_EQ(state.designs.size(), 1U);
    const auto& pinned = state.designs.front();
    EXPECT_EQ(QtRocket::Test::componentMaterialLines(design.components(), pinned.components),
              QtRocket::Test::pinnedComponentMaterialLines(pinned.components));
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*design.document),
              QtRocket::Test::materialPinLines(pinned.documentMaterials));
    EXPECT_EQ(design.document->isSaved(), pinned.saved);
}

TEST_F(MaterialComboActionsGolden, TheComboBoxesCustomMaterialsThroughTheirButtons)
{
    // combo-add-custom-material: the tube's material (Add unticked), the parachute's shroud
    // lines' (Add ticked) and its canopy's (Cancel), each from its panel's combo box. No bug of
    // OpenRocket changes it: QtRocket's result is OpenRocket's.
    const MaterialScenarioPin* const scenario = materialsScenario("combo-add-custom-material");
    ASSERT_NE(scenario, nullptr);
    ConfigDialogServices          services;
    const MaterialsScenarioDesign design(true);
    expectState(design, services.services().materials(), scenario->before);
    const ScenarioPanels panels(design, services.services());
    ASSERT_EQ(scenario->steps.size(), 3U);
    takeSteps(panels, services, scenario->steps);
    expectState(design, services.services().materials(), scenario->expected());
}

/// Names the material of the combo box's custom material dialog "  " and gives it the density of
/// the probe's step (combo-empty-name), tries OK as a click and as Return, and closes the dialog
/// with Cancel, recording what it saw.
struct BlankNameThenCancel
{
    /// Whether OK was enabled after the name was typed, and whether the dialog stayed open.
    bool*  okEnabled;
    bool*  stayedOpen;
    double density;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CustomMaterialDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->nameField().setText(QStringLiteral("  "));
        DoubleBinding& densityField = *dialog->densityBinding();
        densityField.setValue(density);
        *okEnabled = dialog->okButton().isEnabled();
        dialog->okButton().click();
        QTest::keyClick(dialog, Qt::Key_Return);
        *stayedOpen = dialog->isVisible() && dialog->result() != QDialog::Accepted;
        dialog->cancelButton().click();
    }
};

TEST_F(MaterialComboActionsGolden, ABlankNameFromAComboBoxChangesNothing)
{
    // combo-empty-name: OpenRocket makes a nameless material of the blank name "  " and sets it on
    // the tube (lost when the design is saved and opened again); QtRocket's dialog keeps OK
    // disabled (bug 78), and the scenario's qtRocket state is its state before.
    const MaterialScenarioPin* const scenario = materialsScenario("combo-empty-name");
    ASSERT_NE(scenario, nullptr);
    ASSERT_EQ(scenario->steps.size(), 1U);
    const MaterialStepPin& step = scenario->steps.front();
    ASSERT_EQ(step.dialogs.size(), 1U);
    ASSERT_EQ(step.target, std::optional<std::string>("Tube Material"));
    EXPECT_EQ(step.dialogs.front().given.name, std::optional<std::string>("  "));
    EXPECT_EQ(scenario->bugs, std::vector<int>{78});

    const ConfigDialogServices    services;
    WidgetUserPrompts             widgets;
    const GuiServices             asking = services.services().withPrompts(widgets);
    const MaterialsScenarioDesign design(false);
    design.document->setSaved(scenario->before.designs.front().saved);
    expectState(design, services.services().materials(), scenario->before);
    QWidget                      host;
    const RocketComponentConfig* panel = ConfigPanelFactory::create(
        *design.document, asking, std::make_shared<ComponentSelection>(*design.tube), &host);
    const auto* const combo = panel->findChild<MaterialComboBox*>(QStringLiteral("Material"));
    ASSERT_NE(combo, nullptr);

    bool                             okEnabled  = true;
    bool                             stayedOpen = false;
    const Gui::Test::NextModalDialog answerer(
        BlankNameThenCancel{.okEnabled  = &okEnabled,
                            .stayedOpen = &stayedOpen,
                            .density    = step.dialogs.front().given.density.value_or(0.0)});
    combo->addCustomMaterialButton().click();
    QCoreApplication::processEvents();
    EXPECT_TRUE(answerer.acted());
    EXPECT_EQ(std::optional(okEnabled), scenario->qtRocketDialogOkEnabled);
    EXPECT_TRUE(stayedOpen);
    expectState(design, services.services().materials(), scenario->expected());
}

}  // namespace

}  // namespace QtRocket::Gui
