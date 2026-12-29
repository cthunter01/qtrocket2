// The popup of a grouped, searchable combo box (Java: GroupableAndSearchableComboBox's groups and
// search popups), over items of the test's own. MaterialComboBoxTests and DataTypeComboBoxTests
// compare it, through its two owners, with OpenRocket's.

#include "QtRocket/gui/widgets/GroupedSearchPopup.h"

#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QScrollBar>
#include <QString>
#include <QTest>
#include <QWidget>
#include <QWidgetAction>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"
#include "WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using GroupedSearchPopupTest = Test::GuiTest;
using Test::OffscreenPopupWarnings;
using Test::RecordingGuardHook;
using Test::showActive;

/// An item of the test: its text, the key it sorts by and its group.
struct Item
{
    QString     text;
    std::string sortKey;
    std::size_t group{0};
};

/// The owner of a popup: a window with the popup as its child, over items of the test's own.
class Owner
{
public:
    /// The owner of a popup with the groups @p titles.
    explicit Owner(const std::vector<QString>& titles = {QStringLiteral("Fruit"),
                                                         QStringLiteral("Stone"),
                                                         QStringLiteral("Empty")})
      : m_popup(makeChild<GroupedSearchPopup>(&m_window, QStringLiteral("Search here"), titles,
                                              content()))
    {
        m_window.setObjectName(QStringLiteral("owner"));
    }

    [[nodiscard]] GroupedSearchPopup& popup() const noexcept { return *m_popup; }
    [[nodiscard]] QWidget&            window() noexcept { return m_window; }

    std::vector<Item> items{{.text = QStringLiteral("Banana"), .sortKey = "banana", .group = 0},
                            {.text = QStringLiteral("apple"), .sortKey = "apple", .group = 0},
                            {.text = QStringLiteral("(x) Cherry"), .sortKey = "cherry", .group = 1},
                            {.text = QStringLiteral("Avocado"), .sortKey = "avocado", .group = 1}};
    int               current{1};
    std::optional<std::size_t> currentGroup{0};
    std::vector<int>           chosen;
    /// Whether the popup was visible when an item was chosen.
    std::vector<bool> visibleWhenChosen;
    /// What a choice does besides being recorded.
    std::function<void()> onChoice;

private:
    [[nodiscard]] GroupedSearchPopup::Content content()
    {
        return {
            .itemCount = [this] { return static_cast<int>(items.size()); },
            .text      = [this](int item) { return items.at(static_cast<std::size_t>(item)).text; },
            .sortKey =
                [this](int item) { return items.at(static_cast<std::size_t>(item)).sortKey; },
            .groups =
                [this] {
                    std::vector<GroupedSearchPopup::Group> groups;
                    for (std::size_t group = 0; group < 3; ++group)
                    {
                        GroupedSearchPopup::Group entry{.group = group, .items = {}};
                        for (std::size_t item = 0; item < items.size(); ++item)
                        {
                            if (items.at(item).group == group)
                            {
                                entry.items.push_back(static_cast<int>(item));
                            }
                        }
                        if (!entry.items.empty())
                        {
                            groups.push_back(std::move(entry));
                        }
                    }
                    return groups;
                },
            .current      = [this] { return current; },
            .currentGroup = [this] { return currentGroup; },
            .choose =
                [this](int item) {
                    chosen.push_back(item);
                    visibleWhenChosen.push_back(m_popup->isVisible());
                    // A copy: the action may destroy this owner, and its own copy with it.
                    const std::function<void()> action = onChoice;
                    if (action)
                    {
                        action();
                    }
                },
        };
    }

    QWidget             m_window;
    GroupedSearchPopup* m_popup{nullptr};
};

