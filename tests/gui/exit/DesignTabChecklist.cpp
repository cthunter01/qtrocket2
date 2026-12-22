#include "exit/DesignTabChecklist.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QLabel>
#include <QLatin1Char>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QObject>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QString>
#include <QTabWidget>
#include <QTableView>
#include <QTextDocument>
#include <QTextEdit>
#include <QTreeView>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/CollapsiblePanel.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/DropdownButton.h"
#include "QtRocket/gui/widgets/KebabMenu.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui::Test
{

using QtRocket::Test::DesignTabSurfacePin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;

std::unique_ptr<OpenRocketDocument> designTabNewDesign()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    RocketComponent&                    stage    = document->getRocket().getChild(0);
    stage.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::NOSE_CONE));
    RocketComponent& body =
        stage.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::BODY_TUBE));
    stage.addChild(ComponentFactory::createWithBuiltinMaterials(ComponentKind::TRANSITION));
    for (const ComponentKind kind :
         {ComponentKind::TRAPEZOID_FIN_SET, ComponentKind::ELLIPTICAL_FIN_SET,
          ComponentKind::FREEFORM_FIN_SET, ComponentKind::TUBE_FIN_SET, ComponentKind::LAUNCH_LUG,
          ComponentKind::RAIL_BUTTON, ComponentKind::INNER_TUBE, ComponentKind::TUBE_COUPLER,
          ComponentKind::CENTERING_RING, ComponentKind::BULKHEAD, ComponentKind::ENGINE_BLOCK,
          ComponentKind::PARACHUTE, ComponentKind::STREAMER, ComponentKind::SHOCK_CORD,
          ComponentKind::MASS_COMPONENT, ComponentKind::PARALLEL_STAGE, ComponentKind::POD_SET})
    {
        body.addChild(ComponentFactory::createWithBuiltinMaterials(kind));
    }
    return document;
}

// ------------------------------------------------------------------------------------- texts

namespace
{

/// @p c in lower case, for an ASCII letter.
[[nodiscard]] char lowerAscii(char c) noexcept
{
    constexpr int kCaseOffset = 'a' - 'A';
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + kCaseOffset) : c;
}

