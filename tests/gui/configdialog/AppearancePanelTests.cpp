// The Appearance tab of the configuration dialog (OpenRocket's AppearancePanel, swing
// gui/configdialog/AppearancePanel.java), shown in the real dialog (ComponentConfigDialog) as the
// tree's Edit shows it: where the tab goes, what it shows and writes in its "2D Figure Style" and
// "3D Appearance" parts, the OpenRocket bugs 56, 57, 58 and 61 it fixes, and that opening it
// writes nothing. Its model (AppearanceEditing), its texture widgets (TextureComboBox,
// DecalListModel) and the file actions (DecalFileActions) have tests of their own; what
// OpenRocket's tab shows of the examples is appearance_panel_golden_tests.cpp's.

#include "QtRocket/gui/configdialog/AppearancePanel.h"

#include <array>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include <QAction>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTest>
#include <QWidget>
#include <QtContainerFwd>
#include <QtTypes>

#include <gtest/gtest.h>

#include "ConfigDialogTestSupport.h"
#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/HexColorField.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/settings/DecalEditorPreferences.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/BoolCheckBox.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/gui/widgets/EnumComboBox.h"
#include "QtRocket/gui/widgets/TextureComboBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestTempDir.h"
#include "widgets/DecalTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using AppearancePanelTest = Test::ConfigDialogTest;
using Side                = AppearanceEditing::Side;
using Test::componentNamed;
using Test::ConfigDialogServices;
using Test::copyDecalFixture;
using Test::EveryKindDesign;
using Test::ExampleDesign;
using Test::outsideImageOf;
using Test::tabTitles;

/// Shows the configuration dialog of @p main (with @p others) of @p document for @p window, on
/// its first tab as the tree's Edit does without a remembered tab; null (with a test failure)
/// when none opened.
[[nodiscard]] ComponentConfigDialog* showFor(QWidget& window, const ConfigDialogServices& services,
                                             OpenRocketDocument& document, RocketComponent& main,
                                             std::span<RocketComponent* const> others = {})
{
    ComponentConfigDialog::showDialog(window, services.services(), document, main, others, false,
                                      false);
    ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "no configuration dialog";
    }
    return dialog;
}

/// The Appearance tab of @p dialog; null (with a test failure) when it has none.
[[nodiscard]] const AppearancePanel* appearanceOf(const ComponentConfigDialog* dialog)
{
    const AppearancePanel* const panel =
        dialog != nullptr ? dialog->configurator().appearancePanel() : nullptr;
    if (panel == nullptr)
    {
        ADD_FAILURE() << "no Appearance tab";
    }
    return panel;
}

/// Closes the open dialog and deletes it (OK keeps the changes).
void closeDialog()
{
    ComponentConfigDialog::disposeDialog();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The paint of @p component's outside appearance; black (with a test failure) without one.
[[nodiscard]] Color outsidePaintOf(const RocketComponent& component)
{
    const std::optional<Appearance>& appearance = component.getAppearance();
    if (!appearance.has_value())
    {
        ADD_FAILURE() << component.getName() << " has no appearance";
        return {0, 0, 0};
    }
    return appearance->getPaint();
}

/// The inside colour handler of @p component; a test failure (and a throw) for another component.
[[nodiscard]] const InsideColorComponentHandler& handlerOf(const RocketComponent& component)
{
    return dynamic_cast<const InsideColorComponent&>(component).getInsideColorComponentHandler();
}

/// Commits @p text typed into @p field (Enter or a focus loss).
void typeAndCommit(HexColorField& field, const QString& text)
{
    field.setText(text);
    static_cast<void>(field.commit());
}

/// The texts of the labels of @p section, in Java's order.
[[nodiscard]] QStringList labelTexts(const AppearancePanel::Section& section)
{
    QStringList texts;
    for (const QLabel* label : section.labels)
    {
        texts.append(label->text());
    }
    return texts;
}

/// The texts of the items of @p combo, in order.
[[nodiscard]] QStringList comboItems(const QComboBox& combo)
{
    QStringList items;
    for (int i = 0; i < combo.count(); ++i)
    {
        items.append(combo.itemText(i));
    }
    return items;
}

// ---------------------------------------------------------------------------------- the tab

/// The differences of the Appearance tab of @p configurator, the panel of @p component, from Java's
/// (RocketComponentConfig.java:196-208): there for a massive component alone, between Override
/// and Comment, with its title and tooltip, and an inside section for an InsideColorComponent.
[[nodiscard]] std::string appearanceTabDifferences(const RocketComponentConfig& configurator,
                                                   const RocketComponent&       component)
{
    const std::string            name  = std::string(className(component.kind()));
    const QStringList            tabs  = tabTitles(configurator);
    const AppearancePanel* const panel = configurator.appearancePanel();
    if (tabs.contains(QStringLiteral("Appearance")) != component.isMassive() ||
        (panel != nullptr) != component.isMassive())
    {
        return name + ": the tab is there for a component that is not massive, or not there\n";
    }
    if (panel == nullptr)
    {
        return {};
    }
    std::string     differences;
    const qsizetype index = configurator.tabs().indexOf(panel);
    if (configurator.tabs().tabText(static_cast<int>(index)) != QStringLiteral("Appearance") ||
        configurator.tabs().tabToolTip(static_cast<int>(index)) !=
            QStringLiteral("Component's appearance"))
    {
        differences += name + ": the tab's title or tooltip\n";
    }
    if (index < 1 || tabs.at(index - 1) != QStringLiteral("Override") ||
        tabs.value(index + 1) != QStringLiteral("Comment"))
    {
        differences += name + ": not between Override and Comment\n";
    }
    if (panel->objectName() != QStringLiteral("appearancePanel") ||
        !panel->hasSection(Side::OUTSIDE) ||
        panel->hasSection(Side::INSIDE) !=
            (dynamic_cast<const InsideColorComponent*>(&component) != nullptr))
    {
        differences += name + ": the sections\n";
    }
    return differences;
}

/// appearanceTabDifferences() of the dialog of every kind of @p design, shown for @p window.
[[nodiscard]] std::string everyKindsAppearanceTab(QWidget&                    window,
                                                  const ConfigDialogServices& services,
                                                  EveryKindDesign&            design)
{
    std::string differences;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        RocketComponent&                   component = design.component(kind);
        const ComponentConfigDialog* const dialog =
            showFor(window, services, *design.document, component);
        differences += dialog == nullptr
                           ? std::string("no dialog\n")
                           : appearanceTabDifferences(dialog->configurator(), component);
        closeDialog();
    }
    return differences;
}

TEST_F(AppearancePanelTest, TheTabIsTheMassiveComponentsBetweenOverrideAndComment)
{
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    EXPECT_EQ(everyKindsAppearanceTab(window, services, design), "");
}

