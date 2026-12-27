#include "dialogs/SvgOptionsDialogTestSupport.h"

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QChar>
#include <QCheckBox>
#include <QColor>
#include <QItemSelectionModel>
#include <QLabel>
#include <QList>
#include <QModelIndex>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/dialogs/SvgOptionPanel.h"
#include "QtRocket/gui/dialogs/SvgOptionsDialog.h"
#include "QtRocket/gui/tree/SelectableComponentTreeView.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// " disabled" and " tip=<tool tip>" of @p widget.
[[nodiscard]] QString stateOf(const QWidget& widget)
{
    QString state;
    if (!widget.isEnabled())
    {
        state += QStringLiteral(" disabled");
    }
    if (!widget.toolTip().isEmpty())
    {
        state += QStringLiteral(" tip=") + widget.toolTip();
    }
    return state;
}

[[nodiscard]] std::string labelLine(const QLabel& label)
{
    return QtStrings::toUtf8(QStringLiteral("LABEL ") + label.text() + stateOf(label));
}

[[nodiscard]] std::string colorLine(const ColorChooserButton& button)
{
    const QColor& color = button.selectedColor();
    return QtStrings::toUtf8(QStringLiteral("COLOR %1,%2,%3,%4")
                                 .arg(color.red())
                                 .arg(color.green())
                                 .arg(color.blue())
                                 .arg(color.alpha()) +
                             stateOf(button));
}

[[nodiscard]] std::string spinnerLine(const UnitSpinBox& spinner)
{
    return QtStrings::toUtf8(QStringLiteral("SPINNER ") + spinner.text() + stateOf(spinner));
}

[[nodiscard]] std::string unitLine(const UnitSelector& selector)
{
    return QtStrings::toUtf8(QStringLiteral("UNIT ") +
                             QtStrings::unitSymbol(selector.getSelectedUnit()) + stateOf(selector));
}

[[nodiscard]] std::string checkLine(const QCheckBox& box)
{
    return QtStrings::toUtf8(
        QStringLiteral("CHECK ") + box.text() +
        (box.isChecked() ? QStringLiteral(" selected=true") : QStringLiteral(" selected=false")) +
        stateOf(box));
}

/// The line of the row @p index of @p tree, @p depth levels below the Rocket, and the lines of the
/// rows below it.
void addTreeLines(const SelectableComponentTreeView& tree, const QModelIndex& index, int depth,
                  std::vector<std::string>& lines)
{
    QString line = QStringLiteral("TREE ") + QString(qsizetype{2} * depth, QChar(u' ')) +
                   index.data(Qt::DisplayRole).toString();
    if (!index.flags().testFlag(Qt::ItemIsEnabled))
    {
        line += QStringLiteral(" disabled");
    }
    if (tree.selectionModel()->isSelected(index))
    {
        line += QStringLiteral(" selected");
    }
    lines.push_back(QtStrings::toUtf8(line));
    const QAbstractItemModel& model = *tree.model();
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        addTreeLines(tree, model.index(row, 0, index), depth + 1, lines);
    }
}

}  // namespace

std::vector<std::string> svgOptionPanelLines(const SvgOptionPanel& panel)
{
    // SVGOptionPanel's constructor, add() by add().
    return {labelLine(panel.strokeColorLabel()),
            colorLine(panel.colorChooser()),
            labelLine(panel.strokeWidthLabel()),
            spinnerLine(panel.strokeWidthSpinner()),
            unitLine(panel.strokeWidthUnitSelector()),
            checkLine(panel.crosshairCheckbox()),
            labelLine(panel.crosshairColorLabel()),
            colorLine(panel.crosshairColorChooser()),
            labelLine(panel.crosshairSizeLabel()),
            spinnerLine(panel.crosshairSizeSpinner()),
            unitLine(panel.crosshairSizeUnitSelector()),
            checkLine(panel.showLabelsCheckbox()),
            labelLine(panel.labelColorLabel()),
            colorLine(panel.labelColorChooser()),
            labelLine(panel.spacingLabel()),
            spinnerLine(panel.spacingSpinner()),
            unitLine(panel.spacingUnitSelector())};
}

std::vector<std::string> svgOptionsTreeLines(const SvgOptionsDialog& dialog)
{
    const SelectableComponentTreeView& tree  = dialog.componentTree();
    const QAbstractItemModel&          model = *tree.model();
    std::vector<std::string>           lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        addTreeLines(tree, model.index(row, 0), 0, lines);
    }
    return lines;
}

std::string svgOptionsSelectionLine(const SvgOptionsDialog& dialog)
{
    const SelectableComponentTreeView& tree = dialog.componentTree();
    QStringList                        names;
    for (const Uuid& id : dialog.selectedComponentIds())
    {
        names.append(tree.rowOf(id).data(Qt::DisplayRole).toString());
    }
    return QtStrings::toUtf8(names.isEmpty()
                                 ? QStringLiteral("SELECTED")
                                 : QStringLiteral("SELECTED ") + names.join(QStringLiteral(" | ")));
}

std::vector<std::string> svgOptionsDialogLines(const SvgOptionsDialog& dialog)
{
    std::vector<std::string> lines{
        QtStrings::toUtf8(QStringLiteral("TITLE ") + dialog.windowTitle()),
        dialog.windowModality() == Qt::ApplicationModal ? "MODAL true" : "MODAL false"};
    for (std::string& line : svgOptionPanelLines(dialog.optionsPanel()))
    {
        lines.push_back(std::move(line));
    }

    const QTabWidget& tabs = dialog.tabbedPane();
    QString           titles;
    for (int index = 0; index < tabs.count(); ++index)
    {
        titles += QStringLiteral(" [") + tabs.tabText(index) + QStringLiteral("]");
    }
    lines.push_back(QtStrings::toUtf8(QStringLiteral("TABS") + titles +
                                      QStringLiteral(" selected=%1").arg(tabs.currentIndex())));
    for (std::string& line : svgOptionsTreeLines(dialog))
    {
        lines.push_back(std::move(line));
    }

    for (const QPushButton* const button : {&dialog.selectAllButton(), &dialog.selectNoneButton(),
                                            &dialog.cancelButton(), &dialog.okButton()})
    {
        lines.push_back(
            QtStrings::toUtf8(QStringLiteral("BUTTON ") + button->text() +
                              (button->isEnabled() ? QString() : QStringLiteral(" disabled"))));
    }
    // Every push button of the dialog, the colour buttons too (named by their objectNames, as they
    // have no text).
    QStringList defaults;
    for (const QPushButton* const button : dialog.findChildren<const QPushButton*>())
    {
        if (button->isDefault() || button->autoDefault())
        {
            defaults.append(button->text().isEmpty() ? button->objectName() : button->text());
        }
    }
    if (defaults.isEmpty())
    {
        defaults.append(QStringLiteral("none"));
    }
    for (const QString& text : defaults)
    {
        lines.push_back(QtStrings::toUtf8(QStringLiteral("DEFAULT ") + text));
    }
    lines.emplace_back(dialog.width() >= SvgOptionsDialog::kMinimumWidth ? "WIDTH >=600"
                                                                         : "WIDTH <600");
    lines.push_back(svgOptionsSelectionLine(dialog));
    return lines;
}

}  // namespace QtRocket::Gui::Test
