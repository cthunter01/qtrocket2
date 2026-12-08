#include "QtRocket/gui/main/WindowManager.h"

#include <algorithm>
#include <concepts>
#include <functional>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <QAction>
#include <QLayout>
#include <QMenuBar>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QString>
#include <QTabWidget>
#include <QTimer>
#include <QWidget>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/dialogs/AboutDialog.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/dialogs/LicenseDialog.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/figure/DesignViewCapture.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/flightconfig/FlightConfigurationEditing.h"
#include "QtRocket/gui/flightconfig/FlightConfigurationPanel.h"
#include "QtRocket/gui/main/DecalExport.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/settings/WindowGeometry.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// A closed window and its document, which the event loop deletes (deleteLater()): the window
/// first, then the document. Deleting the window at once could pull it from under the code that
/// closed it (its own menu item, its close button's event).
class ClosedWindow final : public QObject
{
public:
    ClosedWindow(std::unique_ptr<OpenRocketDocument> document, std::unique_ptr<MainWindow> window,
                 QObject* parent)
      : QObject(parent), m_document(std::move(document)), m_window(std::move(window))
    {
    }

private:
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<MainWindow>         m_window;
};

/// Calls an action when it goes out of scope, also when an exception passes.
template <std::invocable Action>
class OnScopeExit
{
public:
    explicit OnScopeExit(Action action) : m_action(std::move(action)) { }
    ~OnScopeExit() { m_action(); }
    OnScopeExit(const OnScopeExit&)            = delete;
    OnScopeExit& operator=(const OnScopeExit&) = delete;
    OnScopeExit(OnScopeExit&&)                 = delete;
    OnScopeExit& operator=(OnScopeExit&&)      = delete;

private:
    Action m_action;
};

/// Puts the "Motors & Configuration" tab (FlightConfigurationPanel) into @p window and connects
/// it as BasicFrame's: its columns select in the design's selection (the tree's, which
/// @p designPanel holds; BasicFrame.setSelectedComponents()), the configuration dialog closes
/// before each of its operations that adds an undo step (its Cancel undoes once), and "Save as
/// default" pins the configuration names of the designs of @p documents (every open window's).
void installFlightConfigurationPanel(MainWindow& window, const DesignPanel& designPanel,
                                     const GuiServices&                        services,
                                     FlightConfigurationEditing::OpenDocuments documents)
{
    auto* panel = makeChild<FlightConfigurationPanel>(&window, window.document(), services);
    panel->setDesignSelection(&designPanel.selection());
    FlightConfigurationEditing& editing = panel->editing();
    editing.setOpenDocuments(std::move(documents));
    // Before the operation's undo position: a direct connection.
    QObject::connect(&editing, &FlightConfigurationEditing::closeConfigDialogRequested, &window,
                     guarded([&window] { window.requestConfigDialogClose(); },
                             QStringLiteral("Motors & Configuration")));
    window.setFlightConfigurationPanel(panel);
}

/// Makes the window's selection of components (the tree's, @p components) and its selection of
/// simulations (the simulations table's, @p simulations) exclusive, as OpenRocket's
/// DocumentSelectionModel does across the window's tabs (decision O-M4-7): selecting components
/// (in the tree, the design view or the Motors & Configuration tab's columns) deselects the
/// simulations, and selecting simulations deselects the components. Each side acts only while the
/// other has a selection, which it leaves empty: the other's answer to that finds nothing to do,
/// so neither can call the other back (the re-entrancy guard). Each connection goes with the side
/// it changes.
void coupleSelections(DocumentSelectionModel& components, SimulationTableView& simulations)
{
    QObject::connect(&components, &DocumentSelectionModel::changed, &simulations,
                     guarded(
                         [&components, &simulations] {
                             // The tree's listener: clearSimulationSelection().
                             if (components.selectedComponent() != nullptr &&
                                 !simulations.selectedSimulations().empty())
                             {
                                 simulations.selectSimulations({});
                             }
                         },
                         QStringLiteral("Selection")));
    QObject::connect(&simulations, &SimulationTableView::selectedSimulationsChanged, &components,
                     guarded(
                         [&components, &simulations] {
                             // The simulation list's listener: clearComponentSelection().
                             if (!simulations.selectedSimulations().empty() &&
                                 components.selectedComponent() != nullptr)
                             {
                                 components.clearComponentSelection();
                             }
                         },
                         QStringLiteral("Selection")));
}