/// The massive components of @p document whose dialog, shown for @p window and cancelled, changed
/// the rocket when it opened, was modified or did not close, one line each.
[[nodiscard]] std::string writesOnOpening(QWidget& window, const ConfigDialogServices& services,
                                          OpenRocketDocument& document)
{
    std::string writes;
    for (RocketComponent& component : document.getRocket().subtree(false))
    {
        if (!component.isMassive())
        {
            continue;
        }
        const auto                         modId  = document.getRocket().getModId();
        const ComponentConfigDialog* const dialog = showFor(window, services, document, component);
        if (dialog == nullptr || dialog->configurator().appearancePanel() == nullptr)
        {
            writes += component.getName() + ": no Appearance tab\n";
            continue;
        }
        if (document.getRocket().getModId() != modId || dialog->isModified())
        {
            writes += component.getName() + ": changed when it opened\n";
        }
        dialog->configurator().cancelButton().click();
        if (ComponentConfigDialog::isDialogVisible())
        {
            writes += component.getName() + ": Cancel did not close it\n";
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    return writes;
}

TEST_F(AppearancePanelTest, OpeningTheTabWritesNothing)
{
    // Java's tab of one component changes nothing when it opens; the open-design exits cancel
    // every dialog they open and expect the design untouched.
    const ConfigDialogServices services;
    const ExampleDesign        example{ExampleDesign::kSimpleModelRocket};
    QWidget                    window;
    EXPECT_EQ(writesOnOpening(window, services, example.document()), "");
    EXPECT_TRUE(services.prompts().prompts().empty());
}

TEST_F(AppearancePanelTest, TheFieldsAreNamedAfterJavasFieldsAndProperties)
{
    const ConfigDialogServices   services;
    const ExampleDesign          example{ExampleDesign::kSimpleModelRocket};
    QWidget                      window;
    const AppearancePanel* const panel = appearanceOf(showFor(
        window, services, example.document(), componentNamed(example.document(), "Body tube")));
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(panel->figureStyleGroup().title(), QStringLiteral("2D Figure Style"));
    EXPECT_EQ(panel->useDefaultStyleBox().objectName(), QStringLiteral("colorDefault"));
    EXPECT_EQ(panel->useDefaultStyleBox().text(), QStringLiteral("Use default style"));
    EXPECT_EQ(panel->saveAsDefaultButton().objectName(), QStringLiteral("saveAsDefault"));
    EXPECT_EQ(panel->saveAsDefaultButton().text(), QStringLiteral("Save as default style"));
    EXPECT_EQ(panel->figureColorButton().objectName(), QStringLiteral("figureColorButton"));
    EXPECT_EQ(panel->figureColorHexField().objectName(), QStringLiteral("figureColorHexField"));
    EXPECT_EQ(panel->figureColorHexField().placeholderText(), QStringLiteral("Hex color"));
    EXPECT_EQ(panel->figureColorHexField().toolTip(),
              QStringLiteral("Hexadecimal representation of the color"));
    EXPECT_EQ(panel->figureColorLabel().text(), QStringLiteral("Component color:"));
    EXPECT_EQ(panel->lineStyleLabel().text(), QStringLiteral("Component line style:"));
    EXPECT_EQ(panel->lineStyleComboBox().objectName(), QStringLiteral("LineStyle"));

    EXPECT_EQ(panel->appearanceGroup().title(), QStringLiteral("3D Appearance"));
    ASSERT_NE(panel->separateBox(), nullptr);
    EXPECT_EQ(panel->separateBox()->objectName(), QStringLiteral("customInside"));
    EXPECT_EQ(panel->separateBox()->text(),
              QStringLiteral("Use separate appearance for outside and inside"));
    EXPECT_EQ(panel->separateBox()->toolTip(),
              QStringLiteral("Use a separate appearance for outside and inside"));
    ASSERT_NE(panel->edgesLabel(), nullptr);
    EXPECT_EQ(panel->edgesLabel()->text(), QStringLiteral("Appearance for edges:"));
    ASSERT_NE(panel->edgesComboBox(), nullptr);
    EXPECT_EQ(panel->edgesComboBox()->objectName(), QStringLiteral("edgesComboBox"));
    ASSERT_NE(panel->sideTabs(), nullptr);
    EXPECT_EQ(panel->sideTabs()->objectName(), QStringLiteral("outsideInsidePane"));

    const AppearancePanel::Section& outside = panel->section(Side::OUTSIDE);
    EXPECT_EQ(outside.panel->objectName(), QStringLiteral("outsidePanel"));
    EXPECT_EQ(panel->section(Side::INSIDE).panel->objectName(), QStringLiteral("insidePanel"));
    EXPECT_EQ(outside.useDefault->objectName(), QStringLiteral("materialDefault"));
    EXPECT_EQ(outside.useDefault->text(), QStringLiteral("Use default appearance"));
    EXPECT_EQ(outside.texture->objectName(), QStringLiteral("textureDropDown"));
    EXPECT_EQ(outside.selectFile->objectName(), QStringLiteral("chooseTextureBtn"));
    EXPECT_EQ(outside.selectFile->text(), QStringLiteral("Select file"));
    EXPECT_EQ(outside.edit->objectName(), QStringLiteral("editBtn"));
    EXPECT_EQ(outside.edit->toolTip(), QStringLiteral("Edit"));
    EXPECT_EQ(outside.createTexture->objectName(), QStringLiteral("createTextureBtn"));
    EXPECT_EQ(outside.createTexture->toolTip(), QStringLiteral("Create texture"));
    EXPECT_EQ(outside.deleteTexture->objectName(), QStringLiteral("deleteTextureBtn"));
    EXPECT_EQ(outside.deleteTexture->toolTip(), QStringLiteral("Delete"));
    EXPECT_EQ(outside.paint->objectName(), QStringLiteral("colorButton"));
    EXPECT_EQ(outside.paintHex->objectName(), QStringLiteral("colorHexField"));
    EXPECT_EQ(outside.scaleX->objectName(), QStringLiteral("ScaleX"));
    EXPECT_EQ(outside.scaleY->objectName(), QStringLiteral("ScaleY"));
    EXPECT_EQ(outside.shine->objectName(), QStringLiteral("Shine"));
    EXPECT_EQ(outside.shineUnit->objectName(), QStringLiteral("Shine"));
    EXPECT_EQ(outside.shineSlider->objectName(), QStringLiteral("Shine"));
    EXPECT_EQ(outside.offsetU->objectName(), QStringLiteral("OffsetU"));
    EXPECT_EQ(outside.offsetV->objectName(), QStringLiteral("OffsetV"));
    EXPECT_EQ(outside.opacity->objectName(), QStringLiteral("Opacity"));
    EXPECT_EQ(outside.rotation->objectName(), QStringLiteral("Rotation"));
    EXPECT_EQ(outside.opacityAffects->objectName(), QStringLiteral("OpacityAffectsTexture"));
    EXPECT_EQ(outside.opacityAffects->text(), QStringLiteral("Opacity affects texture"));
    EXPECT_EQ(outside.edgeMode->objectName(), QStringLiteral("EdgeMode"));
    EXPECT_EQ(labelTexts(outside),
              (QStringList{QStringLiteral("Texture:"), QStringLiteral("Color:"),
                           QStringLiteral("Scale:"), QStringLiteral("x:"), QStringLiteral("y:"),
                           QStringLiteral("Shine:"), QStringLiteral("Offset:"),
                           QStringLiteral("x:"), QStringLiteral("y:"), QStringLiteral("Opacity:"),
                           QStringLiteral("Rotation:"), QStringLiteral("Repeat:")}));
    closeDialog();
}

TEST_F(AppearancePanelTest, AMixedEditOpensOnTheAppearanceTabAndReachesEveryComponent)
{
    // ComponentConfigDialog.java:115-120: the literal tab 1 for components of several classes.
    const ConfigDialogServices            services;
    EveryKindDesign                       design;
    QWidget                               window;
    RocketComponent&                      tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&                      nose = design.component(ComponentKind::NOSE_CONE);
    const std::array<RocketComponent*, 1> others{&nose};
    const AppearancePanel* const          panel =
        appearanceOf(showFor(window, services, *design.document, tube, others));
    ASSERT_NE(panel, nullptr);
    const RocketComponentConfig& configurator = ComponentConfigDialog::dialog()->configurator();
    EXPECT_EQ(configurator.selectedTabName(), QStringLiteral("Appearance"));
    EXPECT_EQ(configurator.selectedTabIndex(), 1);
    // A paint typed reaches both.
    const AppearancePanel::Section& outside = panel->section(Side::OUTSIDE);
    outside.useDefault->click();
    typeAndCommit(*outside.paintHex, QStringLiteral("#102030"));
    EXPECT_EQ(outsidePaintOf(tube), Color(0x10, 0x20, 0x30));
    EXPECT_EQ(outsidePaintOf(nose), Color(0x10, 0x20, 0x30));
    closeDialog();

    // With a component that is not massive, tab 1 is Comment (no Appearance tab).
    const std::array<RocketComponent*, 1> podSet{&design.component(ComponentKind::POD_SET)};
    const ComponentConfigDialog* const    mixed =
        showFor(window, services, *design.document, tube, podSet);
    ASSERT_NE(mixed, nullptr);
    EXPECT_EQ(mixed->configurator().appearancePanel(), nullptr);
    EXPECT_EQ(mixed->configurator().selectedTabName(), QStringLiteral("Comment"));
    closeDialog();
}

// ----------------------------------------------------------------------- 2D Figure Style

TEST_F(AppearancePanelTest, UseDefaultStyleFollowsTheComponent)
{
    // OpenRocket bug 61, fixed: the box shows whether the component has a colour of its own,
    // also after "Save as default style" and after a change made elsewhere.
    ConfigDialogServices services;
    EveryKindDesign      design;
    QWidget              window;
    RocketComponent&     tube = design.component(ComponentKind::BODY_TUBE);
    ASSERT_FALSE(tube.getColor().has_value());
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, tube));
    ASSERT_NE(panel, nullptr);
    BoolCheckBox& box = panel->useDefaultStyleBox();
    EXPECT_TRUE(box.isChecked());
    EXPECT_FALSE(panel->saveAsDefaultButton().isEnabled());
    EXPECT_FALSE(panel->figureColorButton().isEnabled());
    EXPECT_FALSE(panel->figureColorHexField().isEnabled());
    EXPECT_FALSE(panel->lineStyleComboBox().isEnabled());
    // The class's default colour, and Java's empty text for no colour when the tab opens.
    const Color defaultColor =
        services.preferences().getDefaultColor(componentClassChain(ComponentKind::BODY_TUBE));
    EXPECT_EQ(panel->figureColorButton().selectedColor(),
              QColor(defaultColor.red(), defaultColor.green(), defaultColor.blue()));
    EXPECT_EQ(panel->figureColorHexField().text(), QString());

    // Unticked: the class's default colour and line style, the fields enabled.
    box.click();
    EXPECT_EQ(tube.getColor(), std::optional<Color>(defaultColor));
    EXPECT_EQ(tube.getLineStyle(), std::optional<LineStyle>(LineStyle::SOLID));
    EXPECT_FALSE(box.isChecked());
    EXPECT_TRUE(panel->saveAsDefaultButton().isEnabled());
    EXPECT_TRUE(panel->figureColorHexField().isEnabled());
    EXPECT_TRUE(panel->lineStyleComboBox().isEnabled());
    EXPECT_EQ(panel->figureColorHexField().text(), QStringLiteral("#0000F0"));

    // Save as default style: the class's defaults in the preferences, the component without.
    tube.setColor(Color(10, 20, 30));
    tube.setLineStyle(LineStyle::DOTTED);
    panel->saveAsDefaultButton().click();
    EXPECT_EQ(services.preferences().getNode("componentColors").get("BodyTube"),
              std::optional<std::string>("10,20,30"));
    EXPECT_EQ(services.preferences().getNode("componentStyle").get("BodyTube"),
              std::optional<std::string>("DOTTED"));
    EXPECT_FALSE(tube.getColor().has_value());
    EXPECT_FALSE(tube.getLineStyle().has_value());
    EXPECT_TRUE(box.isChecked());
    EXPECT_FALSE(panel->saveAsDefaultButton().isEnabled());
    // After a change the text shows the class's (new) default (Java's change listener).
    EXPECT_EQ(panel->figureColorHexField().text(), QStringLiteral("#0A141E"));

    // A colour given elsewhere unticks it.
    tube.setColor(Color(1, 2, 3));
    EXPECT_FALSE(box.isChecked());
    EXPECT_EQ(panel->figureColorButton().selectedColor(), QColor(1, 2, 3));
    closeDialog();
}