/// Each visible submenu of @p popup: its title, " [checked]" when checked, and its items, "[x] "
/// before a checked one.
[[nodiscard]] std::vector<std::string> groupLines(const GroupedSearchPopup& popup)
{
    std::vector<std::string> lines;
    for (const QAction* action : popup.actions())
    {
        const QMenu* menu = action->menu();
        if (menu == nullptr || !action->isVisible())
        {
            continue;
        }
        QString line =
            action->text() + (action->isChecked() ? QStringLiteral(" [checked]") : QString());
        QString separator = QStringLiteral(": ");
        for (const QAction* item : menu->actions())
        {
            line +=
                separator + (item->isChecked() ? QStringLiteral("[x] ") : QString()) + item->text();
            separator = QStringLiteral(" | ");
        }
        lines.push_back(QtStrings::toUtf8(line));
    }
    return lines;
}

/// The rows of the search list of @p popup.
[[nodiscard]] std::vector<std::string> searchRows(const GroupedSearchPopup& popup)
{
    std::vector<std::string> rows;
    rows.reserve(static_cast<std::size_t>(popup.searchList().count()));
    for (int row = 0; row < popup.searchList().count(); ++row)
    {
        rows.push_back(QtStrings::toUtf8(popup.searchList().item(row)->text()));
    }
    return rows;
}

TEST_F(GroupedSearchPopupTest, NeedsEveryFunctionOfItsContent)
{
    const GroupedSearchPopup::Content content{
        .itemCount    = [] { return 0; },
        .text         = [](int) { return QString(); },
        .sortKey      = [](int) { return std::string(); },
        .groups       = [] { return std::vector<GroupedSearchPopup::Group>(); },
        .current      = [] { return -1; },
        .currentGroup = [] { return std::optional<std::size_t>(); },
        .choose       = nullptr,
    };
    EXPECT_THROW(
        static_cast<void>(GroupedSearchPopup(QString(), std::vector<QString>{}, content, nullptr)),
        BugError);
}

TEST_F(GroupedSearchPopupTest, MakesASubmenuPerGroupAndShowsThoseWithItems)
{
    Owner owner;
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    EXPECT_TRUE(owner.popup().isVisible());
    EXPECT_EQ(owner.popup().searchField().placeholderText(), QStringLiteral("Search here"));
    EXPECT_TRUE(owner.popup().searchField().hasFocus());
    EXPECT_FALSE(owner.popup().isSearching());
    EXPECT_EQ(groupLines(owner.popup()),
              (std::vector<std::string>{"Fruit [checked]: Banana | [x] apple",
                                        "Stone: (x) Cherry | Avocado"}));
    EXPECT_EQ(owner.popup().groupMenu(2).title(), QStringLiteral("Empty"));
    EXPECT_THROW(std::ignore = owner.popup().groupMenu(3), BugError);

    // The value's group is checked even when the value is none of the items.
    owner.current      = -1;
    owner.currentGroup = 2;
    owner.popup().refill();
    EXPECT_EQ(groupLines(owner.popup()),
              (std::vector<std::string>{"Fruit: Banana | apple", "Stone: (x) Cherry | Avocado"}));
    EXPECT_TRUE(owner.popup().groupMenu(2).menuAction()->isChecked());
    EXPECT_FALSE(owner.popup().groupMenu(2).menuAction()->isVisible());
}

TEST_F(GroupedSearchPopupTest, TheSearchSortsByTheKeyIgnoringCase)
{
    Owner owner;
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("A"));
    EXPECT_TRUE(owner.popup().isSearching());
    EXPECT_TRUE(groupLines(owner.popup()).empty());
    // Containing "a" ignoring case, sorted by the key: apple, avocado, banana.
    EXPECT_EQ(searchRows(owner.popup()),
              (std::vector<std::string>{"\u2713 apple", "Avocado", "Banana"}));
    EXPECT_EQ(owner.popup().searchRows(), (std::vector<int>{1, 3, 0}));
    EXPECT_EQ(owner.popup().searchList().currentRow(), 0);
    // The text is searched, the key sorts: "(x)" is in the text only.
    owner.popup().searchField().clear();
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("(X)"));
    EXPECT_EQ(searchRows(owner.popup()), (std::vector<std::string>{"(x) Cherry"}));
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("zz"));
    EXPECT_TRUE(searchRows(owner.popup()).empty());
    EXPECT_EQ(owner.popup().searchList().currentRow(), -1);
}

