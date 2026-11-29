#include "DisplaySettingsTestSupport.h"

#include <string>
#include <vector>

#include <QAbstractButton>
#include <QColor>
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

/// The line of @p widget, or none for a widget the probe does not print.
[[nodiscard]] std::string displaySettingsLine(const QWidget& widget)
{
    if (const auto* const color = qobject_cast<const ColorChooserButton*>(&widget);
        color != nullptr)
    {
        return "COLOR " + displaySettingsColorText(color->selectedColor()) +
               displaySettingsLineEnd(widget);
    }
    if (const auto* const button = qobject_cast<const QAbstractButton*>(&widget); button != nullptr)
    {
        return "BUTTON " + QtStrings::toUtf8(button->text()) +
               (button->icon().isNull() ? "" : " icon") + displaySettingsLineEnd(widget);
    }
    if (const auto* const label = qobject_cast<const QLabel*>(&widget); label != nullptr)
    {
        return "LABEL " + QtStrings::toUtf8(label->text()) + displaySettingsLineEnd(widget);
    }
    return "WIDGET " + QtStrings::toUtf8(widget.objectName());
}

/// The lines of the widgets of @p layout, in its order, each after @p indent.
void appendDisplaySettingsLayout(const QLayout& layout, const std::string& indent,
                                 std::vector<std::string>& lines)
{
    for (int index = 0; index < layout.count(); ++index)
    {
        const QLayoutItem* const item = layout.itemAt(index);
        if (item != nullptr && item->widget() != nullptr)
        {
            lines.push_back(indent + displaySettingsLine(*item->widget()));
        }
    }
}

}  // namespace

std::string displaySettingsColorText(const QColor& color)
{
    // QColor::name(HexArgb) is "#aarrggbb".
    return QtStrings::toUtf8(color.name(QColor::HexArgb).mid(1));
}

std::vector<std::string> displaySettingsWalk(const DisplaySettingsDialog& dialog)
{
    std::vector<std::string> lines;
    const QTabWidget&        tabs = dialog.tabs();
    lines.push_back("TABS selected=" + std::to_string(tabs.currentIndex()));
    for (int tab = 0; tab < tabs.count(); ++tab)
    {
        lines.push_back("TAB " + QtStrings::toUtf8(tabs.tabText(tab)));
        if (const QWidget* const page = tabs.widget(tab);
            page != nullptr && page->layout() != nullptr)
        {
            appendDisplaySettingsLayout(*page->layout(), "  ", lines);
        }
    }
    if (const QWidget* const row = dialog.okButton().parentWidget();
        row != nullptr && row->layout() != nullptr)
    {
        appendDisplaySettingsLayout(*row->layout(), "", lines);
    }
    return lines;
}

std::vector<std::string> javaDisplaySettingsWalk()
{
    // tools/openrocket-probes/display-settings/expected.txt, DESIGN walk: the lines "WALK TABS
    // selected=0" to "WALK BUTTON Cancel" less the 3D rows, the box "3D Rendering" with its five
    // lines and the tab "Advanced" (Milestone 6's).
    const std::string backgroundTip = "Set the background color used in the 2D design view.";
    const std::string textTip = "Set the text and measurement color used in the 2D design view.";
    const std::string resetButton = "  BUTTON  icon disabled tip=Reset to factory default";
    return {
        "TABS selected=0",
        "TAB General",
        "  LABEL 2D View Background: tip=" + backgroundTip,
        "  COLOR ffffffff tip=" + backgroundTip,
        resetButton,
        "  LABEL 2D View Text Color: tip=" + textTip,
        "  COLOR ff000000 tip=" + textTip,
        resetButton,
        "BUTTON Save as Default tip=Save current settings as default for new designs",
        "BUTTON OK",
        "BUTTON Cancel",
    };
}

}  // namespace QtRocket::Gui::Test
