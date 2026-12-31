#pragma once

#include <array>

#include <QDialog>
#include <QString>

#include "QtRocket/gui/util/LicenseTexts.h"

class QLabel;
class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

class DescriptionArea;
class StyledLabel;

/// OpenRocket's LicenseDialog (swing gui/dialogs/LicenseDialog.java), Help > License: the licences
/// of QtRocket and of what it contains. Titled "QtRocket license" (Java: "OpenRocket license"),
/// modal to the application, laid out as Java's MigLayout("fill"):
/// - at the top left the application's logo (logoLabel; Icons::applicationLogo(), Java's
///   icon-128.png), aligned to the top; to its right, centred in the rest of the width, "Software
///   Licenses" 10 points larger (titleLabel);
/// - below them across the dialog the texts (licensesArea, Java's local "info"; licensesText()) in
///   a DescriptionArea of kLicensesRows rows in the label font, kLicensesWidth x kLicensesHeight
///   when the dialog opens and at least that (Java: "width 700lp, height 250lp", its preferred
///   size, whose height overrides the rows' height), taking the dialog's growth;
/// - a paragraph gap below, "Close" at the right (closeButton, Java's local "close",
///   dlg.but.close).
/// The dialog opens at the size of its content (Java's pack()). Close, Escape and the window's
/// close button close it; Close is the default button, so Return closes it too
/// (GUIUtil.setDisposableDialogOptions(this, close)).
///
/// The texts are the files QtRocket ships, compiled into the program (util/LicenseTexts) and shown
/// verbatim, untranslated, each under its file's name as NOTICE refers to it (textHeading()), in
/// kShownTexts' order: NOTICE (QtRocket's copyright and licence grant, OpenRocket's copyright, the
/// third-party libraries, icons and data with their notices and licences), LICENSE (the GNU
/// General Public License version 3), packaging/licenses/LGPL-3.0.txt (the GNU Lesser General
/// Public License version 3, under which QtRocket uses Qt), data/components/database/LICENSE (the
/// Apache License 2.0 of the bundled component database), data/fonts/dejavu/LICENSE (the DejaVu
/// fonts' licence: the program contains the two fonts of the printed pages, print/PdfFonts, and
/// their licence wants its notice in every copy of them) and, last as it is by far the longest,
/// packaging/licenses/QT-THIRD-PARTY-NOTICES.txt (the notices of the software of other authors
/// inside the Qt of QtRocket's packages). The text can be selected and copied, by the mouse and the
/// keys.
///
/// Deviations from OpenRocket (the user's decision U-M5-7):
/// - Java's dialog states its licences in its own words (OpenRocket's GPL grant with its project
///   page and contacts, the component database's Apache grant, the DejaVu font, commonmark-java,
///   LWJGL, lwjgl3-awt) and links to the licence texts ("here", copies inside its jar that it opens
///   in a browser). QtRocket shows its own files instead, the licence texts themselves inside the
///   dialog; no link opens a browser (the addresses in the texts are text). Of the last four it
///   uses only the DejaVu fonts (data/fonts/dejavu/: DejaVu Serif, OpenRocket's, for the printed
///   reports, and DejaVu Sans for the printed templates and charts), whose licence text is among
///   those shown.
/// - The texts' area is at least 700 x 250 pixels (Java's preferred size, which the user could
///   shrink by making the dialog smaller).
class LicenseDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The texts' rows (Java: new DescriptionArea(20)), which their height overrides.
    static constexpr int kLicensesRows = 20;
    /// The texts' size when the dialog opens, and least size (Java: "width 700lp, height 250lp").
    static constexpr int kLicensesWidth  = 700;
    static constexpr int kLicensesHeight = 250;
    /// The size change of the title, in points (StyledLabel("Software Licenses", 10)).
    static constexpr double kTitleSize = 10.0;
    /// MigLayout's "wrap para": the gap below the title and below the texts.
    static constexpr int kParagraphGap = 12;

    /// The texts shown, in order.
    static constexpr std::array kShownTexts{
        LicenseTexts::Text::NOTICE,
        LicenseTexts::Text::QTROCKET_LICENSE,
        LicenseTexts::Text::LGPL_3,
        LicenseTexts::Text::COMPONENT_DATABASE_LICENSE,
        LicenseTexts::Text::DEJAVU_FONTS_LICENSE,
        LicenseTexts::Text::QT_THIRD_PARTY_NOTICES,
    };

    /// The dialog, not shown yet.
    explicit LicenseDialog(QWidget* parent = nullptr);

    /// What Help > License does (new LicenseDialog(parent).setVisible(true)): the dialog over
    /// @p parent (the window; null for none: the menus of no window), modal, made for the call
    /// (ModalDialog: a parent destroyed while it is open takes it along). Returns once it is
    /// closed.
    static void showDialog(QWidget* parent);

    /// The heading of @p text: the name NOTICE gives its file ("NOTICE", "LICENSE",
    /// "packaging/licenses/LGPL-3.0.txt", "data/components/database/LICENSE",
    /// "data/fonts/dejavu/LICENSE", "packaging/licenses/QT-THIRD-PARTY-NOTICES.txt"). Not
    /// translated.
    [[nodiscard]] static QString textHeading(LicenseTexts::Text text);

    /// The texts of kShownTexts as HTML: each heading in bold, then the text (LicenseTexts::text())
    /// with its line breaks and spaces kept (CSS white-space: pre-wrap; a line longer than the area
    /// wraps).
    [[nodiscard]] static QString licensesText();

    [[nodiscard]] QLabel&          logoLabel() const noexcept { return *m_logo; }
    [[nodiscard]] StyledLabel&     titleLabel() const noexcept { return *m_title; }
    [[nodiscard]] DescriptionArea& licensesArea() const noexcept { return *m_licenses; }
    [[nodiscard]] QPushButton&     closeButton() const noexcept { return *m_close; }

private:
    QLabel*          m_logo;
    StyledLabel*     m_title;
    DescriptionArea* m_licenses;
    QPushButton*     m_close;
};

}  // namespace QtRocket::Gui
