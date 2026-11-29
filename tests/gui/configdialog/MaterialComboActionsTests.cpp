// What the buttons of a material combo box's popup do (configdialog/MaterialComboActions; Java:
// the listeners of MaterialComboBox.createComboBox() and MaterialModel.addCustomMaterial(),
// MaterialModel.java:94-115): the custom material dialog's request, its answer (through
// ScriptedUserPrompts) reaching the components and the right database, from every configuration
// panel that has a material combo box; a TREE or UNDO change and the combo box's end while the
// dialog is open; "Edit materials" through the tests' RecordingPreferencesOpener.

#include "QtRocket/gui/configdialog/MaterialComboActions.h"

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ConfigDialogTestSupport.h"
#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/MaterialBinding.h"
#include "QtRocket/gui/configdialog/ConfigPanelFactory.h"
#include "QtRocket/gui/configdialog/MaterialPanel.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/GroupedSearchPopup.h"
#include "QtRocket/gui/widgets/MaterialComboBox.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "RecordingGuardHook.h"
#include "RecordingPreferencesOpener.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using MaterialComboActionsTest = Test::GuiTest;
using Test::ConfigDialogServices;
using Test::EveryKindDesign;
using Test::OffscreenPopupWarnings;
using Test::PanelHost;
using Test::RecordingGuardHook;
using Test::RecordingPreferencesOpener;
using Answer  = UserPrompts::CustomMaterialAnswer;
using Request = UserPrompts::CustomMaterialRequest;

/// Prompts that run a step of the test while the custom material dialog is open (before the
/// answer), record the dialog's parents, and answer it themselves when told to (an answer the
/// script refuses); every other question, and the dialog otherwise, goes to the script.
class OpenDialogPrompts final : public Test::ForwardingUserPrompts
{
public:
    explicit OpenDialogPrompts(UserPrompts& delegate) noexcept : ForwardingUserPrompts(delegate) { }

    /// Runs @p step while the next custom material dialog is open, once.
    void whileOpen(std::function<void()> step) { m_step = std::move(step); }
    /// The next custom material dialog answers @p answer, past the script.
    void answerDirectly(const Answer& answer) { m_direct = answer; }
    /// The parent of every custom material dialog so far.
    [[nodiscard]] const std::vector<const QWidget*>& parents() const noexcept { return m_parents; }

    [[nodiscard]] std::optional<Answer> askCustomMaterial(QWidget*       parent,
                                                          const Request& request) override
    {
        m_parents.push_back(parent);
        if (m_step)
        {
            const std::function<void()> step = std::exchange(m_step, nullptr);
            step();
        }
        if (m_direct.has_value())
        {
            return std::exchange(m_direct, std::nullopt);
        }
        return ForwardingUserPrompts::askCustomMaterial(parent, request);
    }

private:
    std::function<void()>       m_step;
    std::optional<Answer>       m_direct;
    std::vector<const QWidget*> m_parents;
};

/// The answer of a custom material @p name of @p type, @p density, @p shear and @p group, added
/// to the application's materials when @p add.
[[nodiscard]] Answer customAnswer(Material::Type type, const char* name, double density,
                                  double shear, MaterialGroup group, bool add)
{
    return {.type                = type,
            .name                = QString::fromUtf8(name),
            .density             = density,
            .inPlaneShearModulus = shear,
            .group               = group,
            .addToDatabase       = add};
}

/// Clicks @p button of a combo box's popup and lets the event loop run the combo box's request.
void clickAndRun(QPushButton& button)
{
    button.click();
    QCoreApplication::processEvents();
}

/// The body tube of @p design with a MaterialPanel of its own, over @p services.
struct TubePanel
{
    PanelHost      host;
    MaterialPanel* panel{nullptr};

    TubePanel(const EveryKindDesign& design, const GuiServices& services)
      : host(design.component(ComponentKind::BODY_TUBE))
    {
        panel = &host.make<MaterialPanel>(*design.document, services, Material::Type::BULK);
    }

    [[nodiscard]] MaterialComboBox& combo() const { return panel->materialComboBox(); }
};

