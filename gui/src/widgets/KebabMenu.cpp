#include "QtRocket/gui/widgets/KebabMenu.h"

#include <QAbstractButton>
#include <QAction>
#include <QMenu>
#include <QPoint>
#include <QString>
#include <QToolButton>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

KebabMenu::KebabMenu(QWidget* parent) : QToolButton(parent), m_menu(makeChild<QMenu>(this))
{
    setObjectName(QStringLiteral("kebabMenu"));
    // Java: setText(null), the icon alone; focusable.
    setToolButtonStyle(Qt::ToolButtonIconOnly);
    setIcon(Icons::icon(Icons::Id::MORE_OPTIONS));
    setFocusPolicy(Qt::StrongFocus);

    m_menu->setObjectName(QStringLiteral("popupMenu"));
    m_menu->setSeparatorsCollapsible(true);
    // A JMenuItem shows its action's SHORT_DESCRIPTION (Scale...:
    // RocketActions.ScaleAct.ttip.Scale); a QMenu shows its actions' tooltips only when asked to.
    m_menu->setToolTipsVisible(true);
    // A press on the button closes the shown menu and is not handed on to the button, which would
    // show the menu again on its release (Java: popupVisibleOnPress).
    m_menu->setNoReplayFor(this);
    connect(m_menu, &QMenu::aboutToHide, this, [this] { setDown(false); });

    connect(this, &QAbstractButton::clicked, this, [this] { showPopup(); });
}

KebabMenu::~KebabMenu() = default;

void KebabMenu::addMenuItem(QAction* action)
{
    if (action == nullptr)
    {
        bug("A kebab menu's item needs an action");
    }
    m_menu->addAction(action);
}

QAction* KebabMenu::addMenuSeparator()
{
    return m_menu->addSeparator();
}

void KebabMenu::showPopup()
{
    if (m_menu->isVisible())
    {
        return;
    }
    // Java: the model pressed and armed while the popup is visible.
    setDown(true);
    m_menu->popup(mapToGlobal(QPoint(0, height())));
}

}  // namespace QtRocket::Gui
