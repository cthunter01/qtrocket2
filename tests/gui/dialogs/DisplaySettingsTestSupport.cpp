#include "DisplaySettingsTestSupport.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

#include <QAbstractButton>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QObject>
#include <QString>
#include <QTabWidget>
#include <QWidget>

#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// " disabled" and " tip=<tooltip>" of @p widget, as the probe ends a line.
[[nodiscard]] std::string displaySettingsLineEnd(const QWidget& widget)
{
    std::string end;
    if (!widget.isEnabled())
    {
        end += " disabled";
    }
    if (!widget.toolTip().isEmpty())
    {
        end += " tip=" + QtStrings::toUtf8(widget.toolTip());
    }
    return end;
}

/// The name of the level of detail of the combo box @p combo's current item (its data: the
/// RenderQuality's ordinal), as Java's enum prints it.
[[nodiscard]] std::string displaySettingsQualityName(const QComboBox& combo)
{
    constexpr std::array<const char*, 3> kNames{"LOW", "MEDIUM", "HIGH"};
    const int                            ordinal = combo.currentData().toInt();
    if (ordinal < 0 || static_cast<std::size_t>(ordinal) >= kNames.size())
    {
        return "?";
    }
    return kNames.at(static_cast<std::size_t>(ordinal));
}

/// The line of @p widget, or none for a widget the probe does not print.
[[nodiscard]] std::string displaySettingsLine(const QWidget& widget, DisplaySettingsPages pages)
{
    if (const auto* const color = qobject_cast<const ColorChooserButton*>(&widget);
        color != nullptr)
    {
        return "COLOR " + displaySettingsColorText(color->selectedColor()) +
               displaySettingsLineEnd(widget);
    }
    if (const auto* const check = qobject_cast<const QCheckBox*>(&widget); check != nullptr)
    {
        return "CHECK " + QtStrings::toUtf8(check->text()) +
               " selected=" + (check->isChecked() ? "true" : "false") +
               displaySettingsLineEnd(widget);
    }
    if (const auto* const button = qobject_cast<const QAbstractButton*>(&widget); button != nullptr)
    {
        return "BUTTON " + QtStrings::toUtf8(button->text()) +
               (button->icon().isNull() ? "" : " icon") + displaySettingsLineEnd(widget);
    }
    if (const auto* const combo = qobject_cast<const QComboBox*>(&widget); combo != nullptr)
    {
        const std::string shown = pages == DisplaySettingsPages::EVERY
                                      ? " shown=[" + QtStrings::toUtf8(combo->currentText()) + "]"
                                      : std::string();
        return "COMBO selected=" + displaySettingsQualityName(*combo) + shown +
               " items=" + std::to_string(combo->count()) + displaySettingsLineEnd(widget);
    }
    if (const auto* const label = qobject_cast<const QLabel*>(&widget); label != nullptr)
    {
        return "LABEL " + QtStrings::toUtf8(label->text()) + displaySettingsLineEnd(widget);
    }
    return "WIDGET " + QtStrings::toUtf8(widget.objectName());
}

/// The lines of the widgets of @p layout that are not hidden, in its order, each after @p indent;
/// a titled box as its BORDER line and its own widgets' lines.
void appendDisplaySettingsLayout(const QLayout& layout, const std::string& indent,
                                 DisplaySettingsPages pages, std::vector<std::string>& lines)
{
    for (int index = 0; index < layout.count(); ++index)
    {
        const QLayoutItem* const item   = layout.itemAt(index);
        const QWidget* const     widget = item != nullptr ? item->widget() : nullptr;
        if (widget == nullptr || widget->isHidden())
        {
            continue;
        }
        if (const auto* const box = qobject_cast<const QGroupBox*>(widget);
            box != nullptr && !box->title().isEmpty())
        {
            lines.push_back(indent + "BORDER " + QtStrings::toUtf8(box->title()));
            if (box->layout() != nullptr)
            {
                appendDisplaySettingsLayout(*box->layout(), indent + "  ", pages, lines);
            }
            continue;
        }
        lines.push_back(indent + displaySettingsLine(*widget, pages));
    }
}

}  // namespace

std::string displaySettingsColorText(const QColor& color)
{
    // QColor::name(HexArgb) is "#aarrggbb".
    return QtStrings::toUtf8(color.name(QColor::HexArgb).mid(1));
}

std::vector<std::string> displaySettingsWalk(const DisplaySettingsDialog& dialog,
                                             DisplaySettingsPages         pages)
{
    std::vector<std::string> lines;
    const QTabWidget&        tabs = dialog.tabs();
    lines.push_back("TABS selected=" + std::to_string(tabs.currentIndex()));
    for (int tab = 0; tab < tabs.count(); ++tab)
    {
        lines.push_back("TAB " + QtStrings::toUtf8(tabs.tabText(tab)));
        const QWidget* const page = tabs.widget(tab);
        if (page == nullptr || page->layout() == nullptr ||
            (pages == DisplaySettingsPages::SHOWN && page->isHidden()))
        {
            continue;
        }
        appendDisplaySettingsLayout(*page->layout(), "  ", pages, lines);
    }
    if (const QWidget* const row = dialog.okButton().parentWidget();
        row != nullptr && row->layout() != nullptr)
    {
        appendDisplaySettingsLayout(*row->layout(), "", pages, lines);
    }
    return lines;
}

