// The UI page of the preferences dialog (UIPreferencesPanel): the theme box, the UI scale, the
// font size, the restart notice and the preview, over a store of the test's, the themes applied
// through a RecordingThemeController (never the real theme). What OpenRocket's page shows and does
// is ui_preferences_panel_golden_tests.cpp's.

#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QGuiApplication>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRect>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/dialogs/UIPreviewPanel.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/UIPreferencesPanelTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using UIPreferencesPanelTest = Gui::Test::GuiTest;
using Theme                  = ThemeController::Theme;
using Gui::Test::UiPreferencesPage;

/// A default font size of the tests' own, which no platform font decides.
constexpr int kDefaultFontSize = 11;

/// The restart notice.
[[nodiscard]] QString restartNotice()
{
    return QStringLiteral("You must restart QtRocket for the UI changes to take effect.");
}

/// The items of @p combo.
[[nodiscard]] QStringList itemTexts(const QComboBox& combo)
{
    QStringList items;
    for (int index = 0; index < combo.count(); ++index)
    {
        items.append(combo.itemText(index));
    }
    return items;
}

/// The theme box's current item when the store holds @p stored (nothing for nullopt).
[[nodiscard]] QString shownThemeFor(const std::optional<std::string>& stored)
{
    UiPreferencesPage page;
    if (stored.has_value())
    {
        page.preferences().putString(PreferenceKeys::kUiTheme, *stored);
    }
    return page.make(kDefaultFontSize).themesCombo().currentText();
}

/// The index of the item @p text in the theme box of @p page.
[[nodiscard]] int themeIndex(const UIPreferencesPanel& page, const QString& text)
{
    return page.themesCombo().findText(text);
}

/// The point sizes of the preview's widgets but the heading, in their order.
[[nodiscard]] std::vector<int> previewTextSizes(const UIPreviewPanel& preview)
{
    std::vector<int> sizes;
    for (const QWidget* const widget : std::array<const QWidget*, 6>{
             &preview.normalText(), &preview.button(), &preview.textField(), &preview.comboBox(),
             &preview.spinner(), &preview.checkBox()})
    {
        sizes.push_back(widget->font().pointSize());
    }
    return sizes;
}

TEST_F(UIPreferencesPanelTest, TheThemesAreInTheOrderOfTheirTexts)
{
    EXPECT_EQ(UIPreferencesPanel::themesInOrder(),
              (std::array<Theme, 3>{Theme::AUTO, Theme::DARK, Theme::LIGHT}));
    EXPECT_EQ(UIPreferencesPanel::themeText(Theme::AUTO), QStringLiteral("Auto (detect)"));
    EXPECT_EQ(UIPreferencesPanel::themeText(Theme::LIGHT), QStringLiteral("Light"));
    EXPECT_EQ(UIPreferencesPanel::themeText(Theme::DARK), QStringLiteral("Dark"));
}

TEST_F(UIPreferencesPanelTest, TheThemeBoxShowsTheStoredTheme)
{
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    EXPECT_EQ(itemTexts(panel.themesCombo()),
              (QStringList{QStringLiteral("Auto (detect)"), QStringLiteral("Dark"),
                           QStringLiteral("Light")}));
    EXPECT_EQ(panel.selectedTheme(), Theme::AUTO);
    EXPECT_EQ(shownThemeFor(std::nullopt), QStringLiteral("Auto (detect)"));
    EXPECT_EQ(shownThemeFor("AUTO"), QStringLiteral("Auto (detect)"));
    EXPECT_EQ(shownThemeFor("LIGHT"), QStringLiteral("Light"));
    EXPECT_EQ(shownThemeFor("DARK"), QStringLiteral("Dark"));
    // OpenRocket's Dark, high-contrast, which QtRocket does not have, and any other text.
    EXPECT_EQ(shownThemeFor("DARK_CONTRAST"), QStringLiteral("Auto (detect)"));
    EXPECT_EQ(shownThemeFor("dark"), QStringLiteral("Auto (detect)"));
}

