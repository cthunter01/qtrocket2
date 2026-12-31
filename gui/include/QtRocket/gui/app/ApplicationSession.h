#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QObject>

#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/WindowPreferencesOpener.h"
#include "QtRocket/gui/main/ComponentAnalysisRequests.h"
#include "QtRocket/gui/main/ConfigDialogRequests.h"
#include "QtRocket/gui/main/CustomExpressionRequests.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/main/PrintRequests.h"
#include "QtRocket/gui/main/RecentFiles.h"
#include "QtRocket/gui/main/RockSimExportRequests.h"
#include "QtRocket/gui/main/SvgExportRequests.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"

namespace QtRocket::Gui
{

class ApplicationContext;
class MainMenus;
class MainWindow;

/// The running application (OpenRocket's SwingStartup.runInEDT() and what it leaves running):
/// made by main() once the command line is read and the services are ready
/// (ApplicationContext), and alive until the event loop ends. The tests make one the same way,
/// with test services, and do not run the event loop. Its constructor starts the application,
/// in SwingStartup's order:
/// 1. the error hook (SwingExceptionHandler): every failure the GUI reports (Guard: a guarded
///    slot, the application's notify() backstop, an error condition) shows the internal error
///    dialog (UserPrompts::showInternalError()) on the GUI thread (a report from another thread
///    is handed to it, queued); Quit there ends the application at once with
///    kInternalErrorExitCode (exitRequested()), without saving anything;
/// 2. the UI theme and the font size of the preferences (the context's ApplicationTheme::
///    applyStoredPreferences(): SwingStartup's GUIUtil.applyLAF() and UITheme's applyTheme()
///    before the first window), and the windows (WindowManager over the context's services, with
///    the platform's last-window behaviour); their exit (the last window closed, File > Quit) is
///    exitRequested(0); their component configuration dialog (ConfigDialogRequests: every window's
///    requests for it answered by ComponentConfigDialog); their Tools menu (each item answered by
///    its request file: ComponentAnalysisRequests, which holds the application's one component
///    analysis dialog, OptimizationRequests and CustomExpressionRequests); the File menu's
///    exports and its Print design info, the same way (RockSimExportRequests, SvgExportRequests
///    and PrintRequests: Milestone 8); their file operations (DocumentFileOperations: File > Open,
///    Import > RockSim, Save, Save as and Properties of every window, Open and Import of the menus
///    of no window too, and the Save of the "Design not saved" question); the recent files
///    (RecentFiles over the context's store, MRUDesignFile: every file opened and every file saved
///    as goes to its top) and, in the menus of every window and of no window, File > Open recent
///    (RecentFilesMenu) and File > Open example (ExampleDesignsMenu over the data directory's
///    examples); and the opener of the preferences dialog over the windows (a
///    WindowPreferencesOpener, to which the context's opener, the services'
///    preferencesOpener(), forwards from now on: ApplicationContext::setWindowPreferencesOpener();
///    a material combo box's "Edit materials" opens its window's preferences dialog on Materials);
/// 3. the platform's requests (OSXSetup): a quit (QEvent::Quit: the macOS Dock and application
///    menu) closes the windows as File > Quit does; a file to open (QFileOpenEvent) goes to
///    openFiles(); on macOS, where the application runs without a window, it opens one when it
///    is reopened (reopenIfNoWindow());
/// 4. the first window: the files of the command line (openFiles()), or when none was opened
///    and no window is open (one may have opened while a question of the files ran: a file the
///    macOS Finder asked to open), reopen() (the most recent design or a New design);
/// 5. the problems of the start the user is to know of, once, over the first window: the bundled
///    motor database's (a message of QtRocket's), then the user's thrust-curve and component
///    preset files that could not be loaded (UserPrompts::showDatabaseProblems(), one message
///    for all, with the texts of OpenRocket's warnings);
/// 6. for the tests of the program: with Options::quitAfterStart, a quit as File > Quit does
///    as soon as the event loop runs;
/// 7. an exit asked for in one of the questions and messages until now (Quit in the internal error
///    dialog, a quit of the platform) is requested once the event loop runs (exitRequested());
///    after it, no New design was opened and no problem of the start shown.
///
/// Deviations: a report from another thread does not wait for the dialog (SwingExceptionHandler
/// waits for an uncaught exception's, invokeAndWait()), so that a worker the GUI thread waits for
/// cannot block it. OpenRocket's welcome dialog, update checks and plug-in migration have no
/// counterpart. Its splash screen's is StartupSplash, which gui/main.cpp shows before it makes the
/// session; the first window or question here takes its place. The UI scale is applied before the
/// QApplication exists (gui/main.cpp, QT_SCALE_FACTOR while the QApplication is made:
/// ScaleFactorEnvironment), where OpenRocket sets FlatLaf's flatlaf.uiScale with its theme.
/// OpenRocket's loaders show a modeless warning, always on top, for each user file they cannot
/// load, from their threads, while the first window opens; here one modal message lists them all
/// once that window is open (O-M3-21). On macOS, Qt reports the Dock's reopen as the application
/// becoming active, which it also becomes by other means (Cmd-Tab): whenever the application
/// becomes active without a window, a New design opens, where OpenRocket opens one only for the
/// Dock's reopen.
class ApplicationSession final : public QObject
{
    Q_OBJECT

public:
    /// The exit code when the user quits from the internal error dialog.
    static constexpr int kInternalErrorExitCode = 1;

