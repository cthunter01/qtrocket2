// Help > About (dialogs/AboutDialog): QtRocket's name, version, copyright and credits in
// OpenRocket's layout, how it closes, and (AboutDialogGolden) the dialog against the design-tab
// pins' walk of OpenRocket's (goldens/DesignTabPins.h, "new/dialog/about"). OpenRocket has no JUnit
// test of its AboutDialog.

#include "QtRocket/gui/dialogs/AboutDialog.h"

#include <initializer_list>
#include <memory>
#include <optional>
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

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "dialogs/DesignTabSurfaceLines.h"
#include "dialogs/HelpDialogTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using AboutDialogTest   = Gui::Test::GuiTest;
using AboutDialogGolden = Gui::Test::GuiTest;
using Gui::Test::HelpDialogClose;
using Lines = std::vector<std::string>;

/// AboutDialog.java's list of OpenRocket's developers (CREDITS, lines 35-48), each a line of the
/// credits.
[[nodiscard]] QStringList openRocketDevelopers()
{
    return {
        QStringLiteral("Sampo Niskanen (main developer)"),
        QStringLiteral("Doug Pedrick (RockSim file format, printing)"),
        QStringLiteral("Kevin Ruland (Android version)"),
        QStringLiteral("Bill Kuker (3D visualization)"),
        QStringLiteral("Boris du Reau (internationalization, translation lead)"),
        QStringLiteral("Richard Graham (geodetic computations)"),
        QStringLiteral("Jason Blood (finset import)"),
        QStringLiteral("Daniel Williams (pod support, maintainer)"),
        QStringLiteral("Joe Pfeiffer (maintainer)"),
        QStringLiteral("Billy Olsen (maintainer)"),
        QStringLiteral(
            "Sibo Van Gool (RASAero file format, 3D OBJ export, dark theme, maintainer)"),
        QStringLiteral("Justin Hanney (maintainer)"),
        QStringLiteral("Neil Weinstock (tester, icons, forum support)"),
        QStringLiteral("H. Craig Miller (tester)"),
    };
}

/// The credits' lines after OpenRocket's developers: what QtRocket contains (NOTICE).
[[nodiscard]] QStringList qtRocketCredits()
{
    return {
        QStringLiteral("QtRocket utilizes the following libraries:"),
        QString(),
        BuildInfo::qtCredit(),
        QStringLiteral("rocketplot (https://github.com/cthunter01/rocketplot)"),
        QStringLiteral("pugixml (https://pugixml.org)"),
        QStringLiteral("minizip-ng (https://github.com/zlib-ng/minizip-ng)"),
        QStringLiteral("zlib-ng (https://github.com/zlib-ng/zlib-ng)"),
        QStringLiteral("SQLite (https://sqlite.org)"),
        QStringLiteral("fast_float (https://github.com/fastfloat/fast_float)"),
        QString(),
        QStringLiteral("QtRocket contains the following icons:"),
        QString(),
        QStringLiteral("OpenRocket's icons (https://openrocket.info)"),
        QStringLiteral("Lucide Icons (https://lucide.dev)"),
        QStringLiteral("Feather (https://feathericons.com)"),
        QStringLiteral("famfamfam Silk (http://www.famfamfam.com/lab/icons/silk/)"),
        QString(),
        QStringLiteral("QtRocket gratefully acknowledges our use of the following databases:"),
        QString(),
        QStringLiteral("Rocket Motor Data (https://www.thrustcurve.org)"),
        QStringLiteral("Enhanced components database for OpenRocket "
                       "(https://github.com/openrocket/openrocket-database)"),
    };
}

/// The credits' lines as the area shows them: the credit to OpenRocket, the paragraph on the code
/// signature, OpenRocket's developers, then qtRocketCredits().
[[nodiscard]] QStringList expectedCreditLines()
{
    QStringList lines{BuildInfo::openRocketCredit(),
                      QString(),
                      QStringLiteral("QtRocket is not code-signed, so Windows and macOS ask before "
                                     "a new version starts for the first time. Get QtRocket only "
                                     "from https://github.com/cthunter01/qtrocket2/releases."),
                      QString(),
                      QStringLiteral("OpenRocket has been developed by:"),
                      QString()};
    lines += openRocketDevelopers();
    lines += QString();
    lines += qtRocketCredits();
    return lines;
}

