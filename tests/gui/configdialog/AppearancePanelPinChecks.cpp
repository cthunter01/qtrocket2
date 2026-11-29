#include "configdialog/AppearancePanelPinChecks.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QTabWidget>
#include <QWidget>

#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/configdialog/AppearancePanel.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/HexColorField.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/BoolCheckBox.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/EnumComboBox.h"
#include "QtRocket/gui/widgets/TextureComboBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "goldens/AppearancePanelPins.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;
using Side = AppearanceEditing::Side;

[[nodiscard]] std::string_view boolText(bool value)
{
    return value ? "true" : "false";
}

[[nodiscard]] std::string quotedText(std::string_view text)
{
    return std::format("\"{}\"", text);
}

/// A tooltip as the lines show it: "null" for none (Swing's null; Qt has no null text).
[[nodiscard]] std::string tipText(const std::optional<std::string>& tip)
{
    return tip.has_value() && !tip->empty() ? quotedText(*tip) : std::string("null");
}

[[nodiscard]] std::string tipText(const QString& tip)
{
    return tip.isEmpty() ? std::string("null") : quotedText(QtStrings::toUtf8(tip));
}

[[nodiscard]] std::string itemsText(const std::vector<std::string>& items)
{
    std::string text;
    for (const std::string& item : items)
    {
        text += (text.empty() ? "" : "|") + item;
    }
    return '[' + text + ']';
}

// --------------------------------------------------------------------------- the line forms

[[nodiscard]] std::string checkLine(std::string_view text, bool selected, bool enabled,
                                    const std::string& tip)
{
    return std::format("check {} selected={} enabled={} tip={}", quotedText(text),
                       boolText(selected), boolText(enabled), tip);
}

[[nodiscard]] std::string buttonLine(std::string_view text, const std::string& tip, bool icon,
                                     bool enabled)
{
    return std::format("button {} tip={} icon={} enabled={}", quotedText(text), tip, boolText(icon),
                       boolText(enabled));
}

[[nodiscard]] std::string labelLine(std::string_view text, bool enabled, const std::string& tip)
{
    return std::format("label {} enabled={} tip={}", quotedText(text), boolText(enabled), tip);
}

[[nodiscard]] std::string colorLine(int red, int green, int blue, int alpha, bool enabled)
{
    return std::format("color {},{},{},{} enabled={}", red, green, blue, alpha, boolText(enabled));
}

[[nodiscard]] std::string fieldLine(std::string_view text, std::string_view placeholder,
                                    const std::string& tip, bool enabled)
{
    return std::format("field {} placeholder={} tip={} enabled={}", quotedText(text),
                       quotedText(placeholder), tip, boolText(enabled));
}

[[nodiscard]] std::string comboLine(std::string_view name, std::string_view text,
                                    const std::vector<std::string>& items, int selected,
                                    bool enabled, const std::string& tip)
{
    return std::format("combo {} {} items={} selected={} enabled={} tip={}",
                       name.empty() ? std::string_view("-") : name, quotedText(text),
                       itemsText(items), selected, boolText(enabled), tip);
}

[[nodiscard]] std::string spinnerLine(std::string_view name, std::string_view text, bool enabled)
{
    return std::format("spinner {} {} enabled={}", name, quotedText(text), boolText(enabled));
}

[[nodiscard]] std::string unitLine(std::string_view name, std::string_view text, bool enabled)
{
    return std::format("unit {} {} enabled={}", name, quotedText(text), boolText(enabled));
}

[[nodiscard]] std::string sliderLine(std::string_view name, int position, bool enabled)
{
    return std::format("slider {} {} enabled={}", name, position, boolText(enabled));
}

// ------------------------------------------------------------------------------ the pin's

/// What the walk of a section is told of the section while its lines are made.
struct PinWalkState
{
    /// Whether the section being walked uses the default appearance.
    bool sectionUsesDefault = false;
};

/// The line of the pin's COMBO @p entry, with QtRocket's differences.
[[nodiscard]] std::string pinComboLine(const SwingEntryPin&             entry,
                                       const AppearancePinExpectations& expectations)
{
    std::vector<std::string> items        = entry.items;
    int                      selected     = entry.selectedIndex.value_or(-1);
    std::string              text         = entry.text.value_or(std::string());
    const bool               textureCombo = !items.empty() && items.front() == "<none>";
    if (entry.name == "LineStyle" && !items.empty() && items.front().empty())
    {
        // OpenRocket bug 57, fixed: the first item reads "Default style" and is the selected one
        // for no line style.
        items.front() = "Default style";
        selected      = std::max(selected, 0);
    }
    if (textureCombo && expectations.refusedDecals)
    {
        items    = expectations.qtRocketTextureItems;
        selected = 0;
        text     = "<none>";
    }
    return comboLine(entry.name, text, items, selected, entry.enabled, tipText(entry.tip));
}

