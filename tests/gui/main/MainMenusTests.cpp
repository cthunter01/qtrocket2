#include "QtRocket/gui/main/MainMenus.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QChar>
#include <QIcon>
#include <QImage>
#include <QKeySequence>
#include <QList>
#include <QMenu>
#include <QMenuBar>
#include <QSize>
#include <QString>
#include <Qt>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Error.h"
#include "TestGuiServices.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using MainMenusTest = Test::GuiTest;
using Texts         = std::vector<std::string>;

/// The name of the item @p action: its object name, or its submenu's.
[[nodiscard]] std::string itemName(const QAction& action)
{
    const QMenu* const submenu = action.menu();
    return QtStrings::toUtf8(submenu != nullptr ? submenu->objectName() : action.objectName());
}

/// The name of each item of @p menu (itemName()), "---" for a separator.
[[nodiscard]] Texts itemNames(const QMenu& menu)
{
    Texts names;
    for (const QAction* action : menu.actions())
    {
        names.push_back(action->isSeparator() ? std::string("---") : itemName(*action));
    }
    return names;
}

/// The text of each item of @p menu, "---" for a separator.
[[nodiscard]] Texts itemTexts(const QMenu& menu)
{
    Texts texts;
    for (const QAction* action : menu.actions())
    {
        texts.push_back(action->isSeparator() ? std::string("---")
                                              : QtStrings::toUtf8(action->text()));
    }
    return texts;
}

/// The object names of the menus of @p menuBar that are shown.
[[nodiscard]] Texts shownMenus(const QMenuBar& menuBar)
{
    Texts names;
    for (const QAction* action : menuBar.actions())
    {
        if (action->isVisible() && action->menu() != nullptr)
        {
            names.push_back(QtStrings::toUtf8(action->menu()->objectName()));
        }
    }
    return names;
}

/// The keys of @p action, as text.
[[nodiscard]] std::string keys(const QAction& action)
{
    return QtStrings::toUtf8(QKeySequence::listToString(action.shortcuts()));
}

/// The platform's keys of @p key, as text.
[[nodiscard]] std::string standardKeys(QKeySequence::StandardKey key)
{
    return QtStrings::toUtf8(QKeySequence::listToString(QKeySequence::keyBindings(key)));
}

/// Ctrl (Cmd on macOS) and @p key, as text.
[[nodiscard]] std::string menuKey(Qt::Key key)
{
    return QtStrings::toUtf8(QKeySequence(Qt::CTRL | key).toString());
}

/// Every action of @p menu and its submenus, the submenus' own actions included.
void collectActions(const QMenu& menu, std::vector<const QAction*>& actions)
{
    for (const QAction* action : menu.actions())
    {
        if (action->isSeparator())
        {
            continue;
        }
        actions.push_back(action);
        if (const QMenu* submenu = action->menu(); submenu != nullptr)
        {
            collectActions(*submenu, actions);
        }
    }
}

/// The names of those of @p actions that are not window shortcuts.
[[nodiscard]] Texts notWindowShortcuts(const std::vector<const QAction*>& actions)
{
    Texts names;
    for (const QAction* action : actions)
    {
        if (action->shortcutContext() != Qt::WindowShortcut)
        {
            names.push_back(itemName(*action));
        }
    }
    return names;
}

/// "<name> <role>" of those of @p actions that have a menu role.
[[nodiscard]] Texts menuRoles(const std::vector<const QAction*>& actions)
{
    Texts roles;
    for (const QAction* action : actions)
    {
        if (action->menuRole() != QAction::NoRole)
        {
            roles.push_back(itemName(*action) + " " + std::to_string(action->menuRole()));
        }
    }
    return roles;
}

/// The names of those of @p actions that are enabled.
[[nodiscard]] Texts enabledItems(const std::vector<const QAction*>& actions)
{
    Texts names;
    for (const QAction* action : actions)
    {
        if (action->isEnabled())
        {
            names.push_back(itemName(*action));
        }
    }
    return names;
}

/// The names of those of @p actions that have no icon.
[[nodiscard]] Texts withoutIcon(const std::vector<const QAction*>& actions)
{
    Texts names;
    for (const QAction* action : actions)
    {
        if (action->icon().isNull())
        {
            names.push_back(itemName(*action));
        }
    }
    return names;
}

/// The keys that more than one of @p actions has, each as "<key>: <name> <name> ...".
[[nodiscard]] Texts sharedKeys(const std::vector<const QAction*>& actions)
{
    std::map<std::string, std::string> owners;
    std::map<std::string, int>         counts;
    for (const QAction* action : actions)
    {
        for (const QKeySequence& key : action->shortcuts())
        {
            const std::string text = QtStrings::toUtf8(key.toString());
            owners[text] += " " + itemName(*action);
            ++counts[text];
        }
    }
    Texts shared;
    for (const auto& [key, count] : counts)
    {
        if (count > 1)
        {
            shared.push_back(key + ":" + owners[key]);
        }
    }
    return shared;
}

/// An item as OpenRocket has it (BasicFrame, RocketActions, UndoRedoAction, messages.properties):
/// its text with the mnemonic marked, its accessible description (here the status tip; empty for
/// none), its tooltip (empty for none of its own: Qt's of the text) and its icon.
struct Item
{
    std::string_view         name;
    std::string_view         text;
    std::string_view         statusTip;
    std::string_view         toolTip;
    std::optional<Icons::Id> icon;
};

constexpr Item item(std::string_view name, std::string_view text, std::string_view statusTip,
                    std::string_view toolTip, std::optional<Icons::Id> icon)
{
    return {.name = name, .text = text, .statusTip = statusTip, .toolTip = toolTip, .icon = icon};
}

using Id = Icons::Id;