/// The lines of the text of @p area.
[[nodiscard]] QStringList shownLines(const DescriptionArea& area)
{
    return area.toPlainText().split(QLatin1Char('\n'));
}

/// The centre of @p widget, horizontally, in @p dialog's coordinates.
[[nodiscard]] int centerIn(const QWidget& widget, const QWidget& dialog)
{
    return widget.mapTo(&dialog, widget.rect().center()).x();
}

/// The rectangle of @p widget in @p dialog's coordinates.
[[nodiscard]] QRect rectIn(const QWidget& widget, const QWidget& dialog)
{
    return {widget.mapTo(&dialog, QPoint(0, 0)), widget.size()};
}

/// Activates the layouts of @p dialog and of its panels (a hidden widget's child layouts lay out
/// only when shown).
void layOut(const AboutDialog& dialog)
{
    for (const QWidget* const widget : std::initializer_list<const QWidget*>{
             &dialog, dialog.logoLabel().parentWidget(), dialog.nameLabel().parentWidget()})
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
[[nodiscard]] AboutDialog* shownAboutDialog(QWidget& shown)
{
    auto* const dialog = qobject_cast<AboutDialog*>(&shown);
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "not the About dialog: " << shown.objectName().toStdString();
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
        if (AboutDialog* const dialog = shownAboutDialog(shown); dialog != nullptr)
        {
            shownOverParent = dialog->isModal() && dialog->parentWidget() == parent &&
                              dialog->windowModality() == Qt::ApplicationModal;
            Gui::Test::closeHelpDialog(*dialog, how);
        }
    });
    AboutDialog::showDialog(parent);
    return close.acted() && shownOverParent;
}