TEST_F(AppearancePanelTest, UntickingUseDefaultStyleGivesEachComponentItsOwnDefault)
{
    // The user's decision U3: Java's setColor() forwards the main component's default colour to
    // every other selected component.
    const ConfigDialogServices            services;
    EveryKindDesign                       design;
    QWidget                               window;
    RocketComponent&                      tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&                      fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const std::array<RocketComponent*, 1> others{&fins};
    const AppearancePanel* const          panel =
        appearanceOf(showFor(window, services, *design.document, tube, others));
    ASSERT_NE(panel, nullptr);
    panel->useDefaultStyleBox().click();
    const Preferences& preferences = services.services().preferences();
    EXPECT_EQ(tube.getColor(), std::optional<Color>(preferences.getDefaultColor(
                                   componentClassChain(ComponentKind::BODY_TUBE))));
    EXPECT_EQ(fins.getColor(), std::optional<Color>(preferences.getDefaultColor(
                                   componentClassChain(ComponentKind::TRAPEZOID_FIN_SET))));
    EXPECT_NE(tube.getColor(), fins.getColor());
    EXPECT_EQ(fins.getLineStyle(), std::optional<LineStyle>(LineStyle::SOLID));
    // Ticked again: no colour and no line style for either.
    panel->useDefaultStyleBox().click();
    EXPECT_FALSE(tube.getColor().has_value());
    EXPECT_FALSE(fins.getColor().has_value());
    EXPECT_FALSE(fins.getLineStyle().has_value());
    closeDialog();
}

TEST_F(AppearancePanelTest, UseDefaultStyleLeavesNoCopyOfTheDefaultColor)
{
    // OpenRocket bug 56, fixed: Java's button writes back the default colour its refresh shows.
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    RocketComponent&           tube = design.component(ComponentKind::BODY_TUBE);
    tube.setColor(Color(255, 0, 0));
    tube.setLineStyle(LineStyle::DASHED);
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, tube));
    ASSERT_NE(panel, nullptr);
    EXPECT_FALSE(panel->useDefaultStyleBox().isChecked());
    EXPECT_EQ(panel->figureColorHexField().text(), QStringLiteral("#F00"));
    panel->useDefaultStyleBox().click();
    EXPECT_FALSE(tube.getColor().has_value());
    EXPECT_FALSE(tube.getLineStyle().has_value());
    EXPECT_TRUE(panel->useDefaultStyleBox().isChecked());
    closeDialog();
}

TEST_F(AppearancePanelTest, OnlyTheUsersColorChoiceWrites)
{
    ConfigDialogServices services;
    EveryKindDesign      design;
    QWidget              window;
    RocketComponent&     tube = design.component(ComponentKind::BODY_TUBE);
    tube.setColor(Color(255, 0, 0));
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, tube));
    ASSERT_NE(panel, nullptr);
    // A refresh shows the colour and writes nothing.
    const auto modId = design.document->getRocket().getModId();
    panel->figureColorButton().setSelectedColor(QColor(0, 255, 0));
    EXPECT_EQ(design.document->getRocket().getModId(), modId);
    EXPECT_EQ(tube.getColor(), std::optional<Color>(Color(255, 0, 0)));

    // The user's choice in the colour question.
    services.prompts().answerColor(QColor(1, 2, 3));
    panel->figureColorButton().click();
    EXPECT_EQ(tube.getColor(), std::optional<Color>(Color(1, 2, 3)));
    EXPECT_EQ(panel->figureColorHexField().text(), QStringLiteral("#010203"));
    closeDialog();
}

TEST_F(AppearancePanelTest, TheLineStyleListStartsWithDefaultStyle)
{
    // OpenRocket bug 57, fixed: Java's first row is blank and choosing it does nothing.
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    RocketComponent&           tube = design.component(ComponentKind::BODY_TUBE);
    tube.setColor(Color(255, 0, 0));
    tube.setLineStyle(LineStyle::DASHED);
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, tube));
    ASSERT_NE(panel, nullptr);
    EnumComboBox& combo = panel->lineStyleComboBox();
    EXPECT_EQ(comboItems(combo),
              (QStringList{QStringLiteral("Default style"), QStringLiteral("Solid"),
                           QStringLiteral("Dashed"), QStringLiteral("Dotted"),
                           QStringLiteral("Dash-dotted")}));
    EXPECT_EQ(combo.currentIndex(), 2);
    combo.setCurrentIndex(0);
    Q_EMIT combo.activated(0);
    EXPECT_FALSE(tube.getLineStyle().has_value());
    EXPECT_EQ(combo.shownText(), QStringLiteral("Default style"));
    closeDialog();
}

