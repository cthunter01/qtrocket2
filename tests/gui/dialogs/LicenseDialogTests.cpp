// Help > License (dialogs/LicenseDialog): the licence files QtRocket ships, verbatim, in
// OpenRocket's layout, how it closes, and (LicenseDialogGolden) the dialog against the design-tab
// pins' walk of OpenRocket's (goldens/DesignTabPins.h, "new/dialog/license"). OpenRocket has no
// JUnit test of its LicenseDialog.

#include "QtRocket/gui/dialogs/LicenseDialog.h"

#include <cstdlib>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include <QChar>
#include <QLabel>
#include <QLayout>
#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/LicenseTexts.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "dialogs/DesignTabSurfaceLines.h"
#include "dialogs/HelpDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using LicenseDialogTest   = Gui::Test::GuiTest;
using LicenseDialogGolden = Gui::Test::GuiTest;
using Gui::Test::HelpDialogClose;
using Text  = LicenseTexts::Text;
using Lines = std::vector<std::string>;

/// The text of @p text as the dialog shows it: the file without the line break that ends it.
[[nodiscard]] QString shownText(Text text)
{
    QString file = LicenseTexts::text(text);
    if (file.endsWith(QLatin1Char('\n')))
    {
        file.chop(1);
    }
    return file;
}

/// Where each text of @p shown starts (under its heading, which the line before it holds), in
/// LicenseDialog::kShownTexts' order; -1 for a text that is not there.
[[nodiscard]] std::vector<qsizetype> textPositions(const QString& shown)
{
    std::vector<qsizetype> positions;
    positions.reserve(LicenseDialog::kShownTexts.size());
    for (const Text text : LicenseDialog::kShownTexts)
    {
        positions.push_back(
            shown.indexOf(LicenseDialog::textHeading(text) + QLatin1Char('\n') + shownText(text)));
    }
    return positions;
}

/// The rectangle of @p widget in @p dialog's coordinates.
[[nodiscard]] QRect rectIn(const QWidget& widget, const QWidget& dialog)
{
    return {widget.mapTo(&dialog, QPoint(0, 0)), widget.size()};
}

/// Activates the layouts of @p dialog and of its top panel (a hidden widget's child layouts lay
/// out only when shown).
void layOut(const LicenseDialog& dialog)
{
    for (const QWidget* const widget :
         std::initializer_list<const QWidget*>{&dialog, dialog.logoLabel().parentWidget()})
    {
        if (widget == nullptr || widget->layout() == nullptr)
        {
            ADD_FAILURE() << "a panel without a layout";
            continue;
        }
        widget->layout()->activate();
    }
}

/// The dialog shown by a NextModalDialog, or null (a test failure).
[[nodiscard]] LicenseDialog* shownLicenseDialog(QWidget& shown)
{
    auto* const dialog = qobject_cast<LicenseDialog*>(&shown);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "not the License dialog: " << shown.objectName().toStdString();
        shown.close();
    }
    return dialog;
}

/// Shows the dialog over @p parent and closes it as @p how says; whether it was shown, modal,
/// over @p parent.
[[nodiscard]] bool showsAndCloses(QWidget* parent, HelpDialogClose how)
{
    bool                             shownOverParent = false;
    const Gui::Test::NextModalDialog close([&shownOverParent, parent, how](QWidget& shown) {
        if (LicenseDialog* const dialog = shownLicenseDialog(shown); dialog != nullptr)
        {
            shownOverParent = dialog->isModal() && dialog->parentWidget() == parent &&
                              dialog->windowModality() == Qt::ApplicationModal;
            Gui::Test::closeHelpDialog(*dialog, how);
        }
    });
    LicenseDialog::showDialog(parent);
    return close.acted() && shownOverParent;
}

