#pragma once

#include <functional>
#include <vector>

#include <QDialog>
#include <QObject>

#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"

class QCheckBox;
class QPushButton;
class QStackedWidget;
class QString;
class QWidget;

namespace QtRocket
{
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class PrintTreeView;

/// OpenRocket's PrintDialog (swing gui/dialogs/PrintDialog.java:92-246), which File > Print design
/// info... opens: "Print or export", modal to the application and as large as its contents
/// (pack()), a larger size going into the tree:
/// - "Select elements to include:" (selectElementsLabel) over the tree of what can be printed. A
///   design of more than one stage has two (stagedTree and noStagedTree, PrintTreeViews), of which
///   one shows, the one by stage at first; each keeps its ticks and its highlighted row while the
///   other shows. Any other design has the unstaged tree alone.
/// - "Update simulation data" (updateSimulationsCheckbox), ticked at first and kept nowhere, over
///   "Show by stage" (sortByStage), which chooses the tree: enabled, and ticked at first, for a
///   design of more than one stage.
/// - at their right "Settings" (settingsButton): PrintSettingsDialog over this dialog, on the
///   stored print settings, which are stored again however it was closed.
/// - below, at the right, "Preview & Print" (previewButton, the default button), "Save as PDF"
///   (saveAsPDF) and "Cancel" (cancel), in Java's order on every platform.
/// The names in brackets are the objectNames, Java's variable names (its label has none of its
/// own); the dialog's own is PrintDialog. Escape and the window's close button do what Cancel does.
///
/// The dialog is the widget alone: it prints nothing, asks for no file and runs no simulation. A
/// click on one of the two output buttons makes a Request of what the dialog shows, with the print
/// settings stored at that moment, and calls the Handler it was made with (Java's onPreview() and
/// onSavePDF(), PrintDialog.java:403-497).
///
/// THE HANDLER'S CONTRACT. It is called on the GUI thread, with the dialog still open:
/// - The dialog it is given is the parent of every question it asks (Java's PrintDialog.this).
/// - Output::PREVIEW ("Preview & Print"): make the PDF in QtRocket's temporary files and open it in
///   the system's viewer, from which the user prints; there is no printer dialog. Output::PDF_FILE
///   ("Save as PDF"): ask for a file, confirm an overwrite and write the PDF there.
/// - It answers true when the output was made: the dialog then closes (accept()). It answers false
///   when the user cancelled something, or when it failed and has said so: the dialog stays open
///   with its ticks (Java: if (onPreview()) setVisible(false)).
/// - Request::selection is never empty, but its TemplatePrintPlan may still have no page: the rows
///   are offered whatever the design holds, and "Transition templates" or "Nose Cone templates"
///   alone give none in a design without a transition or a nose cone. OpenRocket then writes one
///   blank page (PrintController.print(): writer.setPageEmpty(false)).
/// - Request::updateSimulations is the wish to run the outdated simulations of the design report
///   first. The rotation of the figure (the third argument of Java's constructor) is not in the
///   request: whoever makes the handler captures it.
/// - It may run event loops of its own (the choice of the Monte Carlo report's simulations, a run
///   dialog, a file question), in which the window can go and this dialog with it: such a handler
///   keeps the dialog in a QPointer and looks at it before it uses it again. Its own captures and
///   the request stay valid until it returns, also then: the dialog calls a copy of it.
/// - While it runs, another click on an output button is ignored.
/// - What it throws is reported (guarded()) and leaves the dialog open and usable.
///
/// OpenRocket bug fixed here: bug 251, "Preview and Save are enabled by the last tree event, not
/// by the shown tree" (PrintDialog.java:237-246 enables them by the new lead path of the last tick,
/// whichever tree and row it was, and the listener of "Show by stage", :151-170, changes the tree
/// without looking at them). Here both are enabled exactly while the shown tree has a tick,
/// decided anew at every change of a tick and of the tree.
///
/// The rocket is read in the constructor alone: the dialog keeps its name and its stages' names and
/// numbers (PrintTreeModel), no component, so that whatever a handler runs may change the design.
class PrintDialog final : public QDialog
{
    Q_OBJECT

public:
    /// MigLayout's gaps: paragraph ("wrap para", "gap para"), unrelated ("wrap unrel") and related
    /// (between the two check boxes).
    static constexpr int kParagraphGap = 12;
    static constexpr int kUnrelatedGap = 12;
    static constexpr int kRelatedGap   = 6;

