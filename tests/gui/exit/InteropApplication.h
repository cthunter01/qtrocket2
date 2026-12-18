#pragma once

// The application of an interop writer of Milestone 7 (tests/gui/exit/analysis_interop_tests.cpp;
// plan section 14.6, "Interop"; tools/openrocket-goldens/README.md, "Interop check"): QtRocket
// started as main() starts it (an ApplicationSession over a preferences file of the test's own),
// so that the Tools items are served by the session's request files, the tab's Edit opens the
// application's settings dialog and its Run button runs on the application's own executor, and
// worked on only through the GUI: File > Open of an example, the tab's buttons, the dialogs, File >
// Save as. As FlightDataInteropSave's application (flight_data_interop_tests.cpp), with the
// extensions' reports discarded (SimulationExtensionOutput::quiet()) and the run dialog the
// script's to choose (answerRunSimulations() for a question the writer cancels,
// answerRunSimulationsWith() with InteropRunDialog for a run).

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ForwardingUserPrompts.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "ScriptedUserPrompts.h"

class QAbstractButton;
class QDialog;
class QWidget;

namespace QtRocket
{
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class ApplicationSession;
class IconButton;
class MainWindow;
class SimulationPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The questions of an InteropApplication: the test's script (ScriptedUserPrompts: the file of
/// File > Open, the design information of Save as, the run dialog, a test failure for every other
/// question), but for the file chooser of Save as, which these answer with the file saveAs() names
/// and the storage option the chooser offers, noting what it offered.
class InteropPrompts final : public ForwardingUserPrompts
{
public:
    /// The prompts over the test's script @p script, which outlives them.
    explicit InteropPrompts(UserPrompts& script) : ForwardingUserPrompts(script) { }

    /// The file the next Save as saves to.
    void setSaveAs(std::filesystem::path file) { m_saveAs = std::move(file); }

    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(QWidget* /*parent*/,
                                                            const SaveFileRequest& request) override
    {
        m_offeredStorage.push_back(request.saveSimulationData);
        return SaveFileAnswer{.file               = m_saveAs,
                              .directory          = m_saveAs.parent_path(),
                              .saveSimulationData = request.saveSimulationData};
    }

    /// The storage option each file chooser of Save as offered (nullopt: none), in order.
    [[nodiscard]] const std::vector<std::optional<bool>>& offeredStorage() const noexcept
    {
        return m_offeredStorage;
    }

private:
    std::filesystem::path            m_saveAs;
    std::vector<std::optional<bool>> m_offeredStorage;
};

/// The run dialog of an InteropApplication's windows, for the script's answerRunSimulationsWith():
/// the application's own (SimulationRunDialog::run(), on the application's executor; its failure
/// messages go through @p prompts, the script), with a safety net only a defect reaches: after
/// kRunSafetyNet the open run dialogs are cancelled, and the run's answer is then a cancel.
class InteropRunDialog
{
public:
    /// How long a run may take before the safety net cancels it (a run of the short flights the
    /// GUI tests may fly takes well under a second, under the sanitizers a few).
    static constexpr int kRunSafetyNetMilliseconds = 300000;

    explicit InteropRunDialog(UserPrompts& prompts) noexcept : m_prompts(&prompts) { }

    UserPrompts::RunSimulationsAnswer operator()(
        QWidget* parent, const UserPrompts::RunSimulationsRequest& request) const;

private:
    UserPrompts* m_prompts;
};

/// QtRocket started for an interop writer (see the top of the file); its windows, documents and
/// services go with it, then what they gave to deleteLater().
class InteropApplication
{
public:
    /// Starts the application: an ApplicationSession over the preferences file QtRocket.ini of
    /// @p directory (the defaults, but the design view's estimate off: no window runs a simulation
    /// on its own), DataPaths::forApplication(), the questions of InteropPrompts over script(), the
    /// extensions' output SimulationExtensionOutput::quiet(), the application's own executor of
    /// simulations (PollingSimulationExecutor, on its threads); its last window keeps it running.
    explicit InteropApplication(const std::filesystem::path& directory);
    ~InteropApplication();

    InteropApplication(const InteropApplication&)            = delete;
    InteropApplication& operator=(const InteropApplication&) = delete;
    InteropApplication(InteropApplication&&)                 = delete;
    InteropApplication& operator=(InteropApplication&&)      = delete;

    /// The test's script, which every question but Save as's file chooser goes to.
    [[nodiscard]] ScriptedUserPrompts& script() noexcept { return m_script; }
    /// The questions the application asks.
    [[nodiscard]] const InteropPrompts& prompts() const noexcept { return *m_prompts; }
    [[nodiscard]] ApplicationSession&   session() const noexcept { return *m_session; }

    /// File > Open of @p file from the window the application started with, the file chooser
    /// answered with it by the script: the window of the design (the start's New design replaced),
    /// or null with what went wrong in @p problem.
    [[nodiscard]] MainWindow* openThroughTheMenu(const std::filesystem::path& file,
                                                 std::string&                 problem);

    /// File > Save as of @p window to @p file: the design information left as it is by the script,
    /// the file chooser answered with @p file and the storage option it offers (InteropPrompts).
    /// What went wrong, or "".
    [[nodiscard]] std::string saveAs(const MainWindow& window, const std::filesystem::path& file);

    /// Waits in the event loop until the application's executor polls no more (no job is left),
    /// at most a safety net of 30 s; whether it does not.
    [[nodiscard]] bool waitUntilTheExecutorIsIdle() const;

private:
    ScriptedUserPrompts                 m_script;
    InteropPrompts*                     m_prompts{nullptr};
    std::unique_ptr<ApplicationSession> m_session;
};

/// A click on @p button, named @p name, of @p dialog, a modal dialog a NextModalDialog's action
/// answers, which the click must close; what went wrong, or "". A dialog the click leaves open is
/// closed with reject(), so that its event loop ends and the test goes on to fail.
[[nodiscard]] std::string closeWithClick(QDialog& dialog, QAbstractButton& button,
                                         std::string_view name);

/// The Flight simulations tab of @p window shown with a click on its tab, the row of
/// @p simulation selected with a click in its name column, then a click on @p button of the tab
/// (Edit, Run), named @p name; what went wrong, or "". A click that opens a modal dialog returns
/// when the dialog has closed.
[[nodiscard]] std::string clickForSimulation(const MainWindow&                  window,
                                             const std::shared_ptr<Simulation>& simulation,
                                             IconButton* (SimulationPanel::*button)() const,
                                             std::string_view name);

}  // namespace QtRocket::Gui::Test