TEST_F(UIPreferencesPanelTest, ChoosingAThemeStoresItAndAppliesItAtOnce)
{
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    Gui::Test::chooseItem(panel.themesCombo(), themeIndex(panel, QStringLiteral("Dark")));
    EXPECT_EQ(page.preferences().get(PreferenceKeys::kUiTheme), "DARK");
    EXPECT_EQ(page.themeController().appliedThemes(), std::vector<Theme>{Theme::DARK});
    EXPECT_EQ(panel.selectedTheme(), Theme::DARK);
    // The theme shown chosen again: stored and applied again, as Java's combo box fires its
    // action every time (the application's controller ignores the theme in force).
    Gui::Test::chooseItem(panel.themesCombo(), themeIndex(panel, QStringLiteral("Dark")));
    EXPECT_EQ(page.themeController().appliedThemes(),
              (std::vector<Theme>{Theme::DARK, Theme::DARK}));
    Gui::Test::chooseItem(panel.themesCombo(), themeIndex(panel, QStringLiteral("Auto (detect)")));
    EXPECT_EQ(page.preferences().get(PreferenceKeys::kUiTheme), "AUTO");
    EXPECT_EQ(page.themeController().currentTheme(), Theme::AUTO);
    // The theme applies at once: no restart.
    EXPECT_FALSE(panel.needsRestart());
    EXPECT_TRUE(panel.restartLabel().text().isEmpty());
}

TEST_F(UIPreferencesPanelTest, WithoutAThemeControllerAChosenThemeIsStoredOnly)
{
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize, false);
    Gui::Test::chooseItem(panel.themesCombo(), themeIndex(panel, QStringLiteral("Light")));
    EXPECT_EQ(page.preferences().get(PreferenceKeys::kUiTheme), "LIGHT");
    EXPECT_TRUE(page.themeController().appliedThemes().empty());
}

TEST_F(UIPreferencesPanelTest, ThePageStoresNothingWhenItOpens)
{
    UiPreferencesPage page;
    page.make(kDefaultFontSize);
    EXPECT_FALSE(page.preferences().get(PreferenceKeys::kUiTheme).has_value());
    EXPECT_FALSE(page.preferences().get(GuiPreferenceKeys::kUiScaling).has_value());
    EXPECT_FALSE(page.preferences().get(GuiPreferenceKeys::kUiFontSize).has_value());
    EXPECT_TRUE(page.themeController().appliedThemes().empty());
}

TEST_F(UIPreferencesPanelTest, TheUiScaleShowsTwoDecimalsAndStepsByFiveHundredths)
{
    UiPreferencesPage page;
    UiPreferences::setUiScale(page.preferences(), 1.5);
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    EXPECT_EQ(panel.uiScaleSpinner().text(), QStringLiteral("1.50"));
    DoubleBinding& scale = *panel.uiScaleBinding();
    EXPECT_TRUE(scale.stepUp());
    EXPECT_DOUBLE_EQ(UiPreferences::uiScale(page.preferences()), 1.55);
    EXPECT_EQ(panel.uiScaleSpinner().text(), QStringLiteral("1.55"));
    EXPECT_TRUE(scale.commitText("1/2+1/4"));
    EXPECT_DOUBLE_EQ(UiPreferences::uiScale(page.preferences()), 0.75);
    EXPECT_EQ(panel.uiScaleSpinner().text(), QStringLiteral("0.75"));
    // Clamped to 0.5 to 2.0, and no step beyond.
    EXPECT_TRUE(scale.setUnitValue(0.1));
    EXPECT_DOUBLE_EQ(UiPreferences::uiScale(page.preferences()), 0.5);
    EXPECT_FALSE(scale.stepDown());
    EXPECT_TRUE(scale.setUnitValue(7.0));
    EXPECT_EQ(panel.uiScaleSpinner().text(), QStringLiteral("2.00"));
    EXPECT_FALSE(scale.stepUp());
}

TEST_F(UIPreferencesPanelTest, TheFontSizeShowsTheStoredSizeOrTheDefault)
{
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    EXPECT_EQ(panel.defaultFontSize(), kDefaultFontSize);
    EXPECT_EQ(panel.fontSizeSpinner().text(), QStringLiteral("11"));
    IntBinding& size = *panel.fontSizeBinding();
    EXPECT_TRUE(size.stepUp());
    EXPECT_EQ(UiPreferences::storedFontSize(page.preferences()), 12);
    // Clamped to 5 to 25 (Java's IntegerModel(..., 5, 25)).
    EXPECT_TRUE(size.setSpinnerValue(40));
    EXPECT_EQ(page.preferences().get(GuiPreferenceKeys::kUiFontSize), "25");
    EXPECT_EQ(panel.fontSizeSpinner().text(), QStringLiteral("25"));
    EXPECT_TRUE(size.setSpinnerValue(1));
    EXPECT_EQ(page.preferences().get(GuiPreferenceKeys::kUiFontSize), "5");

    UiPreferencesPage stored;
    UiPreferences::setFontSize(stored.preferences(), 17);
    EXPECT_EQ(stored.make(kDefaultFontSize).fontSizeSpinner().text(), QStringLiteral("17"));
}

