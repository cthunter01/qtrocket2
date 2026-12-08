#include "QtRocket/gui/dialogs/PreferencesDialog.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTableView>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/dialogs/DefaultUnitSelector.h"
#include "QtRocket/gui/dialogs/DesignPreferencesPanel.h"
#include "QtRocket/gui/dialogs/GeneralPreferencesPanel.h"
#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/LaunchPreferencesPanel.h"
#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/dialogs/PrefChoiceSelector.h"
#include "QtRocket/gui/dialogs/SimulationPreferencesPanel.h"
#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"
#include "QtRocket/gui/dialogs/UnitsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/WarningsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/simulation/RecoveryWarningsPanel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConditionsPanel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/gui/widgets/NumberSpinBox.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialPreferences.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Strings.h"
#include "RecordingThemeController.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "dialogs/PreferencesPagePins.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Kind      = Gui::Test::ScriptedUserPrompts::Kind;
using Tab       = PreferencesTab;
using Theme     = ThemeController::Theme;
using UserFiles = GeneralPreferencesPanel::UserFiles;

/// Delivers the posted events until the layouts and the figure are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QCoreApplication::processEvents();
    }
}

/// The units node of @p preferences as "GROUP=unit", sorted.
[[nodiscard]] std::vector<std::string> storedUnits(Preferences& preferences)
{
    std::vector<std::string> units;
    const Preferences&       node = preferences.getNode(PreferenceKeys::kUnitsNode);
    for (const std::string& key : node.keys())
    {
        units.push_back(key + '=' + node.get(key).value_or("<none>"));
    }
    return units;
}

/// The name of the default unit of @p group.
[[nodiscard]] std::string defaultUnit(UnitGroupId group)
{
    return unitGroup(group).getDefaultUnit().getUnit();
}

/// The open documents of a General page: @p document.
[[nodiscard]] GeneralPreferencesPanel::OpenDocuments onlyDocument(OpenRocketDocument& document)
{
    return [&document] { return std::vector<OpenRocketDocument*>{&document}; };
}

/// The node "userMaterials" of @p preferences as "key=value" lines, in key order (the materials
/// pins' "preferences" lines); none when it does not exist.
[[nodiscard]] std::vector<std::string> storedUserMaterials(const Preferences& preferences)
{
    std::vector<std::string> lines;
    const Preferences* const node = preferences.findNode(PreferenceKeys::kUserMaterialsNode);
    if (node == nullptr)
    {
        return lines;
    }
    for (const std::string& key : node->keys())
    {
        lines.push_back(key + '=' + node->get(key).value_or("<none>"));
    }
    return lines;
}

/// The names of the user-defined materials of @p materials, every type, in each database's order.
[[nodiscard]] std::vector<std::string> userMaterialNames(const MaterialStorage& materials)
{
    std::vector<std::string> names;
    for (const Material::Type type :
         {Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE})
    {
        for (const Material& material : materials.database(type))
        {
            if (material.isUserDefined())
            {
                names.push_back(material.getName());
            }
        }
    }
    return names;
}

/// A user-defined bulk material of the Custom group (the materials pins' scenarios').
[[nodiscard]] Material customBulkMaterial(std::string name, double density)
{
    return Material::newMaterial(Material::Type::BULK, std::move(name), density, 0.0,
                                 MaterialGroup::CUSTOM, true, false);
}

/// The first row of the material named @p name on @p page, -1 for none.
[[nodiscard]] int materialRow(const MaterialEditPanel& page, std::string_view name)
{
    for (int row = 0; row < page.model().rowCount(); ++row)
    {
        if (page.model().material(row).getName() == name)
        {
            return row;
        }
    }
    return -1;
}

/// Expects every tab of @p dialog at Java's index (PreferencesDialog.TAB_*) with its page.
void expectEveryTabAtJavasIndex(const PreferencesDialog& dialog)
{
    const QTabWidget& tabs = *dialog.tabs();
    for (const Tab tab : {Tab::GENERAL, Tab::UI, Tab::DESIGN, Tab::SIMULATION, Tab::WARNINGS,
                          Tab::LAUNCH, Tab::UNITS, Tab::MATERIALS, Tab::GRAPHICS})
    {
        const int index = static_cast<int>(tab);
        ASSERT_NE(dialog.page(tab), nullptr) << "tab " << index;
        EXPECT_EQ(tabs.widget(index), dialog.page(tab)) << "tab " << index;
    }
}

/// The test's services (a store in memory, scripted questions), a design view of a new design
/// when the test makes one, and the dialog the test makes.
class PreferencesDialogTest : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_dialog.reset();
        m_livePanel.reset();
        m_liveDesign.reset();
        m_panel.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] InMemoryPreferences& preferences() noexcept { return m_services.preferences(); }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept
    {
        return m_services.prompts();
    }

    [[nodiscard]] MaterialStorage& materials() const noexcept
    {
        return m_services.services().materials();
    }
    [[nodiscard]] Gui::Test::RecordingThemeController& themes() noexcept
    {
        return m_services.themeController();
    }

    /// The design view of the test's new design, 800 x 300 pixels and shown.
    RocketPanel& makePanel()
    {
        m_panel = std::make_unique<RocketPanel>(*m_document, preferences(), nullptr);
        m_panel->resize(RocketPanel::kPreferredSize);
        m_panel->show();
        settle();
        return *m_panel;
    }

    /// A second design window's view (unshown), of "A simple model rocket", over the test's
    /// services, whose 3D view is made and switched to 3D on the services' headless backend
    /// (RocketPanel::makeView3D(), View3D::startRendering()): a live 3D view, its configuration
    /// made from the store as it is now.
    View3D& makeLiveView3D()
    {
        constexpr QSize kViewSize{400, 200};
        m_liveDesign = std::make_unique<Gui::Test::ExampleDesign>(
            Gui::Test::ExampleDesign::kSimpleModelRocket);
        m_livePanel =
            std::make_unique<RocketPanel>(m_liveDesign->document(), preferences(), nullptr);
        m_livePanel->setView3DServices(m_services.services());
        View3D& view = m_livePanel->makeView3D();
        view.resize(kViewSize);
        view.startRendering();
        return view;
    }

    /// The dialog over the test's services, its design and its design views (the test's and the
    /// live 3D view's, those it made), its General pages in m_general, on @p tab, not shown.
    PreferencesDialog& makeDialog(Tab tab = Tab::GENERAL)
    {
        m_dialog = std::make_unique<PreferencesDialog>(
            m_services.services(), *m_document,
            [this] {
                std::vector<RocketPanel*> panels;
                for (const std::unique_ptr<RocketPanel>* panel : {&m_panel, &m_livePanel})
                {
                    if (*panel != nullptr)
                    {
                        panels.push_back(panel->get());
                    }
                }
                return panels;
            },
            m_general, tab, nullptr);
        return *m_dialog;
    }

    /// Expects the dialog made on each tab to open on that tab's page.
    void expectEveryTabOpensOnItsPage()
    {
        for (const Tab tab : {Tab::GENERAL, Tab::UI, Tab::DESIGN, Tab::SIMULATION, Tab::WARNINGS,
                              Tab::LAUNCH, Tab::UNITS, Tab::MATERIALS, Tab::GRAPHICS})
        {
            const PreferencesDialog& dialog = makeDialog(tab);
            EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.page(tab))
                << "tab " << static_cast<int>(tab);
        }
    }

    /// The store follows the user materials of materials() from now on, as the application's
    /// (ApplicationContext's storeUserMaterialChanges()), until the test ends.
    void storeUserMaterials()
    {
        m_materialChanges = storeUserMaterialChanges(materials(), preferences());
    }

    Gui::Test::TestGuiServices           m_services;
    GeneralPreferencesPanel::Environment m_general;
    /// The design of the dialog's window (its Materials page's).
    std::unique_ptr<OpenRocketDocument> m_document = OpenRocketDocumentFactory::createNewRocket();
    std::array<Signal<const Material&>::ScopedConnection, 2> m_materialChanges;
    std::unique_ptr<RocketPanel>                             m_panel;
    std::unique_ptr<Gui::Test::ExampleDesign>                m_liveDesign;
    std::unique_ptr<RocketPanel>                             m_livePanel;
    std::unique_ptr<PreferencesDialog>                       m_dialog;
};