TEST_F(LicenseDialogTest, ShowsTheTitleTheLogoAndClose)
{
    // The title (QtRocket's for "OpenRocket license"), the logo, "Software Licenses", Close.
    const LicenseDialog dialog;
    EXPECT_EQ(dialog.objectName(), QStringLiteral("licenseDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("QtRocket license"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_FALSE(dialog.logoLabel().pixmap().isNull());
    EXPECT_EQ(dialog.logoLabel().pixmap().size(), Icons::applicationLogo().size());
    EXPECT_TRUE(dialog.logoLabel().text().isEmpty());
    EXPECT_EQ(dialog.titleLabel().text(), QStringLiteral("Software Licenses"));
    EXPECT_EQ(dialog.closeButton().text(), QStringLiteral("Close"));
    EXPECT_TRUE(dialog.closeButton().isDefault());
    // Java's local variables' names.
    EXPECT_EQ(dialog.licensesArea().objectName(), QStringLiteral("info"));
    EXPECT_EQ(dialog.closeButton().objectName(), QStringLiteral("close"));
    EXPECT_EQ(dialog.logoLabel().objectName(), QStringLiteral("logoLabel"));
    EXPECT_EQ(dialog.titleLabel().objectName(), QStringLiteral("titleLabel"));
}

TEST_F(LicenseDialogTest, ShowsTheFilesQtRocketShipsVerbatimUnderTheirNames)
{
    // U-M5-7: the licence texts inside the dialog (Java links to its jar's copies): NOTICE, the
    // GPL, the LGPL (Qt's licence), the component database's Apache License, the DejaVu fonts'
    // licence (the program contains the fonts) and the notices of the parts of Qt, each as the file
    // is.
    const LicenseDialog dialog;
    EXPECT_EQ(dialog.licensesArea().description(), LicenseDialog::licensesText());
    const QString                shown     = dialog.licensesArea().toPlainText();
    const std::vector<qsizetype> positions = textPositions(shown);
    ASSERT_EQ(positions.size(), 6U);
    EXPECT_EQ(positions.front(), 0);
    EXPECT_LT(positions.at(0), positions.at(1));
    EXPECT_LT(positions.at(1), positions.at(2));
    EXPECT_LT(positions.at(2), positions.at(3));
    EXPECT_LT(positions.at(3), positions.at(4));
    EXPECT_LT(positions.at(4), positions.at(5));
    // Nothing else.
    EXPECT_EQ(shown.size(), positions.at(5) +
                                LicenseDialog::textHeading(Text::QT_THIRD_PARTY_NOTICES).size() +
                                1 + shownText(Text::QT_THIRD_PARTY_NOTICES).size());
    // The files' first lines.
    EXPECT_TRUE(
        shownText(Text::NOTICE)
            .startsWith(QStringLiteral("QtRocket - model rocket design and flight simulation\n")));
    EXPECT_TRUE(shownText(Text::QTROCKET_LICENSE)
                    .startsWith(QStringLiteral("GNU GENERAL PUBLIC LICENSE\nVersion 3")));
    EXPECT_TRUE(shownText(Text::COMPONENT_DATABASE_LICENSE)
                    .trimmed()
                    .startsWith(QStringLiteral("Apache License")));
    EXPECT_TRUE(shownText(Text::DEJAVU_FONTS_LICENSE)
                    .startsWith(QStringLiteral("Fonts are (c) Bitstream (see below).")));
    EXPECT_TRUE(shownText(Text::LGPL_3)
                    .trimmed()
                    .startsWith(QStringLiteral("GNU LESSER GENERAL PUBLIC LICENSE\n")));
    EXPECT_TRUE(shownText(Text::QT_THIRD_PARTY_NOTICES)
                    .startsWith(QStringLiteral("Third-party notices of Qt ")));
}

TEST_F(LicenseDialogTest, NamesEachTextAsNoticeRefersToIt)
{
    EXPECT_EQ(LicenseDialog::textHeading(Text::NOTICE), QStringLiteral("NOTICE"));
    EXPECT_EQ(LicenseDialog::textHeading(Text::QTROCKET_LICENSE), QStringLiteral("LICENSE"));
    EXPECT_EQ(LicenseDialog::textHeading(Text::COMPONENT_DATABASE_LICENSE),
              QStringLiteral("data/components/database/LICENSE"));
    EXPECT_EQ(LicenseDialog::textHeading(Text::DEJAVU_FONTS_LICENSE),
              QStringLiteral("data/fonts/dejavu/LICENSE"));
    EXPECT_EQ(LicenseDialog::textHeading(Text::LGPL_3),
              QStringLiteral("packaging/licenses/LGPL-3.0.txt"));
    EXPECT_EQ(LicenseDialog::textHeading(Text::QT_THIRD_PARTY_NOTICES),
              QStringLiteral("packaging/licenses/QT-THIRD-PARTY-NOTICES.txt"));
    EXPECT_TRUE(
        LicenseTexts::text(Text::NOTICE).contains(QStringLiteral("See LICENSE for the full text")));
    EXPECT_TRUE(LicenseTexts::text(Text::NOTICE)
                    .contains(QStringLiteral("data/components/database/LICENSE")));
    EXPECT_TRUE(LicenseTexts::text(Text::NOTICE)
                    .contains(QStringLiteral("whose text is data/fonts/dejavu/LICENSE")));
    EXPECT_TRUE(LicenseTexts::text(Text::NOTICE)
                    .simplified()
                    .contains(QStringLiteral("whose text is the file LGPL-3.0.txt (in the source "
                                             "packaging/licenses/LGPL-3.0.txt)")));
    EXPECT_TRUE(LicenseTexts::text(Text::NOTICE)
                    .simplified()
                    .contains(QStringLiteral("The file QT-THIRD-PARTY-NOTICES.txt (in the source "
                                             "packaging/licenses/QT-THIRD-PARTY-NOTICES.txt)")));
}

TEST_F(LicenseDialogTest, TheTextsHaveNoLinksAndCanBeSelected)
{
    // U-M5-7: no link opens a browser; the texts can be selected and copied.
    const LicenseDialog dialog;
    EXPECT_EQ(Gui::Test::documentLinkTargets(*dialog.licensesArea().document()), QStringList{});
    EXPECT_EQ(dialog.licensesArea().externalLauncher(), nullptr);
    EXPECT_TRUE(dialog.licensesArea().isReadOnly());
    EXPECT_TRUE(dialog.licensesArea().textInteractionFlags().testFlag(Qt::TextSelectableByMouse));
    EXPECT_TRUE(Gui::Test::keysSelectAllOf(dialog.licensesArea()));
}

TEST_F(LicenseDialogTest, LaysOutTheLogoAndTheTitleAboveTheTextsAndClose)
{
    // MigLayout("fill"): the logo "top", the title "ax 50%, pushx, wrap para", the texts
    // "newline, width 700lp, height 250lp, pushy, grow, spanx, wrap para", Close "spanx, right".
    const LicenseDialog dialog;
    layOut(dialog);
    const QRect logo     = rectIn(dialog.logoLabel(), dialog);
    const QRect title    = rectIn(dialog.titleLabel(), dialog);
    const QRect licenses = rectIn(dialog.licensesArea(), dialog);
    const QRect close    = rectIn(dialog.closeButton(), dialog);
    const QRect top      = rectIn(*dialog.logoLabel().parentWidget(), dialog);
    EXPECT_LT(logo.right(), title.left());
    EXPECT_EQ(logo.top(), top.top());
    // The title centred in the width right of the logo, and in the logo's height.
    const int spacing = dialog.logoLabel().parentWidget()->layout()->spacing();
    EXPECT_LE(std::abs((title.left() - logo.right() - 1 - spacing) - (top.right() - title.right())),
              1);
    EXPECT_LE(std::abs(title.center().y() - logo.center().y()), 1);
    EXPECT_EQ(licenses.top() - top.bottom() - 1, LicenseDialog::kParagraphGap);
    EXPECT_EQ(licenses.left(), logo.left());
    // At least Java's preferred size: an unshown dialog keeps the layout of its default size (the
    // size it opens with, exactly that, is OpensWithTheTextsAtJavasPreferredSize's).
    EXPECT_GE(licenses.width(), LicenseDialog::kLicensesWidth);
    EXPECT_GE(licenses.height(), LicenseDialog::kLicensesHeight);
    EXPECT_EQ(dialog.licensesArea().minimumSize(),
              QSize(LicenseDialog::kLicensesWidth, LicenseDialog::kLicensesHeight));
    EXPECT_EQ(close.top() - licenses.bottom() - 1, LicenseDialog::kParagraphGap);
    EXPECT_EQ(close.right(), licenses.right());
}

TEST_F(LicenseDialogTest, OpensWithTheTextsAtJavasPreferredSize)
{
    // "width 700lp, height 250lp" is the area's preferred size, which pack() opens it with: the
    // height overrides that of DescriptionArea(20)'s rows (a review's finding: the dialog opened
    // with the 20 rows' height).
    QSize                            opened;
    const Gui::Test::NextModalDialog close([&opened](QWidget& shown) {
        if (const LicenseDialog* const dialog = shownLicenseDialog(shown); dialog != nullptr)
        {
            opened = dialog->licensesArea().size();
            dialog->closeButton().click();
        }
    });
    LicenseDialog::showDialog(nullptr);
    EXPECT_TRUE(close.acted());
    EXPECT_EQ(opened, QSize(LicenseDialog::kLicensesWidth, LicenseDialog::kLicensesHeight));
}

TEST_F(LicenseDialogTest, ShowDialogShowsItModalOverItsParentUntilItIsClosed)
{
    // new LicenseDialog(parent).setVisible(true); GUIUtil.setDisposableDialogOptions(this, close):
    // Close, Escape, Return (the default button) and the window's close button close it.
    const std::unique_ptr<QWidget> parent = std::make_unique<QWidget>();
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::CLOSE_BUTTON));
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::ESCAPE));
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::RETURN));
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::WINDOW_CLOSE_BUTTON));
    // Without a parent: the menus of no window.
    EXPECT_TRUE(showsAndCloses(nullptr, HelpDialogClose::ESCAPE));
}

