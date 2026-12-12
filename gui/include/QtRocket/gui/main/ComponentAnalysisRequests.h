#pragma once

#include <optional>

#include <QObject>
#include <QPointer>

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class MainWindow;
class WindowManager;

/// Answers Tools > Component analysis (MainWindow::componentAnalysisRequested()) of the design
/// windows of one WindowManager: those open when it is made and every one opened later
/// (WindowManager::windowOpened()), as ConfigDialogRequests answers the configuration dialog's
/// requests, and enables the item in each of them (MainMenus makes it disabled). The application
/// makes one (app/ApplicationSession), which owns it: it is where the application's one component
/// analysis dialog lives, with what that dialog keeps for the next one (OpenRocket's
/// ComponentAnalysisDialog statics singletonDialog, retainedDocument and retainedSettings, and
/// CADomainDataType's static ranges; decision O-M7-7: no process-wide state).
///
/// - A request (BasicFrame.java:818-829's item: ComponentAnalysisDialog.showDialog(document,
///   rocketpanel), a modeless dialog) closes the dialog open now, whichever window it is of, as
///   showDialog() disposes it (it keeps its settings: dialogClosed()), then shows a new one for
///   the design of the window that asks (showDialog()): a ComponentAnalysisDialog of the window's
///   document and design view (MainWindow::componentRocketPanel(); a window without one is not
///   answered), a child of the window, so that it stays over the window and its plot dialog,
///   window-modal, keeps the window waiting (Java: owned by the window, its plot DOCUMENT_MODAL).
///   It starts from the settings kept for that design (retainedSettings(), when
///   retainedDocument() is the window's document: Java's `document == retainedDocument ?
///   retainedSettings : null`), read before the dialog open now is closed, as Java's new dialog
///   reads them before the dialog it replaces keeps its own (so that the dialog of another design
///   that this request closes does not take the place of the settings kept for this one), and
///   from the sweep ranges kept for every design (ranges(): those of the dialog it replaces,
///   when there is one).
/// - The dialog closed (its Close, Escape, its window button, or a request's close): the dialog
///   ends (ComponentAnalysisDialog::done()) and is deleted later, and its sweep ranges are kept
///   for the next dialog of any design (Java's statics are written as the user edits them, also
///   by a dialog that keeps no settings); unless it keeps no settings (setRetainSettingsOnClose(
///   false): its window closed), its settings are kept for the next dialog of its design, in
///   place of any other design's (Java's windowClosed listener; the dialog itself stores its
///   export's options in the preferences then).
/// - A window closed (MainWindow::closed(): BasicFrame.closeAction()'s
///   ComponentAnalysisDialog.hideDialog()): the dialog of that window closes keeping no settings,
///   and the settings kept for the window's design are forgotten. OpenRocket bug 133:
///   BasicFrame.java:2339 calls hideDialog() whichever window closes, so that closing one design
///   window closed the component analysis dialog of another window's design and forgot the
///   settings kept for another design; here only the closing window's own dialog and settings go.
///   A window destroyed without being closed (its WindowManager going) forgets them too (its
///   dialog, its child, goes with it).
/// - Destroyed (before the windows: ApplicationSession declares it after them), it closes the
///   dialog keeping no settings, as the windows' close would (BasicFrame's quit closes every
///   window), so that the dialog stops listening to the design before the windows go.
///
/// Deviations from OpenRocket:
/// - One dialog, whatever the requests. Java's dispose() posts the disposed dialog's
///   WINDOW_CLOSED event, so that its windowClosed listener runs after showDialog() made the new
///   dialog: the new dialog starts from the settings kept before (not from those of the dialog it
///   replaces, which are kept only then), and the listener sets singletonDialog to null, so that
///   OpenRocket loses track of the new dialog: the next request leaves it open beside the next
///   one, and a window's close (hideDialog()) no longer closes it (an OpenRocket bug found while
///   porting, unnumbered; tools/openrocket-probes/component-analysis-requests prints the
///   sequence). Here the dialog a request replaces is closed first, keeping its settings; the new
///   one starts from the settings kept before for its design, as in OpenRocket, except when it is
///   of the same design as the dialog it replaces: it then starts from that dialog's settings.
/// - OpenRocket bug 133 (above).
class ComponentAnalysisRequests final : public QObject
{
    Q_OBJECT

public:
    /// Answers the requests of the windows of @p windows, those open now and those to come (the
    /// manager may go first: its windows go with it).
    explicit ComponentAnalysisRequests(WindowManager& windows, QObject* parent = nullptr);
    /// Closes the dialog, keeping no settings (see the class comment).
    ~ComponentAnalysisRequests() override;
    ComponentAnalysisRequests(const ComponentAnalysisRequests&)            = delete;
    ComponentAnalysisRequests& operator=(const ComponentAnalysisRequests&) = delete;
    ComponentAnalysisRequests(ComponentAnalysisRequests&&)                 = delete;
    ComponentAnalysisRequests& operator=(ComponentAnalysisRequests&&)      = delete;