// ==================================================================== PreferencesDialogTest

TEST_F(PreferencesDialogTest, ApplyStoresDefaultUnitsAndRefreshesTheVisibleRocket)
{
    // Port of PreferencesDialogTest.applyStoresDefaultUnitsAndRefreshesTheVisibleRocket: Java
    // verifies the calls on mocks; here their effects are checked.
    RocketPanel& panel = makePanel();
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit(std::string_view{"in"}));
    panel.figure().setMinimumSize(QSize(1, 1));
    preferences().setDefaultFlightConfigName("Flight {motors}");
    const QSignalSpy                  extras(&panel.physics(), &DesignPhysics::updated);
    const std::array<RocketPanel*, 1> panels{&panel};

    PreferencesDialog::storeAndApplyPreferences(preferences(), panels);

    // verify(preferences).storeDefaultUnits(): OpenRocket's units node (PreferencesProbe).
    EXPECT_EQ(
        storedUnits(preferences()),
        Gui::Test::transcriptOf(Gui::Test::PreferencesPagePins::kStoredUnitsWithLengthInches));
    // verify(rocketPanel).updateExtras()
    EXPECT_EQ(extras.count(), 1);
    // verify(rocketPanel).updateFigures(): the figure asks for its canvas again.
    EXPECT_EQ(panel.figure().minimumSize(), panel.figure().canvasSize());
    // verify(rocketPanel).updateRulers()
    EXPECT_EQ(panel.scrollArea().rulerUnit().getUnit(), "in");
    // QtRocket's addition: the configuration names (ConfigurationComboBox::refresh()).
    EXPECT_EQ(panel.configurationSelector().itemText(0), QStringLiteral("Flight No motors"));
    UnitGroup::resetDefaultUnits();
}

TEST_F(PreferencesDialogTest, ApplyStoresDefaultUnitsWithoutAnOpenRocketFrame)
{
    // Port of PreferencesDialogTest.applyStoresDefaultUnitsWithoutAnOpenRocketFrame.
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit(std::string_view{"in"}));
    PreferencesDialog::storeAndApplyPreferences(preferences(), {});
    // verify(preferences).storeDefaultUnits()
    EXPECT_EQ(
        storedUnits(preferences()),
        Gui::Test::transcriptOf(Gui::Test::PreferencesPagePins::kStoredUnitsWithLengthInches));
    UnitGroup::resetDefaultUnits();
}

// ======================================================================== the dialog itself

TEST_F(PreferencesDialogTest, HasJavasTitleTabsAndButtons)
{
    const PreferencesDialog& dialog = makeDialog();
    EXPECT_EQ(dialog.objectName(), QStringLiteral("preferencesDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Preferences"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);

    // Java's order and tooltips (PreferencesDialog.java:78-110, messages.properties: pref.dlg.tab.*
    // and SimulationConfigDialog.tab.Warnings; Design, Simulation, Launch, Warnings and Graphics
    // have their title as their tooltip).
    const QTabWidget& tabs = *dialog.tabs();
    ASSERT_EQ(tabs.count(), 9);
    EXPECT_EQ(tabs.tabText(0), QStringLiteral("General"));
    EXPECT_EQ(tabs.tabToolTip(0), QStringLiteral("Miscellaneous options"));
    EXPECT_EQ(tabs.widget(0), dialog.generalPage());
    EXPECT_EQ(tabs.tabText(1), QStringLiteral("UI"));
    EXPECT_EQ(tabs.tabToolTip(1), QStringLiteral("Options related to the user interface."));
    EXPECT_EQ(tabs.widget(1), dialog.uiPage());
    EXPECT_EQ(tabs.tabText(2), QStringLiteral("Design"));
    EXPECT_EQ(tabs.tabToolTip(2), QStringLiteral("Design"));
    EXPECT_EQ(tabs.widget(2), dialog.designPage());
    EXPECT_EQ(tabs.tabText(3), QStringLiteral("Simulation"));
    EXPECT_EQ(tabs.tabToolTip(3), QStringLiteral("Simulation"));
    EXPECT_EQ(tabs.widget(3), dialog.simulationPage());
    EXPECT_EQ(tabs.tabText(4), QStringLiteral("Warnings"));
    EXPECT_EQ(tabs.tabToolTip(4), QStringLiteral("Warnings"));
    EXPECT_EQ(tabs.widget(4), dialog.warningsPage());
    EXPECT_EQ(tabs.tabText(5), QStringLiteral("Launch"));
    EXPECT_EQ(tabs.tabToolTip(5), QStringLiteral("Launch"));
    EXPECT_EQ(tabs.widget(5), dialog.launchPage());
    EXPECT_EQ(tabs.tabText(6), QStringLiteral("Units"));
    EXPECT_EQ(tabs.tabToolTip(6), QStringLiteral("Default units"));
    EXPECT_EQ(tabs.widget(6), dialog.unitsPage());
    EXPECT_EQ(tabs.tabText(7), QStringLiteral("Materials"));
    EXPECT_EQ(tabs.tabToolTip(7), QStringLiteral("Custom materials"));
    EXPECT_EQ(tabs.widget(7), dialog.materialsPage());
    EXPECT_EQ(tabs.tabText(8), QStringLiteral("Graphics"));
    EXPECT_EQ(tabs.tabToolTip(8), QStringLiteral("Graphics"));
    EXPECT_EQ(tabs.widget(8), dialog.graphicsPage());
    EXPECT_EQ(tabs.currentIndex(), 0);

    EXPECT_EQ(dialog.cancelButton()->text(), QStringLiteral("Cancel"));
    EXPECT_EQ(dialog.cancelButton()->toolTip(),
              QStringLiteral("Discard changes and close the dialog"));
    EXPECT_EQ(dialog.applyButton()->text(), QStringLiteral("Apply"));
    EXPECT_EQ(dialog.applyButton()->toolTip(),
              QStringLiteral("Apply changes without closing the dialog"));
    EXPECT_EQ(dialog.okButton()->text(), QStringLiteral("OK"));
    EXPECT_EQ(dialog.okButton()->toolTip(), QStringLiteral("Keep changes and close the dialog"));
    EXPECT_TRUE(dialog.okButton()->isDefault());
    EXPECT_FALSE(dialog.isClosed());
}

TEST_F(PreferencesDialogTest, OpensOnTheTabAskedFor)
{
    {
        const PreferencesDialog& dialog = makeDialog(Tab::UNITS);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.unitsPage());
    }
    {
        const PreferencesDialog& dialog = makeDialog(Tab::SIMULATION);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.simulationPage());
    }
    {
        const PreferencesDialog& dialog = makeDialog(Tab::WARNINGS);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.warningsPage());
    }
    {
        const PreferencesDialog& dialog = makeDialog(Tab::LAUNCH);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.launchPage());
    }
    {
        const PreferencesDialog& dialog = makeDialog(Tab::DESIGN);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.designPage());
    }
}

