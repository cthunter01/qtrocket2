#pragma once

// QtRocket's Appearance tab (configdialog/AppearancePanel) against OpenRocket's
// (goldens/AppearancePanelPins.h, the gui-pins family appearance-panel: AppearancePanel of every
// massive component of the 66 designs of OpenDesignsExitGolden and one mixed multi-component edit
// per design): each widget of the tab as one line, in the order of Java's walk, from the pin and
// from QtRocket's widgets, with QtRocket's differences by design applied to the pin's lines. For
// appearance_panel_golden_tests.cpp (a representative set) and the sweep of the 66 designs in
// OpenDesignsExitGolden's TheAppearanceTabShowsOpenRocketsFields (E2).
//
// A line holds what a user sees of the widget: the text, the tooltip, the enabled state, a check
// box's state, a combo box's items and selected item, a spin box's text, a unit selector's unit, a
// slider's position, a colour button's colour. The expected differences
// (expectedAppearanceLines()):
// - OpenRocket bug 57, fixed: the line style's first item reads "Default style" (Java's is blank)
//   and is the selected one for no line style (Java selects none, -1);
// - the Rotation unit selector is disabled while its section uses the default (Java leaves it
//   enabled: it is not among the box's enable components);
// - a design whose decal images QtRocket refuses (AppearancePinExpectations::refusedDecals: the
//   absolute paths of OpenRocket's re-save of "Parallel booster staging", a Milestone 1 decision)
//   has QtRocket's own texture items, with "<none>" selected, and no Edit.
// OpenRocket bugs 58 and 61 (the hex fields, the "Use default" boxes) change nothing a tab shows
// when it opens; Java's short hex texts ("#333") and the DefaultAppearance values of a component
// without an appearance are QtRocket's too.

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "goldens/AppearancePanelPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{
class AppearancePanel;
class ComponentConfigDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The designs whose decal images QtRocket refuses (an M1 deviation: OpenRocket's plain re-save
/// of "Parallel booster staging" names its built-in textures by absolute paths, which OpenRocket
/// lists in the texture combo box).
inline constexpr std::array<std::string_view, 1> kAppearanceRefusedDecalDesigns{
    "resave_example_parallel_booster_staging"};

/// What a design changes in the expected lines (see the file comment).
struct AppearancePinExpectations
{
    /// The design's decal images are refused (kAppearanceRefusedDecalDesigns).
    bool refusedDecals = false;
    /// The texture items QtRocket shows for such a design: "<none>" and its own decal list.
    std::vector<std::string> qtRocketTextureItems;
};

/// The lines of OpenRocket's walk @p walk (an Appearance tab of the pins), with QtRocket's
/// differences by design (see the file comment) applied.
[[nodiscard]] std::vector<std::string> expectedAppearanceLines(
    const std::vector<QtRocket::Test::SwingEntryPin>& walk,
    const AppearancePinExpectations&                  expectations);

/// The lines of QtRocket's Appearance tab @p panel, in the walk's order and form.
[[nodiscard]] std::vector<std::string> appearanceLines(const AppearancePanel& panel);

/// The differences between QtRocket's configuration dialog @p dialog and OpenRocket's @p pin (a
/// dialog of the appearance-panel pins @p pins): the title, the tabs, the selected tab, the
/// Appearance tab's index, whether opening it changed the rocket (@p changed, the caller's), and
/// the tab's lines; empty when they are the same.
[[nodiscard]] std::string appearanceDialogDifferences(
    const ComponentConfigDialog& dialog, const QtRocket::Test::AppearancePanelPins& pins,
    const QtRocket::Test::AppearancePanelDialogPin& pin,
    const AppearancePinExpectations& expectations, bool changed);

}  // namespace QtRocket::Gui::Test