/// The line of the pin's @p entry (index @p index of @p walk), with QtRocket's differences; empty
/// for an entry no line shows.
[[nodiscard]] std::string pinLine(const std::vector<SwingEntryPin>& walk, std::size_t index,
                                  const AppearancePinExpectations& expectations,
                                  PinWalkState&                    state)
{
    const SwingEntryPin& entry = walk.at(index);
    const std::string    text  = std::string(entry.textOrEmpty());
    switch (entry.kind)
    {
        case SwingEntryKind::BORDER:
            return std::format("border {}", quotedText(text));
        case SwingEntryKind::TABS:
            return std::format("tabs selected={}", entry.selectedTab.value_or(-1));
        case SwingEntryKind::TAB:
            return std::format("tab {} tip={}", quotedText(text), tipText(entry.tip));
        case SwingEntryKind::CHECK:
            if (entry.key() == "AppearanceCfg.lbl.Usedefault")
            {
                state.sectionUsesDefault = entry.selected;
            }
            return checkLine(text, entry.selected, entry.enabled, tipText(entry.tip));
        case SwingEntryKind::BUTTON:
        {
            bool enabled = entry.enabled;
            if (expectations.refusedDecals && entry.tipKeys.size() == 1 &&
                entry.tipKeys.front() == "AppearanceCfg.but.edit")
            {
                enabled = false;  // the refused image is no image of QtRocket's
            }
            return buttonLine(text, tipText(entry.tip), entry.icon, enabled);
        }
        case SwingEntryKind::LABEL:
            return labelLine(text, entry.enabled, tipText(entry.tip));
        case SwingEntryKind::COLOR:
        {
            const QtRocket::Test::SwingColorPin color =
                entry.color.value_or(QtRocket::Test::SwingColorPin{});
            return colorLine(color.red, color.green, color.blue, color.alpha, entry.enabled);
        }
        case SwingEntryKind::FIELD:
            return fieldLine(text, entry.placeholder.value_or(std::string()), tipText(entry.tip),
                             entry.enabled);
        case SwingEntryKind::COMBO:
            return pinComboLine(entry, expectations);
        case SwingEntryKind::SPINNER:
            return spinnerLine(entry.name, text, entry.enabled);
        case SwingEntryKind::UNIT:
            // The Rotation unit selector is disabled with its section's fields (a deviation).
            return unitLine(entry.name, text,
                            entry.name == "Rotation" ? entry.enabled && !state.sectionUsesDefault
                                                     : entry.enabled);
        case SwingEntryKind::SLIDER:
            return sliderLine(entry.name, entry.position.value_or(-1), entry.enabled);
        default:
            return std::format("unexpected {}", QtRocket::Test::swingEntryKindName(entry.kind));
    }
}

// -------------------------------------------------------------------------- QtRocket's

[[nodiscard]] std::string ourCheckLine(const BoolCheckBox& box)
{
    return checkLine(QtStrings::toUtf8(box.text()), box.isChecked(), box.isEnabled(),
                     tipText(box.toolTip()));
}

[[nodiscard]] std::string ourButtonLine(const QPushButton& button)
{
    return buttonLine(QtStrings::toUtf8(button.text()), tipText(button.toolTip()),
                      !button.icon().isNull(), button.isEnabled());
}

[[nodiscard]] std::string ourLabelLine(const QLabel& label)
{
    return labelLine(QtStrings::toUtf8(label.text()), label.isEnabled(), tipText(label.toolTip()));
}

[[nodiscard]] std::string ourColorLine(const ColorChooserButton& button)
{
    const QColor& color = button.selectedColor();
    return colorLine(color.red(), color.green(), color.blue(), color.alpha(), button.isEnabled());
}

[[nodiscard]] std::string ourFieldLine(const HexColorField& field)
{
    return fieldLine(QtStrings::toUtf8(field.text()), QtStrings::toUtf8(field.placeholderText()),
                     tipText(field.toolTip()), field.isEnabled());
}

