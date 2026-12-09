#pragma once

// The check of DesignTabChecklistGolden (plan 12.6, E1, the exit criterion of Milestone 5: "the
// feature checklist against OpenRocket's Design tab complete except 3D"): every entry of the
// design-tab inventory (goldens/DesignTabPins.h: OpenRocket's Design tab walked from a real
// BasicFrame, its menus, popups, design panels, ribbon, calipers, configuration dialogs,
// preferences and dialogs) is found in QtRocket's widgets, with OpenRocket's text, tooltip, enabled
// state, visibility and selection, or it is labelled: absent until a later milestone or for good
// (DesignTabChecklistTables.h, kAbsent), shown otherwise by a decision or a fixed bug (kChanged),
// or a gap of Milestone 5 the orchestrator decides on (kMilestoneFiveGaps).
//
// QtRocket's side is a walk of a surface's widgets (checklistWalk()): each widget, and each item of
// a menu, as the kind of Swing widget it stands for (SwingEntryKind), with its object name, text,
// tooltip and state. checkSurface() finds each inventory entry's counterpart in that walk, inside
// its parent's counterpart (a menu's items in that menu, a tab's widgets on that page, a titled
// border's in that box): by the entry's locator (the tables' kLocators: an object name, searched
// in the whole surface), else by the property its model binds (the object name QtRocket gives a
// bound widget), else by its text (by its tooltip first for a widget that shows a value: a
// spinner, slider, unit, field, text area, combo box, colour, list, table or tree), else by its
// tooltip; an entry with none of these (no property either) by its kind alone, the first node of
// its kind without a text (with a picture for an icon). A node of the entry's own kind is taken
// before one of a kind that stands for it (a FIELD before a LABEL). A counterpart serves one entry
// (a locator's may serve several). An entry whose parent has no counterpart has none either, and
// takes the parent's label unless it has its own. An entry hidden in OpenRocket that QtRocket does
// not have is hidden in both: it needs no label.
//
// A counterpart found is compared field by field (ChecklistField): its text (not a slider's,
// separator's or tabbed pane's, nor that of an entry of kTextNotCompared), its tooltip (a menu
// item's own, not Qt's of its text), its enabled state and visibility (not a tab's), its object
// name when the entry binds a property, a tabbed pane's selected tab, and whether a check box,
// toggle, radio button or check item is selected (ticked, chosen, down). A difference must be a
// row of kChanged, which also gives the text or tooltip to look for; a row whose change does not
// show fails, and so does a label (kAbsent, kMilestoneFiveGaps) of an entry QtRocket has.
//
// Where the inventory and QtRocket differ by design, the tables say so; the check itself knows no
// entry. Its own tests: DesignTabChecklistTests.cpp.

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "goldens/SwingEntryPin.h"

class QMenu;
class QMenuBar;
class QObject;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Test
{
struct DesignTabSurfacePin;
}  // namespace QtRocket::Test

