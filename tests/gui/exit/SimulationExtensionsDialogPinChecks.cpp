#include "exit/SimulationExtensionsDialogPinChecks.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QLabel>
#include <QPushButton>
#include <QString>
#include <Qt>

#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionList.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/Error.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "dialogs/simulation/SimulationExtensionMenuTestSupport.h"
#include "simulation/extension/SimulationExtensionsDialogPins.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::ExtensionTabConfiguratorPin;
using QtRocket::Test::ExtensionTabExtensionPin;
using QtRocket::Test::ExtensionTabRowPin;
using QtRocket::Test::ExtensionTabWidgetPin;

/// The ids of the extensions QtRocket keeps but never runs, which have no configurator in QtRocket
/// (U-M7-1, O-M7-9).
constexpr std::string_view kScriptingId =
    "info.openrocket.core.simulation.extension.impl.ScriptingExtension";
constexpr std::string_view kJavaCodeId = "info.openrocket.core.simulation.extension.impl.JavaCode";

/// The first line of the "Copy extension" submenu in a menu's walk.
constexpr std::string_view kCopyMenuLine = "  MENU [Copy extension] enabled=true";

/// The differences between @p actual and @p expected, line by line, each named by @p what.
void appendLineDifferences(ExtensionTabDifferences& differences, std::string_view what,
                           std::span<const std::string> actual,
                           std::span<const std::string> expected)
{
    if (actual.size() != expected.size())
    {
        differences.push_back(
            std::format("{}: {} lines, not {}", what, actual.size(), expected.size()));
    }
    const std::size_t count = std::min(actual.size(), expected.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        if (actual[i] != expected[i])
        {
            differences.push_back(
                std::format(R"({} line {}: "{}", not "{}")", what, i, actual[i], expected[i]));
        }
    }
}

/// Whether the extension @p extension is a script's (QtRocket has no configurator of it).
[[nodiscard]] bool isScript(const ExtensionTabExtensionPin& extension)
{
    return extension.id == kScriptingId || extension.id == kJavaCodeId;
}

}  // namespace

std::vector<std::string> extensionTabPanelLines(std::span<const ExtensionTabWidgetPin> walk)
{
    std::vector<std::string> lines;
    for (const ExtensionTabWidgetPin& widget : walk)
    {
        if (widget.kind == "LABEL" || widget.kind == "UNIT")
        {
            lines.push_back("LABEL " + widget.text);
        }
        else if (widget.kind == "SPINNER")
        {
            lines.push_back("SPINNER " + widget.text);
        }
        else if (widget.kind == "SLIDER")
        {
            lines.push_back(std::format("SLIDER {}..{} at {}", widget.minimum, widget.maximum,
                                        widget.position));
        }
        else if (widget.kind == "TEXT")
        {
            lines.push_back("FIELD " + widget.text);
        }
    }
    return lines;
}

ExtensionTabDifferences configuratorWalkDifferences(
    const SimulationExtensionConfiguratorDialog& dialog,
    std::span<const ExtensionTabWidgetPin>       walk)
{
    ExtensionTabDifferences differences;
    appendLineDifferences(differences, "the configuration panel",
                          dialogWalk(dialog.configurationPanel()), extensionTabPanelLines(walk));
    std::vector<std::string> buttons;
    for (const ExtensionTabWidgetPin& widget : walk)
    {
        if (widget.kind == "BUTTON")
        {
            buttons.push_back(widget.text);
        }
    }
    const std::vector<std::string> shown{QtStrings::toUtf8(dialog.closeButton().text())};
    if (buttons != shown)
    {
        differences.push_back(std::format("the buttons are [{}]", shown.front()));
    }
    return differences;
}