/// The line of a combo box; @p name: Java's bound property, empty for none; @p text: the text it
/// shows.
[[nodiscard]] std::string ourComboLine(const QComboBox& combo, std::string_view name,
                                       const QString& text)
{
    std::vector<std::string> items;
    items.reserve(static_cast<std::size_t>(combo.count()));
    for (int i = 0; i < combo.count(); ++i)
    {
        items.push_back(QtStrings::toUtf8(combo.itemText(i)));
    }
    return comboLine(name, QtStrings::toUtf8(text), items, combo.currentIndex(), combo.isEnabled(),
                     tipText(combo.toolTip()));
}

[[nodiscard]] std::string ourSpinnerLine(const UnitSpinBox& spin)
{
    return spinnerLine(QtStrings::toUtf8(spin.objectName()), QtStrings::toUtf8(spin.text()),
                       spin.isEnabled());
}

/// The lines of a spin box with its unit selector and slider.
void addNumberLines(const UnitSpinBox& spin, const UnitSelector& unit, const ValueSlider& slider,
                    std::vector<std::string>& lines)
{
    const std::string name = QtStrings::toUtf8(spin.objectName());
    lines.push_back(ourSpinnerLine(spin));
    lines.push_back(unitLine(name, QtStrings::toUtf8(unit.text()), unit.isEnabled()));
    lines.push_back(sliderLine(name, slider.value(), slider.isEnabled()));
}

/// The lines of a section, in Java's walk order (AppearancePanel.appearanceSection()).
void addSectionLines(const AppearancePanel::Section& section, std::vector<std::string>& lines)
{
    const auto& labels = section.labels;
    lines.push_back(ourCheckLine(*section.useDefault));
    lines.push_back(ourLabelLine(*labels[0]));
    lines.push_back(ourComboLine(*section.texture, "", section.texture->currentText()));
    lines.push_back(ourButtonLine(*section.selectFile));
    lines.push_back(ourButtonLine(*section.edit));
    lines.push_back(ourButtonLine(*section.createTexture));
    lines.push_back(ourButtonLine(*section.deleteTexture));
    lines.push_back(ourLabelLine(*labels[1]));
    lines.push_back(ourColorLine(*section.paint));
    lines.push_back(ourFieldLine(*section.paintHex));
    lines.push_back(ourLabelLine(*labels[2]));
    lines.push_back(ourLabelLine(*labels[3]));
    lines.push_back(ourSpinnerLine(*section.scaleX));
    lines.push_back(ourLabelLine(*labels[4]));
    lines.push_back(ourSpinnerLine(*section.scaleY));
    lines.push_back(ourLabelLine(*labels[5]));
    addNumberLines(*section.shine, *section.shineUnit, *section.shineSlider, lines);
    lines.push_back(ourLabelLine(*labels[6]));
    lines.push_back(ourLabelLine(*labels[7]));
    lines.push_back(ourSpinnerLine(*section.offsetU));
    lines.push_back(ourLabelLine(*labels[8]));
    lines.push_back(ourSpinnerLine(*section.offsetV));
    lines.push_back(ourLabelLine(*labels[9]));
    addNumberLines(*section.opacity, *section.opacityUnit, *section.opacitySlider, lines);
    lines.push_back(ourLabelLine(*labels[10]));
    addNumberLines(*section.rotation, *section.rotationUnit, *section.rotationSlider, lines);
    lines.push_back(ourCheckLine(*section.opacityAffects));
    lines.push_back(ourLabelLine(*labels[11]));
    lines.push_back(ourComboLine(*section.edgeMode, "EdgeMode", section.edgeMode->shownText()));
}

/// The lines of the "3D Appearance" part.
void addAppearanceLines(const AppearancePanel& panel, std::vector<std::string>& lines)
{
    lines.push_back(
        std::format("border {}", quotedText(QtStrings::toUtf8(panel.appearanceGroup().title()))));
    if (panel.separateBox() == nullptr)
    {
        addSectionLines(panel.section(Side::OUTSIDE), lines);
        return;
    }
    lines.push_back(ourCheckLine(*panel.separateBox()));
    lines.push_back(ourLabelLine(*panel.edgesLabel()));
    const QComboBox& edges = *panel.edgesComboBox();
    lines.push_back(ourComboLine(edges, "", edges.currentText()));
    if (!panel.showsSideTabs())
    {
        addSectionLines(panel.section(Side::OUTSIDE), lines);
        return;
    }
    const QTabWidget& tabs = *panel.sideTabs();
    lines.push_back(std::format("tabs selected={}", tabs.currentIndex()));
    for (const Side side : AppearanceEditing::kAllSides)
    {
        const AppearancePanel::Section& section = panel.section(side);
        const int                       index   = tabs.indexOf(section.panel);
        lines.push_back(std::format("tab {} tip={}",
                                    quotedText(QtStrings::toUtf8(tabs.tabText(index))),
                                    tipText(tabs.tabToolTip(index))));
        addSectionLines(section, lines);
    }
}