namespace QtRocket::Gui::Test
{

/// The probe's design "new" of the design-tab inventory (DesignTabInventoryProbe.newDesign()): a
/// new rocket whose stage holds a nose cone, a body tube and a transition, and the body tube a
/// component of every other kind, in the probe's order, each with OpenRocket's built-in materials.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designTabNewDesign();

/// One widget, or one item of a menu, of QtRocket's walk of a surface.
struct ChecklistNode
{
    /// The widget, the menu's action, or for a tab its page.
    const QObject* object = nullptr;
    /// The Swing widget it stands for: a QLabel a LABEL, a QLineEdit a FIELD, a QComboBox a COMBO,
    /// a spin box a SPINNER, a QSlider a SLIDER, a UnitSelector a UNIT, a ColorChooserButton a
    /// COLOR, a KebabMenu a KEBAB, a DropdownButton a DROPDOWN, a QCheckBox a CHECK, a
    /// QRadioButton a RADIO, another button a TOGGLE when it is checkable and a BUTTON when not,
    /// a DescriptionArea a DESCRIPTION, another text editor a TEXTAREA, a list, table or tree
    /// view a LIST, TABLE or TREE, a QTabWidget a TABS and each of its pages a TAB, a titled
    /// QGroupBox or a CollapsiblePanel a BORDER, a line (QFrame::HLine, VLine) or a menu's
    /// separator a SEPARATOR, a menu's item an ITEM (a CHECKITEM when it is checkable) and a
    /// submenu a MENU.
    QtRocket::Test::SwingEntryKind kind = QtRocket::Test::SwingEntryKind::LABEL;
    /// Its object name (a submenu's: its menu's).
    std::string name;
    /// What it shows (checklistText()): a label's, button's or item's text without the mnemonic's
    /// mark, a field's, spin box's or unit selector's text, a combo box's current item, a text
    /// editor's plain text, a tab's title, a box's title.
    std::string text;
    /// Its own tooltip (checklistText()): a menu item's only when it is not Qt's of its text.
    std::string tip;
    /// Enabled as it shows (QWidget::isEnabled(), a tab's isTabEnabled()).
    bool enabled = true;
    /// Not hidden itself (!QWidget::isHidden(), QAction::isVisible(), a tab's isTabVisible()).
    bool visible = true;
    /// Checked (QAbstractButton::isChecked(), QAction::isChecked()): a ticked check box or check
    /// item, a chosen radio button, a toggle that is down.
    bool checked = false;
    /// It shows an icon (a button's or item's icon, a label's picture).
    bool icon = false;
    /// The node it lives in (a menu, a tab, a box, a combo box's popup, a button's menu).
    std::optional<std::size_t> parent;
    /// A tab widget's current tab.
    std::optional<int> selectedTab;
};

/// QtRocket's walk of a surface, in the order of the widgets' creation (their order as children).
using ChecklistWalk = std::vector<ChecklistNode>;

/// The walk of @p root's widgets (not @p root itself), leaving out those of @p excluded and the
/// windows among them (a dialog parented to a window is a surface of its own) but menus: a menu
/// that is a widget's child (a combo box's popup, a button's menu) gives its items in its place.
[[nodiscard]] ChecklistWalk checklistWalk(const QWidget&                  root,
                                          std::span<const QWidget* const> excluded = {});

/// The walk of @p menuBar: each menu (a MENU), then its items below it.
[[nodiscard]] ChecklistWalk checklistMenuBarWalk(const QMenuBar& menuBar);

/// The walk of @p menu's items (a popup menu: its items at the top level), then of its child
/// widgets (a popup holding widgets: the caliper's position popup).
[[nodiscard]] ChecklistWalk checklistMenuWalk(const QMenu& menu);

/// @p text as the checklist compares texts: an HTML text (it starts with "<html", or @p richText
/// says Qt shows it as rich text) without its tags, a line break (<br>, <p>) a space and the
/// entities &nbsp;, &amp;, &lt;, &gt; and &quot; decoded; "..." as the ellipsis U+2026; every run
/// of white space (a no-break space too) one space; no white space at either end.
[[nodiscard]] std::string checklistText(std::string_view text, bool richText = false);

/// What of an entry the checklist compares.
enum class ChecklistField
{
    TEXT,
    TIP,
    ENABLED,
    VISIBLE,
    /// A dialog's modality (a surface's, by its id): modal to the application, as a modal JDialog.
    MODAL,
    /// A bound widget's object name: the property its model binds (an entry's name).
    NAME,
    /// A tabbed pane's selected tab (its index, as the walk records it).
    SELECTED_TAB,
    /// A check box's, toggle's, radio button's or check item's selected state (ChecklistNode::
    /// checked against SwingEntryPin::selected).
    SELECTED,
};

/// The field's name in the report ("text", "tip", "enabled", "visible", "selected").
[[nodiscard]] std::string_view checklistFieldName(ChecklistField field) noexcept;

/// Whether @p id matches @p pattern, where '*' stands for any run of characters (none too).
[[nodiscard]] bool checklistPatternMatches(std::string_view pattern, std::string_view id) noexcept;

/// The labels an absence of the tables (ChecklistTables::absent) may carry: a milestone still to
/// come ("M7", "M8", "M9") or for good ("out"). Milestones 5 and 6 are done: what their scope has
/// and QtRocket lacks is a gap of Milestone 5 (ChecklistTables::gaps) or a failure, never an
/// expected absence: checkSurface() fails an absent entry whose row has another label ("M5" and
/// "M6" among them).
inline constexpr std::array<std::string_view, 4> kChecklistAbsenceLabels{"M7", "M8", "M9", "out"};

/// An entry QtRocket does not have, by the pattern of its id: until @p milestone ("M7", "M8",
/// "M9"), for good ("out": kChecklistAbsenceLabels), or a gap of Milestone 5 ("M5",
/// kMilestoneFiveGaps only).
struct ChecklistAbsence
{
    std::string_view pattern;
    std::string_view milestone;
    std::string_view reason;
};

/// An entry QtRocket shows otherwise: its @p field is @p shown ("true"/"false" for a state; a
/// text as checklistText() makes it), for @p reason ("OpenRocket bug <n>", or the
/// docs/gui-differences.md entry).
struct ChecklistChange
{
    std::string_view pattern;
    ChecklistField   field = ChecklistField::TEXT;
    std::string_view shown;
    std::string_view reason;
};

/// The object name of an entry's counterpart where neither its property nor its texts find it:
/// searched in the whole surface, a counterpart that may serve other entries too.
struct ChecklistLocator
{
    std::string_view pattern;
    std::string_view objectName;
};

/// The tables of a check (DesignTabChecklistTables.h).
struct ChecklistTables
{
    std::span<const ChecklistAbsence> absent;
    std::span<const ChecklistChange>  changed;
    std::span<const ChecklistAbsence> gaps;
    std::span<const ChecklistLocator> locators;
    /// The entries whose text is not compared (only found by other means), by pattern.
    std::span<const std::string_view> textNotCompared;
};

/// What the check of a surface found.
struct ChecklistReport
{
    /// Entries found as OpenRocket shows them, and found with a listed change.
    std::size_t present = 0;
    std::size_t changed = 0;
    /// Absent entries by their label ("M7", ..., "out"); the gaps of Milestone 5.
    std::map<std::string, std::size_t, std::less<>> absent;
    std::vector<std::string>                        gaps;
    /// Each failure as a line: an entry absent without a label or labelled outside the gaps with
    /// a label that kChecklistAbsenceLabels does not have (M5, M6), an entry labelled absent or a
    /// gap that QtRocket has, a difference that is not listed, a listed change that does not show.
    std::vector<std::string> failures;