TEST_F(MaterialComboActionsTest, TheRequestIsOpenRocketsDefineCustomMaterial)
{
    // MaterialModel.addCustomMaterial(): CustomMaterialDialog(window, getSelectedItem(), true,
    // false, true, "Define custom material"): the type only, Add not ticked, no note.
    const ConfigDialogServices services;
    const EveryKindDesign      design;
    const TubePanel            tube(design, services.services());
    const Request request = MaterialComboActions::customMaterialRequest(*tube.combo().binding());
    const auto&   body = dynamic_cast<const BodyTube&>(design.component(ComponentKind::BODY_TUBE));
    EXPECT_EQ(request, (Request{.title         = QStringLiteral("Define custom material"),
                                .note          = QString(),
                                .material      = body.getMaterial(),
                                .copyTypeOnly  = true,
                                .addToDatabase = false}));
    EXPECT_EQ(body.getMaterial().getName(), "Cardboard");
}

TEST_F(MaterialComboActionsTest, TheAnswerGivesTheBindingsFields)
{
    const MaterialBinding::CustomMaterialFields fields =
        MaterialComboActions::customMaterialFields(customAnswer(
            Material::Type::LINE, "Cord \u00e9", 0.004, 2.0, MaterialGroup::ELASTICS, true));
    EXPECT_EQ(fields.name, "Cord \u00e9");
    EXPECT_EQ(fields.density, 0.004);
    EXPECT_EQ(fields.inPlaneShearModulus, 2.0);
    EXPECT_EQ(fields.group, MaterialGroup::ELASTICS);
    EXPECT_TRUE(fields.addToApplication);
}

TEST_F(MaterialComboActionsTest, ACustomMaterialOfTheDesignReachesTheComponent)
{
    // From the open popup, as a user: the dialog over the combo box's window, its answer set on
    // the tube and added to the design's materials (Add unticked).
    ConfigDialogServices  services;
    const EveryKindDesign design;
    OpenDialogPrompts     prompts(services.prompts());
    const GuiServices     asking = services.services().withPrompts(prompts);
    TubePanel             tube(design, asking);
    ASSERT_TRUE(Gui::Test::showActive(tube.host.root()));
    services.prompts().answerCustomMaterial(customAnswer(Material::Type::BULK, "Combo bulk", 900,
                                                         1.2e9, MaterialGroup::PLASTICS, false));
    // Of the tube's material before (Cardboard).
    const Request expected = MaterialComboActions::customMaterialRequest(*tube.combo().binding());
    const OffscreenPopupWarnings warnings;
    tube.combo().showPopup();
    QTest::mouseClick(&tube.combo().addCustomMaterialButton(), Qt::LeftButton);
    EXPECT_FALSE(tube.combo().popupMenu().isVisible());
    EXPECT_TRUE(services.prompts().customMaterialRequests().empty());  // the next turn
    QCoreApplication::processEvents();

    ASSERT_EQ(services.prompts().customMaterialRequests().size(), 1U);
    EXPECT_EQ(services.prompts().customMaterialRequests().front(), expected);
    EXPECT_EQ(prompts.parents(), std::vector<const QWidget*>{&tube.host.root()});
    const auto& body = dynamic_cast<const BodyTube&>(design.component(ComponentKind::BODY_TUBE));
    EXPECT_EQ(body.getMaterial().toStorableString(), "BULK|Combo bulk|900.0|1.2E9|Plastics");
    EXPECT_TRUE(body.getMaterial().isUserDefined());
    EXPECT_TRUE(body.getMaterial().isDocumentMaterial());
    EXPECT_TRUE(
        design.document->getDocumentMaterials().bulkMaterials().contains(body.getMaterial()));
    EXPECT_FALSE(services.services().materials().bulkMaterials().contains(body.getMaterial()));
    EXPECT_EQ(tube.combo().currentIndex(), tube.combo().binding()->indexOf(body.getMaterial()));
    EXPECT_GE(tube.combo().currentIndex(), 0);
}

TEST_F(MaterialComboActionsTest, ACustomMaterialOfTheApplicationGoesToItsMaterials)
{
    // Add ticked: an application material (setDocumentMaterial(false)), the shock cord's line.
    ConfigDialogServices  services;
    const EveryKindDesign design;
    auto&     cord = dynamic_cast<ShockCord&>(design.component(ComponentKind::SHOCK_CORD));
    PanelHost host(cord);
    const MaterialPanel& panel =
        host.make<MaterialPanel>(*design.document, services.services(), Material::Type::LINE);
    services.prompts().answerCustomMaterial(
        customAnswer(Material::Type::LINE, "Probe cord", 0.005, 0, MaterialGroup::CUSTOM, true));
    clickAndRun(panel.materialComboBox().addCustomMaterialButton());
    EXPECT_EQ(cord.getMaterial().toStorableString(), "LINE|Probe cord|0.005|0.0|Custom");
    EXPECT_FALSE(cord.getMaterial().isDocumentMaterial());
    EXPECT_TRUE(services.services().materials().lineMaterials().contains(cord.getMaterial()));
    EXPECT_EQ(design.document->getDocumentMaterials().totalMaterialCount(), 0U);
}