TEST_F(PreferencesDialogTest, OpensOnTheTabsOfMilestoneFive)
{
    {
        const PreferencesDialog& dialog = makeDialog(Tab::UI);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.uiPage());
    }
    {
        const PreferencesDialog& dialog = makeDialog(Tab::MATERIALS);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.materialsPage());
    }
    {
        const PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
        EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.graphicsPage());
    }
}

TEST_F(PreferencesDialogTest, EveryTabIsAtJavasIndexWithItsPage)
{
    // PreferencesDialog.TAB_GENERAL 0, TAB_UI 1, ..., TAB_UNITS 6, TAB_MATERIALS 7, TAB_GRAPHICS 8.
    EXPECT_EQ(static_cast<int>(Tab::UI), 1);
    EXPECT_EQ(static_cast<int>(Tab::UNITS), 6);
    EXPECT_EQ(static_cast<int>(Tab::MATERIALS), 7);
    EXPECT_EQ(static_cast<int>(Tab::GRAPHICS), 8);
    expectEveryTabAtJavasIndex(makeDialog());
    expectEveryTabOpensOnItsPage();
}

TEST_F(PreferencesDialogTest, ThePagesOfMilestoneFiveAreOverTheDialogsServicesAndDesign)
{
    // The UI page applies a theme through the services' ThemeController, the Materials page is
    // over the window's design and the application's materials, the Graphics page asks the
    // dialog's prompts; making them stores nothing.
    materials().addMaterial(customBulkMaterial("Application material", 100.0));
    const InMemoryPreferences before(preferences());
    const PreferencesDialog&  dialog = makeDialog();
    EXPECT_EQ(preferences(), before);
    EXPECT_EQ(dialog.snapshot(), preferences());
    EXPECT_EQ(dialog.uiPage()->defaultFontSize(), UIPreferencesPanel::applicationFontSize());
    EXPECT_GE(materialRow(*dialog.materialsPage(), "Application material"), 0);

    Gui::Test::chooseItem(dialog.uiPage()->themesCombo(), 1);  // Dark
    EXPECT_EQ(themes().appliedThemes(), std::vector<Theme>{Theme::DARK});
    EXPECT_EQ(UiPreferences::theme(preferences()), Theme::DARK);

    dialog.graphicsPage()->systemRadio().click();
    EXPECT_EQ(preferences().get(GuiPreferenceKeys::kDecalEditorPreference), "<SYSTEM>");
}

TEST_F(PreferencesDialogTest, ApplyStoresRefreshesAndTakesANewSnapshot)
{
    const RocketPanel&       panel  = makePanel();
    const PreferencesDialog& dialog = makeDialog(Tab::UNITS);
    Gui::Test::chooseItem(*dialog.unitsPage()->unitSelector(UnitGroupId::LENGTH), 3);  // in
    dialog.generalPage()->openLastDesign()->click();
    EXPECT_EQ(preferences().findNode(PreferenceKeys::kUnitsNode), nullptr);
    EXPECT_EQ(panel.scrollArea().rulerUnit().getUnit(), "cm");

    dialog.applyButton()->click();
    EXPECT_FALSE(dialog.isClosed());
    EXPECT_EQ(preferences().getNode(PreferenceKeys::kUnitsNode).get("LENGTH"), "in");
    EXPECT_EQ(panel.scrollArea().rulerUnit().getUnit(), "in");
    EXPECT_EQ(dialog.snapshot(), preferences());
    UnitGroup::resetDefaultUnits();
}

TEST_F(PreferencesDialogTest, OkStoresRefreshesAndCloses)
{
    const RocketPanel&       panel  = makePanel();
    const PreferencesDialog& dialog = makeDialog(Tab::UNITS);
    Gui::Test::chooseItem(*dialog.unitsPage()->unitSelector(UnitGroupId::LENGTH), 2);  // m
    dialog.okButton()->click();
    EXPECT_TRUE(dialog.isClosed());
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(preferences().getNode(PreferenceKeys::kUnitsNode).get("LENGTH"), "m");
    EXPECT_EQ(panel.scrollArea().rulerUnit().getUnit(), "m");
    // No question.
    EXPECT_TRUE(prompts().prompts().empty());
    UnitGroup::resetDefaultUnits();
}

TEST_F(PreferencesDialogTest, EscapeAndTheCloseButtonStoreAsOkDoes)
{
    // Java: both dispose the dialog, whose windowClosed listener stores (storePreferences is
    // still true).
    PreferencesDialog& dialog = makeDialog(Tab::UNITS);
    ASSERT_TRUE(Gui::Test::showActive(dialog));
    Gui::Test::chooseItem(*dialog.unitsPage()->unitSelector(UnitGroupId::MASS), 1);  // kg
    QTest::keyClick(&dialog, Qt::Key_Escape);
    EXPECT_TRUE(dialog.isClosed());
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(preferences().getNode(PreferenceKeys::kUnitsNode).get("MASS"), "kg");
    EXPECT_TRUE(prompts().prompts().empty());

    m_dialog.reset();
    UnitGroup::resetDefaultUnits();
    preferences().reset();
    PreferencesDialog& closed = makeDialog(Tab::UNITS);
    ASSERT_TRUE(Gui::Test::showActive(closed));
    Gui::Test::chooseItem(*closed.unitsPage()->unitSelector(UnitGroupId::MASS), 1);
    EXPECT_TRUE(closed.close());
    EXPECT_TRUE(closed.isClosed());
    EXPECT_EQ(preferences().getNode(PreferenceKeys::kUnitsNode).get("MASS"), "kg");
    UnitGroup::resetDefaultUnits();
}