ExtensionTabDifferences configuratorDifferences(const SimulationExtensionConfiguratorDialog& dialog,
                                                const ExtensionTabConfiguratorPin&           pin)
{
    ExtensionTabDifferences differences;
    if (QtStrings::toUtf8(dialog.windowTitle()) != pin.title)
    {
        differences.push_back(std::format(R"(the title "{}", not "{}")",
                                          QtStrings::toUtf8(dialog.windowTitle()), pin.title));
    }
    if (pin.modality != "APPLICATION_MODAL" || dialog.windowModality() != Qt::ApplicationModal)
    {
        differences.push_back(std::format("not modal for the application as {}", pin.modality));
    }
    const QPushButton& close = dialog.closeButton();
    if (pin.defaultButton != QtStrings::toUtf8(close.text()) || !close.isDefault())
    {
        differences.push_back(std::format("the default button is not {}",
                                          pin.defaultButton.value_or(std::string("none"))));
    }
    // A QDialog's Escape always closes it (QDialog::reject(), the configurator's done() committing
    // its pending edits), as Java's installed action closes OpenRocket's: the exit closes each
    // configurator it compares with Escape, which checks QtRocket's side.
    if (!pin.escape)
    {
        differences.emplace_back("OpenRocket's dialog does not close with Escape");
    }
    const bool resizable = dialog.minimumSize() != dialog.maximumSize();
    if (resizable != pin.resizable)
    {
        differences.push_back(std::format("resizable {}, not {}", resizable, pin.resizable));
    }
    const ExtensionTabDifferences walk = configuratorWalkDifferences(dialog, pin.walk);
    differences.insert(differences.end(), walk.begin(), walk.end());
    return differences;
}

ExtensionTabDifferences extensionRowsDifferences(
    const SimulationOptionsPanel& panel, std::span<const ExtensionTabRowPin> rows,
    std::span<const ExtensionTabExtensionPin> extensions, const std::string& empty)
{
    ExtensionTabDifferences        differences;
    const SimulationExtensionList& list = panel.extensionList();
    if (list.extensionCount() != rows.size() || rows.size() != extensions.size())
    {
        differences.push_back(std::format("{} rows, not {}", list.extensionCount(), rows.size()));
        return differences;
    }
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const ExtensionTabRowPin& row  = rows[i];
        const std::string         name = QtStrings::toUtf8(list.nameLabel(i).text());
        if (name != row.name)
        {
            differences.push_back(std::format(R"(row {}: "{}", not "{}")", i, name, row.name));
        }
        // U-M7-1, O-M7-9: no Configure for a script's extension.
        const bool configure = row.configure && !isScript(extensions[i]);
        if ((list.configureButton(i) != nullptr) != configure ||
            (list.helpButton(i) != nullptr) != row.help || !row.remove)
        {
            differences.push_back(std::format("row {} ({}): other buttons", i, row.name));
        }
    }
    const StyledLabel* const shown = list.noExtensionsLabel();
    if (shown == nullptr ? !empty.empty() : QtStrings::toUtf8(shown->text()) != empty)
    {
        differences.push_back(std::format(
            R"(the empty line is "{}", not "{}")",
            shown == nullptr ? std::string() : QtStrings::toUtf8(shown->text()), empty));
    }
    return differences;
}

ExtensionTabDifferences copyMenuDifferences(const SimulationOptionsPanel& panel,
                                            std::span<const std::string>  copyMenu)
{
    const std::vector<std::string> walk = menuWalk(panel.extensionMenu());
    const auto                     copy = std::ranges::find(walk, kCopyMenuLine);
    const std::vector<std::string> shown(copy, walk.end());
    ExtensionTabDifferences        differences;
    appendLineDifferences(differences, "the Copy extension submenu", shown, copyMenu);
    return differences;
}

ExtensionTabDifferences simulationExtensionsDifferences(
    const Simulation& simulation, std::span<const ExtensionTabExtensionPin> extensions)
{
    ExtensionTabDifferences differences;
    const auto&             held = simulation.getSimulationExtensions();
    if (held.size() != extensions.size())
    {
        differences.push_back(std::format("{}: {} extensions, not {}", simulation.getName(),
                                          held.size(), extensions.size()));
        return differences;
    }
    for (std::size_t i = 0; i < held.size(); ++i)
    {
        const SimulationExtension&      extension = *held.at(i);
        const ExtensionTabExtensionPin& pin       = extensions[i];
        if (extension.getId() != pin.id || extension.getName() != pin.name)
        {
            differences.push_back(std::format(R"({}: the extension {} "{}", not {} "{}")",
                                              simulation.getName(), extension.getId(),
                                              extension.getName(), pin.id, pin.name));
            continue;
        }
        const Result<Config> config = QtRocket::Test::extensionTabConfig(pin.config);
        const Config         actual = extension.getConfig();
        if (!config.has_value() || actual.keySet() != config->keySet() ||
            !actual.sameEntries(*config))
        {
            differences.push_back(std::format("{}: the configuration of \"{}\" is another",
                                              simulation.getName(), pin.name));
        }
    }
    return differences;
}

}  // namespace QtRocket::Gui::Test
