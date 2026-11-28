// The menu button of three vertical dots (Java: KebabMenu, swing gui/widgets/KebabMenu.java; the
// configuration dialog's header menu, RocketComponentConfig.java:225-260).

#include "QtRocket/gui/widgets/KebabMenu.h"

#include <QAction>
#include <QHBoxLayout>
#include <QImage>
#include <QMenu>
#include <QPoint>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QTest>
#include <QToolButton>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"
#include "WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using KebabMenuTest = Test::GuiTest;
using Test::OffscreenPopupWarnings;
using Test::showActive;

/// A window with a kebab menu of the actions "Scale..." and "Export as SVG...", which the window
/// owns, between them a separator (Java's menu but for OBJ, which QtRocket has not).
struct KebabWindow
{
    QWidget    window;
    KebabMenu* menu{makeChild<KebabMenu>(&window)};
    QAction*   scale{makeChild<QAction>(&window, QStringLiteral("Scale..."))};
    QAction*   svg{makeChild<QAction>(&window, QStringLiteral("Export as SVG..."))};

    KebabWindow()
    {
        auto* layout = makeChild<QHBoxLayout>(&window);
        layout->addWidget(menu);
        layout->addStretch(1);
    }
};

TEST_F(KebabMenuTest, IsAButtonOfTheMoreOptionsIconAlone)
{
    // Java: setText(null), Icons.MORE_OPTIONS, focusable; no arrow (a JMenu painted as a button).
    QWidget          window;
    const KebabMenu& menu = *makeChild<KebabMenu>(&window);
    EXPECT_EQ(menu.objectName(), QStringLiteral("kebabMenu"));
    EXPECT_TRUE(menu.text().isEmpty());
    // The same icon: it draws the same (Icons::icon() makes a new one each time).
    EXPECT_EQ(menu.icon().pixmap(QSize(16, 16)).toImage(),
              Icons::icon(Icons::Id::MORE_OPTIONS).pixmap(QSize(16, 16)).toImage());
    EXPECT_FALSE(menu.icon().isNull());
    EXPECT_EQ(menu.toolButtonStyle(), Qt::ToolButtonIconOnly);
    EXPECT_EQ(menu.focusPolicy(), Qt::StrongFocus);
    EXPECT_EQ(menu.menu(), nullptr);  // QToolButton's own menu would draw an arrow
    EXPECT_EQ(menu.popupMenu().objectName(), QStringLiteral("popupMenu"));
    EXPECT_EQ(menu.popupMenu().parent(), &menu);
    EXPECT_TRUE(menu.popupMenu().actions().isEmpty());
    EXPECT_TRUE(menu.popupMenu().separatorsCollapsible());
    // A JMenuItem shows its action's tooltip (SHORT_DESCRIPTION); a QMenu only when asked to.
    EXPECT_TRUE(menu.popupMenu().toolTipsVisible());
}

TEST_F(KebabMenuTest, HoldsTheCallersActionsInOrder)
{
    // Java: menu.add(new JMenuItem(action)), menu.addSeparator().
    const KebabWindow kebab;
    const QMenu&      popup = kebab.menu->popupMenu();
    kebab.menu->addMenuItem(kebab.scale);
    const QAction* separator = kebab.menu->addMenuSeparator();
    kebab.menu->addMenuItem(kebab.svg);
    ASSERT_EQ(popup.actions().size(), 3);
    EXPECT_EQ(popup.actions().at(0), kebab.scale);
    EXPECT_EQ(popup.actions().at(1), separator);
    EXPECT_TRUE(separator->isSeparator());
    EXPECT_EQ(popup.actions().at(2), kebab.svg);
    // The caller's actions stay the caller's.
    EXPECT_EQ(kebab.scale->parent(), &kebab.window);
    EXPECT_EQ(kebab.svg->parent(), &kebab.window);
    EXPECT_THROW(kebab.menu->addMenuItem(nullptr), BugError);
}