// Every item of a design window's File, Edit, Tools and Help menus, in their order.
constexpr std::array kDesignWindowItems{
    item("newAction", "&New", "Create a new rocket design", "", Id::FILE_NEW),
    item("openAction", "&Open\u2026", "Open a rocket design", "", Id::FILE_OPEN),
    item("openRecentMenu", "Open recent", "Open a recent rocket design", "", Id::FILE_OPEN_RECENT),
    item("openExampleMenu", "Open example", "Open an example rocket design", "",
         Id::FILE_OPEN_EXAMPLE),
    // Import and Export as: the generic icons where BasicFrame's RockSim and SVG items show the
    // two programs' logos (the user's decision for Milestone 8).
    item("importMenu", "Import", "Import a rocket design file from another program", "",
         Id::FILE_IMPORT),
    item("importRockSimAction", "RockSim (.rkt)", "Import design from RockSim file into QtRocket",
         "", Id::FILE_IMPORT),
    item("saveAction", "&Save", "Save the current rocket design", "", Id::FILE_SAVE),
    item("saveAsAction", "S&ave as\u2026", "Save the current rocket design to a new file", "",
         Id::FILE_SAVE_AS),
    item("exportAsMenu", "Export as\u2026", "Export design as selected file format", "",
         Id::FILE_EXPORT),
    item("exportRockSimAction", "RockSim (.rkt)", "Export design to RockSim file", "",
         Id::FILE_EXPORT),
    item("exportSvgAction", "SVG (.svg)", "Export component profile(s) to a single SVG sheet.", "",
         Id::FILE_EXPORT),
    item("exportDecalAction", "Save decal images\u2026",
         "Save a decal from the current rocket design to a file for editing.", "", Id::SAVE_DECAL),
    item("printAction", "&Print design info\u2026",
         "Print design specifications, including the parts list and fin templates, print or save "
         "as PDF",
         "", Id::FILE_PRINT),
    item("exportSimulationTableAction", "Export simulation table as CSV file", "", "",
         Id::SIM_TABLE_EXPORT),
    item("propertiesAction", "Propert&ies", "View the file properties", "", Id::CONFIGURE),
    item("closeAction", "&Close design", "Close the current rocket design", "", Id::FILE_CLOSE),
    item("quitAction", "&Quit", "Quit the program", "", Id::FILE_QUIT),
    item("undoAction", "&Undo", "Undo the previous operation", "", Id::EDIT_UNDO),
    item("redoAction", "&Redo", "Redo the previously undone operation", "", Id::EDIT_REDO),
    item("editAction", "&Edit", "", "Edit the selected component.", Id::EDIT_EDIT),
    item("cutAction", "Cu&t", "",
         "Cut these components or simulations to the clipboard and delete from this design",
         Id::EDIT_CUT),
    item("copyAction", "&Copy", "", "Copy these components (and subcomponents) to the clipboard.",
         Id::EDIT_COPY),
    item("pasteAction", "Paste", "",
         "Paste the components or simulations on the clipboard to the design.", Id::EDIT_PASTE),
    item("duplicateAction", "&Duplicate", "", "Duplicate this component (and subcomponents).",
         Id::EDIT_DUPLICATE),
    item("deleteAction", "Delete", "", "Delete the selected components or simulations.",
         Id::EDIT_DELETE),
    item("selectMenu", "Select", "", "", std::nullopt),
    item("selectSameColorAction", "Components of same color", "",
         "Select all components of the same color as this component.", std::nullopt),
    item("deselectAllAction", "Deselect all", "", "Deselect all currently selected components.",
         std::nullopt),
    item("scaleAction", "Scale", "", "Scale parts of the rocket design", Id::EDIT_SCALE),
    item("visibilityMenu", "Visibility", "", "", std::nullopt),
    item("toggleVisibilityAction", "Hide selected", "", "Hide selected component(s).",
         Id::COMPONENT_HIDDEN),
    item("showAllComponentsAction", "Show all", "", "Show all components.", Id::COMPONENT_SHOWING),
    item("preferencesAction", "Preferences", "Setup the application preferences", "",
         Id::PREFERENCES),
    item("componentAnalysisAction", "&Component analysis",
         "Analyze the rocket components separately", "", std::nullopt),
    item("optimizationAction", "R&ocket optimization", "General rocket design optimization", "",
         std::nullopt),
    item("customExpressionsAction", "Custom &expressions",
         "Define new flight data types by writing custom mathematical expressions", "",
         std::nullopt),
    item("bugReportAction", "&Bug report", "Information about reporting bugs in QtRocket", "",
         Id::HELP_BUG_REPORT),
    item("licenseAction", "&License", "QtRocket license information", "", Id::HELP_LICENSE),
    item("aboutAction", "&About", "Copyright details about QtRocket", "", Id::HELP_ABOUT),
};

/// @p icon drawn at 16 pixels (two icons are the same when they draw the same).
[[nodiscard]] QImage drawnIcon(const QIcon& icon)
{
    return icon.pixmap(QSize(16, 16)).toImage();
}

/// What of @p action differs from @p expected, one text each.
[[nodiscard]] Texts differences(const QAction& action, const Item& expected)
{
    Texts      found;
    const auto name = std::string(expected.name);
    const auto text = QtStrings::fromUtf8(expected.text);
    // An action without a tooltip of its own shows Qt's of its text.
    const QAction plain(text);
    const QString toolTip =
        expected.toolTip.empty() ? plain.toolTip() : QtStrings::fromUtf8(expected.toolTip);
    if (action.text() != text)
    {
        found.push_back(name + " text: " + QtStrings::toUtf8(action.text()));
    }
    if (action.statusTip() != QtStrings::fromUtf8(expected.statusTip))
    {
        found.push_back(name + " status tip: " + QtStrings::toUtf8(action.statusTip()));
    }
    if (action.toolTip() != toolTip)
    {
        found.push_back(name + " tooltip: " + QtStrings::toUtf8(action.toolTip()));
    }
    const bool sameIcon = expected.icon.has_value()
                              ? drawnIcon(action.icon()) == drawnIcon(Icons::icon(*expected.icon))
                              : action.icon().isNull();
    if (!sameIcon)
    {
        found.push_back(name + " icon");
    }
    return found;
}