TEST_F(AppearancePanelTest, AHexFieldWritesOnlyAChangedTextAndKeepsTheAlpha)
{
    // OpenRocket bug 58, fixed: Java writes the opaque colour of the text on every Enter and focus
    // loss, so a translucent paint becomes opaque.
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    RocketComponent&           tube = design.component(ComponentKind::BODY_TUBE);
    tube.setColor(Color(1, 2, 3, 77));
    tube.setAppearance(Appearance(Color(200, 100, 50, 128), 0.5));
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, tube));
    ASSERT_NE(panel, nullptr);
    HexColorField& paint = *panel->section(Side::OUTSIDE).paintHex;
    EXPECT_EQ(paint.text(), QStringLiteral("#C86432"));

    // Unchanged: nothing written.
    const auto modId = design.document->getRocket().getModId();
    EXPECT_FALSE(paint.commit());
    EXPECT_FALSE(panel->figureColorHexField().commit());
    EXPECT_EQ(design.document->getRocket().getModId(), modId);

    // Changed: the colour with the alpha kept.
    typeAndCommit(paint, QStringLiteral("FF0000"));
    EXPECT_EQ(outsidePaintOf(tube), Color(255, 0, 0, 128));
    EXPECT_EQ(paint.text(), QStringLiteral("#F00"));
    typeAndCommit(panel->figureColorHexField(), QStringLiteral("#00ff00"));
    EXPECT_EQ(tube.getColor(), std::optional<Color>(Color(0, 255, 0, 77)));

    // Not a colour: the colour's text again, nothing written.
    const auto edited = design.document->getRocket().getModId();
    typeAndCommit(paint, QStringLiteral("orange"));
    EXPECT_EQ(paint.text(), QStringLiteral("#F00"));
    typeAndCommit(paint, QStringLiteral(" "));
    EXPECT_EQ(paint.text(), QStringLiteral("#F00"));
    EXPECT_EQ(design.document->getRocket().getModId(), edited);

    // The dialog commits a pending text before OK.
    paint.setText(QStringLiteral("#123"));
    closeDialog();
    EXPECT_EQ(outsidePaintOf(tube), Color(0x11, 0x22, 0x33, 128));
}

/// Types @p text over the whole text of @p field, which gets the focus, without committing it.
void typeOver(HexColorField& field, const QString& text)
{
    field.setFocus();
    field.selectAll();
    QTest::keyClicks(&field, text);
}

TEST_F(AppearancePanelTest, AColorTypedBeforeUseDefaultIsTickedIsNotWritten)
{
    // A hex field disabled by its box commits nothing. On macOS a click on the box leaves the focus
    // in the field (a button takes no focus there; click() does not move it either), the box then
    // disables the field, and the field's loss of the focus would write the typed colour after the
    // box, which would lose the tick. Java's click takes the focus first, so its text is written
    // before the box, whose default wins. The dialog's commit at OK writes nothing either.
    const ConfigDialogServices   services;
    EveryKindDesign              design;
    QWidget                      window;
    RocketComponent&             tube   = design.component(ComponentKind::BODY_TUBE);
    ComponentConfigDialog* const dialog = showFor(window, services, *design.document, tube);
    const AppearancePanel* const panel  = appearanceOf(dialog);
    ASSERT_NE(panel, nullptr);
    ASSERT_TRUE(Gui::Test::showActive(*dialog));
    const AppearancePanel::Section& outside = panel->section(Side::OUTSIDE);
    outside.useDefault->click();
    ASSERT_TRUE(tube.getAppearance().has_value());
    typeOver(*outside.paintHex, QStringLiteral("123456"));
    outside.useDefault->click();
    EXPECT_FALSE(outside.paintHex->isEnabled());
    EXPECT_FALSE(tube.getAppearance().has_value());
    EXPECT_TRUE(outside.useDefault->isChecked());

    // The 2D colour's field the same.
    BoolCheckBox&  box    = panel->useDefaultStyleBox();
    HexColorField& figure = panel->figureColorHexField();
    box.click();
    ASSERT_TRUE(tube.getColor().has_value());
    typeOver(figure, QStringLiteral("456"));
    box.click();
    EXPECT_FALSE(figure.isEnabled());
    EXPECT_FALSE(tube.getColor().has_value());
    EXPECT_TRUE(box.isChecked());

    // A commit of a disabled field: nothing, and the shown text back.
    figure.setText(QStringLiteral("#789"));
    EXPECT_FALSE(figure.commit());
    EXPECT_EQ(figure.text(), figure.shownText());
    EXPECT_FALSE(tube.getColor().has_value());

    // A text left in the disabled fields at OK.
    outside.paintHex->setText(QStringLiteral("#789"));
    figure.setText(QStringLiteral("#abc"));
    closeDialog();
    EXPECT_FALSE(tube.getAppearance().has_value());
    EXPECT_FALSE(tube.getColor().has_value());
}

// --------------------------------------------------------------------------- 3D Appearance

/// Whether every widget of @p section but its box, the labels and the buttons Edit and Create
/// texture (which have rules of their own) is enabled.
[[nodiscard]] std::string sectionEnabledStates(const AppearancePanel::Section& section)
{
    std::string                          states;
    const std::array<const QWidget*, 20> fields{
        section.texture,      section.selectFile,     section.deleteTexture,  section.paint,
        section.paintHex,     section.scaleX,         section.scaleY,         section.shine,
        section.shineUnit,    section.shineSlider,    section.offsetU,        section.offsetV,
        section.opacity,      section.opacityUnit,    section.opacitySlider,  section.rotation,
        section.rotationUnit, section.rotationSlider, section.opacityAffects, section.edgeMode};
    for (const QWidget* field : fields)
    {
        states += field->isEnabled() ? '1' : '0';
    }
    return states;
}

TEST_F(AppearancePanelTest, ASectionUsingTheDefaultHasOnlyItsBoxEnabled)
{
    const ConfigDialogServices services;
    const ExampleDesign        example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&        document  = example.document();
    RocketComponent&           parachute = componentNamed(document, "Parachute");
    ASSERT_FALSE(parachute.getAppearance().has_value());
    QWidget                      window;
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, document, parachute));
    ASSERT_NE(panel, nullptr);
    const AppearancePanel::Section& section = panel->section(Side::OUTSIDE);
    EXPECT_TRUE(section.useDefault->isChecked());
    EXPECT_TRUE(section.useDefault->isEnabled());
    EXPECT_EQ(sectionEnabledStates(section), std::string(20, '0'));
    EXPECT_FALSE(section.edit->isEnabled());
    // A parachute has no texture creation (TextureCreationService.isComponentSupported()).
    EXPECT_FALSE(section.createTexture->isEnabled());
    EXPECT_EQ(
        section.createTexture->toolTip(),
        QStringLiteral("Automatic texture creation is not supported for this component type"));
    EXPECT_FALSE(panel->hasSection(Side::INSIDE));
    EXPECT_EQ(panel->separateBox(), nullptr);

    // Unticked: the grey defaults, every field enabled; Delete too with "<none>" (kept as Java),
    // Edit not (no image).
    section.useDefault->click();
    EXPECT_EQ(outsidePaintOf(parachute), Color(187, 187, 187));
    EXPECT_FALSE(section.useDefault->isChecked());
    EXPECT_EQ(sectionEnabledStates(section), std::string(20, '1'));
    EXPECT_EQ(section.texture->currentIndex(), 0);
    EXPECT_FALSE(section.edit->isEnabled());
    EXPECT_FALSE(section.createTexture->isEnabled());

    // OpenRocket bug 61, fixed: the box follows the component.
    parachute.setAppearance(std::nullopt);
    EXPECT_TRUE(section.useDefault->isChecked());
    EXPECT_EQ(sectionEnabledStates(section), std::string(20, '0'));
    closeDialog();
}