TEST_F(PreferencesDialogTest, CancelAsksThenRestoresTheSnapshotAndTheUnits)
{
    // A store whose units were applied before (the "units" node holds them).
    preferences().storeDefaultUnits();
    preferences().setShowMarkers(true);
    const InMemoryPreferences before(preferences());
    const RocketPanel&        panel  = makePanel();
    const PreferencesDialog&  dialog = makeDialog(Tab::UNITS);
    Gui::Test::chooseItem(*dialog.unitsPage()->unitSelector(UnitGroupId::LENGTH), 3);  // in
    dialog.generalPage()->openLastDesign()->click();
    dialog.designPage()->showMarkers()->click();
    dialog.applyButton()->click();
    const InMemoryPreferences applied(preferences());
    Gui::Test::chooseItem(*dialog.unitsPage()->unitSelector(UnitGroupId::LENGTH), 5);  // ft
    Gui::Test::chooseItem(*dialog.designPage()->stageInsertPosition(), 2);

    prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    dialog.cancelButton()->click();
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, Kind::DISCARD_CHANGES);
    EXPECT_EQ(prompts().prompts().front().texts, QStringList{QStringLiteral("PREFERENCE_CHANGES")});
    EXPECT_TRUE(dialog.isClosed());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    // Back to the Apply: the store as it was then and its units in force, the design view
    // refreshed with them.
    // The confirmation's preference is written back as the dialog closes (Java's windowClosed).
    InMemoryPreferences expected(applied);
    expected.setShowDiscardPreferencesConfirmation(true);
    EXPECT_EQ(preferences(), expected);
    EXPECT_NE(preferences(), before);
    EXPECT_EQ(defaultUnit(UnitGroupId::LENGTH), "in");
    EXPECT_EQ(panel.scrollArea().rulerUnit().getUnit(), "in");
    UnitGroup::resetDefaultUnits();
}

TEST_F(PreferencesDialogTest, CancelPutsBackTheUnitsOfAStoreThatHoldsNone)
{
    // The user's decision U4: OpenRocket only loads the snapshot's units, which leaves "ft" in
    // force here, where the store holds no units.
    PreferencesDialog& dialog = makeDialog(Tab::UNITS);
    Gui::Test::chooseItem(*dialog.unitsPage()->unitSelector(UnitGroupId::LENGTH), 5);  // ft
    EXPECT_EQ(defaultUnit(UnitGroupId::LENGTH), "ft");
    preferences().setShowDiscardPreferencesConfirmation(false);
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(defaultUnit(UnitGroupId::LENGTH), "cm");
    EXPECT_EQ(preferences().findNode(PreferenceKeys::kUnitsNode), nullptr);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(PreferencesDialogTest, CancelAnsweredNoChangesNothing)
{
    PreferencesDialog& dialog = makeDialog();
    dialog.generalPage()->openLastDesign()->click();
    prompts().answerDiscardChanges({.discard = false, .doNotAskAgain = false});
    EXPECT_FALSE(dialog.cancel());
    EXPECT_FALSE(dialog.isClosed());
    EXPECT_TRUE(preferences().isAutoOpenLastDesignOnStartupEnabled());
    EXPECT_TRUE(preferences().isShowDiscardPreferencesConfirmation());
}

TEST_F(PreferencesDialogTest, DontAskAgainTurnsTheQuestionOffWhateverTheAnswer)
{
    PreferencesDialog& dialog = makeDialog();
    dialog.generalPage()->openLastDesign()->click();
    prompts().answerDiscardChanges({.discard = false, .doNotAskAgain = true});
    EXPECT_FALSE(dialog.cancel());
    EXPECT_FALSE(dialog.isClosed());
    EXPECT_FALSE(preferences().isShowDiscardPreferencesConfirmation());
    // The second Cancel asks nothing; the confirmation's preference survives the restore.
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(prompts().prompts().size(), 1U);
    EXPECT_FALSE(preferences().isAutoOpenLastDesignOnStartupEnabled());
    EXPECT_EQ(preferences().get(PreferenceKeys::kShowDiscardPreferencesConfirmation), "false");
}

TEST_F(PreferencesDialogTest, TheConfirmationsBoxSurvivesCancel)
{
    PreferencesDialog& dialog = makeDialog();
    dialog.generalPage()->showDiscardConfirmation()->click();
    dialog.designPage()->showDiscardConfirmation()->click();
    // Unticked, so Cancel asks nothing.
    EXPECT_TRUE(dialog.cancel());
    EXPECT_TRUE(prompts().prompts().empty());
    EXPECT_EQ(preferences().get(PreferenceKeys::kShowDiscardPreferencesConfirmation), "false");
    EXPECT_EQ(preferences().get(PreferenceKeys::kShowDiscardConfirmation), std::nullopt);
}

TEST_F(PreferencesDialogTest, OkWritesTheConfirmationsPreference)
{
    // Java's windowClosed listener writes it back on every close.
    PreferencesDialog& dialog = makeDialog();
    dialog.accept();
    EXPECT_EQ(preferences().get(PreferenceKeys::kShowDiscardPreferencesConfirmation), "true");
}

TEST_F(PreferencesDialogTest, CancelRemovesWhatWasStoredAfterTheSnapshot)
{
    // PreferencesStore's deviation: OpenRocket's import of its snapshot keeps a key it lacks.
    PreferencesDialog& dialog = makeDialog();
    preferences().put("AddedKey", "added");
    preferences().setShowDiscardPreferencesConfirmation(false);
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(preferences().get("AddedKey"), std::nullopt);
}

TEST_F(PreferencesDialogTest, CancelPutsBackTheGraphicsPagesEditorChoice)
{
    // The Graphics page stores each choice at once; Cancel restores the snapshot: the choice of
    // the dialog's opening comes back (Java's import of its snapshot puts back a key it holds),
    // and one stored where the snapshot held none goes (PreferencesStore's deviation).
    preferences().put(GuiPreferenceKeys::kDecalEditorPreference, "<SYSTEM>");
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
    dialog.graphicsPage()->commandRadio().click();
    dialog.graphicsPage()->commandText().setText(QStringLiteral("editor %%"));
    EXPECT_EQ(preferences().get(GuiPreferenceKeys::kDecalEditorPreference), "editor %%");
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(preferences().get(GuiPreferenceKeys::kDecalEditorPreference), "<SYSTEM>");

    preferences().remove(GuiPreferenceKeys::kDecalEditorPreference);
    PreferencesDialog& next = makeDialog(Tab::GRAPHICS);
    next.graphicsPage()->systemRadio().click();
    EXPECT_EQ(preferences().get(GuiPreferenceKeys::kDecalEditorPreference), "<SYSTEM>");
    EXPECT_TRUE(next.cancel());
    EXPECT_EQ(preferences().get(GuiPreferenceKeys::kDecalEditorPreference), std::nullopt);
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesShowsThePreferencesAnew)
{
    preferences().setAutoOpenLastDesignOnStartup(true);
    preferences().setDefaultMach(0.5);
    const PreferencesDialog&                   dialog = makeDialog(Tab::UNITS);
    const QPointer<GeneralPreferencesPanel>    oldGeneral(dialog.generalPage());
    const QPointer<SimulationPreferencesPanel> oldSimulation(dialog.simulationPage());
    const QPointer<WarningsPreferencesPanel>   oldWarnings(dialog.warningsPage());
    const QPointer<LaunchPreferencesPanel>     oldLaunch(dialog.launchPage());
    preferences().setTimeStep(0.02);
    preferences().setRecoverySpeedWarning(33);
    preferences().setLaunchLatitude(45);
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit(std::string_view{"in"}));

    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    // Closed as by OK (Java's dispose()) and shown anew: new pages on the General tab, which
    // show the reset store, and a new snapshot.
    EXPECT_FALSE(dialog.isClosed());
    EXPECT_NE(dialog.generalPage(), oldGeneral.data());
    EXPECT_NE(dialog.simulationPage(), oldSimulation.data());
    EXPECT_NE(dialog.warningsPage(), oldWarnings.data());
    EXPECT_NE(dialog.launchPage(), oldLaunch.data());
    EXPECT_EQ(dialog.tabs()->count(), 9);
    EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.generalPage());
    EXPECT_FALSE(dialog.generalPage()->openLastDesign()->isChecked());
    EXPECT_EQ(dialog.designPage()->defaultMachSpinner()->text(), QStringLiteral("0.300"));
    EXPECT_EQ(dialog.unitsPage()->unitSelector(UnitGroupId::LENGTH)->currentText(),
              QStringLiteral("cm"));
    // The new pages of Milestone 4 show the reset store too.
    EXPECT_EQ(dialog.simulationPage()->timeStep().spinBox->text(), QStringLiteral("0.05"));
    EXPECT_EQ(dialog.warningsPage()->recoveryWarnings().highSpeedThreshold().spinBox->text(),
              QStringLiteral("20"));
    EXPECT_EQ(dialog.launchPage()->conditions().latitude().spinBox->text(),
              QStringLiteral("28.61"));
    // The store: the factory units, and the confirmation's preference written back on closing
    // (the new launch preferences found the factory wind and stored nothing).
    EXPECT_EQ(preferences().keys(), std::vector<std::string>{"IgnoreDiscardPreferencesWarning"});
    EXPECT_EQ(preferences().childrenNames(), std::vector<std::string>{"units"});
    EXPECT_EQ(dialog.snapshot(), preferences());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(oldGeneral.isNull());
    EXPECT_TRUE(oldSimulation.isNull());
    EXPECT_TRUE(oldWarnings.isNull());
    EXPECT_TRUE(oldLaunch.isNull());
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesMakesThePagesOfMilestoneFiveAnew)
{
    UiPreferences::setUiScale(preferences(), 1.5);
    const PreferencesDialog&                 dialog = makeDialog(Tab::GRAPHICS);
    const QPointer<UIPreferencesPanel>       oldUi(dialog.uiPage());
    const QPointer<MaterialEditPanel>        oldMaterials(dialog.materialsPage());
    const QPointer<GraphicsPreferencesPanel> oldGraphics(dialog.graphicsPage());
    dialog.graphicsPage()->systemRadio().click();

    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_NE(dialog.uiPage(), oldUi.data());
    EXPECT_NE(dialog.materialsPage(), oldMaterials.data());
    EXPECT_NE(dialog.graphicsPage(), oldGraphics.data());
    EXPECT_EQ(dialog.tabs()->indexOf(dialog.uiPage()), 1);
    EXPECT_EQ(dialog.tabs()->indexOf(dialog.materialsPage()), 7);
    EXPECT_EQ(dialog.tabs()->indexOf(dialog.graphicsPage()), 8);
    // They show the reset store.
    EXPECT_EQ(dialog.uiPage()->uiScaleSpinner().text(), QStringLiteral("1.00"));
    EXPECT_TRUE(dialog.graphicsPage()->showPromptRadio().isChecked());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(oldUi.isNull());
    EXPECT_TRUE(oldMaterials.isNull());
    EXPECT_TRUE(oldGraphics.isNull());
}

