#pragma once

// An entry of a walk of OpenRocket's Swing widgets, as the gui-pins families design-tab and
// appearance-panel record them (tools/openrocket-gui-pins/shared/probe/SwingFacts.java; README.md,
// "design-tab" and "appearance-panel"): one widget with its kind, texts, keys, value and state.
// Test-only, Qt-free: QtRocket_test_support (DesignTabPins.h and AppearancePanelPins.h read it).

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The kind of a widget (SwingFacts.kindOf() and its containers).
enum class SwingEntryKind
{
    MENU,         ///< a JMenu (its items follow as its children)
    ITEM,         ///< a JMenuItem
    CHECKITEM,    ///< a JCheckBoxMenuItem
    RADIOITEM,    ///< a JRadioButtonMenuItem
    SEPARATOR,    ///< a JSeparator of a menu or a panel
    KEBAB,        ///< OpenRocket's KebabMenu (a JMenu shown as a button; its items follow)
    BUTTON,       ///< a JButton
    DROPDOWN,     ///< OpenRocket's DropdownButton (its menu's items follow)
    TOGGLE,       ///< a JToggleButton
    CHECK,        ///< a JCheckBox
    RADIO,        ///< a JRadioButton
    COMBO,        ///< a JComboBox (a material combo's extra buttons follow)
    SPINNER,      ///< a JSpinner
    SLIDER,       ///< a JSlider
    FIELD,        ///< a JTextField (OpenRocket's SelectableLabel and URLLabel too)
    TEXTAREA,     ///< a JTextArea
    LABEL,        ///< a JLabel
    UNIT,         ///< OpenRocket's UnitSelector
    COLOR,        ///< OpenRocket's ColorChooserButton
    LIST,         ///< a JList
    TABLE,        ///< a JTable
    TREE,         ///< a JTree (no contents)
    DESCRIPTION,  ///< OpenRocket's DescriptionArea (no text)
    TABS,         ///< a JTabbedPane (its tabs follow)
    TAB,          ///< a tab of a JTabbedPane (its page's widgets follow)
    BORDER,       ///< a panel with a titled border (its widgets follow)
    POPUP,        ///< a popup menu
};

/// Every kind, in declaration order.
inline constexpr std::array<SwingEntryKind, 27> kAllSwingEntryKinds{
    SwingEntryKind::MENU,      SwingEntryKind::ITEM,        SwingEntryKind::CHECKITEM,
    SwingEntryKind::RADIOITEM, SwingEntryKind::SEPARATOR,   SwingEntryKind::KEBAB,
    SwingEntryKind::BUTTON,    SwingEntryKind::DROPDOWN,    SwingEntryKind::TOGGLE,
    SwingEntryKind::CHECK,     SwingEntryKind::RADIO,       SwingEntryKind::COMBO,
    SwingEntryKind::SPINNER,   SwingEntryKind::SLIDER,      SwingEntryKind::FIELD,
    SwingEntryKind::TEXTAREA,  SwingEntryKind::LABEL,       SwingEntryKind::UNIT,
    SwingEntryKind::COLOR,     SwingEntryKind::LIST,        SwingEntryKind::TABLE,
    SwingEntryKind::TREE,      SwingEntryKind::DESCRIPTION, SwingEntryKind::TABS,
    SwingEntryKind::TAB,       SwingEntryKind::BORDER,      SwingEntryKind::POPUP};

/// The kind's name as the tables write it ("MENU", "CHECKITEM").
[[nodiscard]] std::string_view swingEntryKindName(SwingEntryKind kind) noexcept;

/// The kind named @p name, or nullopt.
[[nodiscard]] std::optional<SwingEntryKind> swingEntryKindFromName(std::string_view name) noexcept;

/// A ColorChooserButton's colour.
struct SwingColorPin
{
    int red{};
    int green{};
    int blue{};
    int alpha{};

    [[nodiscard]] bool operator==(const SwingColorPin&) const = default;
};