TEST_F(AboutDialogTest, ShowsQtRocketsNameVersionAndCopyright)
{
    // The title "OpenRocket " + version, the logo, the name, the version and the copyright
    // (U-M5-8: QtRocket's own).
    const AboutDialog dialog;
    EXPECT_EQ(dialog.objectName(), QStringLiteral("aboutDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("QtRocket ") + BuildInfo::applicationVersion());
    EXPECT_EQ(dialog.windowTitle(), BuildInfo::versionText());
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.logoLabel().pixmap().size(), Icons::applicationLogo().size());
    EXPECT_FALSE(dialog.logoLabel().pixmap().isNull());
    EXPECT_TRUE(dialog.logoLabel().text().isEmpty());
    EXPECT_EQ(dialog.nameLabel().text(), QStringLiteral("QtRocket"));
    EXPECT_EQ(dialog.versionLabel().text(),
              QStringLiteral("Version ") + BuildInfo::applicationVersion());
    EXPECT_EQ(dialog.copyrightLabel().text(),
              QStringLiteral("Copyright \u00A9 2026 Travis Hunter"));
    EXPECT_EQ(dialog.closeButton().text(), QStringLiteral("Close"));
    // Java's local variables' names.
    EXPECT_EQ(dialog.creditsArea().objectName(), QStringLiteral("info"));
    EXPECT_EQ(dialog.closeButton().objectName(), QStringLiteral("close"));
    EXPECT_EQ(dialog.logoLabel().objectName(), QStringLiteral("logoLabel"));
    EXPECT_EQ(dialog.nameLabel().objectName(), QStringLiteral("nameLabel"));
    EXPECT_EQ(dialog.versionLabel().objectName(), QStringLiteral("versionLabel"));
    EXPECT_EQ(dialog.copyrightLabel().objectName(), QStringLiteral("copyrightLabel"));
}

TEST_F(AboutDialogTest, CreditsOpenRocketItsDevelopersAndWhatQtRocketContains)
{
    // AboutDialog.java's CREDITS with QtRocket's credit line, OpenRocket's developers and
    // QtRocket's libraries, icons and databases (U-M5-8), centred.
    const AboutDialog dialog;
    EXPECT_EQ(dialog.creditsArea().description(), AboutDialog::creditsText());
    EXPECT_EQ(shownLines(dialog.creditsArea()), expectedCreditLines());
    EXPECT_TRUE(AboutDialog::creditsText().startsWith(QStringLiteral("<center>")));
    EXPECT_EQ(BuildInfo::openRocketCredit(),
              QStringLiteral("QtRocket is a C++ re-implementation of OpenRocket, Copyright "
                             "2007-2026 Sampo Niskanen and others"));
}

TEST_F(AboutDialogTest, SaysWhereQtRocketComesFromAndWhichQtItUses)
{
    // Milestone 9: QtRocket is not code-signed, and it uses Qt under the LGPL (O-M9-8), whose text
    // Help > License shows.
    EXPECT_TRUE(
        AboutDialog::signingText().endsWith(BuildInfo::releasePageAddress() + QLatin1Char('.')));
    const AboutDialog dialog;
    const QString     credits = dialog.creditsArea().toPlainText();
    EXPECT_TRUE(credits.contains(AboutDialog::signingText()));
    EXPECT_TRUE(credits.contains(BuildInfo::qtCredit()));
    EXPECT_TRUE(credits.contains(QStringLiteral("; see Help > License")));
}

TEST_F(AboutDialogTest, TheCreditsHaveNoLinksAndCanBeSelected)
{
    // U-M5-7: the addresses are text, the release page's too; nothing opens a browser.
    const AboutDialog dialog;
    EXPECT_EQ(Gui::Test::documentLinkTargets(*dialog.creditsArea().document()), QStringList{});
    EXPECT_EQ(dialog.creditsArea().externalLauncher(), nullptr);
    EXPECT_TRUE(dialog.creditsArea().isReadOnly());
    EXPECT_TRUE(dialog.creditsArea().textInteractionFlags().testFlag(Qt::TextSelectableByMouse));
    EXPECT_TRUE(Gui::Test::keysSelectAllOf(dialog.creditsArea()));
}

TEST_F(AboutDialogTest, LaysOutTheLogoAndTheCentredColumnAboveTheCreditsAndClose)
{
    // MigLayout("fill"): the logo "top", the column "grow, pushx" with its lines "ax 50%", the
    // credits "newline, width 10px, height 250lp, pushy, grow, spanx, wrap para", Close "spanx,
    // right".
    const AboutDialog dialog;
    layOut(dialog);
    const QRect logo      = rectIn(dialog.logoLabel(), dialog);
    const QRect name      = rectIn(dialog.nameLabel(), dialog);
    const QRect version   = rectIn(dialog.versionLabel(), dialog);
    const QRect copyright = rectIn(dialog.copyrightLabel(), dialog);
    const QRect credits   = rectIn(dialog.creditsArea(), dialog);
    const QRect close     = rectIn(dialog.closeButton(), dialog);
    const QRect column    = rectIn(*dialog.nameLabel().parentWidget(), dialog);
    EXPECT_LT(logo.right(), column.left());
    EXPECT_EQ(logo.top(), column.top());
    EXPECT_EQ(column.right(), credits.right());
    EXPECT_EQ(centerIn(dialog.nameLabel(), dialog),
              centerIn(*dialog.nameLabel().parentWidget(), dialog));
    EXPECT_EQ(centerIn(dialog.versionLabel(), dialog), centerIn(dialog.nameLabel(), dialog));
    EXPECT_EQ(centerIn(dialog.copyrightLabel(), dialog), centerIn(dialog.nameLabel(), dialog));
    EXPECT_EQ(version.top() - name.bottom() - 1, AboutDialog::kParagraphGap);
    EXPECT_EQ(copyright.top() - version.bottom() - 1, AboutDialog::kRelatedGap);
    EXPECT_GT(credits.top(), logo.bottom());
    EXPECT_EQ(credits.left(), logo.left());
    EXPECT_GE(credits.height(), AboutDialog::kCreditsHeight);
    EXPECT_EQ(dialog.creditsArea().minimumSize(),
              QSize(AboutDialog::kCreditsMinimumWidth, AboutDialog::kCreditsHeight));
    EXPECT_EQ(close.top() - credits.bottom() - 1, AboutDialog::kParagraphGap);
    EXPECT_EQ(close.right(), credits.right());
}

TEST_F(AboutDialogTest, CloseIsTheDefaultButton)
{
    const AboutDialog dialog;
    EXPECT_TRUE(dialog.closeButton().isDefault());
}

TEST_F(AboutDialogTest, OpensWithTheCreditsAtJavasPreferredHeight)
{
    // "height 250lp" is the credits' preferred height, which pack() opens them with (their five
    // rows are lower).
    int                              opened = 0;
    const Gui::Test::NextModalDialog close([&opened](QWidget& shown) {
        if (const AboutDialog* const dialog = shownAboutDialog(shown); dialog != nullptr)
        {
            opened = dialog->creditsArea().height();
            dialog->closeButton().click();
        }
    });
    AboutDialog::showDialog(nullptr);
    EXPECT_TRUE(close.acted());
    EXPECT_EQ(opened, AboutDialog::kCreditsHeight);
}

TEST_F(AboutDialogTest, ShowDialogShowsItModalOverItsParentUntilItIsClosed)
{
    // new AboutDialog(parent).setVisible(true); GUIUtil.setDisposableDialogOptions(this, close):
    // Close, Escape, Return (the default button) and the window's close button close it.
    const std::unique_ptr<QWidget> parent = std::make_unique<QWidget>();
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::CLOSE_BUTTON));
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::ESCAPE));
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::RETURN));
    EXPECT_TRUE(showsAndCloses(parent.get(), HelpDialogClose::WINDOW_CLOSE_BUTTON));
    // Without a parent: the menus of no window.
    EXPECT_TRUE(showsAndCloses(nullptr, HelpDialogClose::CLOSE_BUTTON));
}