// ========================================================== OpenRocket bugs 82, 83, 95 and 96

TEST_F(PreferencesDialogTest, CancelKeepsTheUserMaterialsAsTheyAre)
{
    // OpenRocket bug 82 (the materials pins' scenario preferences-cancel): the page deletes the
    // application's user material Before and adds During; Java's Cancel imports the snapshot,
    // which stores Before again (back at the next start) and drops During from the store. Here
    // the store keeps the user materials as they are at the Cancel, the other preferences go back.
    storeUserMaterials();
    materials().addMaterial(customBulkMaterial("Before", 100.0));
    ASSERT_EQ(storedUserMaterials(preferences()),
              std::vector<std::string>{"material0=BULK|Before|100.0|0.0|Custom"});
    const PreferencesDialog& dialog = makeDialog(Tab::MATERIALS);
    dialog.generalPage()->openLastDesign()->click();
    const MaterialEditPanel& page = *dialog.materialsPage();
    const int                row  = materialRow(page, "Before");
    ASSERT_GE(row, 0);
    page.table().selectRow(row);
    page.deleteButton().click();
    prompts().answerCustomMaterial(UserPrompts::CustomMaterialAnswer{
        .type                = Material::Type::BULK,
        .name                = QStringLiteral("During"),
        .density             = 200.0,
        .inPlaneShearModulus = 0.0,
        .group               = MaterialGroup::CUSTOM,
        .addToDatabase       = true,
    });
    page.addButton().click();
    ASSERT_EQ(storedUserMaterials(preferences()),
              std::vector<std::string>{"material0=BULK|During|200.0|0.0|Custom"});

    prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    dialog.cancelButton()->click();
    EXPECT_TRUE(dialog.isClosed());
    EXPECT_EQ(storedUserMaterials(preferences()),
              std::vector<std::string>{"material0=BULK|During|200.0|0.0|Custom"});
    EXPECT_EQ(userMaterialNames(materials()), std::vector<std::string>{"During"});
    // The other preferences are those of the opening again.
    EXPECT_FALSE(preferences().isAutoOpenLastDesignOnStartupEnabled());
    EXPECT_EQ(preferences().get(PreferenceKeys::kAutoOpenLastDesign), std::nullopt);
}