TEST_F(AppearancePanelTest, OpacityAndOpacityAffectsTextureShowAndWriteTheComponents)
{
    // Every dialog of the appearance-panel pins shows 100 % and an unticked box: a component of
    // other values, shown and written through the fields.
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    RocketComponent&           tube = design.component(ComponentKind::BODY_TUBE);
    AppearanceBuilder          builder;
    builder.setPaint(Color(10, 20, 30, 128));
    builder.setOpacityAffectsTexture(true);
    tube.setAppearance(builder.getAppearance());
    ComponentConfigDialog* const dialog = showFor(window, services, *design.document, tube);
    const AppearancePanel* const panel  = appearanceOf(dialog);
    ASSERT_NE(panel, nullptr);
    ASSERT_TRUE(Gui::Test::showActive(*dialog));
    const AppearancePanel::Section& outside = panel->section(Side::OUTSIDE);
    const DoubleBinding&            opacity = *outside.opacity->binding();
    EXPECT_EQ(opacity.value(), 128.0 / 255);
    EXPECT_EQ(outside.opacitySlider->binding(), outside.opacity->binding());
    EXPECT_TRUE(outside.opacityAffects->isChecked());

    outside.opacityAffects->click();
    const std::optional<Appearance>& written = tube.getAppearance();
    EXPECT_TRUE(written.has_value() && !written->isOpacityAffectsTexture());
    Gui::Test::typeInto(*outside.opacity, QStringLiteral("25"));
    EXPECT_TRUE(outside.opacity->commitEdit());
    // AppearanceBuilder.setOpacity(): (int) (0.25 * 255).
    EXPECT_EQ(outsidePaintOf(tube), Color(10, 20, 30, 63));
    EXPECT_EQ(opacity.value(), 63.0 / 255);
    closeDialog();
}

TEST_F(AppearancePanelTest, DeleteHasTheUnrelatedGapBeforeIt)
{
    // Java: "gapleft unrel" before Delete, MigLayout's unrelated gap, whatever the style's metric
    // (one that spaces by the kinds of the widgets gives -1).
    const ConfigDialogServices   services;
    EveryKindDesign              design;
    QWidget                      window;
    const AppearancePanel* const panel = appearanceOf(
        showFor(window, services, *design.document, design.component(ComponentKind::BODY_TUBE)));
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(Gui::Test::spacingBefore(*panel->section(Side::OUTSIDE).deleteTexture), 12);
    EXPECT_EQ(Gui::Test::spacingBefore(*panel->section(Side::OUTSIDE).createTexture), -1);
    closeDialog();
}

TEST_F(AppearancePanelTest, EditAndDeleteFollowTheTexture)
{
    const ConfigDialogServices   services;
    const ExampleDesign          example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&          document = example.document();
    RocketComponent&             tube     = componentNamed(document, "Body tube");
    QWidget                      window;
    const AppearancePanel* const panel = appearanceOf(showFor(window, services, document, tube));
    ASSERT_NE(panel, nullptr);
    const AppearancePanel::Section& section = panel->section(Side::OUTSIDE);
    TextureComboBox&                combo   = *section.texture;
    EXPECT_EQ(combo.currentText(), QStringLiteral("decals/BodyStripe.png"));
    EXPECT_TRUE(section.edit->isEnabled());
    EXPECT_TRUE(section.deleteTexture->isEnabled());
    EXPECT_TRUE(section.createTexture->isEnabled());

    // "<none>": no Edit, no Delete (Java's refreshDeleteButtonState).
    combo.setCurrentIndex(0);
    Q_EMIT combo.activated(0);
    EXPECT_EQ(outsideImageOf(tube), std::nullopt);
    EXPECT_FALSE(section.edit->isEnabled());
    EXPECT_FALSE(section.deleteTexture->isEnabled());

    // The default ticked and unticked: Delete enabled whatever is selected (kept as Java).
    section.useDefault->click();
    EXPECT_FALSE(section.deleteTexture->isEnabled());
    EXPECT_FALSE(section.createTexture->isEnabled());
    section.useDefault->click();
    EXPECT_TRUE(section.deleteTexture->isEnabled());
    EXPECT_FALSE(section.edit->isEnabled());

    // An image chosen again.
    const int stripe = combo.findText(QStringLiteral("decals/BodyStripe.png"));
    combo.setCurrentIndex(stripe);
    Q_EMIT combo.activated(stripe);
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_TRUE(section.edit->isEnabled());
    EXPECT_TRUE(section.deleteTexture->isEnabled());
    closeDialog();
}

TEST_F(AppearancePanelTest, SelectFileAndDeleteActOnTheSection)
{
    ConfigDialogServices          services;
    const QtRocket::Test::TempDir directory;
    const ExampleDesign           example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&           document = example.document();
    RocketComponent&              tube     = componentNamed(document, "Body tube");
    QWidget                       window;
    const AppearancePanel* const  panel = appearanceOf(showFor(window, services, document, tube));
    ASSERT_NE(panel, nullptr);
    const AppearancePanel::Section& section = panel->section(Side::OUTSIDE);

    const std::filesystem::path file = copyDecalFixture("small.png", directory.path());
    services.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});
    section.selectFile->click();
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/small.png"));
    EXPECT_EQ(section.texture->currentText(), QStringLiteral("decals/small.png"));

    services.prompts().answerOkCancel(true);
    section.deleteTexture->click();
    EXPECT_EQ(outsideImageOf(tube), std::nullopt);
    EXPECT_EQ(section.texture->findText(QStringLiteral("decals/small.png")), -1);
    EXPECT_FALSE(section.deleteTexture->isEnabled());
    closeDialog();
}

TEST_F(AppearancePanelTest, SeparateSidesShowTheSectionsAsTabs)
{
    const ConfigDialogServices         services;
    EveryKindDesign                    design;
    QWidget                            window;
    RocketComponent&                   tube   = design.component(ComponentKind::BODY_TUBE);
    const ComponentConfigDialog* const dialog = showFor(window, services, *design.document, tube);
    const AppearancePanel* const       panel  = appearanceOf(dialog);
    ASSERT_NE(panel, nullptr);
    BoolCheckBox& separate = *panel->separateBox();
    QComboBox&    edges    = *panel->edgesComboBox();
    EXPECT_FALSE(separate.isChecked());
    EXPECT_FALSE(panel->showsSideTabs());
    EXPECT_TRUE(panel->sideTabs()->isHidden());
    EXPECT_FALSE(panel->edgesLabel()->isEnabled());
    EXPECT_FALSE(edges.isEnabled());
    EXPECT_EQ(edges.itemText(0), QStringLiteral("Outside"));
    EXPECT_EQ(edges.itemText(1), QStringLiteral("Inside"));
    EXPECT_EQ(panel->section(Side::OUTSIDE).panel->parentWidget(), &panel->appearanceGroup());

    // Separate: the tabs Outside and Inside with Java's literal tooltips, the outside one shown.
    separate.click();
    EXPECT_TRUE(handlerOf(tube).isSeparateInsideOutside());
    EXPECT_TRUE(panel->showsSideTabs());
    const QTabWidget& tabs = *panel->sideTabs();
    EXPECT_FALSE(tabs.isHidden());
    ASSERT_EQ(tabs.count(), 2);
    EXPECT_EQ(tabs.tabText(0), QStringLiteral("Outside"));
    EXPECT_EQ(tabs.tabToolTip(0), QStringLiteral("Outside Tool Tip"));
    EXPECT_EQ(tabs.tabText(1), QStringLiteral("Inside"));
    EXPECT_EQ(tabs.tabToolTip(1), QStringLiteral("Inside Tool Tip"));
    EXPECT_EQ(tabs.widget(0), panel->section(Side::OUTSIDE).panel);
    EXPECT_EQ(tabs.currentIndex(), 0);
    EXPECT_TRUE(panel->edgesLabel()->isEnabled());
    EXPECT_TRUE(edges.isEnabled());
    // The dialog took the size of its contents (Java: parent.pack()).
    EXPECT_EQ(dialog->size(), dialog->sizeHint().expandedTo(dialog->minimumSizeHint()));

    // The edges: the inside appearance.
    edges.setCurrentIndex(1);
    Q_EMIT edges.activated(1);
    EXPECT_TRUE(handlerOf(tube).isEdgesSameAsInside());

    // Not separate again: the outside section alone.
    separate.click();
    EXPECT_FALSE(handlerOf(tube).isSeparateInsideOutside());
    EXPECT_FALSE(panel->showsSideTabs());
    EXPECT_TRUE(panel->sideTabs()->isHidden());
    EXPECT_EQ(panel->sideTabs()->count(), 1);
    EXPECT_EQ(panel->section(Side::OUTSIDE).panel->parentWidget(), &panel->appearanceGroup());
    EXPECT_FALSE(panel->section(Side::OUTSIDE).panel->isHidden());
    EXPECT_FALSE(edges.isEnabled());
    EXPECT_EQ(edges.currentIndex(), 1);
    closeDialog();
}