/// The HTML entity at the start of @p text (&nbsp;, &amp;, &lt;, &gt;, &quot;) and what it
/// stands for, or nullopt.
[[nodiscard]] std::optional<std::pair<std::string_view, std::string_view>> entityAt(
    std::string_view text) noexcept
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 5> kEntities{
        {{"&nbsp;", " "}, {"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}}};
    for (const auto& entity : kEntities)
    {
        if (text.starts_with(entity.first))
        {
            return entity;
        }
    }
    return std::nullopt;
}

/// @p text with its HTML entities decoded (entityAt()).
[[nodiscard]] std::string decodeEntities(std::string_view text)
{
    std::string decoded;
    for (std::size_t at = 0; at < text.size();)
    {
        if (const auto entity = entityAt(text.substr(at)); entity.has_value())
        {
            decoded += entity->second;
            at += entity->first.size();
            continue;
        }
        decoded += text[at];
        ++at;
    }
    return decoded;
}

/// @p text without its HTML tags, a line break (<br>, </p>, <p>) a space, the entities decoded.
[[nodiscard]] std::string withoutTags(std::string_view text)
{
    std::string plain;
    std::size_t index = 0;
    while (index < text.size())
    {
        const std::size_t end = text[index] == '<' ? text.find('>', index) : std::string_view::npos;
        if (end == std::string_view::npos)
        {
            plain += text[index];
            ++index;
            continue;
        }
        std::string tag(text.substr(index + 1, end - index - 1));
        std::ranges::transform(tag, tag.begin(), lowerAscii);
        if (tag.starts_with("br") || tag == "p" || tag == "/p" || tag.starts_with("p "))
        {
            plain += ' ';
        }
        index = end + 1;
    }
    return decodeEntities(plain);
}

/// Whether @p text starts with "<html", in any case.
[[nodiscard]] bool startsAsHtml(std::string_view text)
{
    constexpr std::string_view kHtml = "<html";
    if (text.size() < kHtml.size())
    {
        return false;
    }
    std::string start(text.substr(0, kHtml.size()));
    std::ranges::transform(start, start.begin(), lowerAscii);
    return start == kHtml;
}

}  // namespace

std::string checklistText(std::string_view text, bool richText)
{
    const std::string plain =
        richText || startsAsHtml(text) ? withoutTags(text) : std::string(text);
    // "..." as the ellipsis; white space (a no-break space, U+00A0, too) collapsed.
    constexpr std::string_view kEllipsis = "\u2026";
    constexpr std::string_view kNoBreak  = "\u00A0";
    std::string                collapsed;
    bool                       pendingSpace = false;
    for (std::size_t index = 0; index < plain.size();)
    {
        const std::string_view rest = std::string_view(plain).substr(index);
        const bool space = rest.front() == ' ' || rest.front() == '\n' || rest.front() == '\t' ||
                           rest.front() == '\r' || rest.starts_with(kNoBreak);
        if (space)
        {
            pendingSpace = !collapsed.empty();
            index += rest.starts_with(kNoBreak) ? kNoBreak.size() : 1;
            continue;
        }
        if (pendingSpace)
        {
            collapsed += ' ';
            pendingSpace = false;
        }
        if (rest.starts_with("..."))
        {
            collapsed += kEllipsis;
            index += 3;
            continue;
        }
        collapsed += rest.front();
        ++index;
    }
    return collapsed;
}

std::string_view checklistFieldName(ChecklistField field) noexcept
{
    switch (field)
    {
        case ChecklistField::TEXT:
            return "text";
        case ChecklistField::TIP:
            return "tip";
        case ChecklistField::ENABLED:
            return "enabled";
        case ChecklistField::VISIBLE:
            return "visible";
        case ChecklistField::MODAL:
            return "modal";
        case ChecklistField::NAME:
            return "name";
        case ChecklistField::SELECTED_TAB:
            return "selected tab";
        case ChecklistField::SELECTED:
            return "selected";
    }
    return "?";
}

bool checklistPatternMatches(std::string_view pattern, std::string_view id) noexcept
{
    // Iterative glob with '*' only: the last star's place is where a mismatch backtracks to.
    std::size_t p    = 0;
    std::size_t i    = 0;
    std::size_t star = std::string_view::npos;
    std::size_t mark = 0;
    while (i < id.size())
    {
        if (p < pattern.size() && pattern[p] == '*')
        {
            star = p++;
            mark = i;
        }
        else if (p < pattern.size() && pattern[p] == id[i])
        {
            ++p;
            ++i;
        }
        else if (star != std::string_view::npos)
        {
            p = star + 1;
            i = ++mark;
        }
        else
        {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*')
    {
        ++p;
    }
    return p == pattern.size();
}

void ChecklistReport::add(const ChecklistReport& other)
{
    present += other.present;
    changed += other.changed;
    for (const auto& [label, count] : other.absent)
    {
        absent[label] += count;
    }
    gaps.insert(gaps.end(), other.gaps.begin(), other.gaps.end());
    failures.insert(failures.end(), other.failures.begin(), other.failures.end());
}

// ------------------------------------------------------------------------------------ the walk

namespace
{

/// A text of Qt as UTF-8, without a mnemonic's mark ("&" before a letter; "&&" an ampersand).
[[nodiscard]] std::string withoutMnemonic(const QString& text)
{
    QString plain;
    for (qsizetype index = 0; index < text.size(); ++index)
    {
        if (text.at(index) == QLatin1Char('&') && index + 1 < text.size())
        {
            ++index;
        }
        plain += text.at(index);
    }
    return QtStrings::toUtf8(plain);
}

/// @p text as the checklist compares it, rich when Qt would show it as rich text.
[[nodiscard]] std::string shownText(const QString& text)
{
    return checklistText(QtStrings::toUtf8(text), Qt::mightBeRichText(text));
}

/// Appends the widgets of @p layout that are @p owner's children, in the layout's order (a layout
/// inside it in its place), to @p widgets.
void addLayoutWidgets(const QLayout& layout, const QWidget& owner,
                      std::vector<const QWidget*>& widgets)
{
    for (int index = 0; index < layout.count(); ++index)
    {
        QLayoutItem* const item = layout.itemAt(index);
        if (const QLayout* const inner = item->layout(); inner != nullptr)
        {
            addLayoutWidgets(*inner, owner, widgets);
        }
        else if (const QWidget* const child = item->widget();
                 child != nullptr && child->parentWidget() == &owner)
        {
            widgets.push_back(child);
        }
    }
}

/// The child widgets of @p widget: those its layout holds in the layout's order, then the others
/// in the order of their creation.
[[nodiscard]] std::vector<const QWidget*> orderedChildren(const QWidget& widget)
{
    std::vector<const QWidget*> widgets;
    if (const QLayout* const layout = widget.layout(); layout != nullptr)
    {
        addLayoutWidgets(*layout, widget, widgets);
    }
    for (const QObject* const child : widget.children())
    {
        const auto* const childWidget = qobject_cast<const QWidget*>(child);
        if (childWidget != nullptr && std::ranges::find(widgets, childWidget) == widgets.end())
        {
            widgets.push_back(childWidget);
        }
    }
    return widgets;
}

/// The walk's builder.
class Walker
{
public:
    Walker(ChecklistWalk& walk, std::span<const QWidget* const> excluded)
      : m_walk(&walk), m_excluded(excluded)
    {
    }

    /// The nodes of @p widget's children, below @p parent.
    void children(const QWidget& widget, std::optional<std::size_t> parent)
    {
        for (const QWidget* const childWidget : orderedChildren(widget))
        {
            if (std::ranges::find(m_excluded, childWidget) != m_excluded.end())
            {
                continue;
            }
            if (const auto* const menu = qobject_cast<const QMenu*>(childWidget); menu != nullptr)
            {
                menuItems(*menu, parent);
                children(*menu, parent);
                continue;
            }
            if (childWidget->isWindow())
            {
                continue;
            }
            this->widget(*childWidget, parent);
        }
    }

    /// The items of @p menu, below @p parent: a separator, a submenu (its items below it) or an
    /// item.
    void menuItems(const QMenu& menu, std::optional<std::size_t> parent)
    {
        for (const QAction* const action : menu.actions())
        {
            ChecklistNode node;
            node.object  = action;
            node.parent  = parent;
            node.visible = action->isVisible();
            node.enabled = action->isEnabled();
            node.checked = action->isChecked();
            node.icon    = !action->icon().isNull();
            if (action->isSeparator())
            {
                node.kind = SwingEntryKind::SEPARATOR;
                add(std::move(node));
                continue;
            }
            node.text = checklistText(withoutMnemonic(action->text()));
            // An item without a tooltip of its own shows Qt's of its text.
            const QAction plain(action->text());
            node.tip =
                action->toolTip() == plain.toolTip() ? std::string() : shownText(action->toolTip());
            if (const QMenu* const submenu = action->menu(); submenu != nullptr)
            {
                node.kind               = SwingEntryKind::MENU;
                node.name               = QtStrings::toUtf8(submenu->objectName());
                const std::size_t index = add(std::move(node));
                menuItems(*submenu, index);
                continue;
            }
            node.kind = action->isCheckable() ? SwingEntryKind::CHECKITEM : SwingEntryKind::ITEM;
            node.name = QtStrings::toUtf8(action->objectName());
            add(std::move(node));
        }
    }

    /// The node of @p widget (none for a plain container), and its children's.
    void widget(const QWidget& widget, std::optional<std::size_t> parent)
    {
        if (tabs(widget, parent) || leaf(widget, parent) || button(widget, parent) ||
            container(widget, parent))
        {
            return;
        }
        children(widget, parent);
    }

private:
    /// A node of @p widget of the kind @p kind showing @p text.
    [[nodiscard]] static ChecklistNode nodeOf(const QWidget& widget, SwingEntryKind kind,
                                              std::string text, std::optional<std::size_t> parent)
    {
        return {.object      = &widget,
                .kind        = kind,
                .name        = QtStrings::toUtf8(widget.objectName()),
                .text        = std::move(text),
                .tip         = shownText(widget.toolTip()),
                .enabled     = widget.isEnabled(),
                .visible     = !widget.isHidden(),
                .checked     = false,
                .icon        = false,
                .parent      = parent,
                .selectedTab = std::nullopt};
    }

    std::size_t add(ChecklistNode node)
    {
        m_walk->push_back(std::move(node));
        return m_walk->size() - 1;
    }

    /// A tab widget: TABS, then each page a TAB with its widgets below it.
    bool tabs(const QWidget& widget, std::optional<std::size_t> parent)
    {
        const auto* const tabWidget = qobject_cast<const QTabWidget*>(&widget);
        if (tabWidget == nullptr)
        {
            return false;
        }
        ChecklistNode tabsNode  = nodeOf(widget, SwingEntryKind::TABS, {}, parent);
        tabsNode.selectedTab    = tabWidget->currentIndex();
        const std::size_t index = add(std::move(tabsNode));
        for (int tab = 0; tab < tabWidget->count(); ++tab)
        {
            const QWidget* const page = tabWidget->widget(tab);
            ChecklistNode     node{.object = page,
                                   .kind   = SwingEntryKind::TAB,
                                   .name   = QtStrings::toUtf8(page->objectName()),
                                   .text = checklistText(withoutMnemonic(tabWidget->tabText(tab))),
                                   .tip  = shownText(tabWidget->tabToolTip(tab)),
                                   .enabled     = tabWidget->isTabEnabled(tab),
                                   .visible     = tabWidget->isTabVisible(tab),
                                   .checked     = false,
                                   .icon        = !tabWidget->tabIcon(tab).isNull(),
                                   .parent      = index,
                                   .selectedTab = std::nullopt};
            const std::size_t pageIndex = add(std::move(node));
            children(*page, pageIndex);
        }
        return true;
    }

    /// A widget without widgets of its own: a field, spin box, slider, label, text editor or view.
    bool leaf(const QWidget& widget, std::optional<std::size_t> parent)
    {
        if (qobject_cast<const QScrollBar*>(&widget) != nullptr)
        {
            return true;
        }
        if (const auto* const spin = qobject_cast<const QAbstractSpinBox*>(&widget);
            spin != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::SPINNER,
                       checklistText(QtStrings::toUtf8(spin->text())), parent));
            return true;
        }
        if (qobject_cast<const QAbstractSlider*>(&widget) != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::SLIDER, {}, parent));
            return true;
        }
        if (const auto* const field = qobject_cast<const QLineEdit*>(&widget); field != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::FIELD,
                       checklistText(QtStrings::toUtf8(field->text())), parent));
            return true;
        }
        if (const auto* const label = qobject_cast<const QLabel*>(&widget); label != nullptr)
        {
            const bool rich =
                label->textFormat() == Qt::RichText ||
                (label->textFormat() == Qt::AutoText && Qt::mightBeRichText(label->text()));
            const QString text = label->buddy() != nullptr && !rich
                                     ? QtStrings::fromUtf8(withoutMnemonic(label->text()))
                                     : label->text();
            ChecklistNode node = nodeOf(widget, SwingEntryKind::LABEL,
                                        checklistText(QtStrings::toUtf8(text), rich), parent);
            node.icon          = !label->pixmap().isNull();
            add(std::move(node));
            return true;
        }
        return textOrView(widget, parent);
    }

    /// A text editor or an item view.
    bool textOrView(const QWidget& widget, std::optional<std::size_t> parent)
    {
        if (qobject_cast<const DescriptionArea*>(&widget) != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::DESCRIPTION, {}, parent));
            return true;
        }
        if (const auto* const edit = qobject_cast<const QTextEdit*>(&widget); edit != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::TEXTAREA,
                       checklistText(QtStrings::toUtf8(edit->toPlainText())), parent));
            return true;
        }
        if (const auto* const edit = qobject_cast<const QPlainTextEdit*>(&widget); edit != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::TEXTAREA,
                       checklistText(QtStrings::toUtf8(edit->toPlainText())), parent));
            return true;
        }
        if (qobject_cast<const QTreeView*>(&widget) != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::TREE, {}, parent));
            return true;
        }
        if (qobject_cast<const QTableView*>(&widget) != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::TABLE, {}, parent));
            return true;
        }
        if (qobject_cast<const QAbstractItemView*>(&widget) != nullptr)
        {
            add(nodeOf(widget, SwingEntryKind::LIST, {}, parent));
            return true;
        }
        return false;
    }

    /// A button: a unit selector, colour button, kebab or dropdown button, a check box or radio
    /// button, a toggle or a plain button (its menu's items below it).
    bool button(const QWidget& widget, std::optional<std::size_t> parent)
    {
        const auto* const button = qobject_cast<const QAbstractButton*>(&widget);
        if (button == nullptr)
        {
            return false;
        }
        const std::string text = checklistText(withoutMnemonic(button->text()));
        SwingEntryKind    kind =
            button->isCheckable() ? SwingEntryKind::TOGGLE : SwingEntryKind::BUTTON;
        if (qobject_cast<const UnitSelector*>(&widget) != nullptr)
        {
            kind = SwingEntryKind::UNIT;
        }
        else if (qobject_cast<const ColorChooserButton*>(&widget) != nullptr)
        {
            kind = SwingEntryKind::COLOR;
        }
        else if (qobject_cast<const KebabMenu*>(&widget) != nullptr)
        {
            kind = SwingEntryKind::KEBAB;
        }
        else if (qobject_cast<const DropdownButton*>(&widget) != nullptr)
        {
            kind = SwingEntryKind::DROPDOWN;
        }
        else if (qobject_cast<const QCheckBox*>(&widget) != nullptr)
        {
            kind = SwingEntryKind::CHECK;
        }
        else if (qobject_cast<const QRadioButton*>(&widget) != nullptr)
        {
            kind = SwingEntryKind::RADIO;
        }
        ChecklistNode node      = nodeOf(widget, kind, text, parent);
        node.checked            = button->isChecked();
        node.icon               = !button->icon().isNull();
        const std::size_t index = add(std::move(node));
        children(widget, index);
        return true;
    }

    /// A combo box (a popup menu of its own below it), a titled box, a collapsible section, a
    /// scroll area (its widget in its place) or a line.
    bool container(const QWidget& widget, std::optional<std::size_t> parent)
    {
        if (const auto* const combo = qobject_cast<const QComboBox*>(&widget); combo != nullptr)
        {
            const std::size_t index =
                add(nodeOf(widget, SwingEntryKind::COMBO,
                           checklistText(QtStrings::toUtf8(combo->currentText())), parent));
            for (const QObject* const child : widget.children())
            {
                if (const auto* const menu = qobject_cast<const QMenu*>(child); menu != nullptr)
                {
                    menuItems(*menu, index);
                    children(*menu, index);
                }
            }
            return true;
        }
        if (const auto* const box = qobject_cast<const QGroupBox*>(&widget);
            box != nullptr && !box->title().isEmpty())
        {
            const std::size_t index =
                add(nodeOf(widget, SwingEntryKind::BORDER,
                           checklistText(withoutMnemonic(box->title())), parent));
            children(widget, index);
            return true;
        }
        if (const auto* const panel = qobject_cast<const CollapsiblePanel*>(&widget);
            panel != nullptr)
        {
            const std::size_t index =
                add(nodeOf(widget, SwingEntryKind::BORDER,
                           checklistText(withoutMnemonic(panel->headerButton()->text())), parent));
            if (panel->content() != nullptr)
            {
                this->widget(*panel->content(), index);
            }
            return true;
        }
        if (const auto* const area = qobject_cast<const QScrollArea*>(&widget); area != nullptr)
        {
            if (area->widget() != nullptr)
            {
                this->widget(*area->widget(), parent);
            }
            return true;
        }
        if (const auto* const frame = qobject_cast<const QFrame*>(&widget);
            frame != nullptr &&
            (frame->frameShape() == QFrame::HLine || frame->frameShape() == QFrame::VLine))
        {
            add(nodeOf(widget, SwingEntryKind::SEPARATOR, {}, parent));
            return true;
        }
        return false;
    }

    ChecklistWalk*                  m_walk;
    std::span<const QWidget* const> m_excluded;
};

}  // namespace

