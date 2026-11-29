// The UI page of the preferences dialog (UIPreferencesPanel) against OpenRocket's own, as the
// preferences family's probe walked it and drove it (PreferencesProbe.java's uiPage(),
// PreferencesPagePins.h: kUiPageWalk, kUiPageSteps and their marks), over a store just cleared:
// - the walk, but the lines marked "out" (Font Style and Character Spacing, the user's decision
//   U-M5-4), with QtRocket's theme box for the line marked "items" (U-M5-2) and QtRocket's
//   default font size for the one marked "value" (the application font's size, where OpenRocket
//   showed its look and feel's, 12 in the probe);
// - the steps (the font size, the scale, then the themes Dark and Light chosen), but the one
//   marked "none" (Dark, high-contrast), with the font sizes of the steps marked "value" taken
//   relative to QtRocket's default (the probe set its 12 or 13), the stored font size of the later
//   steps QtRocket's default too, QtRocket's name in the restart notice, QtRocket's "Light", and
//   QtRocket's default theme, Auto (detect) (AUTO: OpenRocket's getter stored LIGHT when the page
//   was made), before a theme is chosen. The look and feel OpenRocket's step shows is what the
//   theme QtRocket applied (RecordingThemeController) gives in OpenRocket.

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/dialogs/PreferencesStore.h"
#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/PreferencesPagePins.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/UIPreferencesPanelTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

namespace Pins = Gui::Test::PreferencesPagePins;
using Theme    = ThemeController::Theme;
using Gui::Test::expectSameLines;
using Gui::Test::TranscriptEdit;
using Gui::Test::UiPreferencesPage;

/// The font size OpenRocket's page showed (its look and feel's in the headless probe): the walk's
/// line marked "value", which the steps marked "value" set, or one more.
constexpr int kOpenRocketFontSize = 12;

/// The walk's lines with the marks "items" and "value", as OpenRocket's page shows them.
constexpr std::string_view kOpenRocketThemeBox =
    "COMBO selected=Light (default) items=Auto (detect)|Dark|Dark, high-contrast|Light (default)";
constexpr std::string_view kOpenRocketFontSizeSpinner =
    "SPINNER 12 tip=The font size of the user interface (default = 13).";
/// QtRocket's theme box (U-M5-2): its themes, Auto (detect) the default.
constexpr std::string_view kQtRocketThemeBox =
    "COMBO selected=Auto (detect) items=Auto (detect)|Dark|Light";

/// OpenRocket's text of the theme QtRocket calls "Light" (U-M5-2), and QtRocket's.
constexpr std::string_view kOpenRocketLight = "Light (default)";
constexpr std::string_view kQtRocketLight   = "Light";

/// The steps' prefixes.
constexpr std::string_view kFontSizeStep = "font size set ";
constexpr std::string_view kScaleStep    = "scale set ";
constexpr std::string_view kThemeStep    = "theme ";

/// The look and feel OpenRocket's steps show after the theme @p theme was applied (its
/// UIManager.getLookAndFeel().getName()).
[[nodiscard]] std::string_view openRocketLook(Theme theme)
{
    switch (theme)
    {
        case Theme::LIGHT:
            return "FlatLaf Light";
        case Theme::DARK:
            return "FlatLaf Darcula";
        case Theme::AUTO:
            break;
    }
    return "<the platform's>";
}

/// The lines of @p lines whose mark in @p marks is @p mark.
[[nodiscard]] std::vector<std::string> linesMarked(std::span<const std::string_view> lines,
                                                   std::span<const std::string_view> marks,
                                                   std::string_view                  mark)
{
    std::vector<std::string> marked;
    for (std::size_t index = 0; index < lines.size() && index < marks.size(); ++index)
    {
        if (marks[index] == mark)
        {
            marked.emplace_back(lines[index]);
        }
    }
    return marked;
}

