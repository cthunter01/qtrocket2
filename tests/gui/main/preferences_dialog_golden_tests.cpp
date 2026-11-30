// The real preferences dialog as a user opens it, a design window's Edit > Preferences, against
// OpenRocket's (plan 12.6, E7):
// - its title, modality, tabs (their order, titles and tooltips, the one selected) and buttons
//   (their texts and tooltips, in Java's order; the dialog lays them out in the platform's, a
//   deviation of PreferencesDialog's) against the design-tab inventory's surface "new/preferences"
//   (goldens/DesignTabPins.h: the dialog of a new design's BasicFrame, DesignTabInventoryProbe);
// - each page of Milestone 5 that the inventory walks (UI, Materials, Graphics), reached by a click
//   on its tab, against the preferences family's walk of OpenRocket's page with QtRocket's
//   differences as the walk's marks give them (dialogs/PreferencesPageWalks.h over
//   dialogs/PreferencesPagePins.h), here as the window's dialog makes the page: over the
//   application's store (TestGuiServices', which holds none of the pages' keys), its built-in
//   materials and the window's new design. The pages made alone are compared in
//   ui_preferences_panel_golden_tests.cpp, material_edit_panel_golden_tests.cpp and
//   GraphicsPreferencesPanelTests.cpp.

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QPushButton>
#include <QString>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/util/Error.h"
#include "TestGuiServices.h"
#include "dialogs/PreferencesPageWalks.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::DesignTabPins;
using QtRocket::Test::DesignTabSurfacePin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;

/// The inventory's surface of the preferences dialog.
constexpr std::string_view kPreferencesSurface = "new/preferences";

/// Delivers the posted events until the windows and the dialog are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QCoreApplication::processEvents();
    }
}

/// The inventory's surface of the preferences dialog (a failure and null when the inventory cannot
/// be read or has none).
[[nodiscard]] const DesignTabSurfacePin* preferencesSurface()
{
    const Result<DesignTabPins>& pins = QtRocket::Test::designTabPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    const DesignTabSurfacePin* const surface = pins->find(kPreferencesSurface);
    if (surface == nullptr)
    {
        ADD_FAILURE() << "no surface " << kPreferencesSurface;
    }
    return surface;
}

/// The tabbed pane of @p surface: its entry's index (a failure and nullopt for none).
[[nodiscard]] std::optional<std::size_t> tabbedPane(const DesignTabSurfacePin& surface)
{
    for (const std::size_t entry : QtRocket::Test::swingEntryChildren(surface.entries, {}))
    {
        if (surface.entries[entry].kind == SwingEntryKind::TABS)
        {
            return entry;
        }
    }
    ADD_FAILURE() << "no tabbed pane in " << surface.id;
    return std::nullopt;
}

/// The tabs of @p surface's tabbed pane: their entries' indices, in order.
[[nodiscard]] std::vector<std::size_t> pinnedTabs(const DesignTabSurfacePin& surface)
{
    const std::optional<std::size_t> pane = tabbedPane(surface);
    return pane.has_value() ? QtRocket::Test::swingEntryChildren(surface.entries, pane)
                            : std::vector<std::size_t>();
}

/// A tab as the lines below write it.
[[nodiscard]] std::string tabLine(std::string_view title, std::string_view tip)
{
    return "tab " + std::string(title) + " tip=" + std::string(tip);
}

/// A button as the lines below write it.
[[nodiscard]] std::string buttonLine(std::string_view text, std::string_view tip)
{
    return "button " + std::string(text) + " tip=" + std::string(tip);
}

/// The tooltip of @p entry, or "" when it has none.
[[nodiscard]] std::string_view tipOrEmpty(const SwingEntryPin& entry)
{
    return entry.tip.has_value() ? std::string_view(*entry.tip) : std::string_view();
}

