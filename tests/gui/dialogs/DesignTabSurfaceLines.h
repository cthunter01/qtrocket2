#pragma once

// The surfaces of the design-tab pins (goldens/DesignTabPins.h: OpenRocket's Design tab walked
// from a real BasicFrame) printed one line per entry, and a QtRocket dialog's title in the same
// form, for the GUI tests that compare a dialog with OpenRocket's walk of it (the decal export's
// selection, About, License): such a test prints its dialog's widgets with
// designTabEntryLine() in the walk's order and compares the lines.

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class QDialog;

namespace QtRocket::Gui::Test
{

/// A walk, one line per entry, the first the title line.
using DesignTabSurfaceLines = std::vector<std::string>;

/// One line of a walk: @p indent, the kind @p kind ("LABEL", "BUTTON", ...), then " <text>"
/// unless @p text is empty, " <item> | <item> ..." for @p items, and " [icon]" when the entry has
/// an icon.
[[nodiscard]] std::string designTabEntryLine(std::string_view indent, std::string_view kind,
                                             const std::string&              text,
                                             const std::vector<std::string>& items, bool icon);

/// A line of OpenRocket's walk and what QtRocket shows in its place (nullopt: nothing, the entry
/// has no counterpart).
using DesignTabLineChange = std::pair<std::string, std::optional<std::string>>;

/// The title line of @p dialog: "title <window title>", with " modal" when it is modal to the
/// application (the pins' "modal": a modal JDialog).
[[nodiscard]] std::string designTabTitleLine(const QDialog& dialog);

/// The lines of the pins' surface @p id: its title line ("title <title>", " modal" when the pins
/// say so), then each entry (designTabEntryLine() of its kind, text, items and icon; an entry that
/// lives in another one indented by two spaces). Pins that cannot be read, or a surface they do not
/// have, fail the test and give no lines.
[[nodiscard]] DesignTabSurfaceLines designTabSurfaceLines(std::string_view id);

/// @p lines with @p changes made: a line equal to a change's first is replaced by its second, or
/// left out when that is nullopt (the expected differences of QtRocket's dialog from OpenRocket's
/// walk). A change whose line is not in @p lines fails the test.
[[nodiscard]] DesignTabSurfaceLines designTabChangedLines(
    const DesignTabSurfaceLines& lines, const std::vector<DesignTabLineChange>& changes);

}  // namespace QtRocket::Gui::Test