/// What of @p actions differs from @p expected, item by item and in order.
[[nodiscard]] Texts itemDifferences(const std::vector<const QAction*>& actions,
                                    const std::vector<Item>&           expected)
{
    Texts found;
    if (actions.size() != expected.size())
    {
        found.push_back(std::to_string(actions.size()) + " items");
    }
    for (std::size_t index = 0; index < actions.size() && index < expected.size(); ++index)
    {
        const QAction& action = *actions.at(index);
        const Item&    wanted = expected.at(index);
        if (itemName(action) != wanted.name)
        {
            found.push_back(itemName(action) + " in the place of " + std::string(wanted.name));
            continue;
        }
        const Texts more = differences(action, wanted);
        found.insert(found.end(), more.begin(), more.end());
    }
    return found;
}

/// A design window's menus: those of a window of a new design.
class DesignWindowMenusTest : public Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_document = OpenRocketDocumentFactory::createNewRocket();
        m_window   = std::make_unique<MainWindow>(*m_document, m_services.services());
    }

    void TearDown() override
    {
        m_window.reset();
        m_document.reset();
        GuiTest::TearDown();
    }

    [[nodiscard]] const MainMenus&  menus() const { return m_window->menus(); }
    [[nodiscard]] const MainWindow& window() const { return *m_window; }

    /// Every action of the menus, in order.
    [[nodiscard]] std::vector<const QAction*> allActions() const
    {
        std::vector<const QAction*> actions;
        collectActions(*menus().fileMenu(), actions);
        collectActions(*menus().editMenu(), actions);
        collectActions(*menus().toolsMenu(), actions);
        collectActions(*menus().helpMenu(), actions);
        return actions;
    }

private:
    Gui::Test::TestGuiServices          m_services;
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<MainWindow>         m_window;
};

/// The menus of no window, in their own menu bar.
struct NoWindowMenuBar
{
    QMenuBar   menuBar;
    MainMenus* menus = makeChild<MainMenus>(&menuBar);
};

TEST_F(DesignWindowMenusTest, HasFileEditToolsAndHelpMenus)
{
    EXPECT_TRUE(menus().isDesignWindowMenus());
    EXPECT_EQ(shownMenus(*menus().menuBar()),
              (Texts{"fileMenu", "editMenu", "toolsMenu", "helpMenu"}));
    ASSERT_NE(menus().helpMenu(), nullptr);
    EXPECT_TRUE(menus().helpMenu()->menuAction()->isVisible());
    EXPECT_EQ(QtStrings::toUtf8(menus().fileMenu()->title()), "&File");
    EXPECT_EQ(QtStrings::toUtf8(menus().editMenu()->title()), "&Edit");
    EXPECT_EQ(QtStrings::toUtf8(menus().helpMenu()->title()), "&Help");
    EXPECT_EQ(menus().fileMenu()->accessibleDescription(),
              QStringLiteral("File-handling related tasks"));
    EXPECT_EQ(menus().editMenu()->accessibleDescription(), QStringLiteral("Rocket editing"));
    EXPECT_EQ(menus().helpMenu()->accessibleDescription(),
              QStringLiteral("Information about QtRocket"));
    // BasicFrame's Tools menu has neither a mnemonic nor a description.
    ASSERT_NE(menus().toolsMenu(), nullptr);
    EXPECT_EQ(QtStrings::toUtf8(menus().toolsMenu()->title()), "Tools");
    EXPECT_TRUE(menus().toolsMenu()->accessibleDescription().isEmpty());
    EXPECT_TRUE(menus().toolsMenu()->menuAction()->isEnabled());
}

TEST_F(DesignWindowMenusTest, FileMenuHasOpenRocketsItemsInItsOrder)
{
    EXPECT_EQ(itemNames(*menus().fileMenu()),
              (Texts{"newAction", "openAction", "openRecentMenu", "openExampleMenu", "importMenu",
                     "---", "saveAction", "saveAsAction", "exportAsMenu", "---",
                     "exportDecalAction", "printAction", "exportSimulationTableAction", "---",
                     "propertiesAction", "closeAction", "---", "quitAction"}));
    EXPECT_EQ(itemTexts(*menus().fileMenu()),
              (Texts{"&New", "&Open\u2026", "Open recent", "Open example", "Import", "---", "&Save",
                     "S&ave as\u2026", "Export as\u2026", "---", "Save decal images\u2026",
                     "&Print design info\u2026", "Export simulation table as CSV file", "---",
                     "Propert&ies", "&Close design", "---", "&Quit"}));
}

TEST_F(DesignWindowMenusTest, ImportAndExportAsHaveOpenRocketsItemsInTheirOrder)
{
    // BasicFrame's Import and Export as but RASAero II and Wavefront OBJ (not planned): Export
    // as keeps its separator, between RockSim and SVG. No mnemonics.
    EXPECT_EQ(itemNames(*menus().importMenu()), (Texts{"importRockSimAction"}));
    EXPECT_EQ(itemTexts(*menus().importMenu()), (Texts{"RockSim (.rkt)"}));
    EXPECT_EQ(itemNames(*menus().exportAsMenu()),
              (Texts{"exportRockSimAction", "---", "exportSvgAction"}));
    EXPECT_EQ(itemTexts(*menus().exportAsMenu()), (Texts{"RockSim (.rkt)", "---", "SVG (.svg)"}));
    EXPECT_EQ(QtStrings::toUtf8(menus().importMenu()->title()), "Import");
    EXPECT_EQ(QtStrings::toUtf8(menus().exportAsMenu()->title()), "Export as\u2026");
}