    /// How the application starts.
    struct Options
    {
        /// The design files of the command line, to open at the start.
        std::vector<std::filesystem::path> files;
        /// What happens when the last window is closed.
        WindowManager::LastWindowBehaviour lastWindowBehaviour =
            WindowManager::platformLastWindowBehaviour();
        /// Quit as File > Quit does as soon as the event loop runs (the program's test hook:
        /// the environment variable QTROCKET_TEST_QUIT_AFTER_START, gui/main.cpp).
        bool quitAfterStart = false;
        /// Called once, when the first window is shown (in step 4: the other files of the command
        /// line are still to be opened then): gui/main.cpp takes the time of the start there
        /// (StartupTimes).
        std::function<void()> firstWindowShown;
    };

    /// Starts the application (see the class comment) on @p application with the services of
    /// @p context (not null), which it takes over. Not before the QApplication's event loop
    /// may run: it shows windows.
    ApplicationSession(Application& application, std::unique_ptr<ApplicationContext> context,
                       const Options& options, QObject* parent = nullptr);
    /// Puts the hooks it replaced back (the error hook, the application's quit and open-files
    /// hooks, the context's opener of the preferences dialog), then destroys the windows and their
    /// documents, then the services.
    ~ApplicationSession() override;
    ApplicationSession(const ApplicationSession&)            = delete;
    ApplicationSession& operator=(const ApplicationSession&) = delete;
    ApplicationSession(ApplicationSession&&)                 = delete;
    ApplicationSession& operator=(ApplicationSession&&)      = delete;

    [[nodiscard]] ApplicationContext&     context() const noexcept { return *m_context; }
    [[nodiscard]] WindowManager&          windows() const noexcept { return *m_windows; }
    [[nodiscard]] DocumentFileOperations& fileOperations() const noexcept
    {
        return *m_fileOperations;
    }
    /// The recent files (the File > Open recent menus').
    [[nodiscard]] RecentFiles& recentFiles() const noexcept { return *m_recentFiles; }
    /// What answers the windows' requests for the configuration dialog.
    [[nodiscard]] ConfigDialogRequests& configDialogRequests() const noexcept
    {
        return *m_configDialogRequests;
    }
    /// What answers the windows' Tools > Component analysis.
    [[nodiscard]] ComponentAnalysisRequests& componentAnalysisRequests() const noexcept
    {
        return *m_componentAnalysisRequests;
    }
    /// What answers the windows' Tools > Rocket optimization.
    [[nodiscard]] OptimizationRequests& optimizationRequests() const noexcept
    {
        return *m_optimizationRequests;
    }
    /// What answers the windows' Tools > Custom expressions.
    [[nodiscard]] CustomExpressionRequests& customExpressionRequests() const noexcept
    {
        return *m_customExpressionRequests;
    }
    /// What answers the windows' File > Export as > RockSim.
    [[nodiscard]] RockSimExportRequests& rockSimExportRequests() const noexcept
    {
        return *m_rockSimExportRequests;
    }
    /// What answers the windows' File > Export as > SVG.
    [[nodiscard]] SvgExportRequests& svgExportRequests() const noexcept
    {
        return *m_svgExportRequests;
    }
    /// What answers the windows' File > Print design info.
    [[nodiscard]] PrintRequests& printRequests() const noexcept { return *m_printRequests; }
    /// The opener of the preferences dialog over the windows, which the context's opener forwards
    /// to while the session runs.
    [[nodiscard]] WindowPreferencesOpener& preferencesOpener() const noexcept
    {
        return *m_preferencesOpener;
    }

    /// SwingStartup.handleCommandLine() and OSXSetup's open-file handler: opens each of
    /// @p files in a window of its own (DocumentFileOperations::openFiles(), BasicFrame.open(file,
    /// origin): @p origin, the window the request came from or null, is replaced when it holds a
    /// New design still saved; a file that cannot be opened shows its error). Whether a window
    /// was opened (or a window of one of the files activated). While they open,
    /// reopenIfNoWindow() opens nothing: the application becoming active during one of their
    /// questions (macOS) is no reopen.
    bool openFiles(const std::vector<std::filesystem::path>& files, MainWindow* origin);

