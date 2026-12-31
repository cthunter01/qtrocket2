#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

class DescriptionArea;
class StyledLabel;

/// OpenRocket's AboutDialog (swing gui/dialogs/AboutDialog.java), Help > About (on macOS the
/// application menu's About: MainMenus' aboutAction has QAction::AboutRole): QtRocket's name,
/// version and copyright, and its credits. Titled BuildInfo::versionText() ("QtRocket 0.2.0";
/// Java: "OpenRocket " + its version), modal to the application, laid out as Java's MigLayout
/// ("fill"):
/// - at the top left the application's logo (logoLabel; Icons::applicationLogo(), Java's
///   icon-128.png), aligned to the top;
/// - to its right a column taking the rest of the width, each line centred: "QtRocket"
///   (nameLabel, 20 points larger), a paragraph gap, "Version 0.2.0" (versionLabel,
///   AboutDialog.lbl.version and BuildInfo::applicationVersion(), 3 points larger), a related gap,
///   "Copyright (c) 2026 Travis Hunter" (copyrightLabel, BuildInfo::copyrightText() with the
///   copyright sign);
/// - below them across the dialog the credits (creditsArea, Java's local "info"; creditsText()) in
///   a DescriptionArea of kCreditsRows rows in the label font, at least kCreditsHeight high (Java:
///   "height 250lp", the size it opens with) and kCreditsMinimumWidth wide ("width 10px": the
///   column above decides the dialog's width), taking the dialog's growth;
/// - a paragraph gap below, "Close" at the right (closeButton, Java's local "close", button.close).
/// The dialog opens at the size of its content (Java's pack()). Close, Escape and the window's
/// close button close it; Close is the default button, so Return closes it too
/// (GUIUtil.setDisposableDialogOptions(this, close)).
///
/// OpenRocket's translation credits (shown only for a translated UI, AboutDialog.lbl.translator)
/// do not apply: QtRocket's interface is English.
///
/// Deviations from OpenRocket (the user's decisions U-M5-7 and U-M5-8):
/// - The texts are QtRocket's: its name, version and copyright (BuildInfo), and credits that name
///   OpenRocket (BuildInfo::openRocketCredit()) with OpenRocket's developers (AboutDialog.java's
///   list, without its translators, contributors' and sponsors' links), the libraries QtRocket
///   utilizes, the icons it contains and the databases it ships (as NOTICE lists them). Qt's line
///   (BuildInfo::qtCredit()) says which Qt runs, whose it is and under which licence QtRocket uses
///   it, and points to Help > License.
/// - The addresses in the credits are text that can be selected and copied: no link opens a
///   browser. Java shows them as links, and OpenRocket's own address (http://openrocket.info/) as
///   a link below the copyright. QtRocket has no such line; the page its releases are on
///   (BuildInfo::releasePageAddress()) stands in the paragraph signingText(), below the credit to
///   OpenRocket: QtRocket is not code-signed, so Windows and macOS ask before a new version starts
///   for the first time.
/// - The credits area is at least 250 pixels high (Java's preferred height, which the user could
///   shrink by making the dialog smaller).
class AboutDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The credits' rows (Java: new DescriptionArea(5)), which their height overrides.
    static constexpr int kCreditsRows = 5;
    /// The credits' height when the dialog opens, and least height (Java: "height 250lp").
    static constexpr int kCreditsHeight = 250;
    /// The credits' least width (Java: "width 10px").
    static constexpr int kCreditsMinimumWidth = 10;
    /// The size changes of the name and the version, in points (StyledLabel(..., 20), (..., 3)).
    static constexpr double kNameSize    = 20.0;
    static constexpr double kVersionSize = 3.0;
    /// MigLayout's gaps: "wrap para" and "wrap rel".
    static constexpr int kParagraphGap = 12;
    static constexpr int kRelatedGap   = 6;

    /// The dialog, not shown yet.
    explicit AboutDialog(QWidget* parent = nullptr);

    /// What Help > About does (new AboutDialog(parent).setVisible(true)): the dialog over
    /// @p parent (the window; null for none: the menus of no window), modal, made for the call
    /// (ModalDialog: a parent destroyed while it is open takes it along). Returns once it is
    /// closed.
    static void showDialog(QWidget* parent);

    /// The credits, as HTML: BuildInfo::openRocketCredit(), signingText(), OpenRocket's developers
    /// (AboutDialog.java's "OpenRocket has been developed by:" and its list), "QtRocket utilizes
    /// the following libraries:" (Qt, rocketplot, pugixml, minizip-ng, zlib-ng, SQLite,
    /// fast_float), "QtRocket contains the following icons:" (OpenRocket's, Lucide, Feather,
    /// famfamfam Silk) and "QtRocket gratefully acknowledges our use of the following databases:"
    /// (Rocket Motor Data, the openrocket-database), each with its address as text in brackets,
    /// centred. Not translated, as OpenRocket's, but for signingText().
    [[nodiscard]] static QString creditsText();

    /// The paragraph on QtRocket's missing code signature: that Windows and macOS ask before a new
    /// version starts for the first time, and the one page to get QtRocket from
    /// (BuildInfo::releasePageAddress()). A build of one's own shows it too.
    [[nodiscard]] static QString signingText();

    [[nodiscard]] QLabel&          logoLabel() const noexcept { return *m_logo; }
    [[nodiscard]] StyledLabel&     nameLabel() const noexcept { return *m_name; }
    [[nodiscard]] StyledLabel&     versionLabel() const noexcept { return *m_version; }
    [[nodiscard]] StyledLabel&     copyrightLabel() const noexcept { return *m_copyright; }
    [[nodiscard]] DescriptionArea& creditsArea() const noexcept { return *m_credits; }
    [[nodiscard]] QPushButton&     closeButton() const noexcept { return *m_close; }

private:
    QLabel*          m_logo;
    StyledLabel*     m_name;
    StyledLabel*     m_version;
    StyledLabel*     m_copyright;
    DescriptionArea* m_credits;
    QPushButton*     m_close;
};

}  // namespace QtRocket::Gui