TEST_F(AppearancePanelTest, ChoosingTheEdgesItemShownGivesItToEveryComponent)
{
    // Java's edgesComboBox writes on every choice (its action listener), the item it shows too,
    // and InsideColorComponentHandler.setEdgesSameAsInside() forwards the main component's flag to
    // every selected component also when the main one's is unchanged.
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;
    RocketComponent&           tube = design.component(ComponentKind::BODY_TUBE);
    RocketComponent&           nose = design.component(ComponentKind::NOSE_CONE);
    for (RocketComponent* const component : std::array<RocketComponent*, 2>{&tube, &nose})
    {
        dynamic_cast<InsideColorComponent&>(*component)
            .getInsideColorComponentHandler()
            .setSeparateInsideOutside(true);
    }
    dynamic_cast<InsideColorComponent&>(nose).getInsideColorComponentHandler().setEdgesSameAsInside(
        true);
    const std::array<RocketComponent*, 1> others{&nose};
    const AppearancePanel* const          panel =
        appearanceOf(showFor(window, services, *design.document, tube, others));
    ASSERT_NE(panel, nullptr);
    QComboBox& edges = *panel->edgesComboBox();
    ASSERT_TRUE(edges.isEnabled());
    EXPECT_EQ(edges.currentIndex(), 0);
    Q_EMIT edges.activated(0);
    EXPECT_FALSE(handlerOf(tube).isEdgesSameAsInside());
    EXPECT_FALSE(handlerOf(nose).isEdgesSameAsInside());
    EXPECT_EQ(edges.currentIndex(), 0);
    closeDialog();
}

TEST_F(AppearancePanelTest, AFinSetHasALeftAndARightSide)
{
    const ConfigDialogServices   services;
    EveryKindDesign              design;
    QWidget                      window;
    RocketComponent&             fins = design.component(ComponentKind::TRAPEZOID_FIN_SET);
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, fins));
    ASSERT_NE(panel, nullptr);
    ASSERT_NE(panel->separateBox(), nullptr);
    EXPECT_EQ(panel->separateBox()->text(),
              QStringLiteral("Use separate appearance for left and right side(s)"));
    EXPECT_EQ(panel->separateBox()->toolTip(),
              QStringLiteral("Use a separate appearance for left and right side(s)"));
    EXPECT_EQ(panel->edgesComboBox()->itemText(0), QStringLiteral("Left Side"));
    EXPECT_EQ(panel->edgesComboBox()->itemText(1), QStringLiteral("Right Side"));
    panel->separateBox()->click();
    EXPECT_EQ(panel->sideTabs()->tabText(0), QStringLiteral("Left Side"));
    EXPECT_EQ(panel->sideTabs()->tabText(1), QStringLiteral("Right Side"));

    // The right side's default box changes the inside appearance alone (OpenRocket bug 60, the
    // model's).
    const AppearancePanel::Section& right = panel->section(Side::INSIDE);
    EXPECT_TRUE(right.useDefault->isChecked());
    right.useDefault->click();
    EXPECT_TRUE(handlerOf(fins).getInsideAppearance().has_value());
    EXPECT_FALSE(fins.getAppearance().has_value());
    EXPECT_FALSE(right.useDefault->isChecked());
    EXPECT_TRUE(panel->section(Side::OUTSIDE).useDefault->isChecked());
    closeDialog();
}

TEST_F(AppearancePanelTest, CancelUndoesTheTabsEdits)
{
    ConfigDialogServices services;
    services.preferences().setShowDiscardConfirmation(false);
    EveryKindDesign              design;
    QWidget                      window;
    RocketComponent&             tube = design.component(ComponentKind::BODY_TUBE);
    const Uuid                   id   = tube.getId();
    const AppearancePanel* const panel =
        appearanceOf(showFor(window, services, *design.document, tube));
    ASSERT_NE(panel, nullptr);
    panel->useDefaultStyleBox().click();
    panel->section(Side::OUTSIDE).useDefault->click();
    ASSERT_TRUE(tube.getColor().has_value());
    ASSERT_TRUE(tube.getAppearance().has_value());
    ComponentConfigDialog::dialog()->configurator().cancelButton().click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const RocketComponent* const restored = design.document->getRocket().findComponent(id);
    ASSERT_NE(restored, nullptr);
    EXPECT_FALSE(restored->getColor().has_value());
    EXPECT_FALSE(restored->getAppearance().has_value());
}

// --------------------------------------------------------------------------- the lifetime

TEST_F(AppearancePanelTest, TheDialogsClosingEndsTheModel)
{
    const ConfigDialogServices   services;
    EveryKindDesign              design;
    QWidget                      window;
    const AppearancePanel* const panel = appearanceOf(
        showFor(window, services, *design.document, design.component(ComponentKind::BODY_TUBE)));
    ASSERT_NE(panel, nullptr);
    const AppearanceEditing& editing = panel->editing();
    EXPECT_TRUE(editing.isValid());
    ComponentConfigDialog::disposeDialog();
    EXPECT_FALSE(editing.isValid());
    EXPECT_FALSE(panel->editingSelection()->isValid());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The class names of the kinds Create texture supports, each followed by a space.
[[nodiscard]] std::string textureCreationKinds()
{
    std::string supported;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (AppearancePanel::isTextureCreationSupported(kind))
        {
            supported += std::string(className(kind)) + ' ';
        }
    }
    return supported;
}

TEST_F(AppearancePanelTest, TextureCreationIsJavasForTheseKinds)
{
    // TextureCreationService.isComponentSupported(): FinSet, SymmetricComponent, InnerTube and
    // TubeCoupler.
    EXPECT_EQ(textureCreationKinds(),
              "BodyTube Transition NoseCone TrapezoidFinSet EllipticalFinSet FreeformFinSet "
              "InnerTube TubeCoupler ");
}

// --------------------------------------------------------------------------- the decal editor

/// The answer of "Edit decal" with the default editor: "just this one" when @p editOne.
[[nodiscard]] UserPrompts::EditDecalAnswer defaultEditorAnswer(bool editOne)
{
    return {.editOne         = editOne,
            .useSystemEditor = true,
            .commandLine     = QString(),
            .rememberEditor  = false};
}