TEST_F(UIPreferencesPanelTest, TheDialogsCommitStoresTypedValues)
{
    // The preferences dialog commits its scope before Apply and OK (a button that takes no focus
    // leaves an edit pending).
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    ASSERT_TRUE(Gui::Test::showActive(*panel.window()));
    Gui::Test::typeInto(panel.uiScaleSpinner(), QStringLiteral("1.3"));
    Gui::Test::typeInto(panel.fontSizeSpinner(), QStringLiteral("14"));
    EXPECT_TRUE(page.scope().commitAll());
    EXPECT_DOUBLE_EQ(UiPreferences::uiScale(page.preferences()), 1.3);
    EXPECT_EQ(UiPreferences::storedFontSize(page.preferences()), 14);
    EXPECT_EQ(panel.uiScaleSpinner().text(), QStringLiteral("1.30"));
    EXPECT_EQ(panel.restartLabel().text(), restartNotice());
    EXPECT_EQ(panel.previewPanel().previewFontSize(), 14);
}

TEST_F(UIPreferencesPanelTest, TheDefaultFontSizeIsTheApplicationFonts)
{
    const int size = QGuiApplication::font().pointSize();
    EXPECT_EQ(UIPreferencesPanel::applicationFontSize(),
              size > 0 ? size : GuiPreferenceKeys::kUiFontSizeFallback);
    UiPreferencesPage page;
    EXPECT_THROW(static_cast<void>(page.make(0)), BugError);
}

TEST_F(UIPreferencesPanelTest, TheRestartNoticeShowsWhileTheScaleOrTheFontSizeDiffer)
{
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    EXPECT_FALSE(panel.needsRestart());
    EXPECT_TRUE(panel.restartLabel().text().isEmpty());
    EXPECT_EQ(panel.restartLabel().fontColorKey(), ThemeColors::Key::DARK_ERROR);

    EXPECT_TRUE(panel.uiScaleBinding()->setUnitValue(1.25));
    EXPECT_TRUE(panel.needsRestart());
    EXPECT_EQ(panel.restartLabel().text(), restartNotice());
    EXPECT_TRUE(panel.uiScaleBinding()->setUnitValue(1.0));
    EXPECT_TRUE(panel.restartLabel().text().isEmpty());

    EXPECT_TRUE(panel.fontSizeBinding()->setSpinnerValue(kDefaultFontSize + 1));
    EXPECT_EQ(panel.restartLabel().text(), restartNotice());
    EXPECT_TRUE(panel.fontSizeBinding()->setSpinnerValue(kDefaultFontSize));
    // Back to the size the page opened with, now stored: nothing to restart for.
    EXPECT_EQ(UiPreferences::storedFontSize(page.preferences()), kDefaultFontSize);
    EXPECT_TRUE(panel.restartLabel().text().isEmpty());
}

TEST_F(UIPreferencesPanelTest, FontSizesTheStartAppliesAlikeNeedNoRestart)
{
    // 5 to 8 all give 8 points at the next start (Java: getUIFontSize()'s Math.max(8, ...)).
    UiPreferencesPage page;
    UiPreferences::setFontSize(page.preferences(), 5);
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    EXPECT_TRUE(panel.fontSizeBinding()->setSpinnerValue(7));
    EXPECT_FALSE(panel.needsRestart());
    EXPECT_TRUE(panel.fontSizeBinding()->setSpinnerValue(9));
    EXPECT_TRUE(panel.needsRestart());
}