TEST_F(AboutDialogTest, ADialogWhoseParentGoesGoesWithIt)
{
    // ModalDialog: the window destroyed while the dialog is open.
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroy([&parent](QWidget& /*dialog*/) { parent.reset(); });
    AboutDialog::showDialog(parent.get());
    EXPECT_TRUE(destroy.acted());
    EXPECT_EQ(parent, nullptr);
}

// ------------------------------------------------------------------------- the design-tab pins

/// The lines of @p dialog, as designTabSurfaceLines() prints the pins' walk of OpenRocket's.
[[nodiscard]] Lines aboutDialogLines(const AboutDialog& dialog)
{
    using Gui::Test::designTabEntryLine;
    const auto text = [](const QString& shown) { return QtStrings::toUtf8(shown); };
    return {Gui::Test::designTabTitleLine(dialog),
            designTabEntryLine("", "LABEL", text(dialog.logoLabel().text()), {},
                               !dialog.logoLabel().pixmap().isNull()),
            designTabEntryLine("", "LABEL", text(dialog.nameLabel().text()), {}, false),
            designTabEntryLine("", "LABEL", text(dialog.versionLabel().text()), {}, false),
            designTabEntryLine("", "LABEL", text(dialog.copyrightLabel().text()), {}, false),
            designTabEntryLine("", "DESCRIPTION", "", {}, false),
            designTabEntryLine("", "BUTTON", text(dialog.closeButton().text()), {}, false)};
}

TEST_F(AboutDialogGolden, IsOpenRocketsWithQtRocketsNameVersionAndCopyright)
{
    // DesignTabInventoryProbe's "new/dialog/about": Help > About in a real BasicFrame. QtRocket's
    // name, version and copyright (U-M5-8) take OpenRocket's places; OpenRocket's address (a
    // URLLabel, a field that is not editable) has no counterpart: QtRocket's release page is in the
    // credits.
    const std::string version = QtStrings::toUtf8(BuildInfo::applicationVersion());
    const std::vector<Gui::Test::DesignTabLineChange> changes{
        {"title OpenRocket 26.xx-SNAPSHOT-5f164fd0e modal",
         "title " + QtStrings::toUtf8(BuildInfo::versionText()) + " modal"},
        {"LABEL OpenRocket", "LABEL QtRocket"},
        {"LABEL Version 26.xx-SNAPSHOT-5f164fd0e", "LABEL Version " + version},
        {"LABEL Copyright \u00A9 2007-2026 Sampo Niskanen and others",
         "LABEL Copyright \u00A9 2026 Travis Hunter"},
        {"FIELD http://openrocket.info/", std::nullopt},
    };
    const AboutDialog dialog;
    EXPECT_EQ(aboutDialogLines(dialog),
              Gui::Test::designTabChangedLines(Gui::Test::designTabSurfaceLines("new/dialog/about"),
                                               changes));
}

}  // namespace

}  // namespace QtRocket::Gui
