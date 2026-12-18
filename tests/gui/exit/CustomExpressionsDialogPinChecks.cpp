#include "exit/CustomExpressionsDialogPinChecks.h"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAction>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QPushButton>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"
#include "QtRocket/gui/dialogs/plot/PlotTypeSelector.h"
#include "QtRocket/gui/dialogs/plot/SimulationPlotPanel.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExportPanel.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/CsvExportPanel.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/gui/widgets/GroupedSearchPopup.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/unit/FixedUnitGroup.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "simulation/customexpression/CustomExpressionsDialogPins.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::CEDialogBuilderButtonPin;
using QtRocket::Test::CEDialogBuilderPin;
using QtRocket::Test::CEDialogButtonPin;
using QtRocket::Test::CEDialogDesignPin;
using QtRocket::Test::CEDialogExportRowPin;
using QtRocket::Test::CEDialogFactsPin;
using QtRocket::Test::CEDialogPlotGroupPin;
using QtRocket::Test::CEDialogRowButtonPin;
using QtRocket::Test::CEDialogRowPin;
using QtRocket::Test::CEDialogRunPin;

/// Java's Dialog.ModalityType of a dialog of @p modality: Qt::NonModal is MODELESS, a window-modal
/// dialog DOCUMENT_MODAL, an application-modal one APPLICATION_MODAL.
[[nodiscard]] std::string_view modalityName(Qt::WindowModality modality)
{
    switch (modality)
    {
        case Qt::NonModal:
            return "MODELESS";
        case Qt::WindowModal:
            return "DOCUMENT_MODAL";
        case Qt::ApplicationModal:
            return "APPLICATION_MODAL";
    }
    return "?";
}

/// Adds "<what>: <actual> (OpenRocket <expected>)" to @p differences when the two differ.
void compareText(CEDialogDifferences& differences, std::string_view what, const QString& actual,
                 std::string_view expected)
{
    if (QtStrings::toUtf8(actual) != expected)
    {
        differences.push_back(std::format(R"({}: "{}" (OpenRocket "{}"))", what,
                                          QtStrings::toUtf8(actual), expected));
    }
}

/// A tool tip: none in Java (nullopt) is an empty one.
void compareTip(CEDialogDifferences& differences, std::string_view what, const QString& actual,
                const std::optional<std::string>& expected)
{
    compareText(differences, what, actual, expected.value_or(std::string()));
}

void compareFlag(CEDialogDifferences& differences, std::string_view what, bool actual,
                 bool expected)
{
    if (actual != expected)
    {
        differences.push_back(std::format("{}: {} (OpenRocket {})", what, actual, expected));
    }
}

void compareStrings(CEDialogDifferences& differences, std::string_view what,
                    const std::vector<std::string>& actual,
                    const std::vector<std::string>& expected)
{
    if (actual == expected)
    {
        return;
    }
    std::string text =
        std::format("{}: {} items (OpenRocket {})", what, actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size() || i < expected.size(); ++i)
    {
        const std::string mine   = i < actual.size() ? actual[i] : "(none)";
        const std::string theirs = i < expected.size() ? expected[i] : "(none)";
        if (mine != theirs)
        {
            text += std::format(R"(; the first difference at {}: "{}" (OpenRocket "{}"))", i, mine,
                                theirs);
            break;
        }
    }
    differences.push_back(std::move(text));
}

/// The names of the units of @p group, in its order; a FixedUnitGroup's one unit (Java's holds
/// none for getUnit(0): the probe reads getDefaultUnit()).
[[nodiscard]] std::vector<std::string> unitNamesOfGroup(const UnitGroup& group)
{
    if (const auto* const fixed = dynamic_cast<const FixedUnitGroup*>(&group); fixed != nullptr)
    {
        return {fixed->getDefaultUnit().getUnit()};
    }
    std::vector<std::string> names;
    names.reserve(static_cast<std::size_t>(group.getUnitCount()));
    for (int i = 0; i < group.getUnitCount(); ++i)
    {
        names.push_back(group.getUnit(i).getUnit());
    }
    return names;
}

void compareButton(CEDialogDifferences& differences, std::string_view what,
                   const QPushButton& button, const CEDialogButtonPin& pin)
{
    compareText(differences, std::format("{} text", what), button.text(), pin.text);
    compareTip(differences, std::format("{} tool tip", what), button.toolTip(), pin.tip);
}

/// A row's icon button: its tool tip, and whether it is shown (not hidden: the dialog is not).
void compareRowButton(CEDialogDifferences& differences, std::string_view what,
                      const QPushButton& button, const CEDialogRowButtonPin& pin)
{
    compareTip(differences, std::format("{} tool tip", what), button.toolTip(), pin.tip);
    compareFlag(differences, std::format("{} shown", what), !button.isHidden(), pin.visible);
}

