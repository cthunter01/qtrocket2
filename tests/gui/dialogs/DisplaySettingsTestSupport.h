#pragma once

// The design view's display settings dialog (DisplaySettingsDialog) as text, in the form of the
// walks of OpenRocket's dialog that the probe tools/openrocket-probes/display-settings prints (its
// WALK lines, without "WALK "), and the probe's own walks, pinned by hand.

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

/// How a walk treats the tabs' pages.
enum class DisplaySettingsPages
{
    /// The pages shown (DisplaySettingsProbe.walk(): a hidden component is left out, and Swing
    /// hides every tab's page but the selected one, as Qt does).
    SHOWN,
    /// Every page (Live3DProbe.walk(): each tab's page walked, shown or not; a combo box also
    /// with the text it shows, " shown=[High quality]").
    EVERY,
};

/// @p dialog's widgets in the order of their layouts: "TABS selected=<index>", then for each tab
/// "TAB <title>" and its page's widgets indented by two spaces (the pages @p pages says), then the
/// buttons' row; a hidden widget is left out; a label as "LABEL <text>", a colour button as
/// "COLOR <displaySettingsColorText()>", a check box as "CHECK <text> selected=<true|false>", a
/// combo box as "COMBO selected=<the level of detail's name: LOW, MEDIUM, HIGH> items=<count>"
/// (with EVERY " shown=[<its text>]" before " items="), another button as "BUTTON <text>" with
/// " icon" when it has an icon, each followed by " disabled" when it is disabled and
/// " tip=<tooltip>" when it has a tooltip; a titled box as "BORDER <title>" and its widgets
/// indented by two more spaces.
[[nodiscard]] std::vector<std::string> displaySettingsWalk(
    const DisplaySettingsDialog& dialog, DisplaySettingsPages pages = DisplaySettingsPages::SHOWN);

/// The probe's walk of OpenRocket's dialog without a live 3D view, over the example "A simple
/// model rocket" without colours of its own (expected.txt, the lines WALK of the DESIGN walk): the
/// 3D settings disabled, each part with its live hint, the Advanced tab's page hidden.
[[nodiscard]] std::vector<std::string> javaDisplaySettingsWalk();

/// The probe's walk of OpenRocket's dialog with a live 3D view (expected.txt, the lines WALK of
/// the block LIVE3D, made in the side view after a visit to 3D: Live3DProbe.walk(), every page),
/// over the same example: the 3D settings enabled, no hint.
[[nodiscard]] std::vector<std::string> javaLiveDisplaySettingsWalk();

}  // namespace QtRocket::Gui::Test