TEST_F(PreferencesDialogTest, CancelLeavesADeletedUserMaterialDeleted)
{
    // OpenRocket bug 82: a node emptied on the page stays empty (Java's import puts the deleted
    // material back), and a store without the node gets none.
    storeUserMaterials();
    materials().addMaterial(customBulkMaterial("Before", 100.0));
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog&       dialog = makeDialog(Tab::MATERIALS);
    const MaterialEditPanel& page   = *dialog.materialsPage();
    page.table().selectRow(materialRow(page, "Before"));
    page.deleteButton().click();
    ASSERT_TRUE(userMaterialNames(materials()).empty());
    EXPECT_TRUE(dialog.cancel());
    EXPECT_TRUE(storedUserMaterials(preferences()).empty());
    EXPECT_NE(preferences().findNode(PreferenceKeys::kUserMaterialsNode), nullptr);

    m_dialog.reset();
    preferences().reset();
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog& none = makeDialog();
    EXPECT_TRUE(none.cancel());
    EXPECT_EQ(preferences().findNode(PreferenceKeys::kUserMaterialsNode), nullptr);
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesTakesTheUserMaterialsOutOfTheApplication)
{
    // OpenRocket bug 83 (the materials pins' scenario preferences-reset): Java's reset empties
    // the store, but the application (and so the new Materials page) lists the user materials
    // until the next start. Here they go from the application too; a component that uses one
    // keeps it, and nothing becomes a document material.
    storeUserMaterials();
    addBuiltinMaterials(materials());
    const std::size_t builtins = materials().totalMaterialCount();
    const Material    user     = customBulkMaterial("ResetUser", 150.0);
    materials().addMaterial(user);
    BodyTube& tube = m_document->getRocket().getChild(0).addChild(std::make_unique<BodyTube>());
    tube.setMaterial(user);
    const PreferencesDialog& dialog = makeDialog(Tab::MATERIALS);
    ASSERT_GE(materialRow(*dialog.materialsPage(), "ResetUser"), 0);
    EXPECT_TRUE(dialog.materialsPage()->revertButton().isEnabled());

    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_TRUE(userMaterialNames(materials()).empty());
    EXPECT_EQ(materials().totalMaterialCount(), builtins);
    EXPECT_TRUE(storedUserMaterials(preferences()).empty());
    // The new page lists no user material: Revert all has nothing to delete.
    EXPECT_EQ(materialRow(*dialog.materialsPage(), "ResetUser"), -1);
    EXPECT_FALSE(dialog.materialsPage()->revertButton().isEnabled());
    EXPECT_TRUE(tube.getMaterial() == user);
    EXPECT_EQ(m_document->getDocumentMaterials().totalMaterialCount(), 0U);
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesLeavesTheDesignsOwnMaterials)
{
    // OpenRocket bug 83 takes the user materials out of the application only: a user-defined
    // material of the design stays, as Java's reset leaves it, so the new Materials page lists it
    // and Revert all stays enabled.
    storeUserMaterials();
    m_document->getDocumentMaterials().addMaterial(Material::newMaterial(
        Material::Type::BULK, "DesignUser", 120.0, 0.0, MaterialGroup::CUSTOM, true, true));
    const PreferencesDialog& dialog = makeDialog(Tab::MATERIALS);
    ASSERT_GE(materialRow(*dialog.materialsPage(), "DesignUser"), 0);
    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_EQ(m_document->getDocumentMaterials().totalMaterialCount(), 1U);
    EXPECT_GE(materialRow(*dialog.materialsPage(), "DesignUser"), 0);
    EXPECT_TRUE(dialog.materialsPage()->revertButton().isEnabled());
}

TEST_F(PreferencesDialogTest, CancelAppliesTheRestoredThemeAgain)
{
    // OpenRocket bug 95: the UI page applies the theme it chooses at once; Java's Cancel restores
    // the store's old theme and leaves the chosen one on screen.
    const PreferencesDialog& dialog = makeDialog(Tab::UI);
    Gui::Test::chooseItem(dialog.uiPage()->themesCombo(), 2);  // Light
    ASSERT_EQ(themes().appliedThemes(), std::vector<Theme>{Theme::LIGHT});
    prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    dialog.cancelButton()->click();
    EXPECT_EQ(UiPreferences::theme(preferences()), Theme::AUTO);
    EXPECT_EQ(themes().appliedThemes(), (std::vector<Theme>{Theme::LIGHT, Theme::AUTO}));
    EXPECT_EQ(themes().currentTheme(), Theme::AUTO);
}

TEST_F(PreferencesDialogTest, CancelWithTheThemeInForceAppliesNothing)
{
    // The theme the restored store holds is in force already (none chosen, or the stored one
    // chosen again): nothing is applied.
    UiPreferences::setTheme(preferences(), Theme::DARK);
    themes().applyTheme(Theme::DARK);
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog& dialog = makeDialog(Tab::UI);
    dialog.generalPage()->openLastDesign()->click();
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(themes().appliedThemes(), std::vector<Theme>{Theme::DARK});
    // OK keeps the chosen theme, applied by the page.
    const PreferencesDialog& next = makeDialog(Tab::UI);
    Gui::Test::chooseItem(next.uiPage()->themesCombo(), 2);  // Light
    next.okButton()->click();
    EXPECT_EQ(themes().appliedThemes(), (std::vector<Theme>{Theme::DARK, Theme::LIGHT}));
    EXPECT_EQ(UiPreferences::theme(preferences()), Theme::LIGHT);
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesAppliesTheResetTheme)
{
    // OpenRocket bug 96: Java's reset leaves the old theme on screen until the next start; here
    // the reset store's, Auto, is applied, and the new UI page shows it.
    UiPreferences::setTheme(preferences(), Theme::DARK);
    themes().applyTheme(Theme::DARK);
    const PreferencesDialog& dialog = makeDialog(Tab::UI);
    ASSERT_EQ(dialog.uiPage()->selectedTheme(), Theme::DARK);
    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_EQ(themes().appliedThemes(), (std::vector<Theme>{Theme::DARK, Theme::AUTO}));
    EXPECT_EQ(dialog.uiPage()->selectedTheme(), Theme::AUTO);
    EXPECT_EQ(preferences().get(PreferenceKeys::kUiTheme), std::nullopt);
}

TEST_F(PreferencesDialogTest, OkResolvesTheSeedAndApplyDoesNot)
{
    // Java: the windowClosed listener calls the Simulation page's prepareForSave(); Apply does
    // not.
    const PreferencesDialog&          dialog = makeDialog(Tab::SIMULATION);
    const SimulationPreferencesPanel& page   = *dialog.simulationPage();
    page.randomSeedCheckBox().click();
    page.randomSeedField().setText(QStringLiteral("abc"));
    dialog.applyButton()->click();
    EXPECT_TRUE(preferences().isRandomSeedFixed());
    EXPECT_EQ(page.randomSeedField().text(), QStringLiteral("abc"));
    dialog.okButton()->click();
    EXPECT_TRUE(dialog.isClosed());
    // No seed in the field: unfixed.
    EXPECT_FALSE(preferences().isRandomSeedFixed());

    m_dialog.reset();
    const PreferencesDialog& next = makeDialog(Tab::SIMULATION);
    next.simulationPage()->randomSeedCheckBox().click();
    next.simulationPage()->randomSeedField().setText(QStringLiteral(" 77 "));
    next.okButton()->click();
    EXPECT_TRUE(preferences().isRandomSeedFixed());
    EXPECT_EQ(preferences().getRandomSeed(), 77);
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesDoesNotResolveTheOldSeed)
{
    // The class comment's deviation: Java resolves the old page's seed after the new dialog has
    // read the store; here the reset store is what the new pages show and keep.
    const PreferencesDialog& dialog = makeDialog(Tab::SIMULATION);
    dialog.simulationPage()->randomSeedCheckBox().click();
    dialog.simulationPage()->randomSeedField().setText(QStringLiteral("31"));
    ASSERT_TRUE(preferences().isRandomSeedFixed());
    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_FALSE(preferences().isRandomSeedFixed());
    EXPECT_FALSE(dialog.simulationPage()->randomSeedCheckBox().isChecked());
    EXPECT_EQ(preferences().get(PreferenceKeys::kSimulationRandomSeed), std::nullopt);
}

