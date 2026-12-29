#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QObject>
#include <QPersistentModelIndex>
#include <QSize>

#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/util/GuiServices.h"

class QEvent;
class QModelIndex;
class QPushButton;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class LandingDispersionAnalysisCache;
class MonteCarloReportTableModel;
class MonteCarloTableView;

/// OpenRocket's question "Monte Carlo report simulations" (swing
/// gui/dialogs/MonteCarloReportOptionsPanel.java, shown by its showDialog() through
/// JOptionPane.showConfirmDialog()): which simulations the printed Monte Carlo report holds. The
/// table of the design's simulations (MonteCarloReportTableModel, objectName "table") over
/// "Configure..." (configureButton), which is enabled exactly while a row is selected, and OK (the
/// initial option) and Cancel.
///
/// A click of the left button anywhere in an "Include" cell ticks or unticks its row and selects
/// it (Java's check box editor fills its cell), a double click ticks and unticks it, and Space
/// ticks or unticks the current cell. A press released in another cell selects its row alone.
///
/// "Configure..." opens the Monte Carlo setup dialog of the selected row's simulation, and so does
/// ticking a simulation without landing-dispersion settings. Once it is closed, a simulation that
/// has settings for the first time is ticked. The setup dialog stores its settings when they
/// differ from what it opened with, or when the analysis runs: closed without a change it stores
/// nothing, and a simulation without settings is still "Not configured" and unticked, as in
/// OpenRocket. A row the user had unticked stays unticked, however it is configured.
///
/// Deviations from OpenRocket:
/// - The setup dialog opens in the next turn of the event loop, never inside the model's setData()
///   or a mouse event, and SimulationDialogs::showLandingDispersion() returns at once where Java's
///   setVisible(true) waits. What Java does after it (configurationChanged()) follows when the
///   setup dialog ends the pause of the window's flight estimate, which is when Java's call
///   returns: the setup dialog closed without results, or the results dialog it opened closed.
///   Until then another request is ignored.
/// - After the table was refreshed the row stays selected and "Configure..." enabled (Java's
///   fireTableDataChanged() clears the selection); a Ctrl+click in a selected row's Include cell
///   leaves the row selected.
/// - A click in the Include cell of a row that shows in part does not scroll the row into view at
///   the press, as a JTable does: one on the box never does, and after one beside the box Qt's view
///   does so when the time for a double click is over.
/// - The dialog can be resized (a JOptionPane cannot): the table grows with it, and its column
///   "Simulation" takes the width; the column "Include" keeps its 55 pixels. OptionDialog's
///   deviations.
class MonteCarloReportOptionsDialog final : public OptionDialog
{
    Q_OBJECT

public:
    /// The panel's preferred size (setPreferredSize()).
    static constexpr QSize kPanelSize{700, 240};
    /// The margin round the panel (createEmptyBorder()) and the gap above the button.
    static constexpr int kMargin = 4;
    /// The width of the column "Include" (its setMaxWidth()).
    static constexpr int kIncludeColumnWidth = 55;
    /// The preferred widths of the others (setPreferredWidth(), and a TableColumn's own 75).
    static constexpr int kSimulationColumnWidth    = 75;
    static constexpr int kConfigurationColumnWidth = 145;
    static constexpr int kRunsColumnWidth          = 60;
    static constexpr int kStatusColumnWidth        = 90;
    /// What each of those four has more when the dialog opens: a JTable shares equally what the
    /// preferred widths leave of the panel's.
    static constexpr int kColumnShare =
        (kPanelSize.width() - (2 * kMargin) - kIncludeColumnWidth - kSimulationColumnWidth -
         kConfigurationColumnWidth - kRunsColumnWidth - kStatusColumnWidth) /
        4;

