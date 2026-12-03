#pragma once

// What the tests of the Help menu's dialogs (dialogs/AboutDialog, dialogs/LicenseDialog) share:
// the links of their texts (there are none), the selection of a text by the keys and the ways a
// user closes them.

#include <QStringList>

class QTextDocument;
class QWidget;

namespace QtRocket::Gui
{
class DescriptionArea;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The targets of the links of @p document (its anchors' hrefs), in the text's order.
[[nodiscard]] QStringList documentLinkTargets(const QTextDocument& document);

/// Types Ctrl+A (QKeySequence::SelectAll) into @p area and tells whether its whole text is then
/// selected. The selection stays.
[[nodiscard]] bool keysSelectAllOf(DescriptionArea& area);

/// How a user closes a Help dialog.
enum class HelpDialogClose
{
    /// Its "Close" button (objectName "close").
    CLOSE_BUTTON,
    /// Escape.
    ESCAPE,
    /// Return (the default button).
    RETURN,
    /// The window's close button.
    WINDOW_CLOSE_BUTTON,
};

/// Closes the Help dialog @p dialog as @p how says (a NextModalDialog's action); a dialog that
/// stays open fails the test and is closed.
void closeHelpDialog(QWidget& dialog, HelpDialogClose how);

}  // namespace QtRocket::Gui::Test