TEST_F(LicenseDialogTest, ADialogWhoseParentGoesGoesWithIt)
{
    // ModalDialog: the window destroyed while the dialog is open.
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroy([&parent](QWidget& /*dialog*/) { parent.reset(); });
    LicenseDialog::showDialog(parent.get());
    EXPECT_TRUE(destroy.acted());
    EXPECT_EQ(parent, nullptr);
}

// ------------------------------------------------------------------------- the design-tab pins

/// The lines of @p dialog, as designTabSurfaceLines() prints the pins' walk of OpenRocket's.
[[nodiscard]] Lines licenseDialogLines(const LicenseDialog& dialog)
{
    using Gui::Test::designTabEntryLine;
    const auto text = [](const QString& shown) { return QtStrings::toUtf8(shown); };
    return {Gui::Test::designTabTitleLine(dialog),
            designTabEntryLine("", "LABEL", text(dialog.logoLabel().text()), {},
                               !dialog.logoLabel().pixmap().isNull()),
            designTabEntryLine("", "LABEL", text(dialog.titleLabel().text()), {}, false),
            designTabEntryLine("", "DESCRIPTION", "", {}, false),
            designTabEntryLine("", "BUTTON", text(dialog.closeButton().text()), {}, false)};
}

TEST_F(LicenseDialogGolden, IsOpenRocketsWithQtRocketsTitle)
{
    // DesignTabInventoryProbe's "new/dialog/license": Help > License in a real BasicFrame, with
    // QtRocket's name in the title.
    const LicenseDialog dialog;
    EXPECT_EQ(licenseDialogLines(dialog),
              Gui::Test::designTabChangedLines(
                  Gui::Test::designTabSurfaceLines("new/dialog/license"),
                  {{"title OpenRocket license modal", "title QtRocket license modal"}}));
}

}  // namespace

}  // namespace QtRocket::Gui