TEST_F(GroupedSearchPopupTest, ShowsAnAmpersandAsItIs)
{
    // Java's menus show a group's title and an item's text as they are (a custom data type's or
    // material's name may hold an '&'), where a QMenu would take the '&' for a shortcut's mark.
    Owner owner({QStringLiteral("Fruit & nuts"), QStringLiteral("Stone"), QStringLiteral("Empty")});
    owner.items.at(0).text = QStringLiteral("A & B");
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    const QMenu& fruit = owner.popup().groupMenu(0);
    EXPECT_EQ(fruit.title(), QStringLiteral("Fruit && nuts"));
    EXPECT_EQ(fruit.menuAction()->iconText(), QStringLiteral("Fruit & nuts"));
    ASSERT_FALSE(fruit.actions().isEmpty());
    EXPECT_EQ(fruit.actions().at(0)->text(), QStringLiteral("A && B"));
    // The text as the menu draws it, without the marks.
    EXPECT_EQ(fruit.actions().at(0)->iconText(), QStringLiteral("A & B"));
    // The search list shows the text itself.
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("&"));
    EXPECT_EQ(searchRows(owner.popup()), std::vector<std::string>{"A & B"});
}

TEST_F(GroupedSearchPopupTest, AnEmptySearchBringsTheGroupsBack)
{
    Owner owner;
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("b"));
    EXPECT_TRUE(owner.popup().searchList().isVisible());
    QTest::keyClick(&owner.popup().searchField(), Qt::Key_Backspace);
    EXPECT_FALSE(owner.popup().isSearching());
    EXPECT_FALSE(owner.popup().searchList().isVisible());
    EXPECT_EQ(groupLines(owner.popup()).size(), 2U);
}

TEST_F(GroupedSearchPopupTest, AChoiceClosesThePopupFirst)
{
    Owner owner;
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    owner.popup().groupMenu(1).actions().at(1)->trigger();  // Avocado
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("an"));
    QTest::keyClick(&owner.popup().searchField(), Qt::Key_Return);  // Banana
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("p"));
    Q_EMIT owner.popup().searchList().itemClicked(owner.popup().searchList().item(0));  // apple
    EXPECT_EQ(owner.chosen, (std::vector<int>{3, 0, 1}));
    EXPECT_EQ(owner.visibleWhenChosen, (std::vector<bool>{false, false, false}));
    EXPECT_FALSE(owner.popup().isVisible());
}

TEST_F(GroupedSearchPopupTest, AnErrorOfAChoiceIsReportedWithTheOwnersName)
{
    Owner owner;
    ASSERT_TRUE(showActive(owner.window()));
    owner.onChoice = [] { bug("a broken choice"); };
    const RecordingGuardHook     hook;
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    owner.popup().groupMenu(0).actions().at(0)->trigger();
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("owner"));
    EXPECT_EQ(owner.chosen, std::vector<int>{0});
}

TEST_F(GroupedSearchPopupTest, AChoiceMayDestroyThePopup)
{
    // The popup uses nothing of itself after it handed the item over (the owner's dialog may go
    // with the choice).
    auto owner = std::make_unique<Owner>();
    ASSERT_TRUE(showActive(owner->window()));
    const OffscreenPopupWarnings warnings;
    owner->onChoice = [&owner] { owner.reset(); };
    owner->popup().popUpBelow(owner->window());
    QTest::keyClicks(&owner->popup().searchField(), QStringLiteral("che"));
    Q_EMIT owner->popup().searchList().itemClicked(owner->popup().searchList().item(0));
    EXPECT_EQ(owner, nullptr);
}

