#pragma once

// What the tests of a simulation's extensions in the simulation options tab share (the "Add
// extension" menu, SimulationExtensionMenu, and the list, SimulationExtensionList): the tab over a
// simulation of an example, a menu walked as the probe tools/openrocket-probes/extension-menu walks
// OpenRocket's (SimulationExtensionMenuPins.h), an item found by its path, and a log of the
// configurators' dialogs that the actions open.

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/widgets/BindingScope.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"

class QAction;
class QEvent;
class QMenu;

namespace QtRocket
{
class Config;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class SimulationOptionsPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The simulation options tab (SimulationOptionsPanel, unshown, in a window of its own) over the
/// simulation @p index of the example @p example (ExampleDesign: the bundled motors and the
/// program's extensions, which TestGuiServices' quiet registry offers too), over the tests'
/// services (ManualSimulationExecutor, scripted prompts).
class ExtensionsTab
{
public:
    ExtensionsTab(const char* example, std::size_t index);
    ~ExtensionsTab();
    ExtensionsTab(const ExtensionsTab&)            = delete;
    ExtensionsTab& operator=(const ExtensionsTab&) = delete;
    ExtensionsTab(ExtensionsTab&&)                 = delete;
    ExtensionsTab& operator=(ExtensionsTab&&)      = delete;

    [[nodiscard]] TestGuiServices&                   services() noexcept { return m_services; }
    [[nodiscard]] const ExampleDesign&               design() const noexcept { return m_design; }
    [[nodiscard]] const std::shared_ptr<Simulation>& simulation() const noexcept
    {
        return m_simulation;
    }
    [[nodiscard]] SimulationOptionsPanel& panel() const noexcept { return *m_panel; }
    [[nodiscard]] QWidget&                window() noexcept { return m_window; }

private:
    TestGuiServices             m_services;
    ExampleDesign               m_design;
    std::shared_ptr<Simulation> m_simulation;
    QWidget                     m_window;
    BindingScope                m_scope{m_window, nullptr};
    SimulationOptionsPanel*     m_panel{nullptr};
};

/// @p menu as the probe walks OpenRocket's (its walkMenu(), each line indented by two spaces at
/// least): "MENU [<title>] enabled=<true|false>" for a submenu, followed by its own lines
/// indented by two more spaces, and "ITEM [<text>] enabled=<true|false> icon=<true|false>
/// tip=<tool tip>" for an item, the tool tip "null" while the menu shows none; a title or text
/// as shown (an escaped '&' as one).
[[nodiscard]] std::vector<std::string> menuWalk(const QMenu& menu);

/// The pinned walk @p pins of OpenRocket's menu without its "Scripts" submenu (the Java code and
/// scripting extensions, which QtRocket does not offer: U-M7-1, O-M7-9); a test failure unless it
/// holds that submenu exactly once.
[[nodiscard]] std::vector<std::string> withoutScriptsSubmenu(
    std::span<const std::string_view> pins);

/// The item of @p menu at @p path ("Launch conditions > Air-start": the submenus' titles and the
/// item's text, as shown, joined by " > "); null, with a test failure, when there is none.
[[nodiscard]] QAction* menuItem(const QMenu& menu, std::string_view path);

/// @p config as the probe prints a configuration: "{ }" when it is empty, else "{ <key>... }"
/// (the keys only: no pin holds a value).
[[nodiscard]] std::string configText(const Config& config);

/// Records the title of every extension configurator's dialog
/// (SimulationExtensionConfiguratorDialog) shown while it lives, and closes each with its Close
/// button in the next turn of the dialog's event loop, so that an action that opens one and an
/// action that opens none can be told apart without a dialog left open (a test watches
/// QEvent::Show, which a modal widget sends).
class ConfiguratorDialogLog final : public QObject
{
public:
    ConfiguratorDialogLog();
    ~ConfiguratorDialogLog() override;
    ConfiguratorDialogLog(const ConfiguratorDialogLog&)            = delete;
    ConfiguratorDialogLog& operator=(const ConfiguratorDialogLog&) = delete;
    ConfiguratorDialogLog(ConfiguratorDialogLog&&)                 = delete;
    ConfiguratorDialogLog& operator=(ConfiguratorDialogLog&&)      = delete;

    /// The dialogs shown since the last call, as the probe prints them: "[<title>]" for one,
    /// "none" for none, the titles of several joined by a space (a pin holds one at most).
    [[nodiscard]] std::string takeShown();

    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::vector<QString> m_titles;
};

}  // namespace QtRocket::Gui::Test