/// The dialog of @p surface as lines: its title, its modality, the selected tab, each tab with its
/// tooltip, then the buttons below the tabs with their tooltips, in the walk's order.
[[nodiscard]] std::vector<std::string> pinnedHeadLines(const DesignTabSurfacePin& surface)
{
    std::vector<std::string> lines{
        "title " + surface.title,
        std::string("modal ") + (surface.modal.value_or(false) ? "true" : "false")};
    const std::optional<std::size_t> pane = tabbedPane(surface);
    lines.push_back(
        "tabs selected=" +
        std::to_string(pane.has_value() ? surface.entries[*pane].selectedTab.value_or(-1) : -1));
    for (const std::size_t tab : pinnedTabs(surface))
    {
        lines.push_back(
            tabLine(surface.entries[tab].textOrEmpty(), tipOrEmpty(surface.entries[tab])));
    }
    for (const std::size_t entry : QtRocket::Test::swingEntryChildren(surface.entries, {}))
    {
        if (surface.entries[entry].kind == SwingEntryKind::BUTTON)
        {
            lines.push_back(buttonLine(surface.entries[entry].textOrEmpty(),
                                       tipOrEmpty(surface.entries[entry])));
        }
    }
    return lines;
}

/// @p dialog as pinnedHeadLines() writes the inventory's: its buttons in Java's order (Cancel,
/// Apply, OK: PreferencesDialog.java:120-160).
[[nodiscard]] std::vector<std::string> dialogHeadLines(const PreferencesDialog& dialog)
{
    std::vector<std::string> lines{"title " + QtStrings::toUtf8(dialog.windowTitle()),
                                   std::string("modal ") + (dialog.isModal() ? "true" : "false")};
    const QTabWidget&        tabs = *dialog.tabs();
    lines.push_back("tabs selected=" + std::to_string(tabs.currentIndex()));
    for (int index = 0; index < tabs.count(); ++index)
    {
        lines.push_back(tabLine(QtStrings::toUtf8(tabs.tabText(index)),
                                QtStrings::toUtf8(tabs.tabToolTip(index))));
    }
    for (const QPushButton* const button :
         {dialog.cancelButton(), dialog.applyButton(), dialog.okButton()})
    {
        lines.push_back(
            buttonLine(QtStrings::toUtf8(button->text()), QtStrings::toUtf8(button->toolTip())));
    }
    return lines;
}

/// The keys of the tabs of @p surface whose pages the inventory walks, in order.
[[nodiscard]] std::vector<std::string> walkedTabKeys(const DesignTabSurfacePin& surface)
{
    std::vector<std::string> keys;
    for (const std::size_t tab : pinnedTabs(surface))
    {
        if (!QtRocket::Test::swingEntryChildren(surface.entries, tab).empty())
        {
            keys.emplace_back(surface.entries[tab].key());
        }
    }
    return keys;
}

/// Clicks, as a user does, the tab of @p dialog at the place of the inventory's tab @p key of
/// @p surface, and expects it to show the page of @p tab: the page shown (a failure and null for
/// no such tab).
[[nodiscard]] const QWidget* reachTab(const PreferencesDialog&   dialog,
                                      const DesignTabSurfacePin& surface, std::string_view key,
                                      PreferencesTab tab)
{
    const std::vector<std::size_t> tabs  = pinnedTabs(surface);
    const auto                     found = std::ranges::find_if(
        tabs, [&surface, key](std::size_t entry) { return surface.entries[entry].key() == key; });
    if (found == tabs.end())
    {
        ADD_FAILURE() << "no tab " << key << " in " << surface.id;
        return nullptr;
    }
    const int index = static_cast<int>(std::distance(tabs.begin(), found));
    QTabBar&  bar   = *dialog.tabs()->tabBar();
    QTest::mouseClick(&bar, Qt::LeftButton, Qt::NoModifier, bar.tabRect(index).center());
    EXPECT_EQ(dialog.tabs()->currentIndex(), index) << key;
    EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.page(tab)) << key;
    const QWidget* const page = dialog.tabs()->currentWidget();
    EXPECT_TRUE(page != nullptr && page->isVisible()) << key;
    return page;
}

