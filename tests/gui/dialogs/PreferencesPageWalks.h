#pragma once

// The walks of the preferences dialog's pages of Milestone 5 (the UI, Materials and Graphics
// pages) as QtRocket is to show them over a store just cleared, made from the preferences
// family's walks of OpenRocket's pages and their marks (PreferencesPagePins.h: kUiPageWalk,
// kMaterialsPageWalk and kGraphicsPageWalk with their *Marks), for the pages' own tests and for
// the pages reached through the real preferences dialog; and the walk of the Materials page,
// whose table dialogWalk() (dialogs/simulation/SimulationDialogWalk.h) does not write.

#include <string>
#include <string_view>
#include <vector>

namespace QtRocket::Gui
{
class MaterialEditPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The line of kUiPageWalk marked "items" (the theme box) as OpenRocket's page shows it.
inline constexpr std::string_view kOpenRocketUiThemeBox =
    "COMBO selected=Light (default) items=Auto (detect)|Dark|Dark, high-contrast|Light (default)";
/// The line of kUiPageWalk marked "value" (the font size spinner) as OpenRocket's page shows it:
/// the size of its theme's UI font, 12 in the headless probe.
inline constexpr std::string_view kOpenRocketUiFontSizeSpinner =
    "SPINNER 12 tip=The font size of the user interface (default = 13).";
/// QtRocket's theme box (the user's decision U-M5-2): its themes, Auto (detect) the default.
inline constexpr std::string_view kQtRocketUiThemeBox =
    "COMBO selected=Auto (detect) items=Auto (detect)|Dark|Light";

/// The walk (dialogWalk()) of QtRocket's UI page over a store just cleared, its default font size
/// @p defaultFontSize: kUiPageWalk without the lines marked "out" (Font Style and Character
/// Spacing, the user's decision U-M5-4), with kQtRocketUiThemeBox for the line marked "items" and
/// the font size spinner at @p defaultFontSize for the one marked "value" (the application font's
/// size, where OpenRocket shows its theme's).
[[nodiscard]] std::vector<std::string> qtRocketUiPageWalk(int defaultFontSize);

/// The walk of @p page in the form of kMaterialsPageWalk: "TABLE columns=<name>|<name>...
/// rows=<count>", its four buttons New, Edit, Delete and Revert all ("BUTTON <text>", then
/// " disabled" when it is disabled and " tip=<tooltip>") and its note ("LABEL <text>").
[[nodiscard]] std::vector<std::string> materialsPageWalk(const MaterialEditPanel& page);

/// The walk (materialsPageWalk()) of QtRocket's Materials page of a new design, the application
/// holding the built-in materials: the lines of kMaterialsPageWalk marked "" (every line: QtRocket
/// shows them as OpenRocket does); a test failure for a line of another mark.
[[nodiscard]] std::vector<std::string> qtRocketMaterialsPageWalk();

/// The line of kGraphicsPageWalk marked "items" (the level of detail's combo box of the group
/// "3D Graphics") as the probe walks OpenRocket's page: the enum's names, where its renderer shows
/// texts.
inline constexpr std::string_view kOpenRocketLevelOfDetailBox =
    "  COMBO selected=HIGH items=LOW|MEDIUM|HIGH";
/// QtRocket's level of detail's combo box: the texts OpenRocket's renderer shows
/// (GraphicsPreferencesPanel::renderQualityText(), LevelOfDetail.*).
inline constexpr std::string_view kQtRocketLevelOfDetailBox =
    "  COMBO selected=High quality items=Low quality|Normal quality|High quality";

/// The walk (dialogWalk()) of QtRocket's Graphics page over a store just cleared: the lines of
/// kGraphicsPageWalk marked "" and the one marked "items" as kQtRocketLevelOfDetailBox (a test
/// failure for a line of another mark), with "  RADIO Use Default Editor selected=false" after
/// "  RADIO Show Prompt selected=true" (QtRocket offers the default editor on every platform, the
/// user's decision U-M5-1, where the headless probe's OpenRocket offers it nowhere).
[[nodiscard]] std::vector<std::string> qtRocketGraphicsPageWalk();

}  // namespace QtRocket::Gui::Test
