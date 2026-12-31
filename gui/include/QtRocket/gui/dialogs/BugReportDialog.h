#pragma once

#include <filesystem>
#include <optional>

#include <QDialog>
#include <QSize>
#include <QString>

#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/Guard.h"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

class GuiServices;
class StyledLabel;
class UserPrompts;

/// OpenRocket's BugReportDialog (swing gui/dialogs/BugReportDialog.java), in QtRocket's form: the
/// text of a bug report (util/BugReportText), which the user completes and gives to the developers
/// himself. The window sends nothing and opens nothing. Titled "Bug report", modal to the
/// application; from the top:
/// - what to do, in bold (headingLabel; heading(), QtRocket's own words): one text for Help > Bug
///   report, one after an internal error;
/// - "To submit a bug online, include the text below at:" (addressLeadLabel,
///   bugreport.dlg.connectedInternet) and the address of QtRocket's issues page (addressLabel,
///   BuildInfo::issuesPageAddress()), plain text to select and copy, no link;
/// - the report (reportEdit, Java's local "editorPane"; BugReportEdit), a plain text of which every
///   line can be edited, the text cursor where the description begins. Return makes a new line, Tab
///   goes on to the buttons;
/// - the notice, a point smaller (noticeLabel, bugreport.lbl.Theinformation), that the report may
///   be made public;
/// - "Copy to clipboard" (copyButton) and "Save..." (saveButton) at the left, "Close" at the right
///   (closeButton, dlg.but.close), the default button. Copied and saved is what stands in the
///   report, character for character: to a file of UTF-8 text with the extension .txt, its lines
///   ended by '\n', through UserPrompts::askSaveFile() and askOverwrite().
///
/// A description is not lost by accident: Close, Escape and the window's close button all end in
/// reject(), which first asks whether to close (UserPrompts::askYesNo()) when the report is kept
/// nowhere else (hasUnkeptChanges()). Another report closes at once.
///
/// The window opens with the report at the size it asks for, as far as the screen has room
/// (openingSize()), and can be made as small as its other parts allow, with a few lines of the
/// report in sight.
///
/// Deviations from OpenRocket:
/// - Java has no Copy and no Save: its user selects the text. Save is there because a copied text
///   does not outlive its program on every system (X11 without a clipboard manager), and after an
///   internal error the user may be about to quit.
/// - Java closes without a question, whatever was written.
/// - The issues page is no link (as the About dialog's addresses, U-M5-7), and there is no e-mail
///   address, nor the second address line for it.
/// - Java's report is HTML, in which a text with an ampersand changes and the indentation is lost,
///   in the window and in what is copied (OpenRocket bugs 270 and 271); here it is plain text.
/// - Java's list of the user's own directories and settings is not there (util/BugReportText).
///
/// An internal error while the window is open: from the Help menu it shows the internal error
/// dialog over the window; opened from that dialog, Guard keeps the error for the next report
/// (Guard::recentFailures()) and shows no second dialog (OpenRocket bug 273).
class BugReportDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The notice's size change, in points (StyledLabel(..., -1)).
    static constexpr double kNoticeSize = -1.0;
    /// MigLayout's "wrap para": the gap below the heading and above the buttons.
    static constexpr int kParagraphGap = 12;
    /// The height left free for the window's frame, which is known only once it is shown.
    static constexpr int kFrameHeight = 40;

    /// What the window was opened for.
    enum class Occasion
    {
        /// Help > Bug report (showBugReportDialog()).
        HELP_MENU,
        /// The internal error dialog's "Bug report..." (showExceptionDialog()).
        INTERNAL_ERROR,
    };

    /// The window of @p report, not shown yet. Its questions go to @p prompts; "Save..." starts in
    /// @p directory, or where the file dialog starts by itself when that is empty.
    BugReportDialog(const BugReportText::Report& report, Occasion occasion, UserPrompts& prompts,
                    std::filesystem::path directory, QWidget* parent = nullptr);
    ~BugReportDialog() override;
    BugReportDialog(const BugReportDialog&)            = delete;
    BugReportDialog& operator=(const BugReportDialog&) = delete;
    BugReportDialog(BugReportDialog&&)                 = delete;
    BugReportDialog& operator=(BugReportDialog&&)      = delete;

    /// What Help > Bug report does: the window over @p parent (null for none: the menus of no
    /// window) with the facts of @p services and the internal errors since the program started,
    /// modal, made for the call (ModalDialog: a parent destroyed while it is open takes it along).
    /// Returns once it is closed.
    static void showDialog(QWidget* parent, const GuiServices& services);

    /// What the internal error dialog @p parent does for @p failure: the window over it, which
    /// stays open. The facts are those of UserPrompts::systemInformation(), so that it also works
    /// before the services exist (app/StartupGuard).
    static void showDialog(QWidget* parent, UserPrompts& prompts, const Guard::Failure& failure);

    /// The heading of @p occasion.
    [[nodiscard]] static QString heading(Occasion occasion);

    /// The size the window opens with: @p wanted, but no larger than @p available, the screen's
    /// room for windows, less kFrameHeight.
    [[nodiscard]] static QSize openingSize(const QSize& wanted, const QSize& available);

    /// The report as it stands in the window now, its lines separated by '\n': what is copied and
    /// saved. (QPlainTextEdit::toPlainText() would give a blank for a no-break space.)
    [[nodiscard]] QString reportText() const;
    /// Whether closing would lose what stands in the report: it is not the text that was shown or
    /// last saved, nor one that "Copy to clipboard" copied and the clipboard still holds. A copy of
    /// anything else, the address of this window above all, takes the copied report's place.
    [[nodiscard]] bool hasUnkeptChanges() const;

    /// Closes the window, after a question when hasUnkeptChanges() (see the class comment).
    void reject() override;

    [[nodiscard]] StyledLabel&    headingLabel() const noexcept { return *m_heading; }
    [[nodiscard]] QLabel&         addressLeadLabel() const noexcept { return *m_addressLead; }
    [[nodiscard]] QLabel&         addressLabel() const noexcept { return *m_address; }
    [[nodiscard]] QPlainTextEdit& reportEdit() const noexcept { return *m_report; }
    [[nodiscard]] StyledLabel&    noticeLabel() const noexcept { return *m_notice; }
    [[nodiscard]] QPushButton&    copyButton() const noexcept { return *m_copy; }
    [[nodiscard]] QPushButton&    saveButton() const noexcept { return *m_save; }
    [[nodiscard]] QPushButton&    closeButton() const noexcept { return *m_close; }

private:
    /// The buttons' row.
    [[nodiscard]] QWidget* makeButtons();
    /// "Copy to clipboard".
    void copyReport();
    /// "Save...": asks for the file and writes it, or says why it could not.
    void saveReport();

    UserPrompts*          m_prompts;
    std::filesystem::path m_directory;
    /// The report as it was shown or last saved, as reportText() gives it.
    QString m_kept;
    /// The report as it was last copied.
    std::optional<QString> m_copied;
    StyledLabel*           m_heading;
    QLabel*                m_addressLead;
    QLabel*                m_address;
    QPlainTextEdit*        m_report;
    StyledLabel*           m_notice;
    QPushButton*           m_copy{nullptr};
    QPushButton*           m_save{nullptr};
    QPushButton*           m_close{nullptr};
};

}  // namespace QtRocket::Gui