namespace
{

/// The General tab's rows of the colours, as both walks print them for a design without colours
/// of its own (no application defaults, the light theme: white and black).
void appendJavaColorRows(std::vector<std::string>& lines)
{
    const std::string resetButton = "  BUTTON  icon disabled tip=Reset to factory default";
    for (const char* const view : {"2D", "3D"})
    {
        const std::string backgroundTip =
            std::string("Set the background color used in the ") + view + " design view.";
        const std::string textTip =
            std::string("Set the text and measurement color used in the ") + view + " design view.";
        lines.push_back(std::string("  LABEL ") + view + " View Background: tip=" + backgroundTip);
        lines.push_back("  COLOR ffffffff tip=" + backgroundTip);
        lines.push_back(resetButton);
        lines.push_back(std::string("  LABEL ") + view + " View Text Color: tip=" + textTip);
        lines.push_back("  COLOR ff000000 tip=" + textTip);
        lines.push_back(resetButton);
    }
}

/// The tooltips of the 3D settings.
constexpr const char* kQualityTip          = "Choose the 3D rendering quality and detail level.";
constexpr const char* kShadowsTip          = "Enable dynamic shadows in the 3D view.";
constexpr const char* kAmbientOcclusionTip = "Add contact shadowing in creases and tight spaces.";
constexpr const char* kRoughnessTip        = "Enable procedural surface roughness shading.";

/// The buttons' row.
void appendJavaButtons(std::vector<std::string>& lines)
{
    lines.emplace_back(
        "BUTTON Save as Default tip=Save current settings as default for new designs");
    lines.emplace_back("BUTTON OK");
    lines.emplace_back("BUTTON Cancel");
}

}  // namespace

std::vector<std::string> javaDisplaySettingsWalk()
{
    // tools/openrocket-probes/display-settings/expected.txt, DESIGN walk: the lines "WALK TABS
    // selected=0" to "WALK BUTTON Cancel".
    std::vector<std::string> lines{"TABS selected=0", "TAB General"};
    appendJavaColorRows(lines);
    lines.emplace_back("  BORDER 3D Rendering");
    lines.push_back(std::string("    LABEL Level of detail: tip=") + kQualityTip);
    lines.push_back(std::string("    COMBO selected=HIGH items=3 disabled tip=") + kQualityTip);
    lines.push_back(std::string("    CHECK Render shadows selected=false disabled tip=") +
                    kShadowsTip);
    lines.push_back(std::string("    CHECK Ambient occlusion selected=false disabled tip=") +
                    kAmbientOcclusionTip);
    lines.push_back(std::string("    CHECK Surface roughness selected=true disabled tip=") +
                    kRoughnessTip);
    lines.emplace_back("    LABEL Open a 3D view to adjust live rendering settings.");
    // Swing hides the page of a tab that is not selected (so does Qt).
    lines.emplace_back("TAB Advanced");
    appendJavaButtons(lines);
    return lines;
}

std::vector<std::string> javaLiveDisplaySettingsWalk()
{
    // tools/openrocket-probes/display-settings/expected.txt, the block LIVE3D: the lines "WALK
    // TABS selected=0" to "WALK BUTTON Cancel" (the dialog over the side view after a visit to 3D
    // Finished, its 3D view live).
    std::vector<std::string> lines{"TABS selected=0", "TAB General"};
    appendJavaColorRows(lines);
    lines.emplace_back("  BORDER 3D Rendering");
    lines.push_back(std::string("    LABEL Level of detail: tip=") + kQualityTip);
    lines.push_back(std::string("    COMBO selected=HIGH shown=[High quality] items=3 tip=") +
                    kQualityTip);
    lines.push_back(std::string("    CHECK Render shadows selected=false tip=") + kShadowsTip);
    lines.push_back(std::string("    CHECK Ambient occlusion selected=false tip=") +
                    kAmbientOcclusionTip);
    lines.push_back(std::string("    CHECK Surface roughness selected=true tip=") + kRoughnessTip);
    lines.emplace_back("TAB Advanced");
    lines.emplace_back(
        "  CHECK Show origin axes selected=false tip=Show the world origin axes in the 3D view.");
    lines.emplace_back(
        "  CHECK Show light visualizers selected=false tip=Show helper visuals for "
        "the active scene lights.");
    lines.emplace_back(
        "  CHECK Show rotation pivot selected=false tip=Show the pivot used by dragging: the "
        "rocket rotation pivot when rotating the rocket, or the camera orbit pivot when orbiting "
        "the camera.");
    lines.emplace_back(
        "  CHECK Rotate rocket when dragging selected=true tip=Dragging rotates the "
        "rocket instead of orbiting the camera.");
    lines.emplace_back(
        "  CHECK Scale carets with view selected=false tip=Keep CG and CP carets "
        "readable while zooming.");
    appendJavaButtons(lines);
    return lines;
}

}  // namespace QtRocket::Gui::Test