void compareRow(CEDialogDifferences& differences, std::size_t index,
                const CustomExpressionPanel::Row& row, const CEDialogRowPin& pin)
{
    const std::string where = std::format("row {}", index);
    compareText(differences, where + " name label", row.nameLabel->text(), pin.nameLabel);
    compareText(differences, where + " name", row.name->text(), pin.name);
    compareText(differences, where + " symbol label", row.symbolLabel->text(), pin.symbolLabel);
    compareText(differences, where + " symbol", row.symbol->text(), pin.symbol);
    compareText(differences, where + " unit label", row.unitLabel->text(), pin.unitLabel);
    compareText(differences, where + " unit selector", row.unitSelector->text(), pin.unit);
    compareStrings(differences, where + " units",
                   unitNamesOfGroup(row.unitSelector->getUnitGroup()), pin.units);
    compareRowButton(differences, where + " Up", *row.upButton, pin.up);
    compareRowButton(differences, where + " Down", *row.downButton, pin.down);
    compareRowButton(differences, where + " Edit", *row.editButton, pin.edit);
    compareRowButton(differences, where + " Delete", *row.deleteButton, pin.remove);
}

/// The items of @p combo, in its order.
[[nodiscard]] std::vector<std::string> comboItems(const DataTypeComboBox& combo)
{
    std::vector<std::string> items;
    items.reserve(static_cast<std::size_t>(combo.count()));
    for (int i = 0; i < combo.count(); ++i)
    {
        items.push_back(QtStrings::toUtf8(combo.itemText(i)));
    }
    return items;
}

/// The groups of @p combo's popup as it shows them: each visible submenu's title and items, the
/// popup opened (as a click opens it: its submenus are filled then) and closed again.
[[nodiscard]] std::vector<CEDialogPlotGroupPin> popupGroups(DataTypeComboBox& combo)
{
    const OffscreenPopupWarnings warnings;
    combo.showPopup();
    std::vector<CEDialogPlotGroupPin> groups;
    for (const QAction* action : combo.popupMenu().actions())
    {
        const QMenu* menu = action->menu();
        if (menu == nullptr || !action->isVisible())
        {
            continue;
        }
        CEDialogPlotGroupPin group{.group = QtStrings::toUtf8(action->text()), .items = {}};
        for (const QAction* item : menu->actions())
        {
            group.items.push_back(QtStrings::toUtf8(item->text()));
        }
        groups.push_back(std::move(group));
    }
    combo.hidePopup();
    return groups;
}

void compareGroups(CEDialogDifferences&                     differences,
                   const std::vector<CEDialogPlotGroupPin>& actual,
                   const std::vector<CEDialogPlotGroupPin>& expected)
{
    std::vector<std::string> titles;
    std::vector<std::string> expectedTitles;
    titles.reserve(actual.size());
    expectedTitles.reserve(expected.size());
    for (const CEDialogPlotGroupPin& group : actual)
    {
        titles.push_back(group.group);
    }
    for (const CEDialogPlotGroupPin& group : expected)
    {
        expectedTitles.push_back(group.group);
    }
    compareStrings(differences, "the X axis box's groups", titles, expectedTitles);
    for (std::size_t i = 0; i < actual.size() && i < expected.size(); ++i)
    {
        compareStrings(differences, std::format("the X axis box's group {}", expected[i].group),
                       actual[i].items, expected[i].items);
    }
}

}  // namespace

CEDialogDifferences ceDialogFactsDifferences(const CustomExpressionDialog&           dialog,
                                             const QtRocket::Test::CEDialogFactsPin& pin)
{
    CEDialogDifferences differences;
    compareText(differences, "title", dialog.windowTitle(), pin.title);
    const std::string_view modality =
        dialog.isModal() ? modalityName(dialog.windowModality()) : modalityName(Qt::NonModal);
    compareText(differences, "modality", QtStrings::fromUtf8(modality), pin.modality);
    // Java's WindowConstants.DISPOSE_ON_CLOSE (2): the dialog goes when it is closed.
    constexpr int kDisposeOnClose = 2;
    compareFlag(differences, "deleted when closed", dialog.testAttribute(Qt::WA_DeleteOnClose),
                pin.defaultClose == kDisposeOnClose);
    const CustomExpressionPanel& panel = dialog.panel();
    compareText(differences, "the rows' tool tip", panel.expressionSelectorPanel().toolTip(),
                pin.rowsTip);
    if (pin.buttons.size() != 3)
    {
        differences.emplace_back("the pins hold no three buttons");
        return differences;
    }
    compareButton(differences, "New expression", panel.newExpressionButton(), pin.buttons[0]);
    compareButton(differences, "Import", panel.importButton(), pin.buttons[1]);
    compareButton(differences, "Close", panel.closeButton(), pin.buttons[2]);
    return differences;
}

CEDialogDifferences ceRowsDifferences(const CustomExpressionPanel&             panel,
                                      const QtRocket::Test::CEDialogDesignPin& pin)
{
    CEDialogDifferences differences;
    if (panel.rowCount() != pin.rows.size())
    {
        differences.push_back(
            std::format("{} rows (OpenRocket {})", panel.rowCount(), pin.rows.size()));
        return differences;
    }
    for (std::size_t i = 0; i < pin.rows.size(); ++i)
    {
        compareRow(differences, i, panel.row(i), pin.rows[i]);
    }
    return differences;
}