/// The Simulations tab's cancel of its window's background estimate (SimulationPanel::
/// BackgroundRuns::cancel): MainWindow::cancelBackgroundRuns(), nothing once the window is gone.
struct CancelTheEstimate
{
    QPointer<MainWindow> window;

    void operator()(std::span<const std::shared_ptr<Simulation>> simulations) const
    {
        if (const MainWindow* const shown = window.data(); shown != nullptr)
        {
            shown->cancelBackgroundRuns(simulations);
        }
    }
};

/// The Simulations tab's pause of its window's background estimate (SimulationPanel::
/// BackgroundRuns::pause): MainWindow::pauseBackgroundRuns(), nothing once the window is gone.
struct PauseTheEstimate
{
    QPointer<MainWindow> window;

    void operator()(bool paused) const
    {
        if (MainWindow* const shown = window.data(); shown != nullptr)
        {
            shown->pauseBackgroundRuns(paused);
        }
    }
};

/// Puts the "Flight simulations" tab (@p panel, a SimulationPanel the WindowManager made) into
/// @p window and connects it as BasicFrame does: its selection and the design panel's
/// (@p designPanel) exclusive (coupleSelections()), the component actions doing its operations on
/// the selected simulations (RocketActions' simulation half, which follows the window's current
/// tab for Paste), and the File menu's "Export simulation table as CSV file" tied to the tab's
/// action (BasicFrame's createMenuItemFromAction(getExportSimulationTableAsCSVAction())): enabled
/// as it is, triggering it. The tab pauses the window's background estimate while its dialogs are
/// open and has its runs take their simulations out of the estimate's hands (O-M4-16), through
/// the window (MainWindow::pauseBackgroundRuns() and cancelBackgroundRuns(): the design view below
/// the tabs, whichever it is when they are called; nothing once the window is gone).
void installSimulationPanel(MainWindow& window, const DesignPanel& designPanel,
                            SimulationPanel& panel)
{
    window.setSimulationPanel(&panel);
    const QPointer<MainWindow> owner(&window);
    panel.setBackgroundRuns({.cancel = CancelTheEstimate{owner}, .pause = PauseTheEstimate{owner}});
    coupleSelections(designPanel.selection(), panel.table());
    RocketActions& actions = designPanel.rocketActions();
    actions.setSimulationPanel(
        &panel, [&window] { return window.selectedTab() == MainWindow::kSimulationTab; });
    QObject::connect(
        window.tabs(), &QTabWidget::currentChanged, &actions,
        guarded([&actions] { actions.updateActions(); }, QStringLiteral("Rocket actions")));
    QAction* const       item   = window.menus().exportSimulationTableAction();
    const QAction* const action = panel.exportSimulationTableAction();
    item->setEnabled(action->isEnabled());
    QObject::connect(action, &QAction::enabledChanged, item, &QAction::setEnabled);
    QObject::connect(item, &QAction::triggered, action, &QAction::trigger);
}