TEST_F(DesignWindowMenusTest, TheExportsAndPrintAreDisabledUntilTheirRequestsServeThem)
{
    // Nothing serves them in a window of its own (main/RockSimExportRequests, SvgExportRequests
    // and PrintRequests; Import > RockSim: DocumentFileOperations); their submenus open.
    const MainMenus& m = menus();
    EXPECT_TRUE(m.importMenu()->menuAction()->isEnabled());
    EXPECT_FALSE(m.importRockSimAction()->isEnabled());
    EXPECT_TRUE(m.exportAsMenu()->menuAction()->isEnabled());
    EXPECT_FALSE(m.exportRockSimAction()->isEnabled());
    EXPECT_FALSE(m.exportSvgAction()->isEnabled());
    EXPECT_FALSE(m.printAction()->isEnabled());
    EXPECT_EQ(m.importMenu()->menuAction()->statusTip(),
              QStringLiteral("Import a rocket design file from another program"));
    EXPECT_EQ(m.importRockSimAction()->statusTip(),
              QStringLiteral("Import design from RockSim file into QtRocket"));
    EXPECT_EQ(m.exportAsMenu()->menuAction()->statusTip(),
              QStringLiteral("Export design as selected file format"));
    EXPECT_EQ(m.exportRockSimAction()->statusTip(),
              QStringLiteral("Export design to RockSim file"));
    EXPECT_EQ(m.exportSvgAction()->statusTip(),
              QStringLiteral("Export component profile(s) to a single SVG sheet."));
    EXPECT_EQ(m.printAction()->statusTip(),
              QStringLiteral("Print design specifications, including the parts list and fin "
                             "templates, print or save as PDF"));
}

TEST_F(DesignWindowMenusTest, EditMenuHasOpenRocketsItemsInItsOrder)
{
    // BasicFrame: Scale shares the Visibility submenu's section.
    EXPECT_EQ(itemNames(*menus().editMenu()),
              (Texts{"undoAction", "redoAction", "---", "editAction", "cutAction", "copyAction",
                     "pasteAction", "duplicateAction", "deleteAction", "---", "selectMenu", "---",
                     "scaleAction", "visibilityMenu", "---", "preferencesAction"}));
    EXPECT_EQ(
        itemTexts(*menus().editMenu()),
        (Texts{"&Undo", "&Redo", "---", "&Edit", "Cu&t", "&Copy", "Paste", "&Duplicate", "Delete",
               "---", "Select", "---", "Scale", "Visibility", "---", "Preferences"}));
    EXPECT_EQ(itemNames(*menus().selectMenu()),
              (Texts{"selectSameColorAction", "deselectAllAction"}));
    EXPECT_EQ(itemTexts(*menus().selectMenu()),
              (Texts{"Components of same color", "Deselect all"}));
    EXPECT_EQ(itemNames(*menus().visibilityMenu()),
              (Texts{"toggleVisibilityAction", "showAllComponentsAction"}));
    EXPECT_EQ(itemTexts(*menus().visibilityMenu()), (Texts{"Hide selected", "Show all"}));
}

TEST_F(DesignWindowMenusTest, ToolsMenuHasOpenRocketsItemsInItsOrder)
{
    // BasicFrame's Tools menu but Photo Studio and the banana (not planned).
    EXPECT_EQ(itemNames(*menus().toolsMenu()),
              (Texts{"componentAnalysisAction", "optimizationAction", "customExpressionsAction"}));
    // Swing's mnemonics C, O and E: the first letter of either case.
    EXPECT_EQ(itemTexts(*menus().toolsMenu()),
              (Texts{"&Component analysis", "R&ocket optimization", "Custom &expressions"}));
}

TEST_F(DesignWindowMenusTest, TheToolsItemsAreDisabledUntilTheirRequestsServeThem)
{
    // Nothing serves them in a window of its own (main/ComponentAnalysisRequests, ...).
    const MainMenus& m = menus();
    EXPECT_FALSE(m.componentAnalysisAction()->isEnabled());
    EXPECT_FALSE(m.optimizationAction()->isEnabled());
    EXPECT_FALSE(m.customExpressionsAction()->isEnabled());
    EXPECT_EQ(m.componentAnalysisAction()->statusTip(),
              QStringLiteral("Analyze the rocket components separately"));
    EXPECT_EQ(m.optimizationAction()->statusTip(),
              QStringLiteral("General rocket design optimization"));
    EXPECT_EQ(
        m.customExpressionsAction()->statusTip(),
        QStringLiteral("Define new flight data types by writing custom mathematical expressions"));
}

TEST_F(DesignWindowMenusTest, HelpMenuHasBugReportLicenseAndAbout)
{
    // BasicFrame.generateHelpMenu() less the items QtRocket does not have and the separator that
    // would stand above them all.
    EXPECT_EQ(itemNames(*menus().helpMenu()),
              (Texts{"bugReportAction", "---", "licenseAction", "aboutAction"}));
    EXPECT_EQ(itemTexts(*menus().helpMenu()), (Texts{"&Bug report", "---", "&License", "&About"}));
}

