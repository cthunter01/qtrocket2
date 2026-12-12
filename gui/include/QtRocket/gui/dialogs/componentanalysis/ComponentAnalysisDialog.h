#pragma once

#include <optional>

#include <QDialog>
#include <QObject>
#include <QPointer>

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
#include "QtRocket/gui/util/GuiServices.h"

class QCloseEvent;
class QHBoxLayout;
class QPushButton;
class QTabWidget;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class RocketPanel;

/// The component analysis dialog (OpenRocket's ComponentAnalysisDialog, swing
/// gui/dialogs/componentanalysis/; Tools > Component analysis): the analysis of one design
/// window's design, titled "Component analysis", modeless, with the tabs "General"
/// (ComponentAnalysisGeneralPanel) and "Plot / Export" ("tabbedPane"), and at the bottom right
/// "Close" ("closeButton") and the Plot / Export tab's OK button (Plot or Export), which shows
/// only while that tab is selected (showOkButton()). Escape, Close and the window's close button
/// close it; no button is the default (Enter clicks nothing).
///
/// Made for a design window (Java's showDialog(document, rocketPanel), the window the dialog
/// belongs to: the parent given, normally the window, so that the dialog stays over it and its
/// plot blocks it), with the design's document and design view (whose selection the tables'
/// rows select and whose CP conditions the General tab sets) and the services, all of which must
/// outlive it; the settings to start from are those a dialog of the same design kept when it
/// closed (Java's static retainedSettings of retainedDocument; app/ApplicationSession's
/// main/ComponentAnalysisRequests keeps them, decision O-M7-7: no process-wide state), or none
/// for a design without (Java's null: the defaults). The dialog is shown by its maker (show()).
///
/// The Plot / Export tab (ComponentAnalysisPlotExportPanel over the General tab's parameters,
/// calculator and rocket) gives the dialog its OK button ("Plot" or "Export"), and starts from the
/// sweep ranges given (ComponentAnalysisPlotExportPanel::Ranges: Java's static CADomainDataType
/// values, which the session keeps across designs: ranges()).
///
/// Closing it (done(), whatever closes it, before finished() is emitted: Java's windowClosed; a
/// hidden dialog's close() too, which emits nothing) ends it for good: the General tab stops
/// (ComponentAnalysisGeneralPanel::stop(): its listeners go, the design view keeps its CP
/// conditions), settings() keeps what the next dialog of the design starts from (Java's
/// DialogSettings: the outer tab, the General tab's settings, the Plot / Export tab's) and
/// ranges() the sweep ranges; unless setRetainSettingsOnClose(false) said otherwise (Java's
/// hideDialog(): the window of the dialog closes), the Plot / Export tab stores its export's CSV
/// options and ticks in the preferences then (Java's getSettings() of the windowClosed listener).
/// Its maker decides whether to keep the settings (Java's hideDialog() keeps none) and deletes the
/// dialog (DISPOSE_ON_CLOSE: deleteLater() on finished()).
///
/// Deviations from OpenRocket:
/// - The dialog is a child of the window it was made for (Java: owned by it, the same), and the
///   application's one dialog is held by main/ComponentAnalysisRequests, not by statics.
/// - Its first size is Qt's size hint of its contents (Java: pack()), placed by Qt over its
///   parent (Java: setLocationByPlatform(), then GUIUtil's setLocationRelativeTo(owner)).
class ComponentAnalysisDialog final : public QDialog
{
    Q_OBJECT

public:
    /// What the dialog keeps for the next dialog of the same design (Java's DialogSettings).
    struct Settings
    {
        /// The selected tab (0 General, 1 Plot / Export).
        int selectedTab{0};
        /// The General tab's.
        ComponentAnalysisGeneralPanel::Settings general;
        /// The Plot / Export tab's.
        ComponentAnalysisPlotExportPanel::Settings plotExport;

        [[nodiscard]] bool operator==(const Settings& other) const = default;
    };