/// Puts the design view (RocketPanel) into @p window, below its tabs, and connects it to the
/// window's @p designPanel as BasicFrame does (rocketpanel.setSelectionModel(tree's), the popup
/// menu of doComponentTreePopup(), DesignPanel's highlight of the figure) and to the window's
/// configuration dialog requests. Its estimate of the flight runs on the executor of
/// @p services (RocketPanel::setSimulationExecutor(): none without one), as jobs of the window,
/// once the window has told it its current tab and its pauses (MainWindow::setRocketPanel()).
void installRocketPanel(MainWindow& window, DesignPanel& designPanel, const GuiServices& services)
{
    auto* panel = makeChild<RocketPanel>(&window, window.document(), services.preferences());
    panel->setSelectionModel(&designPanel.selection());
    // What the figure draws as selected is the design panel's highlight (the selection with the
    // components below a selected assembly; the first stage alone at the start).
    const auto highlight = [panel, &designPanel] {
        panel->setHighlightedComponents(designPanel.highlightedComponents());
    };
    highlight();
    QObject::connect(&designPanel, &DesignPanel::highlightChanged, panel,
                     guarded(highlight, QStringLiteral("Design view selection")));
    RocketActions& actions = designPanel.rocketActions();
    QObject::connect(
        panel, &RocketPanel::componentPopupRequested, &actions,
        guarded(
            [&actions](const QPoint& globalPosition) { actions.showContextMenu(globalPosition); },
            QStringLiteral("Component popup")));
    QObject::connect(
        panel, &RocketPanel::editRequested, &window,
        guarded(
            [&window](RocketComponent* component, const std::vector<RocketComponent*>& others) {
                window.requestConfigDialog(*component, others);
            },
            QStringLiteral("Design view edit")));
    // "View settings": the design view's display settings over the window
    // (RocketPanel.showDisplaySettingsDialog()), then the title: a Cancel that marked the saved
    // design saved again tells no document event of it (OpenRocket bug 93: Java's title kept its
    // modified mark). The window closed while the dialog is open takes the dialog along.
    QObject::connect(panel, &RocketPanel::displaySettingsRequested, panel,
                     guarded(
                         [panel, &window, services] {
                             const QPointer<MainWindow> alive(&window);
                             DisplaySettingsDialog::showDialog(&window, *panel, services);
                             if (MainWindow* const shown = alive.data(); shown != nullptr)
                             {
                                 shown->refreshTitle();
                             }
                         },
                         QStringLiteral("Design view display settings")));
    // "Capture": the design view's capture (RocketPanel.showCaptureDesignViewDialog()).
    QObject::connect(panel, &RocketPanel::captureRequested, panel,
                     guarded([panel, services] { DesignViewCapture::capture(*panel, services); },
                             QStringLiteral("Capture design view")));
    window.setRocketPanel(panel);
    panel->setSimulationExecutor(services.simulationExecutor());
    // The 3D view's services: whether the window offers the 3D views is decided now, once
    // (RocketPanel's enable3d, O-M6-22).
    panel->setView3DServices(services);
}

}  // namespace

WindowManager::LastWindowBehaviour WindowManager::platformLastWindowBehaviour() noexcept
{
#ifdef __APPLE__
    // macOS: an application stays open without a window (BasicFrame.closeAction()).
    return LastWindowBehaviour::KEEP_RUNNING;
#else
    // Linux and Windows.
    return LastWindowBehaviour::EXIT;
#endif
}

WindowManager::WindowManager(const GuiServices& services, LastWindowBehaviour behaviour,
                             QObject* parent)
  : WindowManager(services, OpenRocketClipboard::instance(), behaviour, parent)
{
}

WindowManager::WindowManager(const GuiServices& services, OpenRocketClipboard& clipboard,
                             LastWindowBehaviour behaviour, QObject* parent)
  : QObject(parent), m_services(services), m_clipboard(&clipboard), m_behaviour(behaviour)
{
}

WindowManager::~WindowManager()
{
    // An open preferences dialog goes with its window, as with close().
    if (PreferencesDialog* const dialog = m_preferencesDialog.data(); dialog != nullptr)
    {
        dialog->accept();
    }
    // The last opened first; each window before its document (Entry).
    while (!m_entries.empty())
    {
        m_entries.pop_back();
    }
}

MainWindow& WindowManager::newDesign(MainWindow* origin)
{
    MainWindow& window = open(OpenRocketDocumentFactory::createNewRocket(), true);
    closeIfReplaceable(origin, window);
    return window;
}

MainWindow& WindowManager::addDocument(std::unique_ptr<OpenRocketDocument> document,
                                       MainWindow*                         origin)
{
    QTROCKET_ASSERT(document != nullptr);
    MainWindow& window = open(std::move(document), false);
    closeIfReplaceable(origin, window);
    return window;
}