ChecklistWalk checklistWalk(const QWidget& root, std::span<const QWidget* const> excluded)
{
    ChecklistWalk walk;
    Walker        walker(walk, excluded);
    walker.children(root, std::nullopt);
    return walk;
}

ChecklistWalk checklistMenuBarWalk(const QMenuBar& menuBar)
{
    ChecklistWalk walk;
    Walker        walker(walk, {});
    for (const QAction* const action : menuBar.actions())
    {
        const QMenu* const menu = action->menu();
        if (menu == nullptr)
        {
            continue;
        }
        walk.push_back({.object      = action,
                        .kind        = SwingEntryKind::MENU,
                        .name        = QtStrings::toUtf8(menu->objectName()),
                        .text        = checklistText(withoutMnemonic(action->text())),
                        .tip         = {},
                        .enabled     = action->isEnabled(),
                        .visible     = action->isVisible(),
                        .checked     = false,
                        .icon        = !action->icon().isNull(),
                        .parent      = std::nullopt,
                        .selectedTab = std::nullopt});
        walker.menuItems(*menu, walk.size() - 1);
    }
    return walk;
}

ChecklistWalk checklistMenuWalk(const QMenu& menu)
{
    ChecklistWalk walk;
    Walker        walker(walk, {});
    walker.menuItems(menu, std::nullopt);
    walker.children(menu, std::nullopt);
    return walk;
}