TEST_F(PreferencesDialogTest, TheLaunchPreferencesAreMadeBeforeTheSnapshot)
{
    // What they store of the average wind they load is in the snapshot, which a Cancel restores
    // with the page's edits undone.
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog& dialog = makeDialog(Tab::LAUNCH);
    EXPECT_EQ(dialog.snapshot(), preferences());
    static_cast<void>(
        Gui::Test::enterText(*dialog.launchPage()->conditions().averageWind().spinBox, "5"));
    EXPECT_EQ(preferences().getWindAverage(), 5.0);
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(preferences().getWindAverage(), 2.0);
    EXPECT_EQ(preferences().get(PreferenceKeys::kWindAverage), std::nullopt);
}

TEST_F(PreferencesDialogTest, CancelRestoresTheSimulationPages)
{
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog& dialog = makeDialog(Tab::SIMULATION);
    static_cast<void>(Gui::Test::enterText(*dialog.simulationPage()->timeStep().spinBox, "0.02"));
    static_cast<void>(Gui::Test::enterText(
        *dialog.warningsPage()->recoveryWarnings().highSpeedThreshold().spinBox, "33"));
    dialog.designPage()->updateEstimates()->click();
    EXPECT_EQ(preferences().getTimeStep(), 0.02);
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(preferences().getTimeStep(), 0.05);
    EXPECT_EQ(preferences().getRecoverySpeedWarning(), 20.0);
    EXPECT_EQ(preferences().get(GuiPreferenceKeys::kBackgroundFlight), "false");
}

TEST_F(PreferencesDialogTest, EveryGeneralPageIsMadeInTheDialogsEnvironment)
{
    // The default directories of the user's files and the open documents reach the General page,
    // and the page that a reset makes anew.
    const QtRocket::Test::TempDir home;
    const std::filesystem::path   thrustCurves = home.path() / "QtRocket" / "ThrustCurves";
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    m_general = {.defaultUserThrustCurveDirectory = thrustCurves,
                 .defaultUserComponentDirectory   = std::nullopt,
                 .openDocuments                   = onlyDocument(*document)};
    preferences().setDefaultFlightConfigName("Flight {motors}");
    const PreferencesDialog& dialog = makeDialog();
    EXPECT_EQ(dialog.generalPage()->userFilesField(UserFiles::THRUST_CURVES)->text(),
              QtStrings::fromPath(thrustCurves));
    EXPECT_EQ(dialog.generalPage()->userFilesField(UserFiles::COMPONENT_PRESETS)->text(),
              QString());

    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_EQ(dialog.generalPage()->userFilesField(UserFiles::THRUST_CURVES)->text(),
              QtStrings::fromPath(thrustCurves));
    EXPECT_EQ(document->getRocket().getSelectedConfiguration().getStoredName(),
              std::optional<std::string>("Flight {motors}"));
}

TEST_F(PreferencesDialogTest, APendingEditIsCommittedByOkAndDroppedByCancel)
{
    {
        PreferencesDialog& dialog = makeDialog(Tab::DESIGN);
        ASSERT_TRUE(Gui::Test::showActive(dialog));
        Gui::Test::typeInto(*dialog.designPage()->defaultMachSpinner(), QStringLiteral("0.5"));
        // A click that takes no focus (macOS).
        dialog.okButton()->click();
        EXPECT_EQ(preferences().get(PreferenceKeys::kDefaultMachNumber), "0.5");
    }
    m_dialog.reset();
    preferences().reset();
    {
        PreferencesDialog& dialog = makeDialog(Tab::DESIGN);
        ASSERT_TRUE(Gui::Test::showActive(dialog));
        Gui::Test::typeInto(*dialog.designPage()->defaultMachSpinner(), QStringLiteral("0.6"));
        preferences().setShowDiscardPreferencesConfirmation(false);
        EXPECT_TRUE(dialog.cancel());
        // Hidden, the spin box has lost the focus; its commit stores nothing now.
        EXPECT_FALSE(dialog.isVisible());
        static_cast<void>(dialog.designPage()->defaultMachSpinner()->commitEdit());
        EXPECT_EQ(preferences().get(PreferenceKeys::kDefaultMachNumber), std::nullopt);
    }
}

TEST_F(PreferencesDialogTest, TheMarkersBoxBringsTheFiguresUpToDate)
{
    const RocketPanel&       panel  = makePanel();
    const PreferencesDialog& dialog = makeDialog(Tab::DESIGN);
    panel.figure().setMinimumSize(QSize(1, 1));
    dialog.designPage()->showMarkers()->click();
    EXPECT_TRUE(preferences().isShowMarkers());
    EXPECT_EQ(panel.figure().minimumSize(), panel.figure().canvasSize());
}

// ================================================ the open 3D views (Milestone 6), bug 123

/// The live settings of @p view's configuration: MSAA, the reduce-effects flag and the drag
/// sensitivity, as "msaa=<b> reduce=<b> drag=<float>".
[[nodiscard]] std::string liveSettingsOf(const View3D& view)
{
    const RenderingConfiguration* const config = view.renderingConfiguration();
    if (config == nullptr)
    {
        ADD_FAILURE() << "the 3D view has no scene";
        return {};
    }
    return std::string("msaa=") + (config->getQuality().isMsaaEnabled() ? "true" : "false") +
           " reduce=" +
           (config->getQuality().shouldReduceEffectsDuringInteraction() ? "true" : "false") +
           " drag=" +
           Strings::javaFloatToString(config->getVisualEffects().getDragRotationSensitivity());
}

/// The Graphics page's three live settings changed: MSAA off, the reduce-effects flag on, the drag
/// sensitivity one step up.
void changeTheLiveSettings(const GraphicsPreferencesPanel& page)
{
    page.enableMsaaBox().click();
    page.reduceEffectsBox().click();
    page.dragSensitivitySpinner().stepBy(1);
}

