#pragma once

#include <QObject>
#include <QToolButton>

class QAction;
class QMenu;
class QWidget;

namespace QtRocket::Gui
{

/// A menu that is a button of three vertical dots (OpenRocket's KebabMenu, swing
/// gui/widgets/KebabMenu.java: a JMenu painted as a JButton with Icons.MORE_OPTIONS): the
/// configuration dialog's header menu, after the preset row (RocketComponentConfig.java:183-260,
/// Milestone 5: Scale..., which the design window hands in; Java's "Export as OBJ" is not in
/// QtRocket and "Export as SVG" comes with Milestone 8).
///
/// A QToolButton showing the icon Icons::Id::MORE_OPTIONS alone (no text, no menu arrow) that
/// takes the focus by click and by Tab (Java: setFocusable(true), requestFocusInWindow() on a
/// press). Its menu, popupMenu() (objectName "popupMenu", JMenu's popupMenu), holds the caller's
/// actions in the order they are added (addMenuItem(); Java: menu.add(new JMenuItem(action))),
/// which the menu does not take over, and the separators addMenuSeparator() adds. A click (Java:
/// the release of the left button) or the Space key shows the menu below the button's left edge
/// (showPopup(); Java: getPopupMenu().show(invoker, 0, getHeight())), not modal: the click returns
/// at once and the menu goes as any popup goes (Escape, a click elsewhere, a chosen item). The
/// button looks pressed while its menu is shown (Java: its model pressed and armed while the popup
/// is visible). A press on the button while its menu is shown closes the menu without showing it
/// again (Java: mousePressed() hides it and the release does nothing; Qt: the menu does not replay
/// that press to the button, QMenu::setNoReplayFor()). The menu hides a separator that ends it, or
/// that follows another (QMenu's separatorsCollapsible), so that a menu of Scale alone shows no
/// trailing separator while Java's "Export as SVG" is missing.
///
/// Deviations from OpenRocket: the button's border, background and margins are the platform
/// style's tool button (Java copies its look and feel's Button.border and colours and sets margins
/// of 3, 1, 3, 1); the menu shows on the click, a QAbstractButton's release over the button (Java:
/// any release of the left button after a press on it); Java's use of the menu inside a menu bar
/// or another menu (a submenu) is not ported.
class KebabMenu final : public QToolButton
{
    Q_OBJECT

public:
    /// An empty menu button (KebabMenu()), objectName "kebabMenu".
    explicit KebabMenu(QWidget* parent);
    ~KebabMenu() override;
    KebabMenu(const KebabMenu&)            = delete;
    KebabMenu& operator=(const KebabMenu&) = delete;
    KebabMenu(KebabMenu&&)                 = delete;
    KebabMenu& operator=(KebabMenu&&)      = delete;

    /// Adds @p action, which stays its owner's, at the end of the menu (Java: add(new
    /// JMenuItem(action))): the item shows the action's text, icon, tooltip and enabled state,
    /// and choosing it triggers the action. A null action is a BugError.
    void addMenuItem(QAction* action);

    /// Adds a separator at the end of the menu (addSeparator()), the menu's own action.
    QAction* addMenuSeparator();

    /// The menu (getPopupMenu()).
    [[nodiscard]] QMenu& popupMenu() const noexcept { return *m_menu; }

    /// Shows the menu below the button's left edge, as a click does (showPopupMenu()); nothing
    /// while it is shown.
    void showPopup();

private:
    QMenu* m_menu;
};

}  // namespace QtRocket::Gui
