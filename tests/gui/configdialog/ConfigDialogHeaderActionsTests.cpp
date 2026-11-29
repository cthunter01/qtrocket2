// The configuration dialog's header menu (the kebab menu of RocketComponentConfig,
// RocketComponentConfig.java:225-260) and the window's actions it shows
// (ConfigDialogHeaderActions): Java shows Scale..., OBJ and SVG when the dialog's owner is a
// BasicFrame; here the window's own part installs its actions (main/ConfigDialogRequests, run 3 of
// Milestone 5: the window's Scale action), so these tests install test actions.

#include "QtRocket/gui/configdialog/ConfigDialogHeaderActions.h"

#include <memory>
#include <span>
#include <string>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QPointer>
#include <QSignalSpy>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "ConfigDialogTestSupport.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/KebabMenu.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"

namespace QtRocket::Gui
{

namespace
{

using ConfigDialogHeaderActionsTest = Test::ConfigDialogTest;
using Test::ConfigDialogServices;
using Test::EveryKindDesign;

/// The header menu of the dialog of @p component shown for @p window; null when it has none.
[[nodiscard]] KebabMenu* headerMenuOf(QWidget& window, const ConfigDialogServices& services,
                                      EveryKindDesign& design, ComponentKind kind)
{
    ComponentConfigDialog::showDialog(window, services.services(), *design.document,
                                      design.component(kind), {}, false, false);
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "no configuration dialog";
        return nullptr;
    }
    return dialog->configurator().headerMenu();
}

/// Closes the open dialog and deletes it.
void closeDialog()
{
    ComponentConfigDialog::disposeDialog();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The differences of the header menus of the dialogs of a few kinds of @p design, shown for
/// @p window, from a menu of @p action alone, visible in the header (one line each).
[[nodiscard]] std::string headerMenuDifferences(QWidget&                    window,
                                                const ConfigDialogServices& services,
                                                EveryKindDesign& design, QAction& action)
{
    std::string differences;
    for (const ComponentKind kind :
         {ComponentKind::BODY_TUBE, ComponentKind::POD_SET, ComponentKind::PARACHUTE})
    {
        const KebabMenu* const menu = headerMenuOf(window, services, design, kind);
        const std::string      name(className(kind));
        if (menu == nullptr)
        {
            differences += name + ": no menu\n";
            continue;
        }
        const ComponentConfigDialog& dialog = *ComponentConfigDialog::dialog();
        if (menu->objectName() != QStringLiteral("kebabMenu") ||
            menu->popupMenu().actions() != QList<QAction*>{&action})
        {
            differences += name + ": the menu's name or actions\n";
        }
        if (menu->parentWidget() != dialog.configurator().nameField().parentWidget() ||
            !menu->isVisibleTo(&dialog))
        {
            differences += name + ": not shown in the header\n";
        }
        closeDialog();
    }
    return differences;
}

TEST_F(ConfigDialogHeaderActionsTest, AWindowHoldsTheActionsItWasGiven)
{
    QWidget window;
    EXPECT_TRUE(ConfigDialogHeaderActions::of(window).isEmpty());
    auto* scale     = makeChild<QAction>(&window, QStringLiteral("Scale..."));
    auto  svgExport = std::make_unique<QAction>(QStringLiteral("Export as SVG"));
    ConfigDialogHeaderActions::install(window, {scale, nullptr, svgExport.get()});
    EXPECT_EQ(ConfigDialogHeaderActions::of(window), (QList<QAction*>{scale, svgExport.get()}));
    const auto* installed = window.findChild<ConfigDialogHeaderActions*>(
        QString::fromLatin1(ConfigDialogHeaderActions::kObjectName));
    ASSERT_NE(installed, nullptr);
    EXPECT_EQ(installed->parent(), &window);

    // Installed again: the list replaced, one object still.
    ConfigDialogHeaderActions::install(window, {svgExport.get()});
    EXPECT_EQ(ConfigDialogHeaderActions::of(window), (QList<QAction*>{svgExport.get()}));
    EXPECT_EQ(window.findChildren<ConfigDialogHeaderActions*>().size(), 1);

    // An action that goes is left out.
    svgExport.reset();
    EXPECT_TRUE(ConfigDialogHeaderActions::of(window).isEmpty());
}

TEST_F(ConfigDialogHeaderActionsTest, ADialogOfAWindowWithActionsHasTheMenuInItsHeader)
{
    const ConfigDialogServices services;
    EveryKindDesign            design;
    QWidget                    window;

    // No actions: no menu (Java: an owner that is no BasicFrame).
    EXPECT_EQ(headerMenuOf(window, services, design, ComponentKind::BODY_TUBE), nullptr);
    closeDialog();

    auto scale = std::make_unique<QAction>(QStringLiteral("Scale..."));
    scale->setToolTip(QStringLiteral("Scale parts of the rocket design"));
    ConfigDialogHeaderActions::install(window, {scale.get()});
    // The dialog of every kind has it, in its header after the name field and the preset row.
    EXPECT_EQ(headerMenuDifferences(window, services, design, *scale), "");
    // The Rocket's dialog shows its own rows in place of the header (Java's RocketConfig:
    // removeAll(), the menu with it).
    const KebabMenu* const rocketMenu =
        headerMenuOf(window, services, design, ComponentKind::ROCKET);
    ASSERT_NE(rocketMenu, nullptr);
    EXPECT_FALSE(rocketMenu->isVisibleTo(ComponentConfigDialog::dialog()));
    closeDialog();

    // Choosing the item triggers the window's action. Before the menu: MigLayout's unrelated gap
    // ("gapleft unrel"), whatever the style's metric.
    const KebabMenu* const menu = headerMenuOf(window, services, design, ComponentKind::NOSE_CONE);
    ASSERT_NE(menu, nullptr);
    EXPECT_EQ(Gui::Test::spacingBefore(*menu), 12);
    const QSignalSpy triggered(scale.get(), &QAction::triggered);
    menu->popupMenu().actions().front()->trigger();
    EXPECT_EQ(triggered.count(), 1);
    closeDialog();

    // The action gone: no menu.
    scale.reset();
    EXPECT_EQ(headerMenuOf(window, services, design, ComponentKind::NOSE_CONE), nullptr);
    closeDialog();
}

TEST_F(ConfigDialogHeaderActionsTest, APanelOutsideADialogHasNoMenu)
{
    // Java: no menu without a parent dialog.
    const ConfigDialogServices services;
    const EveryKindDesign      design;
    QWidget                    window;
    auto*                      scale = makeChild<QAction>(&window, QStringLiteral("Scale..."));
    ConfigDialogHeaderActions::install(window, {scale});
    auto* panel = makeChild<RocketComponentConfig>(
        &window, *design.document, services.services(),
        std::make_shared<ComponentSelection>(design.component(ComponentKind::BODY_TUBE),
                                             std::span<RocketComponent* const>{}));
    EXPECT_EQ(panel->headerMenu(), nullptr);
    panel->release();
}

}  // namespace

}  // namespace QtRocket::Gui
