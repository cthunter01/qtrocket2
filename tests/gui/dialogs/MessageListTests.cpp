#include "QtRocket/gui/dialogs/MessageList.h"

#include <optional>

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QCoreApplication>
#include <QListWidgetItem>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using MessageListTest = Test::GuiTest;

TEST_F(MessageListTest, ListsTheMessagesInRowsOfAlternatingBackground)
{
    const QStringList messages{QStringLiteral("Unknown element foo, ignoring."),
                               QStringLiteral("Illegal motor specification")};
    const MessageList list(messages);
    EXPECT_EQ(list.messages(), messages);
    EXPECT_TRUE(list.alternatingRowColors());
    // JList's default selection: any rows.
    EXPECT_EQ(list.selectionMode(), QAbstractItemView::ExtendedSelection);
    EXPECT_EQ(list.item(0)->data(Qt::ForegroundRole), QVariant());
}

TEST_F(MessageListTest, TheTextsCanHaveAColourOfTheirOwn)
{
    // BetterListCellRenderer(Color).
    const QColor      red(0x80, 0, 0);
    const MessageList list({QStringLiteral("first"), QStringLiteral("second")}, red);
    ASSERT_EQ(list.count(), 2);
    EXPECT_EQ(list.item(0)->foreground().color(), red);
    EXPECT_EQ(list.item(1)->foreground().color(), red);
}

TEST_F(MessageListTest, AThemeColourFollowsThePalette)
{
    // ErrorWarningDialog's errors in DARK_ERROR, resolved again on a palette change (OpenRocket's
    // theme listeners).
    using Gui::Test::ScopedApplicationPalette;
    const ScopedApplicationPalette light(ScopedApplicationPalette::light());
    const MessageList              list({QStringLiteral("first"), QStringLiteral("second")},
                                        ThemeColors::Key::DARK_ERROR);
    EXPECT_EQ(list.textColorKey(), ThemeColors::Key::DARK_ERROR);
    const QColor lightError =
        ThemeColors::themeColor(ThemeColors::Key::DARK_ERROR, ThemeColors::Theme::LIGHT);
    EXPECT_EQ(list.item(0)->foreground().color(), lightError);
    EXPECT_EQ(list.item(1)->foreground().color(), lightError);
    const ScopedApplicationPalette dark(ScopedApplicationPalette::dark());
    QCoreApplication::sendPostedEvents();
    const QColor darkError =
        ThemeColors::themeColor(ThemeColors::Key::DARK_ERROR, ThemeColors::Theme::DARK);
    EXPECT_EQ(list.item(0)->foreground().color(), darkError);
    EXPECT_EQ(list.item(1)->foreground().color(), darkError);

    // A fixed colour or none has no key.
    EXPECT_EQ(MessageList(QStringList{QStringLiteral("x")}).textColorKey(), std::nullopt);
    EXPECT_EQ(MessageList(QStringList{QStringLiteral("x")}, QColor(1, 2, 3)).textColorKey(),
              std::nullopt);
}

TEST_F(MessageListTest, APressBelowTheLastRowClearsTheSelection)
{
    // ErrorWarningDialog: "Deselect items if clicked on blank region".
    MessageList list({QStringLiteral("first"), QStringLiteral("second")});
    list.resize(300, 200);
    list.show();
    list.setCurrentRow(1);
    ASSERT_EQ(list.selectedItems().size(), 1);
    const QPoint below(10, list.viewport()->height() - 2);
    ASSERT_EQ(list.itemAt(below), nullptr);
    QTest::mousePress(list.viewport(), Qt::LeftButton, Qt::NoModifier, below);
    QTest::mouseRelease(list.viewport(), Qt::LeftButton, Qt::NoModifier, below);
    EXPECT_TRUE(list.selectedItems().isEmpty());

    // A press on a row selects it.
    const QPoint first = list.visualItemRect(list.item(0)).center();
    QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier, first);
    ASSERT_EQ(list.selectedItems().size(), 1);
    EXPECT_EQ(list.selectedItems().front()->text(), QStringLiteral("first"));
}

}  // namespace

}  // namespace QtRocket::Gui