TEST_F(AppearancePanelTest, EditOpensTheImageInTheEditorAndTheDesignFollowsItsSaves)
{
    // AppearancePanel.editButtonAction(): EditDecalHelper.editDecal() of the main component, then
    // the image it gives on the builder. No program starts: the tests' launcher records.
    ConfigDialogServices         services;
    const ExampleDesign          example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&          document = example.document();
    RocketComponent&             tube     = componentNamed(document, "Body tube");
    QWidget                      window;
    const AppearancePanel* const panel = appearanceOf(showFor(window, services, document, tube));
    ASSERT_NE(panel, nullptr);
    const AppearancePanel::Section& section = panel->section(Side::OUTSIDE);
    ASSERT_TRUE(section.edit->isEnabled());
    const std::shared_ptr<DecalImage> image = document.findDecalImage("decals/BodyStripe.png");
    ASSERT_NE(image, nullptr);

    services.prompts().answerEditDecal(defaultEditorAnswer(true));
    section.edit->click();
    ASSERT_EQ(services.prompts().editDecalRequests().size(), 1U);
    EXPECT_TRUE(services.prompts().editDecalRequests().front().askForEditor);
    EXPECT_EQ(services.prompts().editDecalRequests().front().usageCount, 1U);
    ASSERT_TRUE(image->getDecalFile().has_value());
    const std::filesystem::path file = image->getDecalFile().value_or(std::filesystem::path());
    EXPECT_EQ(file.parent_path(),
              services.temporaryFiles().directory().value_or(std::filesystem::path()));
    EXPECT_EQ(services.externalLauncher().openedUrls().size(), 1U);
    ASSERT_EQ(services.decalFileWatcher().currentWatches().size(), 1U);
    EXPECT_EQ(services.decalFileWatcher().currentWatches().front().file, file);
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(section.texture->currentText(), QStringLiteral("decals/BodyStripe.png"));

    // The editor saved: the components that show the image fire TEXTURE_CHANGE.
    ASSERT_TRUE(QtRocket::writeTextFile(file, "edited").has_value());
    int                                           textureChanges = 0;
    const ComponentChangeSignal::ScopedConnection counting(
        document.getRocket().addComponentChangeListener(
            [&textureChanges](const ComponentChangeEvent& event) {
                textureChanges += event.isTextureChange() ? 1 : 0;
            }));
    EXPECT_TRUE(services.decalFileWatcher().fire(*image));
    EXPECT_EQ(textureChanges, 1);
    closeDialog();
}

