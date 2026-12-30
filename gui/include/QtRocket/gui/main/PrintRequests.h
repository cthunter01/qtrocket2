#pragma once

#include <functional>

#include <QObject>

#include "QtRocket/gui/main/PrintDesignInfo.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"

namespace QtRocket::Gui
{

class MainWindow;
class WindowManager;

/// Answers File > Print design info... in the design windows of one WindowManager: those open when
/// it is made and every one opened later (WindowManager::windowOpened()), as the File menu's
/// exports are answered by RockSimExportRequests and SvgExportRequests and the Tools menu's items
/// by their request files. The application makes one (app/ApplicationSession), which owns it; it
/// keeps nothing between two requests. In each window it enables the item (MainMenus::
/// printAction(), which MainMenus makes disabled, with its key) and answers it (MainWindow::
/// printRequested(): BasicFrame.printAction(), swing gui/main/BasicFrame.java:2359-2362) with
/// PrintDesignInfo::show(): the Print design info dialog of that window's design with the rotation
/// of its design view's figure, "Preview & Print" and "Save as PDF". The dialog opens one turn of
/// the event loop later, once the menu that held the item has closed: it is modal. A window closed
/// before that turn opens none (MainWindow::isClosed()), nor does one that went, nor a request
/// whose turn comes while a dialog modal to the application is open (the keys pressed twice before
/// the first dialog was there).
///
/// The paper of print settings that are not stored is decided at each request
/// (PrintSettingsPreferences::defaultPaperSize() of the environment asked for then), never when
/// the application starts: that reads environment variables and a file. Java decides it once, at
/// its first use (PaperSize.getDefault()).
///
/// Without it File > Print design info stays disabled and its request goes unanswered: the windows
/// of the tests of the parts.
class PrintRequests final : public QObject
{
    Q_OBJECT

public:
    /// Gives what the default paper is decided from.
    using PaperEnvironmentSource = std::function<PrintSettingsPreferences::PaperEnvironment()>;

    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it), with the default paper of this process
    /// (PrintSettingsPreferences::processEnvironment()).
    explicit PrintRequests(WindowManager& windows, QObject* parent = nullptr);

    /// The same with the default paper of @p paperEnvironment (not empty: a BugError), called once
    /// for each request and at no other time, and with @p planObserver for the plan of each output
    /// (PrintDesignInfo::PlanObserver; may be empty): for the tests, which read nothing of the
    /// machine.
    PrintRequests(WindowManager& windows, PaperEnvironmentSource paperEnvironment,
                  PrintDesignInfo::PlanObserver planObserver = {}, QObject* parent = nullptr);

private:
    /// Connects @p window: enables its item and answers its request.
    void connectWindow(MainWindow& window);
    /// PrintDesignInfo::show() of @p window with its services, one turn of the event loop later;
    /// nothing when @p window went meanwhile, or was closed.
    void showLater(MainWindow& window) const;

    PaperEnvironmentSource        m_paperEnvironment;
    PrintDesignInfo::PlanObserver m_planObserver;
};

}  // namespace QtRocket::Gui
