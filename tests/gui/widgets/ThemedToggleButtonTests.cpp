// The toggle button whose icon greys while it is off (Java: ThemedToggleButton, swing
// gui/widgets/ThemedToggleButton.java). The icons are compared with the coloured icon's own
// pixmaps (Qt draws both: no pixel of either is pinned).

#include "QtRocket/gui/widgets/ThemedToggleButton.h"

#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QPoint>
#include <QSignalSpy>
#include <QSize>
#include <QString>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/Icons.h"
#include "ScopedApplicationPalette.h"

namespace QtRocket::Gui
{

namespace
{

using ThemedToggleButtonTest = Test::GuiTest;

/// The size the icons are compared at.
constexpr QSize kIconSize{16, 16};

/// The image of @p icon at kIconSize in @p mode and @p state, at a device pixel ratio of 1.
[[nodiscard]] QImage iconImage(const QIcon& icon, QIcon::Mode mode, QIcon::State state)
{
    return icon.pixmap(kIconSize, 1.0, mode, state).toImage();
}

TEST_F(ThemedToggleButtonTest, IsACheckableButtonWithATextAndAnIcon)
{
    // Java: a JToggleButton(text) with setSelectedIcon(icon); unselected at first.
    const QIcon              ruler = Icons::icon(Icons::Id::RULER);
    const ThemedToggleButton button(QStringLiteral("Calipers"), ruler, nullptr);
    EXPECT_TRUE(button.isCheckable());
    EXPECT_FALSE(button.isChecked());
    EXPECT_EQ(button.text(), QStringLiteral("Calipers"));
    EXPECT_FALSE(button.icon().isNull());
    EXPECT_EQ(button.selectedIcon().cacheKey(), ruler.cacheKey());

    const ThemedToggleButton plain(QStringLiteral("Snap"), nullptr);
    EXPECT_TRUE(plain.isCheckable());
    EXPECT_TRUE(plain.icon().isNull());
    EXPECT_TRUE(plain.selectedIcon().isNull());

    const ThemedToggleButton iconOnly(ruler, nullptr);
    EXPECT_TRUE(iconOnly.text().isEmpty());
    EXPECT_FALSE(iconOnly.icon().isNull());

    const ThemedToggleButton empty(nullptr);
    EXPECT_TRUE(empty.isCheckable());
    EXPECT_TRUE(empty.text().isEmpty());
    EXPECT_TRUE(empty.icon().isNull());
}

TEST_F(ThemedToggleButtonTest, ShowsTheColouredIconSelectedAndItsGreyedVersionUnselected)
{
    // Java: setSelectedIcon(colored) and setIcon(getDisabledIcon(this, colored)).
    const QIcon              snap = Icons::icon(Icons::Id::SNAP);
    const ThemedToggleButton button(QStringLiteral("Snap"), snap, nullptr);
    const QIcon&             shown = button.icon();
    EXPECT_EQ(iconImage(shown, QIcon::Normal, QIcon::On),
              iconImage(snap, QIcon::Normal, QIcon::On));
    EXPECT_EQ(iconImage(shown, QIcon::Normal, QIcon::Off),
              iconImage(snap, QIcon::Disabled, QIcon::Off));
    EXPECT_NE(iconImage(shown, QIcon::Normal, QIcon::Off),
              iconImage(snap, QIcon::Normal, QIcon::Off));
    // The focus's and the hover's modes are greyed as well while unselected.
    EXPECT_EQ(iconImage(shown, QIcon::Active, QIcon::Off),
              iconImage(snap, QIcon::Disabled, QIcon::Off));
    EXPECT_EQ(iconImage(shown, QIcon::Active, QIcon::On),
              iconImage(snap, QIcon::Active, QIcon::On));
    // A disabled button: the greyed icon in both states.
    EXPECT_EQ(iconImage(shown, QIcon::Disabled, QIcon::On),
              iconImage(snap, QIcon::Disabled, QIcon::On));
    EXPECT_EQ(iconImage(shown, QIcon::Disabled, QIcon::Off),
              iconImage(snap, QIcon::Disabled, QIcon::Off));
    EXPECT_EQ(shown.actualSize(kIconSize, QIcon::Normal, QIcon::Off),
              snap.actualSize(kIconSize, QIcon::Normal, QIcon::Off));
}

TEST_F(ThemedToggleButtonTest, TheGreyedIconFollowsThePalette)
{
    // The icon is drawn anew from the coloured one (Java makes the grey icon once).
    const QIcon                               ruler = Icons::icon(Icons::Id::RULER);
    const ThemedToggleButton                  button(ruler, nullptr);
    const Gui::Test::ScopedApplicationPalette light(Gui::Test::ScopedApplicationPalette::light());
    const QImage lightOff = iconImage(button.icon(), QIcon::Normal, QIcon::Off);
    EXPECT_EQ(lightOff, iconImage(ruler, QIcon::Disabled, QIcon::Off));
    const Gui::Test::ScopedApplicationPalette dark(Gui::Test::ScopedApplicationPalette::dark());
    EXPECT_EQ(iconImage(button.icon(), QIcon::Normal, QIcon::Off),
              iconImage(ruler, QIcon::Disabled, QIcon::Off));
    EXPECT_NE(iconImage(button.icon(), QIcon::Normal, QIcon::Off), lightOff);
}

TEST_F(ThemedToggleButtonTest, AClickTogglesItAndAPlainIconShowsInBothStates)
{
    ThemedToggleButton button(QStringLiteral("Calipers"), Icons::icon(Icons::Id::RULER), nullptr);
    button.resize(button.sizeHint());
    const QSignalSpy toggled(&button, &ThemedToggleButton::toggled);
    QTest::mouseClick(&button, Qt::LeftButton, Qt::NoModifier, QPoint(4, 4));
    EXPECT_TRUE(button.isChecked());
    QTest::mouseClick(&button, Qt::LeftButton, Qt::NoModifier, QPoint(4, 4));
    EXPECT_FALSE(button.isChecked());
    EXPECT_EQ(toggled.count(), 2);

    // A plain setIcon() shows its icon in both states (the documented deviation: Java's keeps
    // the selected icon), and selectedIcon() still names the ruler; setSelectedIcon() again
    // greys the unselected state again.
    const QIcon help = Icons::icon(Icons::Id::HELP_ABOUT);
    button.setIcon(help);
    EXPECT_EQ(iconImage(button.icon(), QIcon::Normal, QIcon::Off),
              iconImage(help, QIcon::Normal, QIcon::Off));
    EXPECT_EQ(iconImage(button.icon(), QIcon::Normal, QIcon::On),
              iconImage(help, QIcon::Normal, QIcon::On));
    EXPECT_EQ(iconImage(button.selectedIcon(), QIcon::Normal, QIcon::On),
              iconImage(Icons::icon(Icons::Id::RULER), QIcon::Normal, QIcon::On));
    button.setSelectedIcon(help);
    EXPECT_EQ(iconImage(button.icon(), QIcon::Normal, QIcon::Off),
              iconImage(help, QIcon::Disabled, QIcon::Off));
    EXPECT_EQ(button.selectedIcon().cacheKey(), help.cacheKey());
    // A null icon gives a null icon.
    button.setSelectedIcon(QIcon());
    EXPECT_TRUE(button.icon().isNull());
    EXPECT_TRUE(ThemedToggleButton::toggleIcon(QIcon()).isNull());
}

}  // namespace

}  // namespace QtRocket::Gui