    /// What to make (the class comment says what each means).
    enum class Output
    {
        /// "Preview & Print".
        PREVIEW,
        /// "Save as PDF".
        PDF_FILE,
    };

    /// What the user asked for.
    struct Request
    {
        Output output{Output::PREVIEW};
        /// The ticks of the shown tree (PrintTreeModel::selection()); never empty.
        PrintSelection selection;
        /// The print settings stored at the click.
        PrintSettings settings{PaperSize::A4};
        /// "Update simulation data".
        bool updateSimulations{true};
    };

    /// Makes the output of a request and answers whether it was made (the class comment's
    /// contract).
    using Handler = std::function<bool(PrintDialog& dialog, const Request& request)>;

    /// The dialog of @p rocket's design, not shown yet. @p defaultPaperSize is the paper of print
    /// settings that are not stored and of the settings' Reset
    /// (PrintSettingsPreferences::defaultPaperSize()); @p handler must not be empty (a BugError).
    /// What @p services refer to must outlive the dialog; the rocket need not.
    PrintDialog(const Rocket& rocket, const GuiServices& services, PaperSize defaultPaperSize,
                Handler handler, QWidget* parent = nullptr);
    ~PrintDialog() override;
    PrintDialog(const PrintDialog&)            = delete;
    PrintDialog& operator=(const PrintDialog&) = delete;
    PrintDialog(PrintDialog&&)                 = delete;
    PrintDialog& operator=(PrintDialog&&)      = delete;

    /// Shows the dialog modal, a child of @p window, and returns when it is closed or was destroyed
    /// with the window. What was made, @p handler knows. Over a window that is going already
    /// (closed, its deleteLater() pending: MainWindow::isClosed()) the dialog goes with it in its
    /// first turn of the event loop, before anyone can use it.
    static void showDialog(const Rocket& rocket, const GuiServices& services,
                           PaperSize defaultPaperSize, Handler handler, QWidget& window);

    /// The tree by stage; the unstaged one for a design without it (as Java's stagedTree is).
    [[nodiscard]] PrintTreeView& stagedTree() const noexcept { return *m_stagedTree; }
    [[nodiscard]] PrintTreeView& unstagedTree() const noexcept { return *m_unstagedTree; }
    /// The model of the tree that shows.
    [[nodiscard]] PrintTreeModel& shownModel() const;

    /// The widgets below the tree, in the order of the dialog.
    [[nodiscard]] QCheckBox&   updateSimulationsCheckBox() const noexcept { return *m_update; }
    [[nodiscard]] QCheckBox&   showByStageCheckBox() const noexcept { return *m_byStage; }
    [[nodiscard]] QPushButton& settingsButton() const noexcept { return *m_settings; }
    [[nodiscard]] QPushButton& previewButton() const noexcept { return *m_preview; }
    [[nodiscard]] QPushButton& saveAsPdfButton() const noexcept { return *m_saveAsPdf; }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancel; }

private:
    /// Adds the tree of the shape @p shape, named @p objectName, to m_trees.
    [[nodiscard]] PrintTreeView* addTree(PrintTreeModel::Shape shape, const QString& rocketName,
                                         const std::vector<PrintTreeModel::Stage>& stages,
                                         const QString&                            objectName);
    /// The row of the two check boxes and Settings; @p staged: the design has a tree by stage.
    [[nodiscard]] QWidget* makeOptions(bool staged);
    /// The row of the two output buttons and Cancel.
    [[nodiscard]] QWidget* makeButtons();
    /// Connects the widgets.
    void connectWidgets();

    /// Shows the tree "Show by stage" chooses.
    void showChosenTree();
    /// Enables the output buttons while the shown tree has a tick (OpenRocket bug 251).
    void renewOutputs();
    /// Settings.
    void editSettings();
    /// Hands the request of @p output to the handler; the dialog may be gone when it returns.
    void requestOutput(Output output);

    GuiServices     m_services;
    PaperSize       m_defaultPaperSize;
    Handler         m_handler;
    QStackedWidget* m_trees;
    PrintTreeView*  m_unstagedTree{nullptr};
    /// m_unstagedTree for a design of one stage.
    PrintTreeView* m_stagedTree{nullptr};
    QCheckBox*     m_update{nullptr};
    QCheckBox*     m_byStage{nullptr};
    QPushButton*   m_settings{nullptr};
    QPushButton*   m_preview{nullptr};
    QPushButton*   m_saveAsPdf{nullptr};
    QPushButton*   m_cancel{nullptr};
    /// The handler runs.
    bool m_requesting{false};
};

}  // namespace QtRocket::Gui