// ---------------------------------------------------------------------------------- the check

namespace
{

/// The kinds whose text is a value (found by their property or tooltip before their text).
[[nodiscard]] bool showsAValue(SwingEntryKind kind) noexcept
{
    switch (kind)
    {
        case SwingEntryKind::SPINNER:
        case SwingEntryKind::SLIDER:
        case SwingEntryKind::UNIT:
        case SwingEntryKind::FIELD:
        case SwingEntryKind::TEXTAREA:
        case SwingEntryKind::COMBO:
        case SwingEntryKind::COLOR:
        case SwingEntryKind::LIST:
        case SwingEntryKind::TABLE:
        case SwingEntryKind::TREE:
        case SwingEntryKind::DESCRIPTION:
            return true;
        default:
            return false;
    }
}

/// The kinds whose selected state the inventory records (SwingEntryPin::selected): a check box,
/// toggle, radio button, check item or radio item.
[[nodiscard]] bool hasSelection(SwingEntryKind kind) noexcept
{
    switch (kind)
    {
        case SwingEntryKind::CHECK:
        case SwingEntryKind::TOGGLE:
        case SwingEntryKind::RADIO:
        case SwingEntryKind::CHECKITEM:
        case SwingEntryKind::RADIOITEM:
            return true;
        default:
            return false;
    }
}

/// Whether QtRocket's @p shown kind can stand for OpenRocket's @p swing kind.
[[nodiscard]] bool standsFor(SwingEntryKind swing, SwingEntryKind shown) noexcept
{
    using K = SwingEntryKind;
    if (swing == shown)
    {
        return true;
    }
    const auto any = [shown](std::initializer_list<K> kinds) {
        return std::ranges::find(kinds, shown) != kinds.end();
    };
    switch (swing)
    {
        case K::ITEM:
        case K::CHECKITEM:
        case K::RADIOITEM:
            return any({K::ITEM, K::CHECKITEM, K::RADIOITEM});
        case K::BUTTON:
            return any({K::TOGGLE, K::DROPDOWN});
        case K::TOGGLE:
            return any({K::BUTTON, K::CHECK});
        case K::CHECK:
            return any({K::TOGGLE});
        case K::FIELD:
            return any({K::LABEL, K::TEXTAREA});
        case K::TEXTAREA:
            return any({K::LABEL, K::FIELD, K::DESCRIPTION});
        case K::DESCRIPTION:
            return any({K::TEXTAREA, K::LABEL});
        case K::UNIT:
            return any({K::LABEL});
        case K::COLOR:
        case K::DROPDOWN:
            return any({K::BUTTON});
        case K::POPUP:
            return any({K::MENU});
        default:
            return false;
    }
}

/// The first row of @p rows whose pattern matches @p id, or null.
template <class Row>
[[nodiscard]] const Row* rowFor(std::span<const Row> rows, std::string_view id)
{
    const auto found = std::ranges::find_if(
        rows, [id](const Row& row) { return checklistPatternMatches(row.pattern, id); });
    return found != rows.end() ? &*found : nullptr;
}

/// Whether an absence may carry the label @p milestone (kChecklistAbsenceLabels: a milestone still
/// to come, or "out").
[[nodiscard]] bool isAbsenceLabel(std::string_view milestone) noexcept
{
    return std::ranges::find(kChecklistAbsenceLabels, milestone) != kChecklistAbsenceLabels.end();
}

/// The change of @p field listed for the entry @p id, or null.
[[nodiscard]] const ChecklistChange* changeFor(std::span<const ChecklistChange> changes,
                                               std::string_view id, ChecklistField field)
{
    const auto found = std::ranges::find_if(changes, [id, field](const ChecklistChange& change) {
        return change.field == field && checklistPatternMatches(change.pattern, id);
    });
    return found != changes.end() ? &*found : nullptr;
}

/// "true" or "false".
[[nodiscard]] std::string_view boolText(bool value) noexcept
{
    return value ? "true" : "false";
}

/// One field of an entry as OpenRocket and QtRocket show it.
struct FieldValues
{
    std::string_view id;
    ChecklistField   field = ChecklistField::TEXT;
    std::string_view java;
    std::string_view shown;
};

/// Compares @p values: a difference must be the change @p changes list for the entry, and a listed
/// change must show (a failure into @p report otherwise, and @p failed set); a listed change that
/// shows sets @p changedEntry.
void compareField(ChecklistReport& report, std::span<const ChecklistChange> changes,
                  const FieldValues& values, bool& changedEntry, bool& failed)
{
    const ChecklistChange* const change = changeFor(changes, values.id, values.field);
    const std::string            java(values.java);
    const std::string            prefix = std::string(values.id) + ": " +
                                          std::string(checklistFieldName(values.field)) + " '" +
                                          std::string(values.shown) + "'";
    if (change == nullptr)
    {
        if (values.java != values.shown)
        {
            report.failures.push_back(prefix + ", OpenRocket's '" + java + "'");
            failed = true;
        }
        return;
    }
    if (values.shown == change->shown && values.java != values.shown)
    {
        changedEntry = true;
        return;
    }
    report.failures.push_back(prefix + ", listed as '" + std::string(change->shown) +
                              "' (OpenRocket's '" + java + "')");
    failed = true;
}

/// The check of one surface.
class SurfaceCheck
{
public:
    SurfaceCheck(const DesignTabSurfacePin& surface, const ChecklistWalk& walk,
                 const ChecklistTables& tables)
      : m_surface(&surface),
        m_walk(&walk),
        m_tables(&tables),
        m_claimed(walk.size(), false),
        m_counterpart(surface.entries.size()),
        m_label(surface.entries.size())
    {
    }

