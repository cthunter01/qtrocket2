#pragma once

// What the drivers of the GUI's scenarios (FromScratchScenario, FlightConfigurationScenario,
// SimulationsScenario, DesignTabScenario) do with the widgets as a user does: deliver the events a
// click or a key leaves, make a window the active one, give a field the focus, choose a unit in a
// unit selector, type a number, trigger an action, click a button or a tab, bring a field into
// view. Each function that can fail says what went wrong in a text ("" when nothing did), which
// the scenario puts into the failure of its step.

#include <optional>
#include <string>
#include <string_view>

#include <QPoint>

class QAbstractButton;
class QAbstractSpinBox;
class QAction;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QObject;
class QTabWidget;
class QWidget;

namespace QtRocket::Gui
{
class UnitSelector;
class UnitSpinBox;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test::ScenarioInput
{

/// Delivers the posted events until the windows, the dialogs and their layouts are done.
void settle();

/// settle(), then deletes what was given to deleteLater(), which processEvents() leaves: a
/// window or a dialog that was closed.
void settleAndDelete();

/// The class name of @p object without its namespace ("NoseConeConfig").
[[nodiscard]] std::string shortClassName(const QObject& object);

/// Makes the window of @p widget the active one, which the keyboard focus needs (offscreen as
/// well); whether it is.
[[nodiscard]] bool activateWindowOf(const QWidget& widget);

/// Gives @p widget, the field named @p field in the messages, the keyboard focus, as a click
/// does; what went wrong, or "".
[[nodiscard]] std::string focusOn(QWidget& widget, std::string_view field);

/// Chooses @p unit in @p selector, the unit selector of the field @p field, through its menu when
/// it shows another unit; what went wrong, or "".
[[nodiscard]] std::string chooseUnit(UnitSelector& selector, std::string_view field,
                                     std::string_view unit);

/// Types @p text over the number field @p spinBox (named @p field in the messages) and commits it
/// with Enter; what went wrong, or "".
[[nodiscard]] std::string typeNumber(QAbstractSpinBox& spinBox, std::string_view field,
                                     std::string_view text);

/// Triggers @p action, the item named @p name, as its menu item or its keys do; what went wrong
/// (there is none, or it is disabled), or "".
[[nodiscard]] std::string triggerAction(QAction* action, std::string_view name);

/// Why a user cannot click @p button, named @p name: it is not shown, or disabled; "" when a user
/// can.
[[nodiscard]] std::string unclickable(const QAbstractButton& button, std::string_view name);

/// Where a user clicks @p button: a check box or a radio button on its indicator and text (its
/// style's click rectangle: its own rectangle can be wider, a click beside the text does nothing),
/// another button in its middle.
[[nodiscard]] QPoint clickPoint(const QAbstractButton& button);

/// A click on @p button (at clickPoint()), which must be shown and enabled; what went wrong, or
/// "".
[[nodiscard]] std::string click(QAbstractButton& button, std::string_view name);

/// A click on @p box (click()) when it is not in the state @p checked, which must then be its
/// state; a box in that state already is refused (the edit would check nothing). What went wrong,
/// or "".
[[nodiscard]] std::string setChecked(QCheckBox& box, bool checked, std::string_view name);

/// Chooses the item @p index of @p combo, named @p name, as a user does (Test::chooseItem() of
/// dialogs/PreferencesPageTranscript.h, its window made the active one first); an item shown
/// already is refused. What went wrong, or "".
[[nodiscard]] std::string chooseComboItem(QComboBox& combo, int index, std::string_view name);

/// A click on the tab @p index of @p tabs, which must be enabled; nothing when it is the current
/// one. What went wrong, or "".
[[nodiscard]] std::string showTab(const QTabWidget& tabs, int index);

/// Brings @p widget into view as a user does (the reference tool's bringIntoView()): from the
/// outermost in, each tab page that holds it chosen by a click on its tab, and each collapsed
/// section (CollapsiblePanel) around it expanded by a click on its header. What went wrong, or "".
[[nodiscard]] std::string bringIntoView(QWidget& widget);

/// @p text typed over the text of the field @p line named @p field (its text selected, then the
/// keys; no Enter), which must then show it; what went wrong, or "".
[[nodiscard]] std::string typeText(QLineEdit& line, std::string_view field,
                                   const std::string& text);

/// @p text typed over the number field @p spinBox named @p field, its unit chosen first in
/// @p selector (for a field without one, @p unit must be the unit it shows), committed with Enter;
/// a value the field shows already is refused (the reference tool's fieldEdit()). What went wrong,
/// or "".
[[nodiscard]] std::string typeValue(UnitSpinBox& spinBox, UnitSelector* selector,
                                    const std::optional<std::string>& unit, const std::string& text,
                                    std::string_view field);

}  // namespace QtRocket::Gui::Test::ScenarioInput