TEST_F(MaterialComboActionsTest, CancelChangesNothing)
{
    ConfigDialogServices  services;
    const EveryKindDesign design;
    const TubePanel       tube(design, services.services());
    const std::size_t     materials = services.services().materials().bulkMaterials().size();
    services.prompts().answerCustomMaterial(std::nullopt);
    clickAndRun(tube.combo().addCustomMaterialButton());
    EXPECT_EQ(services.prompts().customMaterialRequests().size(), 1U);
    const auto& body = dynamic_cast<const BodyTube&>(design.component(ComponentKind::BODY_TUBE));
    EXPECT_EQ(body.getMaterial().getName(), "Cardboard");
    EXPECT_EQ(services.services().materials().bulkMaterials().size(), materials);
    EXPECT_EQ(design.document->getDocumentMaterials().totalMaterialCount(), 0U);
}

// ------------------------------------------------------------------ every site of the combo box

/// The number of material combo boxes of each kind's configuration panel, in kAllComponentKinds'
/// order (Java: the MaterialPanel of nine configurations, the parachute's canopy and shroud
/// lines, the streamer's and the fin sets' fillets; the design-tab pins have the same, see
/// material_combo_actions_golden_tests.cpp).
constexpr std::array<std::size_t, kAllComponentKinds.size()> kComboBoxes{
    0,  // ROCKET
    0,  // AXIAL_STAGE
    0,  // PARALLEL_STAGE
    0,  // POD_SET
    1,  // BODY_TUBE
    1,  // TRANSITION
    1,  // NOSE_CONE
    2,  // TRAPEZOID_FIN_SET (and its fillets)
    2,  // ELLIPTICAL_FIN_SET
    2,  // FREEFORM_FIN_SET
    1,  // TUBE_FIN_SET
    1,  // LAUNCH_LUG
    1,  // RAIL_BUTTON
    1,  // INNER_TUBE
    1,  // TUBE_COUPLER
    1,  // ENGINE_BLOCK
    1,  // CENTERING_RING
    1,  // BULKHEAD
    0,  // MASS_COMPONENT
    1,  // SHOCK_CORD
    2,  // PARACHUTE (canopy and shroud lines)
    1,  // STREAMER
};

/// The configuration panel of @p kind's first component in @p design over @p services, each of
/// its material combo boxes given a custom material (scripted on @p prompts, the n-th named
/// "Custom <n>" of the binding's type, Add ticked for the odd ones) and asked to edit the
/// materials; @p counter numbers the custom materials across the panels. Each combo box's name and
/// what it shows then, in order.
[[nodiscard]] std::vector<std::string> useEveryComboBox(const EveryKindDesign&     design,
                                                        ComponentKind              kind,
                                                        const GuiServices&         services,
                                                        Test::ScriptedUserPrompts& prompts,
                                                        int&                       counter)
{
    QWidget                      host;
    const RocketComponentConfig* panel = ConfigPanelFactory::create(
        *design.document, services, std::make_shared<ComponentSelection>(design.component(kind)),
        &host);
    std::vector<std::string> lines;
    for (const MaterialComboBox* combo : panel->findChildren<MaterialComboBox*>())
    {
        const std::shared_ptr<MaterialBinding> binding = combo->binding();
        const std::string                      name    = "Custom " + std::to_string(++counter);
        prompts.answerCustomMaterial(customAnswer(binding->getType(), name.c_str(), 7.5, 0,
                                                  MaterialGroup::CUSTOM, counter % 2 == 1));
        clickAndRun(combo->addCustomMaterialButton());
        clickAndRun(combo->editMaterialsButton());
        lines.push_back(QtStrings::toUtf8(combo->objectName()) + ": " + binding->value().getName() +
                        (binding->value().isDocumentMaterial() ? " (document)" : ""));
    }
    return lines;
}