TEST_F(DesignWindowMenusTest, AccessorsGiveTheItemsOfTheMenus)
{
    const MainMenus& m = menus();
    EXPECT_EQ(m.newAction()->objectName(), QStringLiteral("newAction"));
    EXPECT_EQ(m.openAction()->objectName(), QStringLiteral("openAction"));
    EXPECT_EQ(m.openRecentMenu()->objectName(), QStringLiteral("openRecentMenu"));
    EXPECT_EQ(m.openExampleMenu()->objectName(), QStringLiteral("openExampleMenu"));
    EXPECT_EQ(m.importMenu()->objectName(), QStringLiteral("importMenu"));
    EXPECT_EQ(m.importRockSimAction()->objectName(), QStringLiteral("importRockSimAction"));
    EXPECT_EQ(m.saveAction()->objectName(), QStringLiteral("saveAction"));
    EXPECT_EQ(m.saveAsAction()->objectName(), QStringLiteral("saveAsAction"));
    EXPECT_EQ(m.exportAsMenu()->objectName(), QStringLiteral("exportAsMenu"));
    EXPECT_EQ(m.exportRockSimAction()->objectName(), QStringLiteral("exportRockSimAction"));
    EXPECT_EQ(m.exportSvgAction()->objectName(), QStringLiteral("exportSvgAction"));
    EXPECT_EQ(m.exportDecalAction()->objectName(), QStringLiteral("exportDecalAction"));
    EXPECT_EQ(m.printAction()->objectName(), QStringLiteral("printAction"));
    EXPECT_EQ(m.exportSimulationTableAction()->objectName(),
              QStringLiteral("exportSimulationTableAction"));
    EXPECT_EQ(m.propertiesAction()->objectName(), QStringLiteral("propertiesAction"));
    EXPECT_EQ(m.closeAction()->objectName(), QStringLiteral("closeAction"));
    EXPECT_EQ(m.quitAction()->objectName(), QStringLiteral("quitAction"));
    EXPECT_EQ(m.undoAction()->objectName(), QStringLiteral("undoAction"));
    EXPECT_EQ(m.redoAction()->objectName(), QStringLiteral("redoAction"));
    EXPECT_EQ(m.editAction()->objectName(), QStringLiteral("editAction"));
    EXPECT_EQ(m.cutAction()->objectName(), QStringLiteral("cutAction"));
    EXPECT_EQ(m.copyAction()->objectName(), QStringLiteral("copyAction"));
    EXPECT_EQ(m.pasteAction()->objectName(), QStringLiteral("pasteAction"));
    EXPECT_EQ(m.duplicateAction()->objectName(), QStringLiteral("duplicateAction"));
    EXPECT_EQ(m.deleteAction()->objectName(), QStringLiteral("deleteAction"));
    EXPECT_EQ(m.selectMenu()->objectName(), QStringLiteral("selectMenu"));
    EXPECT_EQ(m.selectSameColorAction()->objectName(), QStringLiteral("selectSameColorAction"));
    EXPECT_EQ(m.deselectAllAction()->objectName(), QStringLiteral("deselectAllAction"));
    EXPECT_EQ(m.scaleAction()->objectName(), QStringLiteral("scaleAction"));
    EXPECT_EQ(m.visibilityMenu()->objectName(), QStringLiteral("visibilityMenu"));
    EXPECT_EQ(m.toggleVisibilityAction()->objectName(), QStringLiteral("toggleVisibilityAction"));
    EXPECT_EQ(m.showAllComponentsAction()->objectName(), QStringLiteral("showAllComponentsAction"));
    EXPECT_EQ(m.preferencesAction()->objectName(), QStringLiteral("preferencesAction"));
    EXPECT_EQ(m.toolsMenu()->objectName(), QStringLiteral("toolsMenu"));
    EXPECT_EQ(m.componentAnalysisAction()->objectName(), QStringLiteral("componentAnalysisAction"));
    EXPECT_EQ(m.optimizationAction()->objectName(), QStringLiteral("optimizationAction"));
    EXPECT_EQ(m.customExpressionsAction()->objectName(), QStringLiteral("customExpressionsAction"));
    EXPECT_EQ(m.helpMenu()->objectName(), QStringLiteral("helpMenu"));
    EXPECT_EQ(m.bugReportAction()->objectName(), QStringLiteral("bugReportAction"));
    EXPECT_EQ(m.licenseAction()->objectName(), QStringLiteral("licenseAction"));
    EXPECT_EQ(m.aboutAction()->objectName(), QStringLiteral("aboutAction"));
    EXPECT_EQ(m.menuBar(), window().menuBar());
}

TEST_F(DesignWindowMenusTest, ItemsHaveTheStandardKeysOrMenuKeys)
{
    const MainMenus& m = menus();
    EXPECT_EQ(keys(*m.newAction()), standardKeys(QKeySequence::New));
    EXPECT_EQ(keys(*m.openAction()), standardKeys(QKeySequence::Open));
    EXPECT_EQ(keys(*m.saveAction()), standardKeys(QKeySequence::Save));
    EXPECT_EQ(keys(*m.saveAsAction()), standardKeys(QKeySequence::SaveAs));
    // BasicFrame's Import and Export as items have no accelerator.
    EXPECT_EQ(keys(*m.importRockSimAction()), "");
    EXPECT_EQ(keys(*m.exportRockSimAction()), "");
    EXPECT_EQ(keys(*m.exportSvgAction()), "");
    // BasicFrame's Save decal images... has no accelerator.
    EXPECT_EQ(keys(*m.exportDecalAction()), "");
    // BasicFrame's Menu+P.
    EXPECT_EQ(keys(*m.printAction()), standardKeys(QKeySequence::Print));
    EXPECT_FALSE(m.printAction()->shortcuts().isEmpty());
    // Java's ExportSimulationTableAsCSVAction has no accelerator.
    EXPECT_EQ(keys(*m.exportSimulationTableAction()), "");
    EXPECT_EQ(keys(*m.propertiesAction()), menuKey(Qt::Key_I));
    EXPECT_EQ(keys(*m.closeAction()), standardKeys(QKeySequence::Close));
    EXPECT_EQ(keys(*m.quitAction()), menuKey(Qt::Key_Q));
    EXPECT_EQ(keys(*m.undoAction()), standardKeys(QKeySequence::Undo));
    EXPECT_EQ(keys(*m.redoAction()), standardKeys(QKeySequence::Redo));
    EXPECT_EQ(keys(*m.editAction()), menuKey(Qt::Key_E));
    EXPECT_EQ(keys(*m.cutAction()), standardKeys(QKeySequence::Cut));
    EXPECT_EQ(keys(*m.copyAction()), standardKeys(QKeySequence::Copy));
    EXPECT_EQ(keys(*m.pasteAction()), standardKeys(QKeySequence::Paste));
    EXPECT_EQ(keys(*m.duplicateAction()), menuKey(Qt::Key_D));
    // RocketActions' Delete key alone, whatever the platform's key scheme.
    EXPECT_EQ(m.deleteAction()->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::Key_Delete)});
    EXPECT_EQ(keys(*m.selectSameColorAction()), "");
    EXPECT_EQ(keys(*m.deselectAllAction()), "");
    EXPECT_EQ(keys(*m.scaleAction()), "");
    EXPECT_EQ(keys(*m.toggleVisibilityAction()), "");
    EXPECT_EQ(keys(*m.showAllComponentsAction()), "");
    EXPECT_EQ(keys(*m.preferencesAction()), "");
    // BasicFrame's Tools items have no accelerator.
    EXPECT_EQ(keys(*m.componentAnalysisAction()), "");
    EXPECT_EQ(keys(*m.optimizationAction()), "");
    EXPECT_EQ(keys(*m.customExpressionsAction()), "");
    // BasicFrame's Bug report, License and About have no accelerator.
    EXPECT_EQ(keys(*m.bugReportAction()), "");
    EXPECT_EQ(keys(*m.licenseAction()), "");
    EXPECT_EQ(keys(*m.aboutAction()), "");
    EXPECT_FALSE(m.newAction()->shortcuts().isEmpty());
    EXPECT_FALSE(m.closeAction()->shortcuts().isEmpty());
}