    /// BasicFrame.reopen(): opens the window the application starts with (and, on macOS, the
    /// one it opens when it is reopened without a window). When the preference "Open last design
    /// file on startup" (AutoOpenLastDesign) is set and the recent files hold one, the most
    /// recent file is opened (open(), as from no window), and goes to the top of the recent
    /// files again; when it cannot be opened (its error was shown), it is taken out of the
    /// recent files and a New design opens. Otherwise a New design opens. The window opened, or
    /// null when a reopen is under way already (BasicFrame's reopenInProgress: a question of
    /// the open runs an event loop, in which macOS may ask for a reopen again).
    MainWindow* reopen();

    /// OSXSetup's reopen handler: reopen() when no window is open and no files are being opened
    /// (openFiles()).
    void reopenIfNoWindow();

Q_SIGNALS:
    /// The event loop is to end with @p returnCode: 0 when the windows were closed (the last
    /// one on Linux and Windows, or all of them by Quit), kInternalErrorExitCode when the user
    /// quit from the internal error dialog. main() connects it to QCoreApplication::exit(),
    /// queued, so that the slot that asked returns first. An exit asked for while the constructor
    /// runs, in an error dialog or a message of the start, comes from the event loop afterwards.
    void exitRequested(int returnCode);

private:
    /// The error hook: the internal error dialog, and its Quit.
    void showInternalError(const Guard::Failure& failure);
    /// exitRequested(@p returnCode), after the constructor when it still runs: nobody can be
    /// connected before.
    void requestExit(int returnCode);
    /// What the user is to know of the start (step 5 of the class comment), over @p window:
    /// showMotorDatabaseProblems(), then showDatabaseProblems() (unless the window was closed
    /// meanwhile).
    void showStartupProblems(MainWindow& window);
    /// The bundled motor database's problems, as a message over @p window.
    void showMotorDatabaseProblems(MainWindow& window);
    /// The user's files that could not be loaded (ApplicationContext::databaseProblems()), as one
    /// message over @p window (UserPrompts::showDatabaseProblems()).
    void showDatabaseProblems(MainWindow& window);
    /// Fills File > Open recent and File > Open example of @p menus, the menus of @p window
    /// (null for the menus of no window).
    void installFileMenus(MainMenus& menus, MainWindow* window);
    /// Puts back each hook this session replaced (the context's opener forwards to none again).
    void restoreHooks();

    Application*                        m_application;
    std::unique_ptr<ApplicationContext> m_context;
    /// The hooks this session replaced, each once it did.
    std::optional<Guard::Hook>                m_previousErrorHook;
    std::optional<Application::QuitHook>      m_previousQuitHook;
    std::optional<Application::OpenFilesHook> m_previousOpenFilesHook;
    /// Declared before the windows: their Open recent menus go first.
    std::unique_ptr<RecentFiles> m_recentFiles;
    /// Declared after the services: the windows go before them.
    std::unique_ptr<WindowManager> m_windows;
    /// Declared after the windows: its connections go before them.
    std::unique_ptr<ConfigDialogRequests> m_configDialogRequests;
    /// The Tools menu's requests, declared after the windows: they (and the dialogs they hold) go
    /// before them.
    std::unique_ptr<ComponentAnalysisRequests> m_componentAnalysisRequests;
    std::unique_ptr<OptimizationRequests>      m_optimizationRequests;
    std::unique_ptr<CustomExpressionRequests>  m_customExpressionRequests;
    /// The requests of the File menu's exports and of its Print design info, declared after the
    /// windows as the Tools menu's.
    std::unique_ptr<RockSimExportRequests> m_rockSimExportRequests;
    std::unique_ptr<SvgExportRequests>     m_svgExportRequests;
    std::unique_ptr<PrintRequests>         m_printRequests;
    /// Declared after the windows, which it opens the dialog over; the context forwards to it
    /// until restoreHooks().
    std::unique_ptr<WindowPreferencesOpener> m_preferencesOpener;
    /// Declared last: the file operations go before the windows, whose save hook they are.
    std::unique_ptr<DocumentFileOperations> m_fileOperations;
    /// Whether reopen() runs (BasicFrame.reopenInProgress).
    bool m_reopening{false};
    /// Whether openFiles() runs.
    bool m_openingFiles{false};
    /// Whether the constructor runs, and the first exit asked for meanwhile: no further window or
    /// message of the start is opened then.
    bool               m_starting{true};
    std::optional<int> m_exitWhileStarting;
};

}  // namespace QtRocket::Gui
