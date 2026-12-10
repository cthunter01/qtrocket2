#include "exit/ScenarioInput.h"

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QLineEdit>
#include <QMenu>
#include <QObject>
#include <QPoint>
#include <QRadioButton>
#include <QStackedWidget>
#include <QString>
#include <QStyle>
#include <QStyleOptionButton>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/CollapsiblePanel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/FromScratchScenario.h"
#include "main/FileMenusTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui::Test::ScenarioInput
{

void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

void settleAndDelete()
{
    settle();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

std::string shortClassName(const QObject& object)
{
    const std::string_view name = object.metaObject()->className();
    const std::size_t      at   = name.rfind("::");
    return std::string(at == std::string_view::npos ? name : name.substr(at + 2));
}

bool activateWindowOf(const QWidget& widget)
{
    QWidget* const window = widget.window();
    if (!window->isActiveWindow())
    {
        window->activateWindow();
        return QTest::qWaitForWindowActive(window);
    }
    return true;
}

std::string focusOn(QWidget& widget, std::string_view field)
{
    if (!activateWindowOf(widget))
    {
        return std::format("the window of the field {} does not become active", field);
    }
    widget.setFocus(Qt::MouseFocusReason);
    settle();
    return widget.hasFocus() ? std::string()
                             : std::format("the field {} does not take the focus", field);
}

std::string chooseUnit(UnitSelector& selector, std::string_view field, std::string_view unit)
{
    const QString wanted = QtStrings::fromUtf8(unit);
    if (selector.text() == wanted)
    {
        return {};
    }
    const OffscreenPopupWarnings popup;
    QTest::mouseClick(&selector, Qt::LeftButton);
    QMenu* const menu = selector.unitMenu();
    if (menu == nullptr || !menu->isVisible())
    {
        return std::format("the unit selector of {} opens no menu", field);
    }
    QAction* const item = menuItem(*menu, wanted);
    if (item == nullptr)
    {
        menu->hide();
        return std::format("the unit selector of {} offers no {}", field, unit);
    }
    QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(item).center());
    if (selector.text() != wanted)
    {
        return std::format("the unit selector of {} shows {} after {} was chosen", field,
                           QtStrings::toUtf8(selector.text()), unit);
    }
    return {};
}

std::string typeNumber(QAbstractSpinBox& spinBox, std::string_view field, std::string_view text)
{
    if (!activateWindowOf(spinBox))
    {
        return std::format("the window of the field {} does not become active", field);
    }
    typeInto(spinBox, QtStrings::fromUtf8(text));
    QTest::keyClick(&spinBox, Qt::Key_Return);
    settle();
    return {};
}

std::string triggerAction(QAction* action, std::string_view name)
{
    if (action == nullptr || !action->isEnabled())
    {
        return std::format("{} is not enabled", name);
    }
    action->trigger();
    settle();
    return {};
}

std::string unclickable(const QAbstractButton& button, std::string_view name)
{
    if (!button.isVisible())
    {
        return std::format("the button {} is not shown", name);
    }
    return button.isEnabled() ? std::string() : std::format("the button {} is disabled", name);
}

QPoint clickPoint(const QAbstractButton& button)
{
    const bool checkBox = qobject_cast<const QCheckBox*>(&button) != nullptr;
    if (!checkBox && qobject_cast<const QRadioButton*>(&button) == nullptr)
    {
        return button.rect().center();
    }
    QStyleOptionButton option;
    option.initFrom(&button);
    option.text     = button.text();
    option.icon     = button.icon();
    option.iconSize = button.iconSize();
    return button.style()
        ->subElementRect(checkBox ? QStyle::SE_CheckBoxClickRect : QStyle::SE_RadioButtonClickRect,
                         &option, &button)
        .center();
}

std::string click(QAbstractButton& button, std::string_view name)
{
    if (std::string refused = unclickable(button, name); !refused.empty())
    {
        return refused;
    }
    QTest::mouseClick(&button, Qt::LeftButton, Qt::NoModifier, clickPoint(button));
    return {};
}

std::string setChecked(QCheckBox& box, bool checked, std::string_view name)
{
    if (box.isChecked() == checked)
    {
        return std::format("the box {} is {} already", name, checked ? "ticked" : "unticked");
    }
    if (std::string problem = click(box, name); !problem.empty())
    {
        return problem;
    }
    settle();
    return box.isChecked() == checked ? std::string()
                                      : std::format("the box {} stays {} after a click", name,
                                                    box.isChecked() ? "ticked" : "unticked");
}

std::string chooseComboItem(QComboBox& combo, int index, std::string_view name)
{
    if (combo.currentIndex() == index)
    {
        return std::format("the combo box {} shows that item already", name);
    }
    if (!activateWindowOf(combo))
    {
        return std::format("the window of the combo box {} does not become active", name);
    }
    chooseItem(combo, index);
    settle();
    return combo.currentIndex() == index
               ? std::string()
               : std::format("the combo box {} shows another item after its choice", name);
}

std::string showTab(const QTabWidget& tabs, int index)
{
    if (tabs.currentIndex() == index)
    {
        return {};
    }
    if (!tabs.isTabEnabled(index))
    {
        return std::format(
            "the tab {} is disabled",
            QtStrings::toUtf8(FromScratchScenario::shownMenuText(tabs.tabText(index))));
    }
    QTabBar* const bar = tabs.tabBar();
    QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(index).center());
    settle();
    return tabs.currentIndex() == index
               ? std::string()
               : std::format(
                     "a click on the tab {} shows another one",
                     QtStrings::toUtf8(FromScratchScenario::shownMenuText(tabs.tabText(index))));
}

