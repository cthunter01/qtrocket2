#include "QtRocket/gui/configdialog/ConfigDialogHeaderActions.h"

#include <QAction>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

namespace
{

/// The object install() made for @p window, or null.
[[nodiscard]] ConfigDialogHeaderActions* installedOn(const QWidget& window)
{
    return window.findChild<ConfigDialogHeaderActions*>(
        QString::fromLatin1(ConfigDialogHeaderActions::kObjectName), Qt::FindDirectChildrenOnly);
}

}  // namespace

ConfigDialogHeaderActions::ConfigDialogHeaderActions(QWidget* window) : QObject(window)
{
    setObjectName(QString::fromLatin1(kObjectName));
}

ConfigDialogHeaderActions::~ConfigDialogHeaderActions() = default;

void ConfigDialogHeaderActions::install(QWidget& window, const QList<QAction*>& actions)
{
    ConfigDialogHeaderActions* installed = installedOn(window);
    if (installed == nullptr)
    {
        installed = makeChild<ConfigDialogHeaderActions>(&window);
    }
    installed->m_actions.clear();
    for (QAction* const action : actions)
    {
        if (action != nullptr)
        {
            installed->m_actions.append(QPointer<QAction>(action));
        }
    }
}

QList<QAction*> ConfigDialogHeaderActions::of(const QWidget& window)
{
    const ConfigDialogHeaderActions* const installed = installedOn(window);
    return installed != nullptr ? installed->actions() : QList<QAction*>();
}

QList<QAction*> ConfigDialogHeaderActions::actions() const
{
    QList<QAction*> actions;
    for (const QPointer<QAction>& action : m_actions)
    {
        if (!action.isNull())
        {
            actions.append(action.data());
        }
    }
    return actions;
}

}  // namespace QtRocket::Gui