CEDialogDifferences ceBuilderDifferences(const ExpressionBuilderDialog&            builder,
                                         const QtRocket::Test::CEDialogBuilderPin& pin)
{
    CEDialogDifferences differences;
    compareText(differences, "title", builder.windowTitle(), pin.title);
    compareText(differences, "modality",
                QtStrings::fromUtf8(modalityName(builder.windowModality())), pin.modality);
    const std::vector<const QLabel*>    labels{&builder.nameLabel(), &builder.symbolLabel(),
                                               &builder.unitLabel(), &builder.expressionLabel()};
    const std::vector<const QLineEdit*> fields{&builder.nameField(), &builder.symbolField(),
                                               &builder.unitField(), &builder.expressionField()};
    if (pin.labels.size() != labels.size() || pin.fields.size() != fields.size())
    {
        differences.push_back(std::format("{} labels and {} fields (OpenRocket {} and {})",
                                          labels.size(), fields.size(), pin.labels.size(),
                                          pin.fields.size()));
    }
    for (std::size_t i = 0; i < labels.size() && i < pin.labels.size() && i < pin.fields.size();
         ++i)
    {
        compareText(differences, std::format("label {}", i), labels[i]->text(), pin.labels[i]);
        compareText(differences, std::format("field {}", i), fields[i]->text(), pin.fields[i]);
    }
    compareFlag(differences, "the name's LED green", builder.nameLed() == Icons::Led::GREEN,
                pin.nameLed);
    compareFlag(differences, "the symbol and unit's LED green",
                builder.unitLed() == Icons::Led::GREEN, pin.unitLed);
    compareFlag(differences, "the expression's LED green",
                builder.expressionLed() == Icons::Led::GREEN, pin.expressionLed);
    const std::vector<const QLabel*> leds{&builder.nameCheck(), &builder.unitCheck(),
                                          &builder.expressionCheck()};
    if (pin.ledTips.size() != leds.size())
    {
        differences.push_back(
            std::format("{} LEDs (OpenRocket {})", leds.size(), pin.ledTips.size()));
    }
    for (std::size_t i = 0; i < leds.size() && i < pin.ledTips.size(); ++i)
    {
        compareText(differences, std::format("LED {} tool tip", i), leds[i]->toolTip(),
                    pin.ledTips[i]);
    }
    const std::vector<const QPushButton*> buttons{&builder.insertOperatorButton(),
                                                  &builder.insertVariableButton(),
                                                  &builder.cancelButton(), &builder.okButton()};
    if (buttons.size() != pin.buttons.size())
    {
        differences.push_back(
            std::format("{} buttons (OpenRocket {})", buttons.size(), pin.buttons.size()));
        return differences;
    }
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        const CEDialogBuilderButtonPin& button = pin.buttons[i];
        compareText(differences, std::format("button {}", i), buttons[i]->text(), button.text);
        compareFlag(differences, std::format("{} enabled", button.text), buttons[i]->isEnabled(),
                    button.enabled);
    }
    return differences;
}

CEDialogDifferences cePlotTypesDifferences(const SimulationPlotPanel&            panel,
                                           const QtRocket::Test::CEDialogRunPin& pin)
{
    CEDialogDifferences differences;
    compareStrings(differences, "the X axis box", comboItems(panel.domainTypeSelector()),
                   pin.domain);
    compareGroups(differences, popupGroups(panel.domainTypeSelector()), pin.domainGroups);
    if (panel.selectorCount() == 0)
    {
        differences.emplace_back("no Y axis row");
        return differences;
    }
    compareStrings(differences, "the first Y row's box",
                   comboItems(panel.selector(0).typeSelector()), pin.rowTypes);
    return differences;
}

CEDialogDifferences ceExportRowsDifferences(const SimulationExportPanel&          panel,
                                            const QtRocket::Test::CEDialogRunPin& pin)
{
    CEDialogDifferences      differences;
    const CsvExportPanel&    rows = panel.exportPanel();
    std::vector<std::string> names;
    std::vector<std::string> expectedNames;
    names.reserve(rows.rowCount());
    expectedNames.reserve(pin.exportRows.size());
    for (std::size_t i = 0; i < rows.rowCount(); ++i)
    {
        names.push_back(QtStrings::toUtf8(rows.name(i)));
    }
    for (const CEDialogExportRowPin& row : pin.exportRows)
    {
        expectedNames.push_back(row.name);
    }
    compareStrings(differences, "the export's variables", names, expectedNames);
    for (std::size_t i = 0; i < rows.rowCount() && i < pin.exportRows.size(); ++i)
    {
        const CEDialogExportRowPin& row = pin.exportRows[i];
        compareFlag(differences, std::format("export of {}", row.name), rows.isSelected(i),
                    row.selected);
        compareText(differences, std::format("the unit of {}", row.name),
                    QtStrings::fromUtf8(rows.unit(i).getUnit()), row.unit);
    }
    return differences;
}

}  // namespace QtRocket::Gui::Test