    /// Adds @p other's counts, gaps and failures.
    void add(const ChecklistReport& other);
};

/// The check of the inventory's @p surface against QtRocket's @p walk (see the file comment).
[[nodiscard]] ChecklistReport checkSurface(const QtRocket::Test::DesignTabSurfacePin& surface,
                                           const ChecklistWalk&                       walk,
                                           const ChecklistTables&                     tables);

/// The check of the title and modality of the inventory's window @p surface (a configuration
/// dialog, the preferences, a dialog) against QtRocket's @p window: its title (QWidget::
/// windowTitle()) as the TEXT and its modality (Qt::ApplicationModal) as the MODAL of the entry
/// whose id is the surface's.
[[nodiscard]] ChecklistReport checkSurfaceTitle(const QtRocket::Test::DesignTabSurfacePin& surface,
                                                const QWidget&                             window,
                                                const ChecklistTables&                     tables);

/// The rows of @p tables (their patterns) that match no entry of the inventory's surfaces
/// @p surfaces, each as a line: a table that has gone stale.
[[nodiscard]] std::vector<std::string> unmatchedChecklistRows(
    std::span<const QtRocket::Test::DesignTabSurfacePin* const> surfaces,
    const ChecklistTables&                                      tables);

}  // namespace QtRocket::Gui::Test