    [[nodiscard]] ChecklistReport run()
    {
        for (std::size_t index = 0; index < m_surface->entries.size(); ++index)
        {
            checkEntry(index);
        }
        return std::move(m_report);
    }

private:
    /// What QtRocket should show of @p entry's @p field: OpenRocket's, or the listed change's.
    [[nodiscard]] std::string expectedText(const SwingEntryPin& entry) const
    {
        const ChecklistChange* const change =
            changeFor(m_tables->changed, entry.id, ChecklistField::TEXT);
        return change != nullptr ? std::string(change->shown)
                                 : checklistText(entry.text.value_or(""));
    }
    [[nodiscard]] std::string expectedTip(const SwingEntryPin& entry) const
    {
        const ChecklistChange* const change =
            changeFor(m_tables->changed, entry.id, ChecklistField::TIP);
        return change != nullptr ? std::string(change->shown)
                                 : checklistText(entry.tip.value_or(""));
    }

    /// Whether the node @p node lies in the scope @p scope (nullopt: the whole walk).
    [[nodiscard]] bool inScope(std::size_t node, std::optional<std::size_t> scope) const
    {
        if (!scope.has_value())
        {
            return true;
        }
        for (std::optional<std::size_t> at = (*m_walk)[node].parent; at.has_value();
             at                            = (*m_walk)[*at].parent)
        {
            if (*at == *scope)
            {
                return true;
            }
        }
        return false;
    }