/// The lines useEveryComboBox() gives for @p names, starting with the custom material number
/// @p first.
[[nodiscard]] std::vector<std::string> expectedSiteLines(const std::vector<std::string>& names,
                                                         int                             first)
{
    std::vector<std::string> lines;
    int                      number = first;
    for (const std::string& name : names)
    {
        lines.push_back(name + ": Custom " + std::to_string(number) +
                        (number % 2 == 1 ? "" : " (document)"));
        ++number;
    }
    return lines;
}

/// The objectNames of the material combo boxes of @p kind's panel, as the configurations name
/// them (Java's property names).
[[nodiscard]] std::vector<std::string> comboNames(ComponentKind kind)
{
    switch (kind)
    {
        case ComponentKind::TRAPEZOID_FIN_SET:
        case ComponentKind::ELLIPTICAL_FIN_SET:
        case ComponentKind::FREEFORM_FIN_SET:
            return {"Material", "FilletMaterial"};
        case ComponentKind::PARACHUTE:
            return {"Material", "LineMaterial"};
        default:
            return std::vector<std::string>(kComboBoxes.at(static_cast<std::size_t>(kind)),
                                            "Material");
    }
}

/// Expects every material combo box of every panel to offer both entries (see
/// useEveryComboBox()).
void expectEverySite(const EveryKindDesign& design, ConfigDialogServices& services)
{
    int counter = 0;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        const int                      first = counter + 1;
        const std::vector<std::string> lines =
            useEveryComboBox(design, kind, services.services(), services.prompts(), counter);
        EXPECT_EQ(lines, expectedSiteLines(comboNames(kind), first)) << componentKindName(kind);
    }
    EXPECT_EQ(counter, 21);
    // One request to the opener per combo box, each for the design's Materials tab.
    const std::vector<RecordingPreferencesOpener::Request> opened(
        21, {.document = design.document.get(), .tab = PreferencesTab::MATERIALS});
    EXPECT_EQ(services.preferencesOpener().requests(), opened);
}

TEST_F(MaterialComboActionsTest, EveryMaterialComboBoxOffersBothEntries)
{
    ConfigDialogServices  services;
    const EveryKindDesign design;
    expectEverySite(design, services);
}

// ---------------------------------------------------------------- changes while the dialog is open

TEST_F(MaterialComboActionsTest, ATreeChangeWhileTheDialogIsOpenDropsTheAnswer)
{
    // The selection ends (Rocket's TREE change): nothing is added nor set (proved under ASan).
    ConfigDialogServices   services;
    const EveryKindDesign  design;
    OpenDialogPrompts      prompts(services.prompts());
    const GuiServices      asking = services.services().withPrompts(prompts);
    const TubePanel        tube(design, asking);
    const RocketComponent& body  = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&       stage = design.component(ComponentKind::AXIAL_STAGE);
    prompts.whileOpen([&stage] { std::ignore = stage.addChild(std::make_unique<BodyTube>()); });
    services.prompts().answerCustomMaterial(
        customAnswer(Material::Type::BULK, "Late", 900, 0, MaterialGroup::CUSTOM, true));
    const std::size_t materials = services.services().materials().bulkMaterials().size();
    clickAndRun(tube.combo().addCustomMaterialButton());
    EXPECT_EQ(prompts.parents().size(), 1U);
    EXPECT_FALSE(tube.combo().binding()->isValid());
    EXPECT_EQ(services.services().materials().bulkMaterials().size(), materials);
    EXPECT_EQ(dynamic_cast<const BodyTube&>(body).getMaterial().getName(), "Cardboard");
}

TEST_F(MaterialComboActionsTest, AnUndoWhileTheDialogIsOpenDropsTheAnswer)
{
    // Rocket::loadFrom() replaces every component: the binding's selection ends.
    ConfigDialogServices  services;
    const EveryKindDesign design;
    OpenDialogPrompts     prompts(services.prompts());
    const GuiServices     asking = services.services().withPrompts(prompts);
    const TubePanel       tube(design, asking);
    auto& body = dynamic_cast<BodyTube&>(design.component(ComponentKind::BODY_TUBE));
    design.document->addUndoPosition("Modify body tube");
    body.setLength(0.5);
    prompts.whileOpen([&design] { design.document->undo(); });
    services.prompts().answerCustomMaterial(
        customAnswer(Material::Type::BULK, "Late", 900, 0, MaterialGroup::CUSTOM, false));
    clickAndRun(tube.combo().addCustomMaterialButton());
    EXPECT_FALSE(tube.combo().binding()->isValid());
    EXPECT_EQ(design.document->getDocumentMaterials().totalMaterialCount(), 0U);
}