bool WindowManager::close(MainWindow& window)
{
    Entry* const entry = find(window);
    if (entry == nullptr || entry->closing)
    {
        return false;
    }
    entry->closing = true;
    // While the question runs (an event loop), the window must not be closed twice; afterwards
    // it is open again, unless it was closed.
    const OnScopeExit reopen([this, &window] noexcept {
        if (Entry* const current = find(window); current != nullptr)
        {
            current->closing = false;
        }
    });
    if (!confirmClose(window))
    {
        return false;
    }
    // Java's preferences dialog is owned by its frame: the frame's dispose() disposes it, and its
    // windowClosed listener stores (as OK does).
    if (PreferencesDialog* const dialog = m_preferencesDialog.data();
        dialog != nullptr && dialog->parentWidget() == &window)
    {
        dialog->accept();
    }
    destroyLater(window);
    // BasicFrame.closeAction(): ComponentConfigDialog.disposeDialog() after the frame's
    // dispose() (the window lives until the event loop deletes it).
    window.requestConfigDialogClose();
    if (m_entries.empty())
    {
        lastWindowClosed();
    }
    return true;
}

bool WindowManager::quit()
{
    if (m_quitting)
    {
        return false;
    }
    m_quitting = true;
    const OnScopeExit done([this] noexcept { m_quitting = false; });
    while (!m_entries.empty())
    {
        if (!close(*m_entries.back()->window))
        {
            return false;
        }
    }
    Q_EMIT exitRequested();
    return true;
}

PreferencesDialog& WindowManager::showPreferences(MainWindow& window, PreferencesTab tab)
{
    // PreferencesDialog.showPreferences(): "if (dialog != null) dialog.dispose()".
    if (PreferencesDialog* const open = m_preferencesDialog.data(); open != nullptr)
    {
        open->accept();
    }
    // The General page's default directories of the user's files are the start's; its "Reset
    // all preferences" pins the configuration names of every window's design first, and the
    // Materials page's open designs are every window's (Java: BasicFrame.getAllFrames()).
    const GuiServices::StartupData& startup = m_services.startupData();
    PreferencesDialog&              dialog  = PreferencesDialog::showPreferences(
        m_services, window.document(), [this] { return viewsToRefresh(); },
        {.defaultUserThrustCurveDirectory = startup.defaultUserThrustCurveDirectory,
         .defaultUserComponentDirectory   = startup.defaultUserComponentDirectory,
         .openDocuments                   = [this] { return documents(); }},
        window, tab);
    m_preferencesDialog = &dialog;
    return dialog;
}

PreferencesDialog* WindowManager::preferencesDialog() const noexcept
{
    return m_preferencesDialog.data();
}

std::vector<RocketPanel*> WindowManager::rocketPanels() const
{
    std::vector<RocketPanel*> panels;
    panels.reserve(m_entries.size());
    for (const std::unique_ptr<Entry>& entry : m_entries)
    {
        panels.push_back(entry->window->componentRocketPanel());
    }
    // A window whose design view is no RocketPanel (none, as the manager opens them).
    std::erase(panels, nullptr);
    return panels;
}

std::vector<RocketPanel*> WindowManager::viewsToRefresh() const
{
    // The dialog asks for the design views whenever it refreshes them (after Apply, OK, Cancel
    // and Reset all preferences): the simulations tables follow, read again in the units of now
    // (critic G6).
    for (const std::unique_ptr<Entry>& entry : m_entries)
    {
        entry->window->refreshSimulationTable();
    }
    return rocketPanels();
}

void WindowManager::setSaveHook(SaveHook hook)
{
    m_saveHook = std::move(hook);
}

std::vector<OpenRocketDocument*> WindowManager::documents() const
{
    std::vector<OpenRocketDocument*> result;
    result.reserve(m_entries.size());
    for (const std::unique_ptr<Entry>& entry : m_entries)
    {
        result.push_back(entry->document.get());
    }
    return result;
}

std::vector<MainWindow*> WindowManager::windows() const
{
    std::vector<MainWindow*> result;
    result.reserve(m_entries.size());
    for (const std::unique_ptr<Entry>& entry : m_entries)
    {
        result.push_back(entry->window.get());
    }
    return result;
}

MainWindow* WindowManager::findWindow(const Rocket& rocket) const noexcept
{
    for (const std::unique_ptr<Entry>& entry : m_entries)
    {
        if (&entry->document->getRocket() == &rocket)
        {
            return entry->window.get();
        }
    }
    return nullptr;
}

bool WindowManager::isReplaceable(const MainWindow& window) const noexcept
{
    const Entry* const entry = find(window);
    return entry != nullptr && entry->replaceable;
}