    /// The first unclaimed node of @p scope that stands for @p entry's kind and satisfies @p test.
    template <class Test>
    [[nodiscard]] std::optional<std::size_t> firstNode(const SwingEntryPin&       entry,
                                                       std::optional<std::size_t> scope,
                                                       Test                       test) const
    {
        // A node of the entry's own kind first, then one of a kind that stands for it.
        for (const bool exact : {true, false})
        {
            for (std::size_t node = 0; node < m_walk->size(); ++node)
            {
                const SwingEntryKind kind = (*m_walk)[node].kind;
                if (!m_claimed[node] &&
                    (exact ? kind == entry.kind : standsFor(entry.kind, kind)) &&
                    inScope(node, scope) && test((*m_walk)[node]))
                {
                    return node;
                }
            }
        }
        return std::nullopt;
    }

    /// The node whose object name is @p objectName, anywhere in the walk (a locator's), or
    /// nullopt.
    [[nodiscard]] std::optional<std::size_t> named(std::string_view objectName) const
    {
        for (std::size_t node = 0; node < m_walk->size(); ++node)
        {
            if ((*m_walk)[node].name == objectName)
            {
                return node;
            }
        }
        return std::nullopt;
    }

    /// The counterpart of @p entry in @p scope by its texts (see the file comment): the text
    /// first, or the tooltip first for a widget that shows a value; nullopt when neither finds it.
    [[nodiscard]] std::optional<std::size_t> byTexts(const SwingEntryPin&       entry,
                                                     std::optional<std::size_t> scope,
                                                     const std::string&         text,
                                                     const std::string&         tip) const
    {
        const auto byText   = [&text](const ChecklistNode& node) { return node.text == text; };
        const auto byTip    = [&tip](const ChecklistNode& node) { return node.tip == tip; };
        const bool tipFirst = showsAValue(entry.kind);
        std::optional<std::size_t> found;
        if (const std::string& first = tipFirst ? tip : text; !first.empty())
        {
            found = tipFirst ? firstNode(entry, scope, byTip) : firstNode(entry, scope, byText);
        }
        if (const std::string& second = tipFirst ? text : tip;
            !found.has_value() && !second.empty())
        {
            found = tipFirst ? firstNode(entry, scope, byText) : firstNode(entry, scope, byTip);
        }
        return found;
    }

