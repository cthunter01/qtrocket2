#include "QtRocket/gui/app/ApplicationSession.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QApplication>
#include <QGuiApplication>
#include <QMenu>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QScopeGuard>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/file/motor/MotorDatabaseLoader.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/app/SplashWindow.h"
#include "QtRocket/gui/app/WindowPreferencesOpener.h"
#include "QtRocket/gui/main/ComponentAnalysisRequests.h"
#include "QtRocket/gui/main/ConfigDialogRequests.h"
#include "QtRocket/gui/main/CustomExpressionRequests.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/ExampleDesignsMenu.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OptimizationRequests.h"
#include "QtRocket/gui/main/PrintRequests.h"
#include "QtRocket/gui/main/RecentFiles.h"
#include "QtRocket/gui/main/RecentFilesMenu.h"
#include "QtRocket/gui/main/RockSimExportRequests.h"
#include "QtRocket/gui/main/SvgExportRequests.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// @p context, which must not be null.
[[nodiscard]] std::unique_ptr<ApplicationContext> nonNullContext(
    std::unique_ptr<ApplicationContext> context)
{
    QTROCKET_ASSERT(context != nullptr);
    return context;
}

}  // namespace

ApplicationSession::ApplicationSession(Application&                        application,
                                       std::unique_ptr<ApplicationContext> context,
                                       const Options& options, QObject* parent)
  : QObject(parent), m_application(&application), m_context(nonNullContext(std::move(context)))
{
    try
    {
        // 1. SwingExceptionHandler.registerExceptionHandler().
        m_previousErrorHook =
            Guard::setHook([this](const Guard::Failure& failure) { showInternalError(failure); });

        // 2. GUIUtil.applyLAF(): the stored theme and font size, before any window opens.
        m_context->applicationTheme().applyStoredPreferences(m_context->services().preferences());
        // The windows, their file operations, the recent files (MRUDesignFile) and the menus of
        // the recent files and the examples, before any window opens.
        m_recentFiles = std::make_unique<RecentFiles>(m_context->services().preferences());
        m_windows =
            std::make_unique<WindowManager>(m_context->services(), options.lastWindowBehaviour);
        connect(m_windows.get(), &WindowManager::exitRequested, this, [this] { requestExit(0); });
        m_configDialogRequests = std::make_unique<ConfigDialogRequests>(*m_windows);
        // BasicFrame's Tools menu: each item's request file serves it (and enables it).
        m_componentAnalysisRequests = std::make_unique<ComponentAnalysisRequests>(*m_windows);
        m_optimizationRequests      = std::make_unique<OptimizationRequests>(*m_windows);
        m_customExpressionRequests  = std::make_unique<CustomExpressionRequests>(*m_windows);
        // BasicFrame's File > Export as > RockSim and SVG and File > Print design info, the same
        // way (Milestone 8).
        m_rockSimExportRequests = std::make_unique<RockSimExportRequests>(*m_windows);
        m_svgExportRequests     = std::make_unique<SvgExportRequests>(*m_windows);
        m_printRequests         = std::make_unique<PrintRequests>(*m_windows);
        // The services' opener of the preferences dialog (the context's) opens it over the
        // windows from now on.
        m_preferencesOpener = std::make_unique<WindowPreferencesOpener>(*m_windows);
        m_context->setWindowPreferencesOpener(m_preferencesOpener.get());
        m_fileOperations =
            std::make_unique<DocumentFileOperations>(*m_windows, m_context->services());
        // BasicFrame's MRUDesignFile.addFile() after an open and after a Save as.
        const auto addRecentFile = [this](const QString& file) { m_recentFiles->addFile(file); };
        connect(m_fileOperations.get(), &DocumentFileOperations::designFileOpened,
                m_recentFiles.get(), guarded(addRecentFile, QStringLiteral("Recent files")));
        connect(m_fileOperations.get(), &DocumentFileOperations::designFileSavedAs,
                m_recentFiles.get(), guarded(addRecentFile, QStringLiteral("Recent files")));
        connect(m_windows.get(), &WindowManager::menusCreated, this,
                guarded([this](MainMenus*  menus,
                               MainWindow* window) { installFileMenus(*menus, window); },
                        QStringLiteral("Recent files and examples")));

        // 3. OSXSetup's handlers.
        m_previousQuitHook = application.setQuitHook([this] { return m_windows->quit(); });
        m_previousOpenFilesHook =
            application.setOpenFilesHook([this](const std::vector<std::filesystem::path>& files) {
                const std::vector<MainWindow*> open = m_windows->windows();
                static_cast<void>(openFiles(files, open.empty() ? nullptr : open.back()));
            });
        if (options.lastWindowBehaviour == WindowManager::LastWindowBehaviour::KEEP_RUNNING)
        {
            connect(&application, &QGuiApplication::applicationStateChanged, this,
                    guarded(
                        [this](Qt::ApplicationState state) {
                            if (state == Qt::ApplicationActive)
                            {
                                reopenIfNoWindow();
                            }
                        },
                        QStringLiteral("Reopen")));
        }

        // 4. SwingStartup.handleCommandLine(), else BasicFrame.reopen() when no window opened
        // meanwhile (BasicFrame.isFramesEmpty()).
        if (options.firstWindowShown)
        {
            connect(m_windows.get(), &WindowManager::windowOpened, this, options.firstWindowShown,
                    Qt::SingleShotConnection);
        }
        if (!openFiles(options.files, nullptr) && !m_exitWhileStarting.has_value())
        {
            reopenIfNoWindow();
        }

        // 5. What the user is to know of the start.
        if (const std::vector<MainWindow*> open = m_windows->windows();
            !open.empty() && !m_exitWhileStarting.has_value())
        {
            showStartupProblems(*open.back());
        }

        // 6. The program's test hook.
        if (options.quitAfterStart)
        {
            QTimer::singleShot(std::chrono::milliseconds(0), this,
                               guarded([this] { static_cast<void>(m_windows->quit()); },
                                       QStringLiteral("Quit after start")));
        }

        // 7. An exit asked for until now, which nobody could hear.
        m_starting = false;
        if (m_exitWhileStarting.has_value())
        {
            QTimer::singleShot(
                std::chrono::milliseconds(0), this,
                [this, returnCode = *m_exitWhileStarting] { Q_EMIT exitRequested(returnCode); });
        }
    }
    catch (...)
    {
        // The destructor does not run for a constructor that throws.
        restoreHooks();
        throw;
    }
}