    /// The dialog of @p document's analysis, @p rocketPanel its design view (of the same
    /// document), started from @p initialSettings (nullopt: the defaults), a child of @p parent
    /// (the design window). Not shown yet.
    /// @throws BugError when @p rocketPanel shows another document
    ComponentAnalysisDialog(OpenRocketDocument& document, RocketPanel& rocketPanel,
                            const GuiServices&             services,
                            const std::optional<Settings>& initialSettings, QWidget* parent);
    /// The same, the Plot / Export tab's sweep ranges @p ranges (those the session kept; the
    /// constructor above takes the default ranges).
    /// @throws BugError when @p rocketPanel shows another document
    ComponentAnalysisDialog(OpenRocketDocument& document, RocketPanel& rocketPanel,
                            const GuiServices&                              services,
                            const std::optional<Settings>&                  initialSettings,
                            const ComponentAnalysisPlotExportPanel::Ranges& ranges,
                            QWidget*                                        parent);
    ~ComponentAnalysisDialog() override;
    ComponentAnalysisDialog(const ComponentAnalysisDialog&)            = delete;
    ComponentAnalysisDialog& operator=(const ComponentAnalysisDialog&) = delete;
    ComponentAnalysisDialog(ComponentAnalysisDialog&&)                 = delete;
    ComponentAnalysisDialog& operator=(ComponentAnalysisDialog&&)      = delete;

    /// The design analysed.
    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    /// The design view the dialog was made for; null once it is gone.
    [[nodiscard]] RocketPanel*       rocketPanel() const noexcept { return m_rocketPanel.data(); }
    [[nodiscard]] const GuiServices& services() const noexcept { return m_services; }

    /// The outer tabs ("tabbedPane").
    [[nodiscard]] QTabWidget& tabs() const noexcept { return *m_tabs; }
    /// The General tab.
    [[nodiscard]] ComponentAnalysisGeneralPanel& generalPanel() const noexcept
    {
        return *m_general;
    }
    /// The Plot / Export tab's page.
    [[nodiscard]] QWidget& plotExportTab() const noexcept { return *m_plotExport; }
    /// The Plot / Export tab.
    [[nodiscard]] ComponentAnalysisPlotExportPanel& plotExportPanel() const noexcept
    {
        return *m_plotExport;
    }
    /// "Close".
    [[nodiscard]] QPushButton& closeButton() const noexcept { return *m_closeButton; }
    /// The Plot / Export tab's OK button; null while that tab has none.
    [[nodiscard]] QPushButton* okButton() const noexcept { return m_okButton; }

    /// Shows the OK button when @p visible (Java's showOkButton()): while the Plot / Export tab is
    /// selected. Nothing without one.
    void showOkButton(bool visible);

    /// The settings to keep: those of the close once the dialog closed, else those now.
    [[nodiscard]] Settings settings() const;

    /// The sweep ranges to keep (for a dialog of any design): those of the close once the dialog
    /// closed, else those now.
    [[nodiscard]] ComponentAnalysisPlotExportPanel::Ranges ranges() const;

    /// Whether closing the dialog stores the Plot / Export tab's export options in the preferences
    /// (Java's retainSettingsOnClose: true, until hideDialog() sets it false before it disposes
    /// the dialog of a window that closes).
    void setRetainSettingsOnClose(bool retain) noexcept { m_retainSettingsOnClose = retain; }
    [[nodiscard]] bool retainsSettingsOnClose() const noexcept { return m_retainSettingsOnClose; }

    /// Whether the dialog was closed (done()).
    [[nodiscard]] bool isClosed() const noexcept { return m_closed; }

    /// Closes the dialog (QDialog::done()), ending it first (see the class comment).
    void done(int result) override;

protected:
    /// Ends a dialog that is closed while it is hidden too (QDialog's close of a shown dialog is
    /// done()).
    void closeEvent(QCloseEvent* event) override;

private:
    /// Ends the dialog: the General tab stops and the settings are kept. Nothing the second time.
    void end();
    /// Builds the Plot / Export tab over the General tab, from @p initialSettings and @p ranges.
    [[nodiscard]] ComponentAnalysisPlotExportPanel* makePlotExportTab(
        const std::optional<Settings>&                  initialSettings,
        const ComponentAnalysisPlotExportPanel::Ranges& ranges);
    /// The settings now.
    [[nodiscard]] Settings captureSettings() const;

    OpenRocketDocument*                                     m_document;
    QPointer<RocketPanel>                                   m_rocketPanel;
    GuiServices                                             m_services;
    QTabWidget*                                             m_tabs;
    ComponentAnalysisGeneralPanel*                          m_general{nullptr};
    ComponentAnalysisPlotExportPanel*                       m_plotExport{nullptr};
    QHBoxLayout*                                            m_buttons{nullptr};
    QPushButton*                                            m_closeButton{nullptr};
    QPushButton*                                            m_okButton{nullptr};
    std::optional<Settings>                                 m_closedSettings;
    std::optional<ComponentAnalysisPlotExportPanel::Ranges> m_closedRanges;
    bool                                                    m_closed{false};
    bool                                                    m_retainSettingsOnClose{true};
};

}  // namespace QtRocket::Gui