TEST_F(AppearancePanelTest, EditOfASharedImageGivesTheEditedComponentsACopy)
{
    // "just this one": the main component's copy (EditDecalHelper.makeDecalUnique()), which the
    // builder then gives every selected component (Java: the config listeners), and not the
    // components outside the selection.
    ConfigDialogServices services;
    const ExampleDesign  example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&  document = example.document();
    RocketComponent&     tube     = componentNamed(document, "Body tube");
    RocketComponent&     nose     = componentNamed(document, "Nose cone");
    RocketComponent&     fins     = componentNamed(document, "Trapezoidal fin set");
    nose.setAppearance(tube.getAppearance());
    fins.setAppearance(tube.getAppearance());
    QWidget                               window;
    const std::array<RocketComponent*, 1> others{&nose};
    const AppearancePanel* const          panel =
        appearanceOf(showFor(window, services, document, tube, others));
    ASSERT_NE(panel, nullptr);
    services.prompts().answerEditDecal(defaultEditorAnswer(true));
    panel->section(Side::OUTSIDE).edit->click();
    ASSERT_EQ(services.prompts().editDecalRequests().size(), 1U);
    EXPECT_EQ(services.prompts().editDecalRequests().front().usageCount, 3U);
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe (1).png"));
    EXPECT_EQ(outsideImageOf(nose), std::optional<std::string>("decals/BodyStripe (1).png"));
    EXPECT_EQ(outsideImageOf(fins), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(panel->section(Side::OUTSIDE).texture->currentText(),
              QStringLiteral("decals/BodyStripe (1).png"));
    const std::shared_ptr<DecalImage> copy = document.findDecalImage("decals/BodyStripe (1).png");
    ASSERT_NE(copy, nullptr);
    EXPECT_TRUE(copy->getDecalFile().has_value());
    EXPECT_FALSE(document.findDecalImage("decals/BodyStripe.png")->getDecalFile().has_value());
    closeDialog();
}

TEST_F(AppearancePanelTest, EditWithAStoredEditorAsksNothingAndCancelUndoesTheCopy)
{
    // A stored editor and an image used once: the editor starts at once. The writes belong to the
    // dialog's undo session: its Cancel takes the copy off the component (the image stays in the
    // document's list, as Java's).
    ConfigDialogServices services;
    services.preferences().setShowDiscardConfirmation(false);
    DecalEditorPreferences::setEditor(
        services.preferences(), {.useSystemEditor = false, .commandLine = QStringLiteral("gimp")});
    const ExampleDesign          example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&          document = example.document();
    RocketComponent&             tube     = componentNamed(document, "Body tube");
    const Uuid                   id       = tube.getId();
    QWidget                      window;
    const AppearancePanel* const panel = appearanceOf(showFor(window, services, document, tube));
    ASSERT_NE(panel, nullptr);
    panel->section(Side::OUTSIDE).edit->click();
    EXPECT_TRUE(services.prompts().editDecalRequests().empty());
    ASSERT_EQ(services.externalLauncher().launches().size(), 1U);
    EXPECT_EQ(services.externalLauncher().launches().front().program,
              EditorCommandLine::build(QStringLiteral("gimp"), QStringLiteral("f")).first());

    // "just this one" of an image used twice, then Cancel.
    componentNamed(document, "Nose cone").setAppearance(tube.getAppearance());
    services.prompts().answerEditDecal(defaultEditorAnswer(true));
    panel->section(Side::OUTSIDE).edit->click();
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe (1).png"));
    ComponentConfigDialog::dialog()->configurator().cancelButton().click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const RocketComponent* const restored = document.getRocket().findComponent(id);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(outsideImageOf(*restored), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_NE(document.findDecalImage("decals/BodyStripe (1).png"), nullptr);
}

/// The prompts of a test's ScriptedUserPrompts that run @p whileAsked in "Edit decal" before the
/// script answers it, as something its event loop runs (the configuration dialog closed by a
/// change in another window).
class WhileEditDecalAsked final : public Test::ForwardingUserPrompts
{
public:
    WhileEditDecalAsked(UserPrompts& delegate, std::function<void()> whileAsked)
      : ForwardingUserPrompts(delegate), m_whileAsked(std::move(whileAsked))
    {
    }

    // The parent is not passed on: it may have gone.
    [[nodiscard]] std::optional<EditDecalAnswer> askEditDecal(
        QWidget* /*parent*/, const EditDecalRequest& request) override
    {
        m_whileAsked();
        return delegate().askEditDecal(nullptr, request);
    }

private:
    std::function<void()> m_whileAsked;
};

TEST_F(AppearancePanelTest, ADialogClosedDuringEditDecalEndsTheEdit)
{
    // The tab goes with its dialog while "Edit decal" is open: nothing is copied, written or
    // started afterwards (the writes would fall outside the closed dialog's undo session).
    ConfigDialogServices services;
    WhileEditDecalAsked  closing(services.prompts(), [] { closeDialog(); });
    const GuiServices    asking = Gui::Test::withPrompts(services.services(), closing);
    const ExampleDesign  example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&  document = example.document();
    RocketComponent&     tube     = componentNamed(document, "Body tube");
    componentNamed(document, "Nose cone").setAppearance(tube.getAppearance());
    QWidget window;
    ComponentConfigDialog::showDialog(window, asking, document, tube, {}, false, false);
    const AppearancePanel* const panel = appearanceOf(ComponentConfigDialog::dialog());
    ASSERT_NE(panel, nullptr);
    services.prompts().answerEditDecal(defaultEditorAnswer(true));
    panel->section(Side::OUTSIDE).edit->click();
    EXPECT_EQ(ComponentConfigDialog::dialog(), nullptr);
    EXPECT_EQ(services.prompts().editDecalRequests().size(), 1U);
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(document.findDecalImage("decals/BodyStripe (1).png"), nullptr);
    EXPECT_TRUE(services.externalLauncher().launches().empty());
}

// ---------------------------------------------------------------------------- Create texture

/// The answer of "Create texture" for a body tube at 10 DPI named "Body tube", the transforms
/// reset when @p reset.
[[nodiscard]] UserPrompts::TextureCreationSettings tubeTextureAnswer(bool reset)
{
    return {.dpi             = 10.0,
            .fileName        = QStringLiteral("Body tube"),
            .resetTransforms = reset,
            .drawOutline     = false,
            .outlineWidth    = 0,
            .outlineColor    = QColor(0, 0, 0)};
}

/// The texture transforms of @p component's outside decal: its scale u and v, its offset u and v
/// and its rotation; NaNs with a test failure without one.
[[nodiscard]] std::array<double, 5> outsideTransformsOf(const RocketComponent& component)
{
    const std::optional<Appearance>& appearance = component.getAppearance();
    if (!appearance.has_value() || !appearance->getTexture().has_value())
    {
        ADD_FAILURE() << component.getName() << " has no decal";
        constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
        return {kNaN, kNaN, kNaN, kNaN, kNaN};
    }
    const Decal& decal = *appearance->getTexture();
    return {decal.getScale().x, decal.getScale().y, decal.getOffset().x, decal.getOffset().y,
            decal.getRotation()};
}

/// The body tube's Appearance tab of "A simple model rocket" with its texture transforms set
/// (scale x 4, offset x 0.25, rotation 1 rad), shown for its own window.
struct TransformedTube
{
    ConfigDialogServices         services;
    ExampleDesign                example{ExampleDesign::kSimpleModelRocket};
    RocketComponent&             tube{componentNamed(example.document(), "Body tube")};
    QWidget                      window;
    const AppearancePanel* const panel{
        appearanceOf(showFor(window, services, example.document(), tube))};

    TransformedTube()
    {
        if (panel != nullptr)
        {
            panel->editing().setScaleX(Side::OUTSIDE, 4.0);
            panel->editing().setOffsetU(Side::OUTSIDE, 0.25);
            panel->editing().setRotation(Side::OUTSIDE, 1.0);
        }
    }
};

TEST_F(AppearancePanelTest, CreateTextureMakesATextureAndOpensItInTheEditor)
{
    // AppearancePanel.handleCreateTexture(): TextureCreationDialog, the texture registered and
    // chosen on the section, its transforms reset, then the decal editor (editButtonAction()).
    TransformedTube test;
    ASSERT_NE(test.panel, nullptr);
    const AppearancePanel::Section& section = test.panel->section(Side::OUTSIDE);
    ASSERT_TRUE(section.createTexture->isEnabled());
    const std::array<double, 5> transformed = outsideTransformsOf(test.tube);
    EXPECT_EQ(transformed.at(0), 0.25);
    test.services.prompts().answerTextureCreation(tubeTextureAnswer(true));
    test.services.prompts().answerEditDecal(defaultEditorAnswer(true));
    section.createTexture->click();

    ASSERT_EQ(test.services.prompts().textureCreationRequests().size(), 1U);
    EXPECT_EQ(test.services.prompts().textureCreationRequests().front().initial.fileName,
              QStringLiteral("body-tube"));
    EXPECT_EQ(outsideImageOf(test.tube), std::optional<std::string>("decals/body-tube.png"));
    EXPECT_EQ(section.texture->currentText(), QStringLiteral("decals/body-tube.png"));
    // Java's resetTextureTransforms(): scale 1, offset 0, rotation 0.
    EXPECT_EQ(outsideTransformsOf(test.tube), (std::array<double, 5>{1.0, 1.0, 0.0, 0.0, 0.0}));
    // The decal editor on the new image, used by the tube alone: a temporary copy given to the
    // default editor, watched.
    ASSERT_EQ(test.services.prompts().editDecalRequests().size(), 1U);
    EXPECT_EQ(test.services.prompts().editDecalRequests().front().usageCount, 1U);
    EXPECT_EQ(test.services.externalLauncher().openedUrls().size(), 1U);
    EXPECT_EQ(test.services.decalFileWatcher().currentWatches().size(), 1U);
    EXPECT_TRUE(section.edit->isEnabled());
    closeDialog();
}

TEST_F(AppearancePanelTest, CreateTextureWithoutTheResetKeepsTheTransforms)
{
    TransformedTube test;
    ASSERT_NE(test.panel, nullptr);
    test.services.prompts().answerTextureCreation(tubeTextureAnswer(false));
    test.services.prompts().answerEditDecal(std::nullopt);
    test.panel->section(Side::OUTSIDE).createTexture->click();
    EXPECT_EQ(outsideImageOf(test.tube), std::optional<std::string>("decals/body-tube.png"));
    const std::array<double, 5> transforms = outsideTransformsOf(test.tube);
    EXPECT_EQ(transforms.at(0), 0.25);
    EXPECT_EQ(transforms.at(2), 0.25);
    EXPECT_EQ(transforms.at(4), 1.0);
    // "Edit decal" cancelled: no editor, the texture stays chosen (Java: the builder's image).
    EXPECT_EQ(test.services.prompts().editDecalRequests().size(), 1U);
    EXPECT_TRUE(test.services.externalLauncher().openedUrls().empty());
    closeDialog();
}

TEST_F(AppearancePanelTest, CreateTextureCancelledChangesNothing)
{
    TransformedTube test;
    ASSERT_NE(test.panel, nullptr);
    test.services.prompts().answerTextureCreation(std::nullopt);
    test.panel->section(Side::OUTSIDE).createTexture->click();
    EXPECT_EQ(outsideImageOf(test.tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(test.example.document().findDecalImage("decals/body-tube.png"), nullptr);
    EXPECT_TRUE(test.services.prompts().editDecalRequests().empty());
    EXPECT_EQ(outsideTransformsOf(test.tube).at(0), 0.25);
    closeDialog();
}

/// The prompts of a test's ScriptedUserPrompts that run @p whileAsked in "Create texture" before
/// the script answers it (the configuration dialog closed by a change in another window).
class WhileTextureCreationAsked final : public Test::ForwardingUserPrompts
{
public:
    WhileTextureCreationAsked(UserPrompts& delegate, std::function<void()> whileAsked)
      : ForwardingUserPrompts(delegate), m_whileAsked(std::move(whileAsked))
    {
    }

    // The parent is not passed on: it may have gone.
    [[nodiscard]] std::optional<TextureCreationSettings> askTextureCreation(
        QWidget* /*parent*/, const TextureCreationRequest& request) override
    {
        m_whileAsked();
        return delegate().askTextureCreation(nullptr, request);
    }

private:
    std::function<void()> m_whileAsked;
};

TEST_F(AppearancePanelTest, ADialogClosedDuringCreateTextureEndsIt)
{
    // The tab goes with its dialog while "Create texture" is open: no texture is made, registered
    // or edited (its writes would fall outside the closed dialog's undo session).
    ConfigDialogServices      services;
    WhileTextureCreationAsked closing(services.prompts(), closeDialog);
    const GuiServices         asking = Gui::Test::withPrompts(services.services(), closing);
    const ExampleDesign       example{ExampleDesign::kSimpleModelRocket};
    OpenRocketDocument&       document = example.document();
    RocketComponent&          tube     = componentNamed(document, "Body tube");
    QWidget                   window;
    ComponentConfigDialog::showDialog(window, asking, document, tube, {}, false, false);
    const AppearancePanel* const panel = appearanceOf(ComponentConfigDialog::dialog());
    ASSERT_NE(panel, nullptr);
    services.prompts().answerTextureCreation(tubeTextureAnswer(true));
    panel->section(Side::OUTSIDE).createTexture->click();
    EXPECT_EQ(ComponentConfigDialog::dialog(), nullptr);
    EXPECT_EQ(services.prompts().textureCreationRequests().size(), 1U);
    EXPECT_EQ(outsideImageOf(tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(document.findDecalImage("decals/body-tube.png"), nullptr);
    EXPECT_TRUE(services.prompts().editDecalRequests().empty());
    EXPECT_FALSE(services.temporaryFiles().directory().has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