TEST_F(DesignWindowMenusTest, NoTwoItemsShareAKey)
{
    // An ambiguous window shortcut triggers neither item (Qt warns "Ambiguous shortcut overload").
    EXPECT_EQ(sharedKeys(allActions()), Texts{});
}

TEST_F(DesignWindowMenusTest, EveryItemHasOpenRocketsTextDescriptionTooltipAndIcon)
{
    const std::vector<Item> items(kDesignWindowItems.begin(), kDesignWindowItems.end());
    EXPECT_EQ(itemDifferences(allActions(), items), Texts{});
}

TEST_F(DesignWindowMenusTest, EveryItemIsAWindowShortcutWithoutAMenuRoleButPreferencesQuitAndAbout)
{
    // macOS moves these to the application menu (OSXSetup's handlers).
    EXPECT_EQ(notWindowShortcuts(allActions()), Texts{});
    EXPECT_EQ(menuRoles(allActions()),
              (Texts{"quitAction " + std::to_string(QAction::QuitRole),
                     "preferencesAction " + std::to_string(QAction::PreferencesRole),
                     "aboutAction " + std::to_string(QAction::AboutRole)}));
}

TEST_F(DesignWindowMenusTest, OnlyNewCloseAndQuitAreEnabledInANewDesign)
{
    // The others are enabled by what connects them (the Help items by the WindowManager);
    // the submenus Import, Export as, Select and Visibility open.
    EXPECT_EQ(enabledItems(allActions()),
              (Texts{"newAction", "importMenu", "exportAsMenu", "closeAction", "quitAction",
                     "selectMenu", "visibilityMenu"}));
    EXPECT_TRUE(menus().openRecentMenu()->isEmpty());
    EXPECT_TRUE(menus().openExampleMenu()->isEmpty());
}

TEST_F(DesignWindowMenusTest, ItemsHaveOpenRocketsIconsDescriptionsAndTooltips)
{
    const MainMenus& m = menus();
    // OpenRocket's items without an icon: the submenus Select and Visibility, Select's items and
    // the Tools items.
    EXPECT_EQ(withoutIcon(allActions()),
              (Texts{"selectMenu", "selectSameColorAction", "deselectAllAction", "visibilityMenu",
                     "componentAnalysisAction", "optimizationAction", "customExpressionsAction"}));
    EXPECT_EQ(m.newAction()->statusTip(), QStringLiteral("Create a new rocket design"));
    EXPECT_EQ(m.openRecentMenu()->menuAction()->statusTip(),
              QStringLiteral("Open a recent rocket design"));
    EXPECT_EQ(m.propertiesAction()->statusTip(), QStringLiteral("View the file properties"));
    EXPECT_EQ(m.exportDecalAction()->statusTip(),
              QStringLiteral("Save a decal from the current rocket design to a file for editing."));
    EXPECT_EQ(m.quitAction()->statusTip(), QStringLiteral("Quit the program"));
    EXPECT_EQ(m.preferencesAction()->statusTip(),
              QStringLiteral("Setup the application preferences"));
    EXPECT_EQ(m.editAction()->toolTip(), QStringLiteral("Edit the selected component."));
    EXPECT_EQ(m.cutAction()->toolTip(),
              QStringLiteral("Cut these components or simulations to the clipboard and delete "
                             "from this design"));
    EXPECT_EQ(m.deleteAction()->toolTip(),
              QStringLiteral("Delete the selected components or simulations."));
    EXPECT_EQ(m.toggleVisibilityAction()->toolTip(), QStringLiteral("Hide selected component(s)."));
    EXPECT_EQ(m.selectSameColorAction()->toolTip(),
              QStringLiteral("Select all components of the same color as this component."));
    EXPECT_EQ(m.scaleAction()->toolTip(), QStringLiteral("Scale parts of the rocket design"));
    EXPECT_EQ(m.bugReportAction()->statusTip(),
              QStringLiteral("Information about reporting bugs in QtRocket"));
    EXPECT_EQ(m.licenseAction()->statusTip(), QStringLiteral("QtRocket license information"));
    EXPECT_EQ(m.aboutAction()->statusTip(), QStringLiteral("Copyright details about QtRocket"));
    EXPECT_TRUE(m.editMenu()->toolTipsVisible());
    EXPECT_TRUE(m.selectMenu()->toolTipsVisible());
    EXPECT_TRUE(m.visibilityMenu()->toolTipsVisible());
}