    /// The counterpart of @p entry in @p scope (see the file comment).
    [[nodiscard]] std::optional<std::size_t> find(const SwingEntryPin&       entry,
                                                  std::optional<std::size_t> scope) const
    {
        if (const ChecklistLocator* const locator = rowFor(m_tables->locators, entry.id);
            locator != nullptr)
        {
            return named(locator->objectName);
        }
        if (entry.kind == SwingEntryKind::SEPARATOR)
        {
            // The next separator of its menu or panel.
            return firstNode(entry, scope, [](const ChecklistNode& /*node*/) { return true; });
        }
        if (!entry.name.empty())
        {
            const std::optional<std::size_t> byName =
                firstNode(entry, scope,
                          [&entry](const ChecklistNode& node) { return node.name == entry.name; });
            if (byName.has_value())
            {
                return byName;
            }
        }
        const std::string                text  = expectedText(entry);
        const std::string                tip   = expectedTip(entry);
        const std::optional<std::size_t> found = byTexts(entry, scope, text, tip);
        if (found.has_value() || !text.empty() || !tip.empty() || !entry.name.empty())
        {
            return found;
        }
        // Nothing to find it by but its kind: an empty one of its kind (a picture for an icon).
        return firstNode(entry, scope, [&entry](const ChecklistNode& node) {
            return node.text.empty() && (!entry.icon || node.icon);
        });
    }

    void checkEntry(std::size_t index)
    {
        const SwingEntryPin&       entry = m_surface->entries[index];
        std::optional<std::size_t> scope;
        if (entry.parent.has_value())
        {
            const std::optional<std::size_t>& parent = m_counterpart[*entry.parent];
            if (!parent.has_value())
            {
                absent(index, m_label[*entry.parent]);
                return;
            }
            scope = parent;
        }
        const std::optional<std::size_t> node = find(entry, scope);
        if (!node.has_value() && !entry.visible && rowFor(m_tables->absent, entry.id) == nullptr)
        {
            // Hidden in OpenRocket and not in QtRocket: neither shows it.
            ++m_report.present;
            return;
        }
        if (!node.has_value())
        {
            absent(index, std::nullopt);
            return;
        }
        m_counterpart[index] = node;
        m_claimed[*node]     = true;
        present(entry, (*m_walk)[*node]);
    }

    /// The entry @p index has no counterpart; its parent's label is @p inherited.
    void absent(std::size_t index, const std::optional<std::string>& inherited)
    {
        const SwingEntryPin&          entry = m_surface->entries[index];
        const ChecklistAbsence* const gap   = rowFor(m_tables->gaps, entry.id);
        if (gap != nullptr)
        {
            m_report.gaps.push_back(entry.id + ": " + std::string(gap->reason));
            m_label[index] = "M5";
            return;
        }
        const ChecklistAbsence* const row = rowFor(m_tables->absent, entry.id);
        if (row != nullptr && isAbsenceLabel(row->milestone))
        {
            m_label[index] = std::string(row->milestone);
            ++m_report.absent[std::string(row->milestone)];
            return;
        }
        if (row != nullptr)
        {
            // Any other label: a finished milestone's ("M5", "M6", "M7"), whose entries QtRocket
            // must have, or a mistake.
            m_report.failures.push_back(entry.id + ": absent, labelled " +
                                        std::string(row->milestone) + " outside the gaps");
            return;
        }
        if (inherited.has_value())
        {
            m_label[index] = inherited;
            if (*inherited != "M5")
            {
                ++m_report.absent[*inherited];
            }
            return;
        }
        m_report.failures.push_back(entry.id + ": absent, without a label (" +
                                    std::string(QtRocket::Test::swingEntryKindName(entry.kind)) +
                                    " '" + entry.text.value_or("") + "' tip '" +
                                    entry.tip.value_or("") + "')");
    }

    /// Compares the found entry @p entry with its counterpart @p node.
    void present(const SwingEntryPin& entry, const ChecklistNode& node)
    {
        if (rowFor(m_tables->absent, entry.id) != nullptr)
        {
            m_report.failures.push_back(entry.id + ": labelled absent, but QtRocket has it (" +
                                        node.name + ")");
            return;
        }
        if (rowFor(m_tables->gaps, entry.id) != nullptr)
        {
            m_report.failures.push_back(entry.id + ": listed as a gap, but QtRocket has it (" +
                                        node.name + ")");
            return;
        }
        bool       changedEntry = false;
        bool       failed       = false;
        const bool compareText =
            entry.kind != SwingEntryKind::SLIDER && entry.kind != SwingEntryKind::SEPARATOR &&
            entry.kind != SwingEntryKind::TABS &&
            std::ranges::none_of(m_tables->textNotCompared, [&entry](std::string_view pattern) {
                return checklistPatternMatches(pattern, entry.id);
            });
        if (compareText)
        {
            compare(entry, ChecklistField::TEXT, checklistText(entry.text.value_or("")), node.text,
                    changedEntry, failed);
        }
        if (entry.kind != SwingEntryKind::SEPARATOR)
        {
            compare(entry, ChecklistField::TIP, checklistText(entry.tip.value_or("")), node.tip,
                    changedEntry, failed);
        }
        if (!entry.name.empty())
        {
            // A bound widget's object name is the property its model binds.
            compare(entry, ChecklistField::NAME, entry.name, node.name, changedEntry, failed);
        }
        compare(entry, ChecklistField::ENABLED, std::string(boolText(entry.enabled)),
                std::string(boolText(node.enabled)), changedEntry, failed);
        if (entry.kind != SwingEntryKind::TAB)
        {
            compare(entry, ChecklistField::VISIBLE, std::string(boolText(entry.visible)),
                    std::string(boolText(node.visible)), changedEntry, failed);
        }
        if (entry.selectedTab.has_value())
        {
            compare(entry, ChecklistField::SELECTED_TAB, std::to_string(*entry.selectedTab),
                    node.selectedTab.has_value() ? std::to_string(*node.selectedTab) : "none",
                    changedEntry, failed);
        }
        if (hasSelection(entry.kind))
        {
            compare(entry, ChecklistField::SELECTED, std::string(boolText(entry.selected)),
                    std::string(boolText(node.checked)), changedEntry, failed);
        }
        if (!failed)
        {
            ++(changedEntry ? m_report.changed : m_report.present);
        }
    }