TEST_F(GroupedSearchPopupTest, RefillsOnlyWhileOpen)
{
    Owner owner;
    ASSERT_TRUE(showActive(owner.window()));
    owner.popup().refill();  // closed: nothing filled
    EXPECT_TRUE(owner.popup().groupMenu(0).isEmpty());
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("a"));
    owner.items.push_back({.text = QStringLiteral("Apricot"), .sortKey = "apricot", .group = 1});
    owner.popup().refill();
    EXPECT_EQ(searchRows(owner.popup()),
              (std::vector<std::string>{"\u2713 apple", "Apricot", "Avocado", "Banana"}));
    EXPECT_EQ(owner.popup().groupMenu(1).actions().size(), 3);
}

/// Sixty items that a search for "item" finds, in this order.
[[nodiscard]] std::vector<Item> manyItems()
{
    std::vector<Item> items;
    for (int item = 0; item < 60; ++item)
    {
        const std::string text = std::format("item {:02}", item);
        items.push_back({.text = QtStrings::fromUtf8(text), .sortKey = text, .group = 0});
    }
    return items;
}

TEST_F(GroupedSearchPopupTest, TheRowUnderTheMouseIsHighlightedWithoutScrolling)
{
    // Java: mouseMoved() only sets highlightedListIdx and repaints.
    Owner owner;
    owner.items = manyItems();
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("item"));
    QCoreApplication::processEvents();
    QListWidget& list = owner.popup().searchList();
    // The last row that shows, cut off.
    const int height = list.sizeHintForRow(0);
    list.setFixedHeight((5 * height) + (height * 3 / 4) + (2 * list.frameWidth()));
    QCoreApplication::processEvents();
    const QRect  viewport = list.viewport()->rect();
    const QPoint bottom(viewport.width() / 2, viewport.bottom() - 1);
    const int    row = list.row(list.itemAt(bottom));
    ASSERT_GT(row, 1);
    ASSERT_FALSE(viewport.contains(list.visualItemRect(list.item(row))));
    QTest::mouseMove(list.viewport(), list.visualItemRect(list.item(row - 1)).center());
    EXPECT_EQ(list.currentRow(), row - 1);
    QTest::mouseMove(list.viewport(), bottom);
    EXPECT_EQ(list.currentRow(), row);
    EXPECT_EQ(list.verticalScrollBar()->value(), 0);
    owner.popup().hide();
}

/// Presses @p key twenty times in the search field of @p popup.
void pressTwentyTimes(const GroupedSearchPopup& popup, Qt::Key key)
{
    for (int press = 0; press < 20; ++press)
    {
        QTest::keyClick(&popup.searchField(), key);
    }
}

TEST_F(GroupedSearchPopupTest, TheKeysGoOnWhereTheMouseRestsOnTheList)
{
    Owner owner;
    owner.items = manyItems();
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("item"));
    QCoreApplication::processEvents();
    const QListWidget& list = owner.popup().searchList();
    QTest::mouseMove(list.viewport(), list.visualItemRect(list.item(3)).center());
    ASSERT_EQ(list.currentRow(), 3);
    pressTwentyTimes(owner.popup(), Qt::Key_Down);
    EXPECT_EQ(list.currentRow(), 23);
    EXPECT_GT(list.verticalScrollBar()->value(), 0);
    EXPECT_TRUE(list.viewport()->rect().contains(list.visualItemRect(list.item(23))));
    pressTwentyTimes(owner.popup(), Qt::Key_Up);
    EXPECT_EQ(list.currentRow(), 3);
    EXPECT_TRUE(list.viewport()->rect().contains(list.visualItemRect(list.item(3))));
}

// ------------------------------------------------------ the buttons below the groups (M5, M2)