    /// The request of @p window (the item's answer, Java's showDialog()): reads the settings kept
    /// for @p window's design, closes the dialog open now, then shows the dialog of @p window's
    /// design over it, which it returns (see the class comment); null for a window without a
    /// design view (MainWindow::componentRocketPanel()), which is not answered.
    ComponentAnalysisDialog* showDialog(MainWindow& window);

    /// The dialog open now, or null (Java's singletonDialog).
    [[nodiscard]] ComponentAnalysisDialog* dialog() const noexcept { return m_dialog.data(); }

    /// The design whose settings are kept (Java's retainedDocument), or null: the document of the
    /// dialog that closed last keeping its settings, as long as its window is open. Only compared,
    /// never dereferenced.
    [[nodiscard]] const OpenRocketDocument* retainedDocument() const noexcept
    {
        return m_retainedDocument;
    }
    /// The settings kept for retainedDocument()'s next dialog (Java's retainedSettings), or
    /// nullopt.
    [[nodiscard]] const std::optional<ComponentAnalysisDialog::Settings>& retainedSettings()
        const noexcept
    {
        return m_retainedSettings;
    }

    /// The sweep ranges the next dialog starts from, whatever its design: those of the dialog that
    /// closed last (Java's static CADomainDataType ranges), the defaults at first.
    [[nodiscard]] const ComponentAnalysisPlotExportPanel::Ranges& ranges() const noexcept
    {
        return m_ranges;
    }

private:
    /// Connects @p window: enables its item and answers its request and its close.
    void connectWindow(MainWindow& window);
    /// @p window was closed (Java's hideDialog(), but for @p window's own dialog and settings
    /// only: OpenRocket bug 133).
    void windowClosed(const MainWindow& window);
    /// Forgets the settings kept for @p document (its window closed or went).
    void forgetSettingsOf(const OpenRocketDocument* document) noexcept;
    /// Closes @p dialog (the dialog open now), keeping its settings when @p retainSettings, and
    /// takes what it keeps (dialogClosed()).
    void closeDialog(ComponentAnalysisDialog& dialog, bool retainSettings);
    /// @p dialog closed (its finished(), or closeDialog()): keeps its ranges and, when it retains
    /// them, its settings for its design, and deletes it later; nothing for a dialog that is not
    /// the one open now (taken already).
    void dialogClosed(ComponentAnalysisDialog& dialog);

    QPointer<ComponentAnalysisDialog>                m_dialog;
    const OpenRocketDocument*                        m_retainedDocument{nullptr};
    std::optional<ComponentAnalysisDialog::Settings> m_retainedSettings;
    ComponentAnalysisPlotExportPanel::Ranges         m_ranges;
};

}  // namespace QtRocket::Gui