TEST_F(UIPreferencesPanelTest, ThePreviewShowsTheChosenFontSizeAtOnce)
{
    const QFont               application = QGuiApplication::font();
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel   = page.make(kDefaultFontSize);
    const UIPreviewPanel&     preview = panel.previewPanel();
    EXPECT_EQ(preview.previewFontSize(), kDefaultFontSize);
    EXPECT_EQ(previewTextSizes(preview), std::vector<int>(6, kDefaultFontSize));
    EXPECT_EQ(preview.heading().font().pointSize(), kDefaultFontSize + 2);

    EXPECT_TRUE(panel.fontSizeBinding()->setSpinnerValue(15));
    EXPECT_EQ(previewTextSizes(preview), std::vector<int>(6, 15));
    EXPECT_EQ(preview.heading().font().pointSize(), 17);
    EXPECT_TRUE(preview.heading().font().bold());
    // The size the start applies: at least 8.
    EXPECT_TRUE(panel.fontSizeBinding()->setSpinnerValue(5));
    EXPECT_EQ(preview.previewFontSize(), 8);
    // The scale applies to the whole interface at the next start, not to the preview's font.
    EXPECT_TRUE(panel.uiScaleBinding()->setUnitValue(2.0));
    EXPECT_EQ(preview.previewFontSize(), 8);
    // The application's font is left as it was.
    EXPECT_EQ(QGuiApplication::font(), application);
}

TEST_F(UIPreferencesPanelTest, ThePreviewOfAStoredSizeShowsItFromTheStart)
{
    UiPreferencesPage page;
    UiPreferences::setFontSize(page.preferences(), 19);
    EXPECT_EQ(page.make(kDefaultFontSize).previewPanel().previewFontSize(), 19);
}

TEST_F(UIPreferencesPanelTest, TheFieldsShareOneWidthBesideTheirLabels)
{
    // Java: each field "sizegroup uiSettings", each label "gapright para".
    UiPreferencesPage   page;
    UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    panel.resize(panel.sizeHint().width() + 200, panel.sizeHint().height());
    panel.layout()->invalidate();
    panel.layout()->activate();
    const QRect theme = panel.themesCombo().geometry();
    EXPECT_GT(theme.width(), 0);
    EXPECT_EQ(panel.uiScaleSpinner().geometry().left(), theme.left());
    EXPECT_EQ(panel.uiScaleSpinner().width(), theme.width());
    EXPECT_EQ(panel.fontSizeSpinner().geometry().left(), theme.left());
    EXPECT_EQ(panel.fontSizeSpinner().width(), theme.width());
    EXPECT_GE(theme.left() - panel.themeLabel().geometry().right() - 1,
              UIPreferencesPanel::kParagraphGap);
    // The rows in Java's order, the notice and the preview below them, as wide as the page.
    EXPECT_LT(theme.bottom(), panel.uiScaleSpinner().geometry().top());
    EXPECT_LT(panel.uiScaleSpinner().geometry().bottom(), panel.fontSizeSpinner().geometry().top());
    EXPECT_LE(panel.fontSizeSpinner().geometry().bottom(), panel.restartLabel().geometry().top());
    EXPECT_LE(panel.restartLabel().geometry().bottom(), panel.previewPanel().geometry().top());
    EXPECT_GT(panel.previewPanel().width(), theme.right());
}

TEST_F(UIPreferencesPanelTest, TheWidgetsAreNamedAfterOpenRocketsFieldsAndModels)
{
    UiPreferencesPage         page;
    const UIPreferencesPanel& panel = page.make(kDefaultFontSize);
    EXPECT_EQ(panel.objectName(), QStringLiteral("uiPreferencesPanel"));
    EXPECT_EQ(panel.themesCombo().objectName(), QStringLiteral("themesCombo"));
    EXPECT_EQ(panel.uiScaleSpinner().objectName(), QStringLiteral("UIScale"));
    EXPECT_EQ(panel.fontSizeSpinner().objectName(), QStringLiteral("UIFontSizeRaw"));
    EXPECT_EQ(panel.restartLabel().objectName(), QStringLiteral("lblRestartOR"));
    EXPECT_EQ(panel.previewPanel().objectName(), QStringLiteral("previewPanel"));
    EXPECT_EQ(panel.themeLabel().buddy(), &panel.themesCombo());
    EXPECT_EQ(panel.uiScaleLabel().buddy(), &panel.uiScaleSpinner());
    EXPECT_EQ(panel.fontSizeLabel().buddy(), &panel.fontSizeSpinner());
    // The labels' tooltips are their fields' too.
    EXPECT_EQ(panel.uiScaleSpinner().toolTip(), panel.uiScaleLabel().toolTip());
    EXPECT_EQ(panel.fontSizeSpinner().toolTip(), panel.fontSizeLabel().toolTip());
    EXPECT_FALSE(panel.uiScaleLabel().toolTip().isEmpty());
}

}  // namespace

}  // namespace QtRocket::Gui
