#pragma once

// The windows of the exit suites that open OpenRocket's designs (OpenDesignsExitGolden,
// open_designs_exit_tests.cpp, and the flight block's OpenDesignsFlightBlockExitGolden,
// open_designs_flight_block_exit_tests.cpp): the application's windows without its start-up, a
// design opened in them through File > Open of a New design's window, as a user opens it. Each
// suite gives them the services it needs (the environment of the designs, the questions, the
// executor of the simulations).

#include <filesystem>
#include <memory>

#include <QSize>

#include "QtRocket/gui/main/OpenRocketClipboard.h"

namespace QtRocket::Gui
{
class ConfigDialogRequests;
class DocumentFileOperations;
class GuiServices;
class MainWindow;
class RocketPanel;
class WindowManager;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

class ScriptedUserPrompts;

/// Delivers the posted events until the windows, their layouts and their figures are done.
void settleWindows();

/// The size of the contents of @p panel's figure holder (RocketPanel::figureHolder()), where the
/// 3D view shows (go3D: the 3D view at the holder's contents rectangle).
[[nodiscard]] QSize figureSizeOf(const RocketPanel& panel);

/// Sizes @p window as a user does, so that the figure holder of its design view @p panel is
/// @p size: the window resized by the difference (twice the height's, of which the window's split
/// pane gives the design view half, MainWindow::kResizeWeight), then the split pane's divider
/// moved by what remains of the height, at most three times; whether the holder has the size then.
/// (OpenDesigns3DExitGolden sizes its windows to the pins' 800 x 400, DesignView3DExitGolden to the
/// 3D view's size of OpenRocket's reference.)
[[nodiscard]] bool sizeFigureHolder(MainWindow& window, const RocketPanel& panel, QSize size);

/// The windows of the application without its start-up (the start is tested in tests/gui/app/):
/// a WindowManager over @p services (the last window's close exits), with a clipboard of its own,
/// ConfigDialogRequests and DocumentFileOperations, as ApplicationSession connects them.
class OpenDesignWindows
{
public:
    /// The windows of @p services, which must outlive them.
    explicit OpenDesignWindows(const GuiServices& services);
    /// The file operations and the dialog requests go first, then the windows (with their
    /// documents and dialogs); the deletions they posted are delivered.
    ~OpenDesignWindows();
    OpenDesignWindows(const OpenDesignWindows&)            = delete;
    OpenDesignWindows& operator=(const OpenDesignWindows&) = delete;
    OpenDesignWindows(OpenDesignWindows&&)                 = delete;
    OpenDesignWindows& operator=(OpenDesignWindows&&)      = delete;

    /// Opens @p file through File > Open of a New design's window, the file chooser answered by
    /// @p prompts (the services' scripted questions: answerOpenFiles()), and returns the window it
    /// opened in, which took the New design's place (settled); null, with a test failure, when
    /// none did or its design has another file.
    [[nodiscard]] MainWindow* openThroughFileOpen(const std::filesystem::path& file,
                                                  ScriptedUserPrompts&         prompts);

    /// Opens @p file through File > Import > RockSim of a New design's window, as
    /// openThroughFileOpen() opens one through File > Open (BasicFrame.importRockSimAction() is
    /// its openAction() with the RockSim designs' filter chosen: the same file chooser, answered
    /// the same way, and the same replacement of the New design); the exit suite of the RockSim
    /// import, RockSimImportExitGolden (rocksim_import_exit_tests.cpp), opens its files so.
    [[nodiscard]] MainWindow* openThroughFileImport(const std::filesystem::path& file,
                                                    ScriptedUserPrompts&         prompts);

    [[nodiscard]] WindowManager& windows() const noexcept { return *m_windows; }

private:
    OpenRocketClipboard                     m_clipboard;
    std::unique_ptr<WindowManager>          m_windows;
    std::unique_ptr<ConfigDialogRequests>   m_requests;
    std::unique_ptr<DocumentFileOperations> m_fileOperations;
};

}  // namespace QtRocket::Gui::Test