/// The walk QtRocket's page is to show, its font size @p fontSize (see the file comment).
[[nodiscard]] std::vector<std::string> expectedWalk(int fontSize)
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < Pins::kUiPageWalk.size(); ++index)
    {
        if (Pins::kUiPageWalkMarks.at(index) != "out")
        {
            lines.emplace_back(Pins::kUiPageWalk.at(index));
        }
    }
    const std::string spinner =
        "SPINNER " + std::to_string(fontSize) +
        std::string(kOpenRocketFontSizeSpinner.substr(std::string_view("SPINNER 12").size()));
    const std::array<TranscriptEdit, 2> edits{{
        {.openRocket = kOpenRocketThemeBox, .qtRocket = kQtRocketThemeBox},
        {.openRocket = kOpenRocketFontSizeSpinner, .qtRocket = spinner},
    }};
    return Gui::Test::transcriptEdited(std::move(lines), edits);
}

/// @p text with every @p from replaced by @p to; how many there were in @p count.
[[nodiscard]] std::string replacedAll(std::string text, std::string_view from, std::string_view to,
                                      int& count)
{
    count = 0;
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at))
    {
        text.replace(at, from.size(), to);
        at += to.size();
        ++count;
    }
    return text;
}

/// replacedAll(), which must replace something (a test failure otherwise: an edit that outlived
/// its pin).
[[nodiscard]] std::string edited(std::string text, std::string_view from, std::string_view to)
{
    int count = 0;
    text      = replacedAll(std::move(text), from, to, count);
    if (count == 0)
    {
        ADD_FAILURE() << "'" << from << "' is not in the step '" << text << "'";
    }
    return text;
}

/// The number the step @p line sets after its @p prefix ("font size set 13 | ..."), as text.
[[nodiscard]] std::string typedText(std::string_view line, std::string_view prefix)
{
    const std::string_view rest = line.substr(prefix.size());
    return std::string(rest.substr(0, rest.find(" |")));
}

/// The font size the font size step @p line marked @p mark sets on QtRocket's page, whose default
/// is @p fontSize.
[[nodiscard]] int typedFontSize(std::string_view line, std::string_view mark, int fontSize)
{
    const std::optional<int> typed = Strings::parseInt(typedText(line, kFontSizeStep));
    if (!typed.has_value())
    {
        ADD_FAILURE() << "No font size in the step '" << line << "'";
        return fontSize;
    }
    return mark == "value" ? *typed - kOpenRocketFontSize + fontSize : *typed;
}

/// The font size step @p line, marked "value", with its sizes relative to QtRocket's @p fontSize.
[[nodiscard]] std::string shiftedFontSizeStep(std::string line, int fontSize)
{
    const std::string typed   = typedText(line, kFontSizeStep);
    const std::string shifted = std::to_string(typedFontSize(line, "value", fontSize));
    line = edited(std::move(line), std::string(kFontSizeStep) + typed + " | [" + typed + "]",
                  std::string(kFontSizeStep) + shifted + " | [" + shifted + "]");
    return edited(std::move(line), "UIFontSize=" + typed + " ", "UIFontSize=" + shifted + " ");
}

/// The step @p line, marked @p mark, as QtRocket's page is to show it, its default font size
/// @p fontSize (see the file comment); @p beforeThemes while no theme was chosen yet.
[[nodiscard]] std::string expectedStep(std::string line, std::string_view mark, int fontSize,
                                       bool beforeThemes)
{
    int count = 0;
    // QtRocket's own name (in the steps that show the notice).
    line = replacedAll(std::move(line), "restart OpenRocket", "restart QtRocket", count);
    if (line.starts_with(kFontSizeStep))
    {
        if (mark == "value")
        {
            line = shiftedFontSizeStep(std::move(line), fontSize);
        }
    }
    else
    {
        // The size the font size steps left stored, the walk's (they end on a "value" step).
        line = edited(std::move(line), "UIFontSize=" + std::to_string(kOpenRocketFontSize) + " ",
                      "UIFontSize=" + std::to_string(fontSize) + " ");
    }
    if (beforeThemes)
    {
        line = edited(std::move(line), "UITheme=LIGHT", "UITheme=AUTO");
    }
    if (line.starts_with(kThemeStep))
    {
        line = replacedAll(std::move(line), kOpenRocketLight, kQtRocketLight, count);
    }
    return line;
}