    /// Compares @p entry's @p field, OpenRocket's @p java against QtRocket's @p shown.
    void compare(const SwingEntryPin& entry, ChecklistField field, const std::string& java,
                 const std::string& shown, bool& changedEntry, bool& failed)
    {
        compareField(m_report, m_tables->changed,
                     {.id = entry.id, .field = field, .java = java, .shown = shown}, changedEntry,
                     failed);
    }

    const DesignTabSurfacePin*              m_surface;
    const ChecklistWalk*                    m_walk;
    const ChecklistTables*                  m_tables;
    std::vector<bool>                       m_claimed;
    std::vector<std::optional<std::size_t>> m_counterpart;
    std::vector<std::optional<std::string>> m_label;
    ChecklistReport                         m_report;
};

}  // namespace

ChecklistReport checkSurface(const DesignTabSurfacePin& surface, const ChecklistWalk& walk,
                             const ChecklistTables& tables)
{
    return SurfaceCheck(surface, walk, tables).run();
}

ChecklistReport checkSurfaceTitle(const DesignTabSurfacePin& surface, const QWidget& window,
                                  const ChecklistTables& tables)
{
    ChecklistReport report;
    bool            changed = false;
    bool            failed  = false;
    const bool      compareTitle =
        std::ranges::none_of(tables.textNotCompared, [&surface](std::string_view pattern) {
            return checklistPatternMatches(pattern, surface.id);
        });
    if (compareTitle)
    {
        const std::string javaTitle  = checklistText(surface.title);
        const std::string shownTitle = shownText(window.windowTitle());
        compareField(report, tables.changed,
                     {.id    = surface.id,
                      .field = ChecklistField::TEXT,
                      .java  = javaTitle,
                      .shown = shownTitle},
                     changed, failed);
    }
    // A surface whose modality the walk did not record (a JOptionPane's panel) is not compared.
    if (surface.modal.has_value())
    {
        const std::string javaModal(boolText(*surface.modal));
        const std::string shownModal(boolText(window.windowModality() == Qt::ApplicationModal));
        compareField(report, tables.changed,
                     {.id    = surface.id,
                      .field = ChecklistField::MODAL,
                      .java  = javaModal,
                      .shown = shownModal},
                     changed, failed);
    }
    if (!failed)
    {
        ++(changed ? report.changed : report.present);
    }
    return report;
}

namespace
{

/// Whether @p pattern matches a surface of @p surfaces or an entry of one.
[[nodiscard]] bool matchesAnyEntry(std::span<const DesignTabSurfacePin* const> surfaces,
                                   std::string_view                            pattern)
{
    return std::ranges::any_of(surfaces, [pattern](const DesignTabSurfacePin* surface) {
        return checklistPatternMatches(pattern, surface->id) ||
               std::ranges::any_of(surface->entries, [pattern](const SwingEntryPin& entry) {
                   return checklistPatternMatches(pattern, entry.id);
               });
    });
}

/// Appends "<table> <pattern>" to @p unmatched for each of @p patterns that matches nothing of
/// @p surfaces.
void addUnmatched(std::vector<std::string>& unmatched, std::string_view table,
                  const std::vector<std::string_view>&        patterns,
                  std::span<const DesignTabSurfacePin* const> surfaces)
{
    for (const std::string_view pattern : patterns)
    {
        if (!matchesAnyEntry(surfaces, pattern))
        {
            unmatched.push_back(std::string(table) + " " + std::string(pattern));
        }
    }
}

/// The patterns of @p rows.
template <class Row>
[[nodiscard]] std::vector<std::string_view> patternsOf(std::span<const Row> rows)
{
    std::vector<std::string_view> patterns;
    patterns.reserve(rows.size());
    for (const Row& row : rows)
    {
        patterns.push_back(row.pattern);
    }
    return patterns;
}

}  // namespace

std::vector<std::string> unmatchedChecklistRows(
    std::span<const DesignTabSurfacePin* const> surfaces, const ChecklistTables& tables)
{
    std::vector<std::string> unmatched;
    addUnmatched(unmatched, "kAbsent", patternsOf(tables.absent), surfaces);
    addUnmatched(unmatched, "kMilestoneFiveGaps", patternsOf(tables.gaps), surfaces);
    addUnmatched(unmatched, "kChanged", patternsOf(tables.changed), surfaces);
    addUnmatched(unmatched, "kLocators", patternsOf(tables.locators), surfaces);
    addUnmatched(
        unmatched, "kTextNotCompared",
        std::vector<std::string_view>(tables.textNotCompared.begin(), tables.textNotCompared.end()),
        surfaces);
    return unmatched;
}

}  // namespace QtRocket::Gui::Test