MainWindow& WindowManager::open(std::unique_ptr<OpenRocketDocument> document, bool replaceable)
{
    auto entry         = std::make_unique<Entry>();
    entry->document    = std::move(document);
    entry->window      = std::make_unique<MainWindow>(*entry->document, m_services);
    entry->replaceable = replaceable;
    MainWindow& window = *entry->window;
    // BasicFrame's SimulationPanel, made first, as BasicFrame makes it (it listens to the rocket
    // and the document before the other panels); put into its tab once the design panel exists.
    auto* simulationPanel =
        makeChild<SimulationPanel>(&window, window.document(), m_services, *m_clipboard);
    // BasicFrame's DesignPanel, which selects the first stage; the tree has the focus when the
    // window is shown.
    auto* designPanel = makeChild<DesignPanel>(&window, window, *m_clipboard);
    window.setDesignPanel(designPanel);
    designPanel->takeTheSpotlight();
    installSimulationPanel(window, *designPanel, *simulationPanel);
    // BasicFrame's FlightConfigurationPanel, made after the design panel and before the rocket
    // panel, as BasicFrame makes them (the order in which they listen to the rocket).
    installFlightConfigurationPanel(window, *designPanel, m_services,
                                    [this] { return documents(); });
    // BasicFrame's RocketPanel, sharing the tree's selection.
    installRocketPanel(window, *designPanel, m_services);
    // File > Save decal images... (BasicFrame.exportDecalAction()), enabled as the design has
    // decals.
    static_cast<void>(DecalExport::install(window, m_services));
    // BasicFrame.positionRelativeToExistingFrames(), after the remembered geometry.
    if (!m_entries.empty())
    {
        WindowGeometry::cascade(window, *m_entries.back()->window);
    }
    connectMenus(window.menus(), &window);
    connect(&window, &MainWindow::closeRequested, this,
            guarded([this, &window] { static_cast<void>(close(window)); },
                    QStringLiteral("Close design")));
    m_entries.push_back(std::move(entry));
    Q_EMIT menusCreated(&window.menus(), &window);
    // The layout's sizes before the platform window exists: a window whose minimum size is set
    // as it is shown passes it on to the platform window, which the offscreen platform cannot
    // take (it warns "This plugin does not support propagateSizeHints()" on every start).
    window.layout()->activate();
    window.show();
    Q_EMIT windowOpened(&window);
    return window;
}

void WindowManager::connectMenus(MainMenus& menus, MainWindow* window)
{
    connect(
        menus.newAction(), &QAction::triggered, this,
        guarded([this, window] { static_cast<void>(newDesign(window)); }, QStringLiteral("New")));
    if (window != nullptr)
    {
        connect(menus.closeAction(), &QAction::triggered, this,
                guarded([this, window] { static_cast<void>(close(*window)); },
                        QStringLiteral("Close design")));
    }
    connect(menus.quitAction(), &QAction::triggered, this,
            guarded([this] { static_cast<void>(quit()); }, QStringLiteral("Quit")));
    // Edit > Preferences (BasicFrame: PreferencesDialog.showPreferences(BasicFrame.this)); the
    // menus of no window have none.
    if (QAction* const preferences = menus.preferencesAction();
        preferences != nullptr && window != nullptr)
    {
        connect(preferences, &QAction::triggered, this,
                guarded([this, window] { static_cast<void>(showPreferences(*window)); },
                        QStringLiteral("Preferences")));
        preferences->setEnabled(true);
    }
    connectHelpMenu(menus, window);
}

void WindowManager::connectHelpMenu(MainMenus& menus, MainWindow* window)
{
    // BasicFrame.generateHelpMenu(): new LicenseDialog(parent).setVisible(true) and new
    // AboutDialog(parent).setVisible(true), parent the window (DummyFrameMenuOSX's invisible frame
    // for the menus of no window: here none).
    connectHelpItem(*menus.licenseAction(), window, &LicenseDialog::showDialog,
                    QStringLiteral("License"));
    connectHelpItem(*menus.aboutAction(), window, &AboutDialog::showDialog,
                    QStringLiteral("About"));
}

