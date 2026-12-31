// The report's field of the Bug report window (dialogs/BugReportEdit): what a file dropped on it or
// pasted into it leaves in the report.

#include "QtRocket/gui/dialogs/BugReportEdit.h"

#include <memory>

#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QKeySequence>
#include <QList>
#include <QMimeData>
#include <QRect>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "tree/TreeViewMouse.h"

namespace QtRocket::Gui
{

namespace
{

using BugReportEditTest = Gui::Test::GuiTest;

/// Drops @p data on the middle of @p edit, as a file manager does; whether it was taken.
[[nodiscard]] bool drop(const BugReportEdit& edit, const QMimeData& data)
{
    QWidget& viewport = *edit.viewport();
    return Gui::Test::dropAt(viewport, data, viewport.rect().center(), Qt::NoModifier).dropAccepted;
}

/// What a file manager gives for the files or folders @p urls.
[[nodiscard]] std::unique_ptr<QMimeData> filesAt(const QList<QUrl>& urls)
{
    auto data = std::make_unique<QMimeData>();
    data->setUrls(urls);
    return data;
}

TEST_F(BugReportEditTest, ADroppedFileLeavesItsNameAlone)
{
    // The report asks for the .ork file; its path would name the user.
    const BugReportEdit edit;
    EXPECT_TRUE(drop(edit, *filesAt({QUrl::fromLocalFile(QDir::homePath() +
                                                         QStringLiteral("/Rockets/my a.ork"))})));
    EXPECT_EQ(edit.toPlainText(), QStringLiteral("my a.ork"));
}

TEST_F(BugReportEditTest, FilesThatAreDroppedOrPastedLeaveALineEach)
{
    // A folder, whose address may end with a separator, a file of a server and the home directory,
    // whose name is the user's.
    const auto data = filesAt({QUrl(QStringLiteral("file:///home/ann/Rockets/")),
                               QUrl(QStringLiteral("sftp://ann@server/home/ann/b.ork")),
                               QUrl::fromLocalFile(QDir::homePath())});
    // Some give the paths as a text too.
    data->setText(QStringLiteral("/home/ann/Rockets"));
    const BugReportEdit dropped;
    EXPECT_TRUE(drop(dropped, *data));
    EXPECT_EQ(dropped.toPlainText(), QStringLiteral("Rockets\nb.ork\n~"));

    QClipboard* const clipboard = QGuiApplication::clipboard();
    auto              copied    = filesAt({QUrl(QStringLiteral("file:///home/ann/a.ork"))});
    clipboard->setMimeData(copied.release());
    BugReportEdit pasted;
    QTest::keySequence(&pasted, QKeySequence::Paste);
    EXPECT_EQ(pasted.toPlainText(), QStringLiteral("a.ork"));
    clipboard->clear();
}

TEST_F(BugReportEditTest, TextAndTheAddressOfAWebPageStayAsTheyAre)
{
    const BugReportEdit edit;
    QMimeData           text;
    text.setText(QStringLiteral("I opened /home/ann/a.ork\nand "));
    EXPECT_TRUE(drop(edit, text));
    EXPECT_EQ(edit.toPlainText(), text.text());

    const BugReportEdit linked;
    const auto          link = filesAt({QUrl(QStringLiteral("https://example.org/a/b?c=1"))});
    EXPECT_TRUE(drop(linked, *link));
    EXPECT_EQ(linked.toPlainText(), QStringLiteral("https://example.org/a/b?c=1"));
}

}  // namespace

}  // namespace QtRocket::Gui
