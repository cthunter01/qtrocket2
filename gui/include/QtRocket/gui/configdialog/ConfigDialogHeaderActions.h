#pragma once

#include <QList>
#include <QObject>
#include <QPointer>

class QAction;
class QWidget;

namespace QtRocket::Gui
{

/// The actions of the configuration dialog's header menu (the kebab menu, KebabMenu) for the
/// dialogs shown for one window: OpenRocket's RocketComponentConfig.createHeaderActionMenu()
/// (swing gui/configdialog/RocketComponentConfig.java:225-260), which asks the dialog's owner for
/// its RocketActions when the owner is a BasicFrame, the design window, and fills the menu with
/// Scale..., a separator, Export as OBJ and Export as SVG.
///
/// The area configdialog sits below main/, so a dialog cannot ask its window for the window's
/// actions: the window's own part hands them in. install() makes an object of this class a child
/// of the window, holding the actions; RocketComponentConfig reads them (of()) for the window its
/// dialog belongs to, when the panel is made, and shows the kebab menu after the header's preset
/// row only when there is an action to show (Java: no menu when the owner is no BasicFrame). An
/// action that has gone is left out. A window without installed actions (every window of the tests
/// of the parts, a dialog shown for some other widget) gets no kebab menu.
///
/// Who installs them: the application's main/ConfigDialogRequests, which connects every design
/// window to the dialog, is to install the window's Scale action (RocketActions) when Milestone 5's
/// menu items come (plan 12.7, run 3; Milestone 5's kebab holds Scale alone until Milestone 8's SVG
/// export: Java's "Export as OBJ" is not in QtRocket, and a separator that would end the menu is
/// not added, as KebabMenu would hide it anyway). Until then nothing installs any action, and no
/// dialog of a design window shows the menu. The actions stay their owner's; installing again
/// replaces the list.
///
/// GUI thread only.
class ConfigDialogHeaderActions final : public QObject
{
    Q_OBJECT

public:
    /// The objectName of the object install() makes.
    static constexpr const char* kObjectName = "configDialogHeaderActions";

    /// The actions of the window @p window (use install()).
    explicit ConfigDialogHeaderActions(QWidget* window);
    ~ConfigDialogHeaderActions() override;
    ConfigDialogHeaderActions(const ConfigDialogHeaderActions&)            = delete;
    ConfigDialogHeaderActions& operator=(const ConfigDialogHeaderActions&) = delete;
    ConfigDialogHeaderActions(ConfigDialogHeaderActions&&)                 = delete;
    ConfigDialogHeaderActions& operator=(ConfigDialogHeaderActions&&)      = delete;

    /// Gives the configuration dialogs shown for @p window the header actions @p actions, in that
    /// order (a separator action is a separator); null entries are left out. The object holding
    /// them is a child of @p window, made on the first call and reused afterwards.
    static void install(QWidget& window, const QList<QAction*>& actions);

    /// The header actions installed for @p window that are still there, in their order; empty
    /// when none were installed.
    [[nodiscard]] static QList<QAction*> of(const QWidget& window);

    /// The actions that are still there, in their order.
    [[nodiscard]] QList<QAction*> actions() const;

private:
    QList<QPointer<QAction>> m_actions;
};

}  // namespace QtRocket::Gui