/// The steps QtRocket's page is to show, its default font size @p fontSize.
[[nodiscard]] std::vector<std::string> expectedSteps(int fontSize)
{
    std::vector<std::string> lines;
    bool                     beforeThemes = true;
    for (std::size_t index = 0; index < Pins::kUiPageSteps.size(); ++index)
    {
        const std::string_view line = Pins::kUiPageSteps.at(index);
        const std::string_view mark = Pins::kUiPageStepMarks.at(index);
        beforeThemes                = beforeThemes && !line.starts_with(kThemeStep);
        if (mark != "none")
        {
            lines.push_back(expectedStep(std::string(line), mark, fontSize, beforeThemes));
        }
    }
    return lines;
}

/// What the probe prints of the store after a step: the UI page's three keys, with what
/// QtRocket's getters give for an absent key (QtRocket's default theme, AUTO).
[[nodiscard]] std::string storedKeys(const Preferences& preferences, int fontSize)
{
    return Gui::Test::storedDouble(preferences, GuiPreferenceKeys::kUiScaling,
                                   GuiPreferenceKeys::kUiScalingDefault) +
           " " +
           Gui::Test::storedText(preferences, GuiPreferenceKeys::kUiFontSize,
                                 std::to_string(fontSize)) +
           " " + Gui::Test::storedText(preferences, PreferenceKeys::kUiTheme, "AUTO");
}

/// " restart=[<the notice>]".
[[nodiscard]] std::string restartText(const UIPreferencesPanel& page)
{
    return " restart=[" + QtStrings::toUtf8(page.restartLabel().text()) + "]";
}

/// The probe's step @p line (marked @p mark) done on the page of @p page, whose default font
/// size is @p fontSize: what QtRocket's page then shows, up to the stored keys.
[[nodiscard]] std::string doStep(UiPreferencesPage& page, std::string_view line,
                                 std::string_view mark, int fontSize)
{
    const UIPreferencesPanel& panel = page.page();
    if (line.starts_with(kFontSizeStep))
    {
        // fontSize.getModel().setValue(typed).
        const int   typed       = typedFontSize(line, mark, fontSize);
        IntBinding& sizeBinding = *panel.fontSizeBinding();
        static_cast<void>(sizeBinding.setSpinnerValue(typed));
        return std::string(kFontSizeStep) + std::to_string(typed) + " | [" +
               QtStrings::toUtf8(panel.fontSizeSpinner().text()) + "]" + restartText(panel);
    }
    if (line.starts_with(kScaleStep))
    {
        // scale.getModel().setValue(typed).
        const std::string typed = typedText(line, kScaleStep);
        DoubleBinding&    scale = *panel.uiScaleBinding();
        static_cast<void>(scale.setUnitValue(Strings::parseDouble(typed).value_or(1.0)));
        return std::string(kScaleStep) + typed + " | [" +
               QtStrings::toUtf8(panel.uiScaleSpinner().text()) + "]" + restartText(panel);
    }
    // themes.setSelectedIndex(i) of the theme's item.
    std::string theme = typedText(line, kThemeStep);
    if (theme == kOpenRocketLight)
    {
        theme = kQtRocketLight;
    }
    QComboBox& themes = panel.themesCombo();
    const int  index  = themes.findText(QtStrings::fromUtf8(theme));
    EXPECT_GE(index, 0) << theme;
    Gui::Test::chooseItem(themes, index);
    return std::string(kThemeStep) + theme +
           " | selected=" + QtStrings::toUtf8(themes.currentText()) +
           " laf=" + std::string(openRocketLook(page.themeController().currentTheme())) +
           restartText(panel);
}

/// The probe's steps (but the one marked "none") done on the page of @p page, whose default font
/// size is @p fontSize: what QtRocket's page shows and stores after each.
[[nodiscard]] std::vector<std::string> doSteps(UiPreferencesPage& page, int fontSize)
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < Pins::kUiPageSteps.size(); ++index)
    {
        const std::string_view mark = Pins::kUiPageStepMarks.at(index);
        if (mark != "none")
        {
            const std::string shown = doStep(page, Pins::kUiPageSteps.at(index), mark, fontSize);
            lines.push_back(shown + " | " + storedKeys(page.preferences(), fontSize));
        }
    }
    return lines;
}