std::string bringIntoView(QWidget& widget)
{
    std::vector<QWidget*> chain{&widget};
    while (!chain.back()->isWindow() && chain.back()->parentWidget() != nullptr)
    {
        chain.push_back(chain.back()->parentWidget());
    }
    for (QWidget* const at : std::views::reverse(chain))
    {
        QWidget* const    parent = at->parentWidget();
        const auto* const stack  = qobject_cast<const QStackedWidget*>(parent);
        const auto* const tabs =
            stack != nullptr ? qobject_cast<const QTabWidget*>(stack->parentWidget()) : nullptr;
        if (tabs != nullptr && tabs->indexOf(at) >= 0)
        {
            if (std::string problem = showTab(*tabs, tabs->indexOf(at)); !problem.empty())
            {
                return problem;
            }
        }
        if (const auto* const section = qobject_cast<const CollapsiblePanel*>(at);
            section != nullptr && !section->isExpanded())
        {
            QTest::mouseClick(section->headerButton(), Qt::LeftButton);
            settle();
            if (!section->isExpanded())
            {
                return "a click on a collapsed section's header leaves it collapsed";
            }
        }
    }
    return {};
}

std::string typeValue(UnitSpinBox& spinBox, UnitSelector* selector,
                      const std::optional<std::string>& unit, const std::string& text,
                      std::string_view field)
{
    const std::shared_ptr<DoubleBinding>& binding = spinBox.binding();
    if (selector != nullptr)
    {
        if (!unit.has_value())
        {
            return std::format("the field {} has a unit selector: the edit needs a unit", field);
        }
        if (std::string problem = chooseUnit(*selector, field, *unit); !problem.empty())
        {
            return problem;
        }
    }
    else if (unit.has_value() && binding->getCurrentUnit().getUnit() != *unit)
    {
        return std::format("the field {} shows {}, not {} (it has no unit selector)", field,
                           binding->getCurrentUnit().getUnit(), *unit);
    }
    const std::optional<double> typed = Strings::javaParseDouble(text);
    if (!typed.has_value())
    {
        return std::format("the field {} does not take '{}'", field, text);
    }
    if (binding->getCurrentUnit().fromUnit(*typed) == binding->value())
    {
        return std::format("the field {} shows that value already", field);
    }
    return typeNumber(spinBox, field, text);
}

std::string typeText(QLineEdit& line, std::string_view field, const std::string& text)
{
    if (std::string problem = focusOn(line, field); !problem.empty())
    {
        return problem;
    }
    line.selectAll();
    if (text.empty())
    {
        QTest::keyClick(&line, Qt::Key_Delete);
    }
    else
    {
        QTest::keyClicks(&line, QtStrings::fromUtf8(text));
    }
    settle();
    return line.text() == QtStrings::fromUtf8(text)
               ? std::string()
               : std::format("the field {} shows '{}' after '{}' was typed", field,
                             QtStrings::toUtf8(line.text()), text);
}

}  // namespace QtRocket::Gui::Test::ScenarioInput