TEST_F(MainMenusTest, MenusOfNoWindowHaveFileAndHelp)
{
    const NoWindowMenuBar bar;
    const MainMenus&      m = *bar.menus;
    EXPECT_FALSE(m.isDesignWindowMenus());
    EXPECT_EQ(m.menuBar(), &bar.menuBar);
    EXPECT_EQ(shownMenus(bar.menuBar), (Texts{"fileMenu", "helpMenu"}));
    // BasicFrame.generateHelpMenu(menubar, dummy frame).
    EXPECT_EQ(itemNames(*m.helpMenu()),
              (Texts{"bugReportAction", "---", "licenseAction", "aboutAction"}));
    EXPECT_EQ(m.aboutAction()->menuRole(), QAction::AboutRole);
    EXPECT_EQ(m.bugReportAction()->menuRole(), QAction::NoRole);
    EXPECT_EQ(m.licenseAction()->menuRole(), QAction::NoRole);
    // BasicFrame.addFileCreateAndOpenMenuItems(): Import is one of the items the menus share.
    EXPECT_EQ(itemNames(*m.fileMenu()),
              (Texts{"newAction", "openAction", "openRecentMenu", "openExampleMenu", "importMenu",
                     "---", "quitAction"}));
    ASSERT_NE(m.importMenu(), nullptr);
    EXPECT_EQ(itemNames(*m.importMenu()), (Texts{"importRockSimAction"}));
    EXPECT_TRUE(m.importMenu()->menuAction()->isEnabled());
    EXPECT_TRUE(m.newAction()->isEnabled());
    EXPECT_TRUE(m.quitAction()->isEnabled());
    EXPECT_FALSE(m.openAction()->isEnabled());
    EXPECT_FALSE(m.importRockSimAction()->isEnabled());
    EXPECT_EQ(m.quitAction()->menuRole(), QAction::QuitRole);
    EXPECT_EQ(m.saveAction(), nullptr);
    EXPECT_EQ(m.exportAsMenu(), nullptr);
    EXPECT_EQ(m.exportRockSimAction(), nullptr);
    EXPECT_EQ(m.exportSvgAction(), nullptr);
    EXPECT_EQ(m.exportDecalAction(), nullptr);
    EXPECT_EQ(m.printAction(), nullptr);
    EXPECT_EQ(m.closeAction(), nullptr);
    EXPECT_EQ(m.editMenu(), nullptr);
    EXPECT_EQ(m.undoAction(), nullptr);
    EXPECT_EQ(m.preferencesAction(), nullptr);
    // DummyFrameMenuOSX has no Tools menu.
    EXPECT_EQ(m.toolsMenu(), nullptr);
    EXPECT_EQ(m.componentAnalysisAction(), nullptr);
    EXPECT_EQ(m.optimizationAction(), nullptr);
    EXPECT_EQ(m.customExpressionsAction(), nullptr);
}

// ------------------------------------------------------------------------- the design-tab pins

using DesignWindowMenusGolden = DesignWindowMenusTest;

/// The keys of BasicFrame's Help items that QtRocket leaves out: Guided tours, Documentation
/// (Online), Debug log and Check for updates (not in QtRocket).
constexpr std::array<std::string_view, 4> kLeftOutHelpKeys{
    "main.menu.help.tours", "main.menu.help.documentation", "main.menu.help.debugLog",
    "main.menu.help.checkForUpdates"};

/// The keys of BasicFrame's Tools items that QtRocket leaves out: Photo Studio (not planned; the
/// banana, shown with Alt, is no entry of the pins).
constexpr std::array<std::string_view, 1> kLeftOutToolsKeys{"PhotoFrame.title"};

/// The key of BasicFrame's Import item that QtRocket leaves out: RASAero II (not planned).
constexpr std::array<std::string_view, 1> kLeftOutImportKeys{"main.menu.file.import.RASAero"};

/// The keys of BasicFrame's Export as items that QtRocket leaves out: RASAero II and Wavefront
/// OBJ (not planned).
constexpr std::array<std::string_view, 2> kLeftOutExportAsKeys{
    "main.menu.file.exportAs.RASAero", "main.menu.file.exportAs.WavefrontOBJ"};

/// What pinnedMenuLines() does with the pins' separators: none is a line (a menu of which QtRocket
/// leaves the separators out with the items between them), each is the line "---", as menuLines()
/// prints QtRocket's, or each but the first (a menu of which QtRocket leaves out every item above
/// that one, as Help).
enum class PinnedSeparators
{
    LEFT_OUT,
    KEPT,
    KEPT_BUT_THE_FIRST,
};

/// The pins' menu entry @p entry as a line: its kind, text and mnemonic, " key" when it has an
/// accelerator, " [icon]" when it has an icon.
[[nodiscard]] std::string pinnedMenuLine(const QtRocket::Test::SwingEntryPin& entry)
{
    return std::string(QtRocket::Test::swingEntryKindName(entry.kind)) + " " +
           entry.text.value_or("") + " mnemonic=" + entry.mnemonic.value_or("") +
           (entry.accelerator.has_value() ? " key" : "") + (entry.icon ? " [icon]" : "");
}

/// @p action as pinnedMenuLine() prints a menu's entry ("MENU" for a menu's action): its text
/// without the mnemonic's mark, the marked letter.
[[nodiscard]] std::string menuActionLine(const QAction& action)
{
    QString         text = action.text();
    const qsizetype mark = text.indexOf(QLatin1Char('&'));
    const QString   mnemonic =
        mark >= 0 && mark + 1 < text.size() ? QString(text.at(mark + 1)).toUpper() : QString();
    text.remove(QLatin1Char('&'));
    return std::string(action.menu() != nullptr ? "MENU" : "ITEM") + " " + QtStrings::toUtf8(text) +
           " mnemonic=" + QtStrings::toUtf8(mnemonic) +
           (action.shortcuts().isEmpty() ? "" : " key") + (action.icon().isNull() ? "" : " [icon]");
}

