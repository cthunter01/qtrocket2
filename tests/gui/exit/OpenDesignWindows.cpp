#include "OpenDesignWindows.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QList>
#include <QPointer>
#include <QSize>
#include <QSplitter>
#include <QStackedWidget>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/ConfigDialogRequests.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/BugError.h"
#include "ScriptedUserPrompts.h"

namespace QtRocket::Gui::Test
{

void settleWindows()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

QSize figureSizeOf(const RocketPanel& panel)
{
    return panel.figureHolder().contentsRect().size();
}

bool sizeFigureHolder(MainWindow& window, const RocketPanel& panel, QSize size)
{
    constexpr int kRounds = 3;
    for (int round = 0; round < kRounds && figureSizeOf(panel) != size; ++round)
    {
        const QSize missing = size - figureSizeOf(panel);
        window.resize(window.width() + missing.width(),
                      window.height() + (2 * std::max(missing.height(), 0)));
        settleWindows();
        QSplitter* const splitter = window.splitter();
        QTROCKET_ASSERT(splitter != nullptr && splitter->count() == 2);
        const int  height = size.height() - figureSizeOf(panel).height();
        QList<int> sizes  = splitter->sizes();
        sizes[0] -= height;
        sizes[1] += height;
        splitter->setSizes(sizes);
        settleWindows();
    }
    return figureSizeOf(panel) == size;
}

OpenDesignWindows::OpenDesignWindows(const GuiServices& services)
  : m_windows(std::make_unique<WindowManager>(services, m_clipboard,
                                              WindowManager::LastWindowBehaviour::EXIT)),
    m_requests(std::make_unique<ConfigDialogRequests>(*m_windows)),
    m_fileOperations(std::make_unique<DocumentFileOperations>(*m_windows, services))
{
}

OpenDesignWindows::~OpenDesignWindows()
{
    m_fileOperations = nullptr;
    m_requests       = nullptr;
    m_windows        = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

namespace
{

/// The item of the File menu a design is opened through.
enum class FileItem
{
    OPEN,            ///< File > Open
    IMPORT_ROCKSIM,  ///< File > Import > RockSim (.rkt)
};

/// The name of @p item, for a failure's text.
[[nodiscard]] std::string_view itemName(FileItem item) noexcept
{
    return item == FileItem::OPEN ? "File > Open" : "File > Import > RockSim";
}

/// The item @p item of @p menus.
[[nodiscard]] QAction& itemOf(const MainMenus& menus, FileItem item)
{
    QAction* const action =
        item == FileItem::OPEN ? menus.openAction() : menus.importRockSimAction();
    QTROCKET_ASSERT(action != nullptr);
    return *action;
}

/// Opens @p file through @p item of a New design's window of @p windows, the file chooser
/// answered by @p prompts, and returns the window it opened in, which took the New design's place
/// (settled); null, with a test failure, when none did or its design has another file.
[[nodiscard]] MainWindow* openThroughItem(WindowManager& windows, FileItem item,
                                          const std::filesystem::path& file,
                                          ScriptedUserPrompts&         prompts)
{
    const QPointer<MainWindow> start = &windows.newDesign();
    settleWindows();
    const MainWindow* const newDesign = start.data();
    QTROCKET_ASSERT(newDesign != nullptr);
    prompts.answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});
    itemOf(newDesign->menus(), item).trigger();
    settleWindows();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // The design took the place of the New design, whose window is gone.
    if (windows.windowCount() != 1U || !start.isNull())
    {
        ADD_FAILURE() << windows.windowCount() << " windows after " << itemName(item)
                      << ", the New design's closed: " << start.isNull();
        return nullptr;
    }
    MainWindow* const                          window = windows.windows().front();
    const std::optional<std::filesystem::path> opened = window->document().getFile();
    std::error_code                            error;
    if (!opened.has_value() || !std::filesystem::equivalent(*opened, file, error))
    {
        ADD_FAILURE() << "the window's design has another file";
        return nullptr;
    }
    return window;
}

}  // namespace

MainWindow* OpenDesignWindows::openThroughFileOpen(const std::filesystem::path& file,
                                                   ScriptedUserPrompts&         prompts)
{
    return openThroughItem(*m_windows, FileItem::OPEN, file, prompts);
}

MainWindow* OpenDesignWindows::openThroughFileImport(const std::filesystem::path& file,
                                                     ScriptedUserPrompts&         prompts)
{
    return openThroughItem(*m_windows, FileItem::IMPORT_ROCKSIM, file, prompts);
}

}  // namespace QtRocket::Gui::Test