/// Each visible entry of @p popup, in order: "field", "separator", "menu <title>", "button
/// <text>" or "list" (Java's groups popup: its components, the extra widgets after the menus).
[[nodiscard]] std::vector<std::string> entryLines(const GroupedSearchPopup& popup)
{
    std::vector<std::string> lines;
    for (const QAction* action : popup.actions())
    {
        if (!action->isVisible())
        {
            continue;
        }
        const auto* const    widgetAction = qobject_cast<const QWidgetAction*>(action);
        const QWidget* const widget =
            widgetAction != nullptr ? widgetAction->defaultWidget() : nullptr;
        if (action->menu() != nullptr)
        {
            lines.push_back("menu " + QtStrings::toUtf8(action->text()));
        }
        else if (action->isSeparator())
        {
            lines.emplace_back("separator");
        }
        else if (widget == &popup.searchField())
        {
            lines.emplace_back("field");
        }
        else if (widget == &popup.searchList())
        {
            lines.emplace_back("list");
        }
        else if (const auto* const button =
                     widget != nullptr ? widget->findChild<QPushButton*>() : nullptr)
        {
            lines.push_back("button " + QtStrings::toUtf8(button->text()));
        }
        else
        {
            lines.emplace_back("other");
        }
    }
    return lines;
}

/// Records each click of a button, with whether the popup was visible then.
struct ButtonClicks
{
    std::vector<std::string> clicked;
    std::vector<bool>        visibleWhenClicked;
};

/// The action of a button named @p name: records the click in @p clicks.
[[nodiscard]] std::function<void()> recordClick(ButtonClicks& clicks, std::string name,
                                                const GroupedSearchPopup& popup)
{
    return [&clicks, name = std::move(name), &popup] {
        clicks.clicked.push_back(name);
        clicks.visibleWhenClicked.push_back(popup.isVisible());
    };
}

TEST_F(GroupedSearchPopupTest, TheButtonsFollowTheGroups)
{
    // Java: the extra widgets of the groups popup come after its submenus.
    Owner        owner;
    ButtonClicks clicks;
    QPushButton& one = owner.popup().addButton(QStringLiteral("One"), QStringLiteral("oneButton"),
                                               recordClick(clicks, "one", owner.popup()));
    QPushButton& two = owner.popup().addButton(QStringLiteral("Two"), QStringLiteral("twoButton"),
                                               recordClick(clicks, "two", owner.popup()));
    EXPECT_EQ(owner.popup().buttons(), (std::vector<QPushButton*>{&one, &two}));
    EXPECT_EQ(one.objectName(), QStringLiteral("oneButton"));
    EXPECT_EQ(two.text(), QStringLiteral("Two"));
    EXPECT_FALSE(one.autoDefault());
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    EXPECT_EQ(entryLines(owner.popup()),
              (std::vector<std::string>{"field", "separator", "menu Fruit", "menu Stone",
                                        "button One", "button Two"}));
    EXPECT_TRUE(one.isVisible());
    EXPECT_TRUE(one.isEnabled());
    EXPECT_TRUE(two.isVisible());
    // The groups and the buttons are still the groups popup's alone: no button in the search.
    EXPECT_EQ(groupLines(owner.popup()),
              (std::vector<std::string>{"Fruit [checked]: Banana | [x] apple",
                                        "Stone: (x) Cherry | Avocado"}));
    EXPECT_TRUE(clicks.clicked.empty());
}

TEST_F(GroupedSearchPopupTest, TheButtonsAreHiddenWhileSearching)
{
    // Java's search popup has the search field and the list only.
    Owner              owner;
    ButtonClicks       clicks;
    const QPushButton& one =
        owner.popup().addButton(QStringLiteral("One"), QStringLiteral("oneButton"),
                                recordClick(clicks, "one", owner.popup()));
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("a"));
    EXPECT_EQ(entryLines(owner.popup()), (std::vector<std::string>{"field", "separator", "list"}));
    EXPECT_FALSE(one.isVisible());
    QTest::keyClick(&owner.popup().searchField(), Qt::Key_Backspace);
    EXPECT_EQ(
        entryLines(owner.popup()),
        (std::vector<std::string>{"field", "separator", "menu Fruit", "menu Stone", "button One"}));
    EXPECT_TRUE(one.isVisible());
    // Opened again while searching: the groups popup with its button.
    QTest::keyClicks(&owner.popup().searchField(), QStringLiteral("b"));
    owner.popup().hide();
    owner.popup().popUpBelow(owner.window());
    EXPECT_TRUE(one.isVisible());
}