/// The pins' menu @p menuPath of the new design's window ("new/stage/menubar"), a menu of the
/// menu bar by its key ("main.menu.help") or a submenu by its path below the bar
/// ("main.menu.file/menu:main.menu.file.import"): the menu, then the items QtRocket has (not those
/// of @p leftOutKeys), with its separators as @p separators says. Pins without the menu, or
/// without one of the left-out items, fail the test.
[[nodiscard]] Texts pinnedMenuLines(std::string_view                  menuPath,
                                    std::span<const std::string_view> leftOutKeys,
                                    PinnedSeparators separators = PinnedSeparators::LEFT_OUT)
{
    const Result<QtRocket::Test::DesignTabPins>&     pins = QtRocket::Test::designTabPins();
    const QtRocket::Test::DesignTabSurfacePin* const surface =
        pins.has_value() ? pins->find("new/stage/menubar") : nullptr;
    const std::optional<std::size_t> menu =
        surface != nullptr ? surface->indexOf("new/stage/menubar/menu:" + std::string(menuPath))
                           : std::nullopt;
    if (!menu.has_value())
    {
        ADD_FAILURE() << "the pins have no menu " << menuPath;
        return {};
    }
    const std::vector<QtRocket::Test::SwingEntryPin>& walk = surface->entries;
    Texts                                             lines{pinnedMenuLine(walk.at(*menu))};
    std::size_t                                       leftOut        = 0;
    std::size_t                                       separatorCount = 0;
    for (const std::size_t child : QtRocket::Test::swingEntryChildren(walk, menu))
    {
        const QtRocket::Test::SwingEntryPin& entry = walk.at(child);
        if (std::ranges::find(leftOutKeys, entry.key()) != leftOutKeys.end())
        {
            ++leftOut;
        }
        else if (entry.kind != QtRocket::Test::SwingEntryKind::SEPARATOR)
        {
            lines.push_back(pinnedMenuLine(entry));
        }
        else if (++separatorCount;
                 separators == PinnedSeparators::KEPT ||
                 (separators == PinnedSeparators::KEPT_BUT_THE_FIRST && separatorCount > 1))
        {
            lines.emplace_back("---");
        }
    }
    EXPECT_EQ(leftOut, leftOutKeys.size());
    return lines;
}

/// @p menu's lines as pinnedMenuLines() prints the pins': the menu, then its items.
[[nodiscard]] Texts menuLines(const QMenu& menu)
{
    Texts lines{menuActionLine(*menu.menuAction())};
    for (const QAction* action : menu.actions())
    {
        lines.push_back(action->isSeparator() ? std::string("---") : menuActionLine(*action));
    }
    return lines;
}

TEST_F(DesignWindowMenusGolden, HelpHasOpenRocketsBugReportLicenseAndAbout)
{
    // DesignTabInventoryProbe's "new/stage/menubar": BasicFrame's Help menu, of which QtRocket
    // has Bug report, a separator, License and About (texts, mnemonics, no keys, icons).
    EXPECT_EQ(
        menuLines(*menus().helpMenu()),
        pinnedMenuLines("main.menu.help", kLeftOutHelpKeys, PinnedSeparators::KEPT_BUT_THE_FIRST));
}

TEST_F(DesignWindowMenusGolden, ToolsHasOpenRocketsItemsButPhotoStudio)
{
    // BasicFrame's Tools menu (no mnemonic) with Component analysis, Rocket optimization and
    // Custom expressions (texts, mnemonics, no keys, no icons), and Photo Studio, which QtRocket
    // leaves out.
    EXPECT_EQ(menuLines(*menus().toolsMenu()),
              pinnedMenuLines("main.menu.tools", kLeftOutToolsKeys));
}

TEST_F(DesignWindowMenusGolden, FileHasOpenRocketsItemsAndSeparators)
{
    // BasicFrame's File menu, every item, submenu and separator of its top level in their order
    // (texts, mnemonics, keys, icons): New to Open example and Import, Save, Save as and Export
    // as, Save decal images, Print design info and the simulation table's export, Properties and
    // Close design, Quit.
    EXPECT_EQ(menuLines(*menus().fileMenu()),
              pinnedMenuLines("main.menu.file", {}, PinnedSeparators::KEPT));
}

TEST_F(DesignWindowMenusGolden, ImportHasOpenRocketsItemsButRasAero)
{
    // BasicFrame's Import submenu (no mnemonic, an icon) with RockSim (.rkt) (no mnemonic, no
    // key, an icon), and RASAero II, which QtRocket leaves out.
    EXPECT_EQ(menuLines(*menus().importMenu()),
              pinnedMenuLines("main.menu.file/menu:main.menu.file.import", kLeftOutImportKeys,
                              PinnedSeparators::KEPT));
}

TEST_F(DesignWindowMenusGolden, ExportAsHasOpenRocketsItemsButRasAeroAndWavefrontObj)
{
    // BasicFrame's Export as submenu (no mnemonic, an icon): RASAero II, RockSim (.rkt), a
    // separator, Wavefront OBJ and SVG (.svg), of which QtRocket leaves RASAero II and Wavefront
    // OBJ out and keeps the separator, between RockSim and SVG.
    EXPECT_EQ(menuLines(*menus().exportAsMenu()),
              pinnedMenuLines("main.menu.file/menu:main.menu.file.exportAs", kLeftOutExportAsKeys,
                              PinnedSeparators::KEPT));
}

}  // namespace

}  // namespace QtRocket::Gui