    /// What the question is about; everything named here outlives the dialog.
    struct Request
    {
        /// The design, whose simulations are offered in their order.
        OpenRocketDocument* document{nullptr};
        /// The design's window: the parent of the setup dialogs (Java's getOwner()).
        QWidget* window{nullptr};
        /// The window's results (MainWindow::landingDispersionCache()): the column "Result status".
        LandingDispersionAnalysisCache* cache{nullptr};
        /// Pauses (true) and resumes (false) the window's flight estimate, for the setup dialogs
        /// (MainWindow::pauseBackgroundRuns()); may be empty.
        std::function<void(bool paused)> pauseBackgroundRuns;
    };

    /// The question, not shown yet. @p request names a document, a window and a cache (else a
    /// BugError). What @p services refer to outlives the dialog.
    MonteCarloReportOptionsDialog(const GuiServices& services, Request request,
                                  QWidget* parent = nullptr);
    ~MonteCarloReportOptionsDialog() override;
    MonteCarloReportOptionsDialog(const MonteCarloReportOptionsDialog&)            = delete;
    MonteCarloReportOptionsDialog& operator=(const MonteCarloReportOptionsDialog&) = delete;
    MonteCarloReportOptionsDialog(MonteCarloReportOptionsDialog&&)                 = delete;
    MonteCarloReportOptionsDialog& operator=(MonteCarloReportOptionsDialog&&)      = delete;

    /// Asks over @p parent (Java's showDialog() with getSelectedSimulations()): the simulations
    /// ticked that have settings, in the document's order, when the user pressed OK. That list may
    /// be empty: the caller then says that at least one configured simulation must be selected.
    /// Nullopt for Cancel, Escape, the close button and a parent destroyed meanwhile. The settings
    /// the user changed on the way are stored in the simulations either way.
    [[nodiscard]] static std::optional<std::vector<std::shared_ptr<Simulation>>> ask(
        QWidget* parent, const GuiServices& services, const Request& request);

    [[nodiscard]] MonteCarloReportTableModel& model() const noexcept { return *m_model; }
    [[nodiscard]] MonteCarloTableView&        table() const noexcept { return *m_table; }
    [[nodiscard]] QPushButton& configureButton() const noexcept { return *m_configure; }
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_ok; }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancel; }
    /// Whether the dialog was closed with OK.
    [[nodiscard]] bool isOk() const noexcept;

protected:
    /// The table's clicks on the Include cells.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /// The table with its columns and its signals.
    void makeTable(QWidget& panel);
    /// updateConfigureButton().
    void updateConfigureButton();
    /// The left button went down on @p index.
    void press(const QModelIndex& index);
    /// The left button went up on @p index: toggles the Include cell it went down on when that is
    /// the same. Whether it went down on one: the view must not see its release.
    bool release(const QModelIndex& index);

    /// Opens the setup dialog of the row @p row's simulation in the next turn of the event loop,
    /// unless one is asked for already.
    void requestConfiguration(int row);
    /// Opens the setup dialog of @p simulation (Java's configureSimulation()).
    void configure(const std::shared_ptr<Simulation>& simulation);
    /// What the setup dialog of @p simulation is given to pause the window's estimate with: the
    /// request's own pause, and at false, when the setup dialog (or the results dialog it opened)
    /// is closed, then configured(), also when that pause throws. Outlives the question.
    [[nodiscard]] std::function<void(bool paused)> setupPauseOf(
        const std::shared_ptr<Simulation>& simulation);
    /// The setup dialog of @p simulation was closed.
    void configured(const Simulation& simulation);

    GuiServices                 m_services;
    Request                     m_request;
    MonteCarloReportTableModel* m_model;
    MonteCarloTableView*        m_table{nullptr};
    QPushButton*                m_configure{nullptr};
    QPushButton*                m_ok;
    QPushButton*                m_cancel;
    /// The Include cell the left button is held on.
    QPersistentModelIndex m_pressed;
    /// Whether a setup dialog is asked for or open.
    bool m_configuring{false};
};

}  // namespace QtRocket::Gui