/// A default font size of the test's own besides the application font's, so that the steps
/// marked "value" are taken relative to a size other than OpenRocket's whatever the platform.
constexpr int kOtherFontSize = 16;

/// Expects the walk of the UI page over a store just cleared, its default font size @p fontSize,
/// to be OpenRocket's (see the file comment).
void expectWalk(int fontSize)
{
    SCOPED_TRACE("default font size " + std::to_string(fontSize));
    UiPreferencesPage page;
    PreferencesStore::clearPreferences(page.preferences());
    page.make(fontSize);
    expectSameLines(Gui::Test::dialogWalk(page.page()), expectedWalk(fontSize));
}

/// Expects the probe's steps on the UI page over a store just cleared, its default font size
/// @p fontSize, to do what they did on OpenRocket's (see the file comment).
void expectSteps(int fontSize)
{
    SCOPED_TRACE("default font size " + std::to_string(fontSize));
    // The steps' restart notices take the default to be above the least font size the start
    // applies (8: OpenRocket's walk showed 12) and below the greatest (25).
    ASSERT_GT(fontSize, GuiPreferenceKeys::kUiFontSizeScaledMinimum);
    ASSERT_LT(fontSize + 1, GuiPreferenceKeys::kUiFontSizeMaximum);
    UiPreferencesPage page;
    PreferencesStore::clearPreferences(page.preferences());
    page.make(fontSize);
    expectSameLines(doSteps(page, fontSize), expectedSteps(fontSize));
    EXPECT_EQ(page.themeController().appliedThemes(),
              (std::vector<Theme>{Theme::DARK, Theme::LIGHT}));
}

using UIPreferencesPanelGolden = Gui::Test::GuiTest;

TEST_F(UIPreferencesPanelGolden, TheMarksAreTheOnesThisTestKnows)
{
    // The walk: Font Style and Character Spacing out, the theme box with QtRocket's items, the
    // font size QtRocket's own; the steps: Dark, high-contrast has no counterpart.
    EXPECT_EQ(linesMarked(Pins::kUiPageWalk, Pins::kUiPageWalkMarks, "items"),
              std::vector<std::string>{std::string(kOpenRocketThemeBox)});
    EXPECT_EQ(linesMarked(Pins::kUiPageWalk, Pins::kUiPageWalkMarks, "value"),
              std::vector<std::string>{std::string(kOpenRocketFontSizeSpinner)});
    EXPECT_EQ(linesMarked(Pins::kUiPageWalk, Pins::kUiPageWalkMarks, "out").size(), 4U);
    EXPECT_EQ(linesMarked(Pins::kUiPageWalk, Pins::kUiPageWalkMarks, "").size() + 6U,
              Pins::kUiPageWalk.size());
    EXPECT_EQ(linesMarked(Pins::kUiPageSteps, Pins::kUiPageStepMarks, "none"),
              std::vector<std::string>{std::string(Pins::kUiPageSteps.at(10))});
    EXPECT_EQ(linesMarked(Pins::kUiPageSteps, Pins::kUiPageStepMarks, "value").size() +
                  linesMarked(Pins::kUiPageSteps, Pins::kUiPageStepMarks, "").size() + 1U,
              Pins::kUiPageSteps.size());
}

TEST_F(UIPreferencesPanelGolden, ShowsWhatOpenRocketsPageShows)
{
    expectWalk(UIPreferencesPanel::applicationFontSize());
    expectWalk(kOtherFontSize);
}

TEST_F(UIPreferencesPanelGolden, DoesWhatOpenRocketsPageDoes)
{
    expectSteps(UIPreferencesPanel::applicationFontSize());
    expectSteps(kOtherFontSize);
}

}  // namespace

}  // namespace QtRocket::Gui