TEST_F(KebabMenuTest, AClickShowsTheMenuBelowTheButtonWhichLooksPressedMeanwhile)
{
    // Java: on the release, getPopupMenu().show(invoker, 0, getHeight()); the model pressed and
    // armed while the popup is visible.
    KebabWindow kebab;
    kebab.menu->addMenuItem(kebab.scale);
    ASSERT_TRUE(showActive(kebab.window));
    QMenu& popup = kebab.menu->popupMenu();
    {
        const OffscreenPopupWarnings warnings;
        QTest::mouseClick(kebab.menu, Qt::LeftButton);
        EXPECT_TRUE(popup.isVisible());
        EXPECT_EQ(popup.pos(), kebab.menu->mapToGlobal(QPoint(0, kebab.menu->height())));
        EXPECT_TRUE(kebab.menu->isDown());
        // Shown already: nothing.
        kebab.menu->showPopup();
        EXPECT_TRUE(popup.isVisible());
        popup.hide();
    }
    EXPECT_FALSE(kebab.menu->isDown());
}

TEST_F(KebabMenuTest, AChosenItemTriggersTheCallersActionAndClosesTheMenu)
{
    KebabWindow kebab;
    kebab.menu->addMenuItem(kebab.scale);
    ASSERT_TRUE(showActive(kebab.window));
    const QSignalSpy triggered(kebab.scale, &QAction::triggered);
    QMenu&           popup = kebab.menu->popupMenu();
    {
        const OffscreenPopupWarnings warnings;
        kebab.menu->showPopup();
        ASSERT_TRUE(popup.isVisible());
        const QPoint item = popup.actionGeometry(kebab.scale).center();
        QTest::mouseClick(&popup, Qt::LeftButton, Qt::NoModifier, item);
    }
    EXPECT_EQ(triggered.count(), 1);
    EXPECT_FALSE(popup.isVisible());
    EXPECT_FALSE(kebab.menu->isDown());
}

TEST_F(KebabMenuTest, APressOnTheButtonClosesTheShownMenuWithoutShowingItAgain)
{
    // Java: mousePressed() hides a visible popup, and the release does not show it again. In Qt
    // the press goes to the menu, which closes and does not hand the press on to the button.
    KebabWindow kebab;
    kebab.menu->addMenuItem(kebab.scale);
    ASSERT_TRUE(showActive(kebab.window));
    QMenu& popup = kebab.menu->popupMenu();
    {
        const OffscreenPopupWarnings warnings;
        kebab.menu->showPopup();
        ASSERT_TRUE(popup.isVisible());
        const QPoint onButton =
            popup.mapFromGlobal(kebab.menu->mapToGlobal(kebab.menu->rect().center()));
        ASSERT_FALSE(popup.rect().contains(onButton));
        QTest::mousePress(&popup, Qt::LeftButton, Qt::NoModifier, onButton);
        EXPECT_FALSE(popup.isVisible());
        EXPECT_TRUE(popup.testAttribute(Qt::WA_NoMouseReplay));
    }
    EXPECT_FALSE(kebab.menu->isDown());
}

TEST_F(KebabMenuTest, ATrailingSeparatorIsNotShown)
{
    // Milestone 5's menu: Scale... alone, Java's separator before its export items hidden
    // (QMenu's separatorsCollapsible) while "Export as SVG..." is missing.
    KebabWindow kebab;
    kebab.menu->addMenuItem(kebab.scale);
    QAction* separator = kebab.menu->addMenuSeparator();
    ASSERT_TRUE(showActive(kebab.window));
    QMenu& popup = kebab.menu->popupMenu();
    {
        const OffscreenPopupWarnings warnings;
        kebab.menu->showPopup();
        EXPECT_FALSE(popup.actionGeometry(kebab.scale).isEmpty());
        EXPECT_TRUE(popup.actionGeometry(separator).isEmpty());
        popup.hide();
    }
    // With an item after it, it is shown.
    kebab.menu->addMenuItem(kebab.svg);
    {
        const OffscreenPopupWarnings warnings;
        kebab.menu->showPopup();
        EXPECT_FALSE(popup.actionGeometry(separator).isEmpty());
        popup.hide();
    }
}

TEST_F(KebabMenuTest, TheSpaceKeyShowsTheMenu)
{
    KebabWindow kebab;
    kebab.menu->addMenuItem(kebab.scale);
    ASSERT_TRUE(showActive(kebab.window));
    QMenu& popup = kebab.menu->popupMenu();
    {
        const OffscreenPopupWarnings warnings;
        QTest::keyClick(kebab.menu, Qt::Key_Space);
        EXPECT_TRUE(popup.isVisible());
        popup.hide();
    }
    EXPECT_FALSE(kebab.menu->isDown());
}

}  // namespace

}  // namespace QtRocket::Gui