TEST_F(MaterialComboActionsTest, TheComboBoxDestroyedWhileTheDialogIsOpenDropsTheAnswer)
{
    // The configuration dialog closed while the dialog was open (proved under ASan).
    ConfigDialogServices  services;
    const EveryKindDesign design;
    OpenDialogPrompts     prompts(services.prompts());
    const GuiServices     asking = services.services().withPrompts(prompts);
    auto                  tube   = std::make_unique<TubePanel>(design, asking);
    QPushButton&          button = tube->combo().addCustomMaterialButton();
    prompts.whileOpen([&tube] { tube.reset(); });
    services.prompts().answerCustomMaterial(
        customAnswer(Material::Type::BULK, "Late", 900, 0, MaterialGroup::CUSTOM, false));
    clickAndRun(button);
    EXPECT_EQ(tube, nullptr);
    EXPECT_EQ(prompts.parents().size(), 1U);
    EXPECT_EQ(design.document->getDocumentMaterials().totalMaterialCount(), 0U);
    const auto& body = dynamic_cast<const BodyTube&>(design.component(ComponentKind::BODY_TUBE));
    EXPECT_EQ(body.getMaterial().getName(), "Cardboard");
}

TEST_F(MaterialComboActionsTest, NothingIsAskedOnceTheSelectionEnded)
{
    // The selection ended between the click and the request's turn: no question (the script
    // has no answer; one asked would fail the test).
    const ConfigDialogServices services;
    const EveryKindDesign      design;
    const TubePanel            tube(design, services.services());
    tube.combo().addCustomMaterialButton().click();
    tube.combo().editMaterialsButton().click();
    std::ignore =
        design.component(ComponentKind::AXIAL_STAGE).addChild(std::make_unique<BodyTube>());
    QCoreApplication::processEvents();
    EXPECT_TRUE(services.prompts().customMaterialRequests().empty());
    EXPECT_TRUE(services.preferencesOpener().requests().empty());
}

TEST_F(MaterialComboActionsTest, AnErrorOfTheAnswerIsReportedWithTheComboBoxsName)
{
    // A blank name, which the dialog never answers (OK is disabled: OpenRocket bug 78), is a
    // BugError of the binding, reported through Guard.
    ConfigDialogServices     services;
    const EveryKindDesign    design;
    OpenDialogPrompts        prompts(services.prompts());
    const GuiServices        asking = services.services().withPrompts(prompts);
    const TubePanel          tube(design, asking);
    const RecordingGuardHook hook;
    prompts.answerDirectly(
        customAnswer(Material::Type::BULK, "  ", 900, 0, MaterialGroup::CUSTOM, false));
    clickAndRun(tube.combo().addCustomMaterialButton());
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Material"));
    // And an answer of another type than the combo box's.
    prompts.answerDirectly(
        customAnswer(Material::Type::LINE, "Cord", 0.1, 0, MaterialGroup::CUSTOM, false));
    clickAndRun(tube.combo().addCustomMaterialButton());
    EXPECT_EQ(hook.failures().size(), 2U);
    EXPECT_EQ(design.document->getDocumentMaterials().totalMaterialCount(), 0U);
}

// ------------------------------------------------------------------------------ Edit materials

TEST_F(MaterialComboActionsTest, EditMaterialsOpensTheMaterialsPreferences)
{
    // Java: PreferencesDialog.showPreferences(frame, TAB_MATERIALS) for the design's frame.
    const ConfigDialogServices services;
    const EveryKindDesign      design;
    const TubePanel            tube(design, services.services());
    clickAndRun(tube.combo().editMaterialsButton());
    EXPECT_EQ(services.preferencesOpener().requests(),
              (std::vector<RecordingPreferencesOpener::Request>{
                  {.document = design.document.get(), .tab = PreferencesTab::MATERIALS}}));
    EXPECT_TRUE(services.prompts().customMaterialRequests().empty());
}

TEST_F(MaterialComboActionsTest, EditMaterialsWithoutAnOpenerDoesNothing)
{
    const ConfigDialogServices services;
    const EveryKindDesign      design;
    GuiServices                without = services.services();
    without.setPreferencesOpener(nullptr);
    const TubePanel tube(design, without);
    clickAndRun(tube.combo().editMaterialsButton());
    EXPECT_TRUE(services.preferencesOpener().requests().empty());
}

}  // namespace

}  // namespace QtRocket::Gui
