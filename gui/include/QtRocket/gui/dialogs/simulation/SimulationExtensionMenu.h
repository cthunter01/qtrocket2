#pragma once

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include <QMenu>
#include <QObject>
#include <QString>

#include "QtRocket/simulation/extension/SimulationExtension.h"

class QWidget;

namespace QtRocket
{
class Simulation;
class SimulationExtensionRegistry;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The menu of the simulation options tab's "Add extension" button (OpenRocket's
/// SimulationOptionsPanel, swing gui/simulation/: its extensionMenu, made by getExtensionMenu(),
/// findMenu() and updateExtensionMenuCopyExtension()), objectName extensionMenu:
/// - first, made once, an item for every extension id of every provider of the registry, in the
///   registry's order (SimulationExtensionRegistry::bundled(): OpenRocket's), under the nested
///   submenus its menu path names (SimulationExtensionProvider::getName(): "Launch conditions" >
///   "Air-start", "Reports" > "CSV Save" and "Print Simulation", ...; a submenu of a name already
///   there is reused, as Java's findMenu()), an id whose provider gives no path left out;
/// - last, "Copy extension" (copyExtensionMenu()), made again by updateCopyExtension(): a submenu
///   for each simulation of the simulation's document that has extensions, the menu's own
///   simulation too, in the document's order, named after it, with an item for each of its
///   extensions named after it (SimulationExtension::getName() then); absent when no simulation
///   has an extension.
/// An item chosen makes a new extension, which extensionChosen() hands out, not yet added anywhere
/// (the simulation options tab adds it through SimulationExtensionList::addExtension(): Java's
/// action adds it, then opens its configurator): an "Add" item the provider's new instance
/// (SimulationExtensionProvider::getInstance() of its id), a "Copy extension" item a clone of the
/// simulation's extension (SimulationExtension::clone(); one that is no longer there, nothing).
/// The registry is GuiServices::loadingContext()'s (its getSimulationExtensionRegistry()) and
/// must outlive the menu.
///
/// Deviations from OpenRocket:
/// - The Java code and scripting extensions (JavaCode::kId, ScriptingExtension::kId: the
///   "Scripts" submenu's "Java listeners" and "JavaScript") are left out (isOffered()): QtRocket
///   keeps and saves them but never runs them (the user's decision U-M7-1, O-M7-9). "Copy
///   extension" still lists and clones them, as Java.
/// - The menu path of a bundled extension is shown through tr() (menuPathText(): a table keyed by
///   the extension's id, OpenRocket's texts, which it hard-codes in English and never
///   translates); an id the table does not know shows its provider's texts.
/// - A simulation's or an extension's name is shown as it is (MenuText::escaped(): an '&' is no
///   mnemonic mark), as Swing shows it.
/// - Without a document (Simulation::getDocument() null), "Copy extension" lists the menu's own
///   simulation alone (Java's panel always has its document).
class SimulationExtensionMenu final : public QMenu
{
    Q_OBJECT

public:
    /// The menu of @p simulation (Java: getExtensionMenu() and the first
    /// updateExtensionMenuCopyExtension()) over the providers of @p registry (null: none, a menu
    /// with "Copy extension" alone).
    /// @throws BugError when @p simulation is null
    SimulationExtensionMenu(std::shared_ptr<Simulation>        simulation,
                            const SimulationExtensionRegistry* registry, QWidget* parent);
    ~SimulationExtensionMenu() override;
    SimulationExtensionMenu(const SimulationExtensionMenu&)            = delete;
    SimulationExtensionMenu& operator=(const SimulationExtensionMenu&) = delete;
    SimulationExtensionMenu(SimulationExtensionMenu&&)                 = delete;
    SimulationExtensionMenu& operator=(SimulationExtensionMenu&&)      = delete;

    /// The simulation whose document "Copy extension" lists.
    [[nodiscard]] const std::shared_ptr<Simulation>& simulation() const noexcept
    {
        return m_simulation;
    }

    /// "Copy extension" (objectName copyExtensionMenu, the menu's last entry), null while no
    /// simulation has an extension.
    [[nodiscard]] QMenu* copyExtensionMenu() const noexcept { return m_copyMenu; }

    /// Makes "Copy extension" again from the simulations' extensions as they are now (Java:
    /// updateExtensionMenuCopyExtension(), at every updateCurrentExtensions()); the one it
    /// replaces goes later (deleteLater(): one of its items may be what is being chosen).
    void updateCopyExtension();

    /// The shown texts of the menu path of the bundled extension @p id (OpenRocket's provider's
    /// getName(), "Launch conditions" and "Air-start" for AirStart::kId, each through tr()), or
    /// nullopt for an id the table does not know (the Java code and scripting extensions'
    /// included, which the menu leaves out).
    [[nodiscard]] static std::optional<std::vector<QString>> menuPathText(std::string_view id);

    /// Whether the menu offers an item for the extension @p id: every id but JavaCode::kId and
    /// ScriptingExtension::kId (see the class comment).
    [[nodiscard]] static bool isOffered(std::string_view id) noexcept;

Q_SIGNALS:
    /// An item was chosen: @p extension is the new extension it made (see the class comment).
    void extensionChosen(const std::shared_ptr<QtRocket::SimulationExtension>& extension);

private:
    /// The items of @p registry's providers (Java: getExtensionMenu()'s loop).
    void addProviderItems(const SimulationExtensionRegistry& registry);
    /// The submenu of the menu path @p path (all but its last text), made where it is missing
    /// (Java: findMenu()).
    [[nodiscard]] QMenu& findMenu(const std::vector<QString>& path);
    /// The simulations "Copy extension" looks at, in order.
    [[nodiscard]] std::vector<std::shared_ptr<Simulation>> listedSimulations() const;

    std::shared_ptr<Simulation> m_simulation;
    QMenu*                      m_copyMenu{nullptr};
};

}  // namespace QtRocket::Gui
