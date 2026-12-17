#include "dialogs/simulation/SimulationExtensionMenuTestSupport.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QList>
#include <QMenu>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QTimer>

#include <gtest/gtest.h>

#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Config.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// @p text as a menu shows it: an escaped '&' as one.
[[nodiscard]] std::string shown(const QString& text)
{
    QString unescaped = text;
    return QtStrings::toUtf8(unescaped.replace(QStringLiteral("&&"), QStringLiteral("&")));
}

/// "true" or "false", as Java prints a boolean.
[[nodiscard]] const char* javaBool(bool value)
{
    return value ? "true" : "false";
}

/// The lines of menuWalk() of @p menu, indented by @p indent, appended to @p lines.
void appendMenuWalk(std::vector<std::string>& lines, const QMenu& menu, const std::string& indent)
{
    for (const QAction* const action : menu.actions())
    {
        if (const QMenu* const submenu = action->menu(); submenu != nullptr)
        {
            lines.push_back(indent + "MENU [" + shown(submenu->title()) +
                            "] enabled=" + javaBool(action->isEnabled()));
            appendMenuWalk(lines, *submenu, indent + "  ");
        }
        else if (action->isSeparator())
        {
            lines.push_back(indent + "OTHER separator");
        }
        else
        {
            lines.push_back(
                indent + "ITEM [" + shown(action->text()) + "] enabled=" +
                javaBool(action->isEnabled()) + " icon=" + javaBool(!action->icon().isNull()) +
                " tip=" + (menu.toolTipsVisible() ? QtStrings::toUtf8(action->toolTip()) : "null"));
        }
    }
}

/// The texts of @p path, split at " > ".
[[nodiscard]] std::vector<std::string> pathTexts(std::string_view path)
{
    constexpr std::string_view kSeparator = " > ";
    std::vector<std::string>   texts;
    while (true)
    {
        const std::size_t at = path.find(kSeparator);
        if (at == std::string_view::npos)
        {
            texts.emplace_back(path);
            return texts;
        }
        texts.emplace_back(path.substr(0, at));
        path.remove_prefix(at + kSeparator.size());
    }
}

/// The action of @p menu shown as @p text (a submenu's when @p submenu), or null.
[[nodiscard]] QAction* actionShownAs(const QMenu& menu, const std::string& text, bool submenu)
{
    for (QAction* const action : menu.actions())
    {
        const bool isSubmenu = action->menu() != nullptr;
        if (isSubmenu == submenu &&
            shown(isSubmenu ? action->menu()->title() : action->text()) == text)
        {
            return action;
        }
    }
    return nullptr;
}

}  // namespace

ExtensionsTab::ExtensionsTab(const char* example, std::size_t index)
  : m_design(example),
    m_simulation(m_design.simulation(index)),
    m_panel(
        makeChild<SimulationOptionsPanel>(&m_window, m_simulation, m_services.services(), m_scope))
{
}

ExtensionsTab::~ExtensionsTab()
{
    m_scope.release();
}

std::vector<std::string> menuWalk(const QMenu& menu)
{
    std::vector<std::string> lines;
    appendMenuWalk(lines, menu, "  ");
    return lines;
}

std::vector<std::string> withoutScriptsSubmenu(std::span<const std::string_view> pins)
{
    constexpr std::string_view kScripts = "  MENU [Scripts] enabled=true";
    constexpr std::string_view kInside  = "    ";
    std::vector<std::string>   lines;
    int                        found  = 0;
    bool                       inside = false;
    for (const std::string_view pin : pins)
    {
        if (pin == kScripts)
        {
            ++found;
            inside = true;
            continue;
        }
        if (inside && pin.starts_with(kInside))
        {
            continue;
        }
        inside = false;
        lines.emplace_back(pin);
    }
    EXPECT_EQ(found, 1) << "the Scripts submenu of the pinned menu";
    return lines;
}

QAction* menuItem(const QMenu& menu, std::string_view path)
{
    const std::vector<std::string> texts = pathTexts(path);
    const QMenu*                   inner = &menu;
    for (std::size_t index = 0; index + 1 < texts.size(); ++index)
    {
        const QAction* const submenu = actionShownAs(*inner, texts[index], true);
        if (submenu == nullptr)
        {
            ADD_FAILURE() << "no submenu " << texts[index] << " of " << path;
            return nullptr;
        }
        inner = submenu->menu();
    }
    QAction* const item = actionShownAs(*inner, texts.back(), false);
    EXPECT_NE(item, nullptr) << "no item " << path;
    return item;
}

std::string configText(const Config& config)
{
    std::string text = "{";
    for (const std::string& key : config.keySet())
    {
        text += " " + key;
    }
    return text + " }";
}

ConfiguratorDialogLog::ConfiguratorDialogLog()
{
    QCoreApplication::instance()->installEventFilter(this);
}

ConfiguratorDialogLog::~ConfiguratorDialogLog()
{
    QCoreApplication::instance()->removeEventFilter(this);
}

std::string ConfiguratorDialogLog::takeShown()
{
    std::string text;
    for (const QString& title : m_titles)
    {
        text += (text.empty() ? "[" : " [") + QtStrings::toUtf8(title) + "]";
    }
    m_titles.clear();
    return text.empty() ? "none" : text;
}

bool ConfiguratorDialogLog::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Show)
    {
        if (const auto* const dialog =
                qobject_cast<const SimulationExtensionConfiguratorDialog*>(watched);
            dialog != nullptr)
        {
            m_titles.push_back(dialog->windowTitle());
            QTimer::singleShot(0, dialog, [dialog] { dialog->closeButton().click(); });
        }
    }
    return QObject::eventFilter(watched, event);
}

}  // namespace QtRocket::Gui::Test