ApplicationSession::~ApplicationSession()
{
    restoreHooks();
}

bool ApplicationSession::openFiles(const std::vector<std::filesystem::path>& files,
                                   MainWindow*                               origin)
{
    // The questions of the files run event loops, in which macOS may tell that the application
    // became active while it has no window yet: the files' windows are to come, so no reopen
    // (OpenRocket reopens only for the Dock's reopen).
    const bool wasOpeningFiles = std::exchange(m_openingFiles, true);
    const auto reset = qScopeGuard([this, wasOpeningFiles] { m_openingFiles = wasOpeningFiles; });
    return m_fileOperations->openFiles(files, origin);
}

MainWindow* ApplicationSession::reopen()
{
    // BasicFrame.reopenInProgress: "Guards against re-entrant reopen() calls from EDT event
    // pumping".
    if (m_reopening)
    {
        return nullptr;
    }
    m_reopening      = true;
    const auto reset = qScopeGuard([this] { m_reopening = false; });
    if (!m_context->services().preferences().isAutoOpenLastDesignOnStartupEnabled())
    {
        return &m_windows->newDesign();
    }
    const std::optional<QString> lastFile = m_recentFiles->lastEditedDesignFile();
    if (!lastFile.has_value())
    {
        return &m_windows->newDesign();
    }
    MainWindow* const window = m_fileOperations->open(QtStrings::toPath(*lastFile), nullptr);
    if (window == nullptr)
    {
        m_recentFiles->removeFile(*lastFile);
        return &m_windows->newDesign();
    }
    m_recentFiles->addFile(*lastFile);
    return window;
}

void ApplicationSession::reopenIfNoWindow()
{
    if (!m_openingFiles && m_windows->windowCount() == 0)
    {
        static_cast<void>(reopen());
    }
}