TEST_F(PreferencesDialogTest, TheGraphicsPagesLiveSettingsReachEveryOpenThreeDView)
{
    // GraphicsPreferencesPanel.applyDragSensitivityToOpenViews(): every window's 3D view at each
    // change; MSAA and the reduce-effects flag through the store's change (View3D's listener). A
    // window without a 3D view has nothing to take it.
    const View3D&            view   = makeLiveView3D();
    const RocketPanel&       plain  = makePanel();
    const PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
    ASSERT_TRUE(view.isLive());
    EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=1.0");
    changeTheLiveSettings(*dialog.graphicsPage());
    EXPECT_EQ(liveSettingsOf(view), "msaa=false reduce=true drag=1.1");
    static_cast<void>(
        Gui::Test::commitText(dialog.graphicsPage()->dragSensitivitySpinner(), "0.05"));
    EXPECT_EQ(liveSettingsOf(view), "msaa=false reduce=true drag=0.05");
    EXPECT_EQ(plain.view3D(), nullptr);
    // Apply refreshes the views from the store, which holds what they show.
    dialog.applyButton()->click();
    EXPECT_EQ(liveSettingsOf(view), "msaa=false reduce=true drag=0.05");
}

TEST_F(PreferencesDialogTest, ApplyDragSensitivityToOpenViewsSkipsWhatHasNoLiveView)
{
    // Null panels and panels without a 3D view are skipped; a 3D view whose scene is not made yet
    // takes nothing (it reads the store when it is made).
    const RocketPanel& plain = makePanel();
    const View3D&      live  = makeLiveView3D();
    ASSERT_NE(m_livePanel, nullptr);
    RocketPanel unstarted(*m_document, preferences(), nullptr);
    unstarted.setView3DServices(m_services.services());
    View3D& idle = unstarted.makeView3D();
    idle.resize(QSize(200, 100));
    const std::array<RocketPanel*, 4> panels{nullptr, m_panel.get(), &unstarted, m_livePanel.get()};
    PreferencesDialog::applyDragSensitivityToOpenViews(panels, 2.5F);
    EXPECT_EQ(plain.view3D(), nullptr);
    EXPECT_EQ(idle.renderingConfiguration(), nullptr);
    EXPECT_EQ(liveSettingsOf(live), "msaa=true reduce=false drag=2.5");
    // Below the minimum: the view's rule (max(0.05, value)).
    PreferencesDialog::applyDragSensitivityToOpenViews(panels, 0.01F);
    EXPECT_EQ(liveSettingsOf(live), "msaa=true reduce=false drag=0.05");
    // Made later, the scene reads the store, which the calls did not change.
    idle.startRendering();
    EXPECT_EQ(liveSettingsOf(idle), "msaa=true reduce=false drag=1.0");
}

TEST_F(PreferencesDialogTest, CancelPutsTheStoredLiveSettingsBackIntoTheOpenThreeDViews)
{
    // OpenRocket bug 123: Java's Cancel imports its snapshot without a change event, and its open
    // 3D views keep the discarded MSAA, reduce-effects flag and drag sensitivity.
    View3DPreferences::setDragRotationSensitivity(preferences(), 2.5F);
    const View3D& view = makeLiveView3D();
    preferences().setShowDiscardPreferencesConfirmation(false);
    PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
    ASSERT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=2.5");
    changeTheLiveSettings(*dialog.graphicsPage());
    ASSERT_EQ(liveSettingsOf(view), "msaa=false reduce=true drag=2.6");
    EXPECT_TRUE(dialog.cancel());
    EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=2.5");
}

TEST_F(PreferencesDialogTest, APendingDragSensitivityIsCommittedByApplyAndOkAndDroppedByCancel)
{
    // As APendingEditIsCommittedByOkAndDroppedByCancel for the Graphics page's spinner, which no
    // binding holds: a click that takes no focus (macOS) leaves the typed text pending, which
    // Apply and OK take (into the store and the open 3D views); after a Cancel the spinner's late
    // commit, as the hidden dialog's focus leaves it, reaches neither (OpenRocket bug 123's fix
    // kept).
    const View3D& view = makeLiveView3D();
    {
        PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
        ASSERT_TRUE(Gui::Test::showActive(dialog));
        NumberSpinBox& spinner = dialog.graphicsPage()->dragSensitivitySpinner();
        Gui::Test::typeInto(spinner, QStringLiteral("2.5"));
        dialog.applyButton()->click();
        EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(preferences()), 2.5F);
        EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(dialog.snapshot()), 2.5F);
        EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=2.5");
        Gui::Test::typeInto(spinner, QStringLiteral("3"));
        dialog.okButton()->click();
        EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(preferences()), 3.0F);
        EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=3.0");
    }
    m_dialog.reset();
    {
        PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
        ASSERT_TRUE(Gui::Test::showActive(dialog));
        NumberSpinBox& spinner = dialog.graphicsPage()->dragSensitivitySpinner();
        Gui::Test::typeInto(spinner, QStringLiteral("4.5"));
        preferences().setShowDiscardPreferencesConfirmation(false);
        EXPECT_TRUE(dialog.cancel());
        // Hidden, the spin box has lost the focus; its commit stores and tells nothing now.
        EXPECT_FALSE(dialog.isVisible());
        EXPECT_TRUE(dialog.graphicsPage()->isReleased());
        // A later commit of another text (as a focus loss of the hidden dialog would make).
        EXPECT_TRUE(Gui::Test::commitText(spinner, "4"));
        EXPECT_EQ(View3DPreferences::getDragRotationSensitivity(preferences()), 3.0F);
        EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=3.0");
    }
}

TEST_F(PreferencesDialogTest, ResetAllPreferencesPutsTheDefaultLiveSettingsIntoTheOpenThreeDViews)
{
    // OpenRocket bug 123: Java's reset empties the store without a change event either.
    View3DPreferences::setDragRotationSensitivity(preferences(), 2.5F);
    View3DPreferences::setMsaaEnabled(preferences(), false);
    const View3D&            view   = makeLiveView3D();
    const PreferencesDialog& dialog = makeDialog(Tab::GRAPHICS);
    ASSERT_EQ(liveSettingsOf(view), "msaa=false reduce=false drag=2.5");
    dialog.graphicsPage()->reduceEffectsBox().click();
    prompts().answerYesNo(true);
    EXPECT_TRUE(dialog.generalPage()->resetAllPreferences());
    EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=1.0");
    // The new Graphics page reaches the views too.
    static_cast<void>(Gui::Test::commitText(dialog.graphicsPage()->dragSensitivitySpinner(), "3"));
    EXPECT_EQ(liveSettingsOf(view), "msaa=true reduce=false drag=3.0");
}

TEST_F(PreferencesDialogTest, ShowPreferencesShowsItModalAndDeletesItOnceClosed)
{
    QWidget parent;
    parent.show();
    PreferencesDialog& dialog = PreferencesDialog::showPreferences(
        m_services.services(), *m_document, {}, {}, parent, Tab::DESIGN);
    const QPointer<PreferencesDialog> shown(&dialog);
    EXPECT_EQ(dialog.parentWidget(), &parent);
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_TRUE(dialog.isModal());
    EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.designPage());
    dialog.okButton()->click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(shown.isNull());
}

}  // namespace

}  // namespace QtRocket::Gui