/// The lines of the differences between @p ours and @p theirs, by position.
void addLineDifferences(const std::vector<std::string>& ours,
                        const std::vector<std::string>& theirs, std::string& differences)
{
    const std::size_t count = std::max(ours.size(), theirs.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::string_view pinned = i < theirs.size() ? std::string_view(theirs[i]) : "(none)";
        const std::string_view shown  = i < ours.size() ? std::string_view(ours[i]) : "(none)";
        if (pinned != shown)
        {
            differences += std::format("line {}:\n- {}\n+ {}\n", i, pinned, shown);
        }
    }
}

}  // namespace

std::vector<std::string> expectedAppearanceLines(const std::vector<SwingEntryPin>& walk,
                                                 const AppearancePinExpectations&  expectations)
{
    std::vector<std::string> lines;
    PinWalkState             state;
    for (std::size_t i = 0; i < walk.size(); ++i)
    {
        if (std::string line = pinLine(walk, i, expectations, state); !line.empty())
        {
            lines.push_back(std::move(line));
        }
    }
    return lines;
}

std::vector<std::string> appearanceLines(const AppearancePanel& panel)
{
    std::vector<std::string> lines;
    lines.push_back(
        std::format("border {}", quotedText(QtStrings::toUtf8(panel.figureStyleGroup().title()))));
    lines.push_back(ourCheckLine(panel.useDefaultStyleBox()));
    lines.push_back(ourButtonLine(panel.saveAsDefaultButton()));
    lines.push_back(ourLabelLine(panel.figureColorLabel()));
    lines.push_back(ourColorLine(panel.figureColorButton()));
    lines.push_back(ourFieldLine(panel.figureColorHexField()));
    lines.push_back(ourLabelLine(panel.lineStyleLabel()));
    lines.push_back(ourComboLine(panel.lineStyleComboBox(), "LineStyle",
                                 panel.lineStyleComboBox().shownText()));
    addAppearanceLines(panel, lines);
    return lines;
}

std::string appearanceDialogDifferences(const ComponentConfigDialog&                    dialog,
                                        const QtRocket::Test::AppearancePanelPins&      pins,
                                        const QtRocket::Test::AppearancePanelDialogPin& pin,
                                        const AppearancePinExpectations& expectations, bool changed)
{
    std::string differences;
    if (QtStrings::toUtf8(dialog.windowTitle()) != pin.title)
    {
        differences += std::format("title '{}', OpenRocket '{}'\n",
                                   QtStrings::toUtf8(dialog.windowTitle()), pin.title);
    }
    const RocketComponentConfig& configurator = dialog.configurator();
    std::vector<std::string>     tabs;
    tabs.reserve(static_cast<std::size_t>(configurator.tabs().count()));
    for (int i = 0; i < configurator.tabs().count(); ++i)
    {
        tabs.push_back(QtStrings::toUtf8(configurator.tabs().tabText(i)));
    }
    if (tabs != pin.tabs)
    {
        differences +=
            std::format("tabs {}, OpenRocket {}\n", itemsText(tabs), itemsText(pin.tabs));
    }
    if (configurator.selectedTabIndex() != static_cast<int>(pin.selected))
    {
        differences += std::format("tab {} selected, OpenRocket {}\n",
                                   configurator.selectedTabIndex(), pin.selected);
    }
    const AppearancePanel* const panel = configurator.appearancePanel();
    if (panel == nullptr)
    {
        return differences + "no Appearance tab\n";
    }
    if (configurator.tabs().indexOf(panel) != static_cast<int>(pin.appearance))
    {
        differences += std::format("the Appearance tab at {}, OpenRocket {}\n",
                                   configurator.tabs().indexOf(panel), pin.appearance);
    }
    if (changed != pin.changed)
    {
        differences += std::format("opening changed the rocket: {}, OpenRocket {}\n",
                                   boolText(changed), boolText(pin.changed));
    }
    addLineDifferences(appearanceLines(*panel),
                       expectedAppearanceLines(pins.panelOf(pin), expectations), differences);
    return differences;
}

}  // namespace QtRocket::Gui::Test