void ApplicationSession::installFileMenus(MainMenus& menus, MainWindow* window)
{
    // BasicFrame.addFileCreateAndOpenMenuItems(): MRUDesignFileAction and
    // ExampleDesignFileAction, children of their menus.
    auto* recent   = makeChild<RecentFilesMenu>(menus.openRecentMenu(), *m_recentFiles,
                                                *m_fileOperations, window);
    auto* examples = makeChild<ExampleDesignsMenu>(menus.openExampleMenu(),
                                                   m_context->dataPaths().examplesDirectory(),
                                                   *m_fileOperations, window);
    recent->setObjectName(QStringLiteral("recentFilesMenu"));
    examples->setObjectName(QStringLiteral("exampleDesignsMenu"));
}

void ApplicationSession::showInternalError(const Guard::Failure& failure)
{
    if (QThread::currentThread() != thread())
    {
        // SwingExceptionHandler shows its dialog on the event dispatch thread: a report from
        // another thread is reported again on the GUI thread, from its event loop.
        static_cast<void>(QMetaObject::invokeMethod(
            this, [failure] { Guard::report(failure); }, Qt::QueuedConnection));
        return;
    }
    QWidget* parent = QApplication::activeModalWidget();
    if (parent == nullptr)
    {
        // Not over the splash (StartupSplash), which goes when the dialog is painted and would
        // take it along.
        QWidget* const active = QApplication::activeWindow();
        parent                = qobject_cast<SplashWindow*>(active) == nullptr ? active : nullptr;
    }
    if (m_context->prompts().showInternalError(parent, failure) ==
        UserPrompts::InternalErrorAnswer::QUIT)
    {
        requestExit(kInternalErrorExitCode);
    }
}

void ApplicationSession::requestExit(int returnCode)
{
    if (!m_starting)
    {
        Q_EMIT exitRequested(returnCode);
    }
    else if (!m_exitWhileStarting.has_value())
    {
        m_exitWhileStarting = returnCode;
    }
}

void ApplicationSession::restoreHooks()
{
    // Before the opener and the windows go.
    if (m_preferencesOpener != nullptr)
    {
        m_context->setWindowPreferencesOpener(nullptr);
    }
    if (m_previousOpenFilesHook.has_value())
    {
        static_cast<void>(m_application->setOpenFilesHook(std::move(*m_previousOpenFilesHook)));
        m_previousOpenFilesHook.reset();
    }
    if (m_previousQuitHook.has_value())
    {
        static_cast<void>(m_application->setQuitHook(std::move(*m_previousQuitHook)));
        m_previousQuitHook.reset();
    }
    if (m_previousErrorHook.has_value())
    {
        static_cast<void>(Guard::setHook(std::move(*m_previousErrorHook)));
        m_previousErrorHook.reset();
    }
}

void ApplicationSession::showStartupProblems(MainWindow& window)
{
    const QPointer<MainWindow> guard(&window);
    showMotorDatabaseProblems(window);
    if (!guard.isNull())
    {
        showDatabaseProblems(window);
    }
}

void ApplicationSession::showMotorDatabaseProblems(MainWindow& window)
{
    const std::vector<MotorDatabaseLoader::Problem>& problems = m_context->motorDatabaseProblems();
    if (problems.empty())
    {
        return;
    }
    // QtRocket's own texts (OpenRocket reports a broken bundled database as a bug).
    QStringList lines{
        tr("Not every motor of the motor database could be loaded: a design that "
           "uses a missing motor opens without it.")};
    for (const MotorDatabaseLoader::Problem& problem : problems)
    {
        lines.append(QtStrings::fromPath(problem.file) + QStringLiteral(": ") +
                     QtStrings::fromUtf8(problem.error.message));
    }
    m_context->prompts().showMessage(&window, {.severity = UserPrompts::Severity::WARNING,
                                               .title    = tr("Motor database"),
                                               .lines    = lines});
}

void ApplicationSession::showDatabaseProblems(MainWindow& window)
{
    // The warnings of MotorDatabaseLoader.loadFile() and ComponentPresetDatabaseLoader.
    // showLoadingErrorDialog(), in one message.
    if (const std::vector<UserPrompts::DatabaseProblem>& problems = m_context->databaseProblems();
        !problems.empty())
    {
        m_context->prompts().showDatabaseProblems(&window, problems);
    }
}

}  // namespace QtRocket::Gui
