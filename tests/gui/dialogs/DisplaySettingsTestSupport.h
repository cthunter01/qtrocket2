#pragma once

// The design view's display settings dialog (DisplaySettingsDialog) as text, in the form of the
// walk of OpenRocket's dialog that the probe tools/openrocket-probes/display-settings prints (its
// WALK lines, without "WALK "), and the probe's own walk, pinned by hand.

#include <string>
#include <vector>

class QColor;

namespace QtRocket::Gui
{
class DisplaySettingsDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// @p color as the probe prints a colour: its ARGB value in eight lower-case hex digits
/// ("ffffffff" for opaque white, "800a141e" for a translucent one).
[[nodiscard]] std::string displaySettingsColorText(const QColor& color);

/// @p dialog's widgets in the order of their layouts: "TABS selected=<index>", then for each tab
/// "TAB <title>" and its rows' widgets indented by two spaces, then the buttons' row; a label as
/// "LABEL <text>", a colour button as "COLOR <displaySettingsColorText()>", another button as
/// "BUTTON <text>" with " icon" when it has an icon, each followed by " disabled" when it is
/// disabled and " tip=<tooltip>" when it has a tooltip.
[[nodiscard]] std::vector<std::string> displaySettingsWalk(const DisplaySettingsDialog& dialog);

/// The probe's walk of OpenRocket's dialog over the example "A simple model rocket" without
/// colours of its own (expected.txt, the lines WALK of the DESIGN walk) less what QtRocket leaves
/// to Milestone 6: the rows "3D View Background:" and "3D View Text Color:", the box "3D
/// Rendering" and the tab "Advanced".
[[nodiscard]] std::vector<std::string> javaDisplaySettingsWalk();

}  // namespace QtRocket::Gui::Test