TEST_F(GroupedSearchPopupTest, AButtonKeepsItsWidthAtTheLeft)
{
    // Java: a JButton in the popup's BoxLayout keeps its preferred width, left-aligned.
    Owner              owner;
    ButtonClicks       clicks;
    const QPushButton& one =
        owner.popup().addButton(QStringLiteral("1"), QStringLiteral("oneButton"),
                                recordClick(clicks, "one", owner.popup()));
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    const QWidget* const row = one.parentWidget();
    ASSERT_NE(row, nullptr);
    EXPECT_EQ(one.x(), 0);
    EXPECT_EQ(one.width(), one.sizeHint().width());
    EXPECT_LT(one.width(), row->width());
    EXPECT_EQ(row->width(), owner.popup().searchField().width());
}

TEST_F(GroupedSearchPopupTest, AButtonClosesThePopupFirst)
{
    Owner        owner;
    ButtonClicks clicks;
    QPushButton& one = owner.popup().addButton(QStringLiteral("One"), QStringLiteral("oneButton"),
                                               recordClick(clicks, "one", owner.popup()));
    QPushButton& two = owner.popup().addButton(QStringLiteral("Two"), QStringLiteral("twoButton"),
                                               recordClick(clicks, "two", owner.popup()));
    ASSERT_TRUE(showActive(owner.window()));
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    QTest::mouseClick(&two, Qt::LeftButton);
    EXPECT_FALSE(owner.popup().isVisible());
    owner.popup().popUpBelow(owner.window());
    one.click();
    EXPECT_FALSE(owner.popup().isVisible());
    EXPECT_EQ(clicks.clicked, (std::vector<std::string>{"two", "one"}));
    EXPECT_EQ(clicks.visibleWhenClicked, (std::vector<bool>{false, false}));
    EXPECT_TRUE(owner.chosen.empty());
}

TEST_F(GroupedSearchPopupTest, AnErrorOfAButtonIsReportedWithTheOwnersName)
{
    Owner        owner;
    QPushButton& broken = owner.popup().addButton(QStringLiteral("Broken"), QStringLiteral("x"),
                                                  [] { bug("a broken button"); });
    ASSERT_TRUE(showActive(owner.window()));
    const RecordingGuardHook     hook;
    const OffscreenPopupWarnings warnings;
    owner.popup().popUpBelow(owner.window());
    broken.click();
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("owner"));
    EXPECT_FALSE(owner.popup().isVisible());
}

TEST_F(GroupedSearchPopupTest, AButtonMayDestroyThePopup)
{
    // The popup uses nothing of itself after it called the button's action (proved under ASan).
    auto         owner   = std::make_unique<Owner>();
    QPushButton& destroy = owner->popup().addButton(QStringLiteral("Destroy"), QStringLiteral("x"),
                                                    [&owner] { owner.reset(); });
    ASSERT_TRUE(showActive(owner->window()));
    const OffscreenPopupWarnings warnings;
    owner->popup().popUpBelow(owner->window());
    destroy.click();
    EXPECT_EQ(owner, nullptr);
}

TEST_F(GroupedSearchPopupTest, AButtonNeedsItsAction)
{
    const Owner owner;
    EXPECT_THROW(static_cast<void>(owner.popup().addButton(QStringLiteral("None"), QString(), {})),
                 BugError);
    EXPECT_TRUE(owner.popup().buttons().empty());
}

}  // namespace

}  // namespace QtRocket::Gui