/// Expects the UI page that the click on its tab shows in @p dialog to be OpenRocket's: the
/// application font's size its default.
void expectUiPageReached(const PreferencesDialog& dialog, const DesignTabSurfacePin& surface)
{
    SCOPED_TRACE("the UI page");
    const QWidget* const page = reachTab(dialog, surface, "pref.dlg.tab.UI", PreferencesTab::UI);
    ASSERT_NE(page, nullptr);
    Gui::Test::expectSameLines(
        Gui::Test::dialogWalk(*page),
        Gui::Test::qtRocketUiPageWalk(UIPreferencesPanel::applicationFontSize()));
}

/// Expects the Materials page that the click on its tab shows in @p dialog to be OpenRocket's of
/// a new design.
void expectMaterialsPageReached(const PreferencesDialog& dialog, const DesignTabSurfacePin& surface)
{
    SCOPED_TRACE("the Materials page");
    const QWidget* const page =
        reachTab(dialog, surface, "pref.dlg.tab.Materials", PreferencesTab::MATERIALS);
    ASSERT_NE(page, nullptr);
    ASSERT_NE(dialog.materialsPage(), nullptr);
    Gui::Test::expectSameLines(Gui::Test::materialsPageWalk(*dialog.materialsPage()),
                               Gui::Test::qtRocketMaterialsPageWalk());
}

/// Expects the Graphics page that the click on its tab shows in @p dialog to be OpenRocket's.
void expectGraphicsPageReached(const PreferencesDialog& dialog, const DesignTabSurfacePin& surface)
{
    SCOPED_TRACE("the Graphics page");
    const QWidget* const page =
        reachTab(dialog, surface, "pref.dlg.tab.Graphics", PreferencesTab::GRAPHICS);
    ASSERT_NE(page, nullptr);
    Gui::Test::expectSameLines(Gui::Test::dialogWalk(*page), Gui::Test::qtRocketGraphicsPageWalk());
}

/// A window of a new design over the test's services, whose materials are the built-in ones (as
/// the application's: ApplicationContext).
class PreferencesDialogGolden : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        addBuiltinMaterials(m_services.services().materials());
        m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                    WindowManager::LastWindowBehaviour::EXIT);
        m_window  = &m_manager->newDesign();
        settle();
    }

    void TearDown() override
    {
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    /// The dialog the window's Edit > Preferences opens, shown (null for none).
    [[nodiscard]] PreferencesDialog* openPreferences() const
    {
        m_window->menus().preferencesAction()->trigger();
        settle();
        return m_manager->preferencesDialog();
    }

private:
    Gui::Test::TestGuiServices     m_services;
    OpenRocketClipboard            m_clipboard;
    std::unique_ptr<WindowManager> m_manager;
    MainWindow*                    m_window = nullptr;
};

TEST_F(PreferencesDialogGolden, ShowsOpenRocketsTabsAndButtons)
{
    // Java's order General, UI, Design, Simulation, Warnings, Launch, Units, Materials, Graphics
    // (PreferencesDialog.java:78-110), each with its tooltip, on General; Cancel, Apply and OK.
    const DesignTabSurfacePin* const surface = preferencesSurface();
    ASSERT_NE(surface, nullptr);
    const PreferencesDialog* const dialog = openPreferences();
    ASSERT_NE(dialog, nullptr);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(dialogHeadLines(*dialog), pinnedHeadLines(*surface));
}

TEST_F(PreferencesDialogGolden, ThePagesOfMilestoneFiveReachedByTheirTabsAreOpenRockets)
{
    // The inventory walks the pages Milestone 5 ports, and only those.
    const DesignTabSurfacePin* const surface = preferencesSurface();
    ASSERT_NE(surface, nullptr);
    EXPECT_EQ(walkedTabKeys(*surface),
              (std::vector<std::string>{"pref.dlg.tab.UI", "pref.dlg.tab.Materials",
                                        "pref.dlg.tab.Graphics"}));
    const PreferencesDialog* const dialog = openPreferences();
    ASSERT_NE(dialog, nullptr);
    expectUiPageReached(*dialog, *surface);
    expectMaterialsPageReached(*dialog, *surface);
    expectGraphicsPageReached(*dialog, *surface);
}

}  // namespace

}  // namespace QtRocket::Gui