/// One widget of a walk. A member the table leaves out is at its default here: no text, no keys,
/// enabled and visible.
struct SwingEntryPin
{
    /// The entry's id (design-tab only: "new/stage/menubar/menu:main.menu.file/item:..."; empty
    /// in appearance-panel, whose entries are shared by the walks).
    std::string id;
    /// The index, in its walk, of the entry it lives in (a menu, a tab, a titled border, a combo
    /// box with extra buttons); nullopt at the walk's top level.
    std::optional<std::size_t> parent;
    SwingEntryKind             kind{SwingEntryKind::LABEL};
    /// The property the widget's OpenRocket model binds ("Length", "ScaleX", "LineStyle"): the
    /// objectName QtRocket gives the widget. Empty when none.
    std::string name;
    /// What the widget shows: a label's, button's or menu item's text, a spinner's or field's
    /// text, a combo box's selected item as rendered, a unit selector's unit, a tab's title.
    std::optional<std::string> text;
    /// The keys of OpenRocket's messages.properties whose English is the text (narrowed by the
    /// probe to those asked for while the surface was made; several where it could not tell).
    std::vector<std::string>   keys;
    std::optional<std::string> tip;
    std::vector<std::string>   tipKeys;
    /// A spinner's or slider's model value (SI, exact) and a spinner's unit.
    std::optional<double>      value;
    std::optional<std::string> unit;
    /// A slider's range and position.
    std::optional<int> min;
    std::optional<int> max;
    std::optional<int> position;
    /// A ColorChooserButton's colour.
    std::optional<SwingColorPin> color;
    /// A PlaceholderTextField's placeholder.
    std::optional<std::string> placeholder;
    /// A combo box's or list's items, as rendered.
    std::vector<std::string> items;
    /// A combo box's selected index (-1 for none).
    std::optional<int> selectedIndex;
    /// A table's column names and row count.
    std::vector<std::string> columns;
    std::optional<int>       rows;
    /// A tabbed pane's selected tab.
    std::optional<int> selectedTab;
    /// A check box, toggle, radio button or check menu item that is selected.
    bool selected{false};
    bool enabled{true};
    bool visible{true};
    /// false for a text field that is not editable, true for an editable combo box.
    std::optional<bool> editable;
    /// A menu item's accelerator (Java's KeyStroke.toString(): "ctrl pressed N") and mnemonic.
    std::optional<std::string> accelerator;
    std::optional<std::string> mnemonic;
    /// Whether the widget has an icon.
    bool icon{false};
    /// The widget's MigLayout constraints where the walk records them (the ribbon's cells).
    std::optional<std::string> cell;

    /// The one key of the text, or empty when there is none or several.
    [[nodiscard]] std::string_view key() const noexcept
    {
        return keys.size() == 1 ? std::string_view(keys.front()) : std::string_view();
    }
    /// The text, or empty.
    [[nodiscard]] std::string_view textOrEmpty() const noexcept
    {
        return text.has_value() ? std::string_view(*text) : std::string_view();
    }
};

/// Interprets the entry @p value, the @p index-th of its walk (its parent must come before it).
/// Throws SwingPinFormatError (goldens/SwingPinJson.h) when a member is of the wrong type, unknown
/// or out of range: the readers of the families turn it into their Result.
[[nodiscard]] SwingEntryPin parseSwingEntryPin(const nlohmann::json& value, std::size_t index);

/// parseSwingEntryPin() of the JSON text @p text: the entry, or ErrorCode::PARSE with the reason
/// (also when the text is not JSON).
[[nodiscard]] Result<SwingEntryPin> parseSwingEntryPinText(std::string_view text,
                                                           std::size_t      index);

/// The children of @p parent (nullopt: the top level) in @p walk, in order: their indices.
[[nodiscard]] std::vector<std::size_t> swingEntryChildren(const std::vector<SwingEntryPin>& walk,
                                                          std::optional<std::size_t>        parent);

/// The first entry of @p walk below @p parent (nullopt: anywhere) whose kind is @p kind and whose
/// name is @p name (the bound property), or nullopt.
[[nodiscard]] std::optional<std::size_t> findSwingEntryByName(
    const std::vector<SwingEntryPin>& walk, SwingEntryKind kind, std::string_view name,
    std::optional<std::size_t> parent = std::nullopt);

/// The first entry of @p walk below @p parent (nullopt: anywhere) whose kind is @p kind and whose
/// one key is @p key (SwingEntryPin::key()), or nullopt.
[[nodiscard]] std::optional<std::size_t> findSwingEntryByKey(
    const std::vector<SwingEntryPin>& walk, SwingEntryKind kind, std::string_view key,
    std::optional<std::size_t> parent = std::nullopt);

/// Whether the entry @p index of @p walk lies below the entry @p ancestor.
[[nodiscard]] bool isSwingEntryBelow(const std::vector<SwingEntryPin>& walk, std::size_t index,
                                     std::size_t ancestor);

}  // namespace QtRocket::Test