void WindowManager::connectHelpItem(QAction& item, MainWindow* window, HelpDialog show,
                                    const QString& what)
{
    // The dialog runs once the menu has closed, in the next turn of the event loop: a timer with
    // the window (or this manager) as its context, which a window destroyed before it takes along.
    const QObject* const context = window != nullptr ? static_cast<const QObject*>(window) : this;
    const auto           queued  = [this, window, show] { showHelpDialog(window, show); };
    connect(
        &item, &QAction::triggered, context,
        guarded([context, queued, what] { QTimer::singleShot(0, context, guarded(queued, what)); },
                what));
    item.setEnabled(true);
}

void WindowManager::showHelpDialog(MainWindow* window, HelpDialog show) const
{
    // A window closed meanwhile (hidden, still to be deleted) shows nothing.
    if (window == nullptr || find(*window) != nullptr)
    {
        show(window);
    }
}

void WindowManager::closeIfReplaceable(MainWindow* origin, MainWindow& replacement)
{
    if (origin == nullptr || origin == &replacement)
    {
        return;
    }
    const Entry* const entry = find(*origin);
    if (entry == nullptr || !entry->replaceable || !origin->document().isSaved())
    {
        return;
    }
    // The new window takes the place of the one it replaces.
    replacement.move(origin->pos());
    static_cast<void>(close(*origin));
}

bool WindowManager::confirmClose(MainWindow& window)
{
    // BasicFrame first closes the component configuration dialog, when the design is not saved.
    // Here before that is looked at: closing the dialog commits the edit still being typed in it
    // (which the macOS menu bar or a key leaves pending), so that it counts as a change of the
    // design, as before an undo or a save (Java loses it when the design was saved).
    window.requestConfigDialogClose();
    const OpenRocketDocument& document = window.document();
    if (document.isSaved())
    {
        return true;
    }
    switch (m_services.prompts().askSaveChanges(
        &window, QtStrings::fromUtf8(document.getRocket().getName())))
    {
        case UserPrompts::SaveChangesAnswer::SAVE:
            if (m_saveHook)
            {
                return m_saveHook(window);
            }
            m_services.prompts().showMessage(
                &window,
                {.severity = UserPrompts::Severity::WARNING,
                 //: BasicFrame.dlg.title
                 .title = tr("Design not saved"),
                 // QtRocket's own text: a manager without file operations (DocumentFileOperations,
                 // which the application installs) cannot save.
                 .lines = {tr("Saving designs is not available in this version of QtRocket.")}});
            return false;
        case UserPrompts::SaveChangesAnswer::DISCARD:
            return true;
        case UserPrompts::SaveChangesAnswer::CANCEL:
            return false;
    }
    QTROCKET_UNREACHABLE();
}

WindowManager::Entry* WindowManager::find(const MainWindow& window) const noexcept
{
    for (const std::unique_ptr<Entry>& entry : m_entries)
    {
        if (entry->window.get() == &window)
        {
            return entry.get();
        }
    }
    return nullptr;
}

void WindowManager::destroyLater(const MainWindow& window)
{
    const auto found = std::ranges::find_if(
        m_entries,
        [&window](const std::unique_ptr<Entry>& entry) { return entry->window.get() == &window; });
    QTROCKET_ASSERT(found != m_entries.end());
    const std::unique_ptr<Entry> entry = std::move(*found);
    m_entries.erase(found);
    // Its queued questions (Save decal images, Scale) ask nothing from now on.
    entry->window->markClosed();
    entry->window->hide();
    makeChild<ClosedWindow>(this, std::move(entry->document), std::move(entry->window))
        ->deleteLater();
}

void WindowManager::lastWindowClosed()
{
    if (m_quitting)
    {
        // quit() exits once every window is closed.
        return;
    }
    if (m_behaviour == LastWindowBehaviour::EXIT)
    {
        Q_EMIT exitRequested();
        return;
    }
    // DummyFrameMenuOSX.createDummyDialog(): made once, kept.
    if (m_noWindowMenuBar == nullptr)
    {
        m_noWindowMenuBar = std::make_unique<QMenuBar>();
        m_noWindowMenuBar->setObjectName(QStringLiteral("noWindowMenuBar"));
        m_noWindowMenus = makeChild<MainMenus>(m_noWindowMenuBar.get());
        connectMenus(*m_noWindowMenus, nullptr);
        Q_EMIT menusCreated(m_noWindowMenus, nullptr);
    }
}

}  // namespace QtRocket::Gui
