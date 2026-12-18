#include "exit/ComponentAnalysisDialogPinChecks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QLabel>
#include <QModelIndex>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QToolButton>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChoice.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotTypeSelector.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/gui/widgets/StageSelector.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/util/Strings.h"
#include "componentanalysis/ComponentAnalysisDialogPins.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::CADialogColor;
using QtRocket::Test::CADialogFactsPin;
using QtRocket::Test::CADialogGeneralPin;
using QtRocket::Test::CADialogPlotExportPin;
using QtRocket::Test::CADialogRowPin;
using QtRocket::Test::CADialogSetPin;
using QtRocket::Test::CADialogTable;

/// The tables in the order of CADialogTable.
constexpr std::array<CADialogTable, QtRocket::Test::kCADialogTableCount> kTables{
    CADialogTable::STABILITY, CADialogTable::DRAG, CADialogTable::ROLL};

/// Collects the differences of one comparison, each named with a place.
class Differences
{
public:
    explicit Differences(CADialogDifferences& out) : m_out(&out) { }

    /// A difference unless @p actual is @p expected.
    void text(const std::string& what, const std::string& expected, const QString& actual)
    {
        if (QtStrings::toUtf8(actual) != expected)
        {
            m_out->push_back(std::format("{}: '{}' where OpenRocket shows '{}'", what,
                                         QtStrings::toUtf8(actual), expected));
        }
    }

    /// A difference unless @p actual is @p expected.
    void same(const std::string& what, long long expected, long long actual)
    {
        if (actual != expected)
        {
            m_out->push_back(std::format("{}: {} where OpenRocket has {}", what, actual, expected));
        }
    }

    /// A difference unless the texts @p actual are @p expected.
    void texts(const std::string& what, const std::vector<std::string>& expected,
               const QStringList& actual)
    {
        same(what + ": the count", static_cast<long long>(expected.size()), actual.size());
        const std::size_t count =
            std::min(expected.size(), static_cast<std::size_t>(actual.size()));
        for (std::size_t i = 0; i < count; ++i)
        {
            text(std::format("{} [{}]", what, i), expected[i],
                 actual.at(static_cast<qsizetype>(i)));
        }
    }

    void note(std::string text) { m_out->push_back(std::move(text)); }

private:
    CADialogDifferences* m_out;
};

/// The tabs' texts of @p tabs.
[[nodiscard]] QStringList tabTexts(const QTabWidget& tabs)
{
    QStringList texts;
    for (int i = 0; i < tabs.count(); ++i)
    {
        texts.append(tabs.tabText(i));
    }
    return texts;
}

/// The tabs' tool tips of @p tabs.
[[nodiscard]] QStringList tabToolTips(const QTabWidget& tabs)
{
    QStringList tips;
    for (int i = 0; i < tabs.count(); ++i)
    {
        tips.append(tabs.tabToolTip(i));
    }
    return tips;
}

/// The texts of @p combo's items.
[[nodiscard]] QStringList itemTexts(const QComboBox& combo)
{
    QStringList texts;
    for (int i = 0; i < combo.count(); ++i)
    {
        texts.append(combo.itemText(i));
    }
    return texts;
}

/// @p texts without their HTML tags (StringUtils.removeHTMLTags()).
[[nodiscard]] std::vector<std::string> withoutHtml(const std::vector<std::string>& texts)
{
    std::vector<std::string> stripped;
    stripped.reserve(texts.size());
    for (const std::string& text : texts)
    {
        stripped.push_back(Strings::removeHtmlTags(text));
    }
    return stripped;
}

/// The non-empty texts of @p panel's labels, in the order they were made.
[[nodiscard]] QStringList labelTexts(const QWidget& panel)
{
    QStringList texts;
    for (const QLabel* const label : panel.findChildren<QLabel*>())
    {
        if (!label->text().isEmpty())
        {
            texts.append(label->text());
        }
    }
    return texts;
}

/// The table models of @p panel in the order of CADialogTable.
[[nodiscard]] std::array<const ComponentAnalysisTableModel*, QtRocket::Test::kCADialogTableCount>
tableModelsOf(const ComponentAnalysisGeneralPanel& panel)
{
    return {&panel.stabilityModel(), &panel.dragModel(), &panel.rollModel()};
}

// ------------------------------------------------------------------------------------ the dialog

void compareHeaders(Differences& d, const std::string& where,
                    const ComponentAnalysisTableModel&       model,
                    const QtRocket::Test::CADialogHeaderPin& pin)
{
    d.same(where + " columns", static_cast<long long>(pin.headers.size()), model.columnCount());
    // The pins hold a tool tip (or null) per header.
    d.same(where + " header tool tips", static_cast<long long>(pin.headers.size()),
           static_cast<long long>(pin.headerTips.size()));
    const std::size_t count = std::min(
        {pin.headers.size(), pin.headerTips.size(), static_cast<std::size_t>(model.columnCount())});
    for (std::size_t c = 0; c < count; ++c)
    {
        const int section = static_cast<int>(c);
        d.text(std::format("{} header {}", where, c), pin.headers[c],
               model.headerData(section, Qt::Horizontal, Qt::DisplayRole).toString());
        const QString tip = model.headerData(section, Qt::Horizontal, Qt::ToolTipRole).toString();
        d.text(std::format("{} header {} tip", where, c), pin.headerTips.at(c).value_or(""), tip);
    }
}

// ---------------------------------------------------------------------------------- General tab

void compareConditions(Differences& d, const std::string& where,
                       const ComponentAnalysisGeneralPanel& panel, const CADialogGeneralPin& pin)
{
    for (const QtRocket::Test::CADialogConditionPin& row : pin.rows)
    {
        const QString     name     = QtStrings::fromUtf8(row.name);
        const auto* const spinBox  = panel.findChild<UnitSpinBox*>(name);
        const auto* const selector = panel.findChild<UnitSelector*>(name);
        if (spinBox == nullptr || selector == nullptr)
        {
            d.note(std::format("{}: no spin box or unit selector {}", where, row.name));
            continue;
        }
        d.text(std::format("{} {}", where, row.name), row.text, spinBox->text());
        d.text(std::format("{} {} unit", where, row.name), row.unit, selector->text());
    }
}

void compareSelectors(Differences& d, const std::string& where,
                      const ComponentAnalysisGeneralPanel& panel, const CADialogGeneralPin& pin)
{
    d.same(where + " Worst", pin.worst ? 1 : 0, panel.worstToggle().isChecked() ? 1 : 0);
    d.texts(where + " warnings", withoutHtml(pin.warnings), panel.warningTexts());
    const StageSelector& stages = panel.stageSelector();
    d.same(where + " stages", static_cast<long long>(pin.stages.size()),
           static_cast<long long>(stages.buttonCount()));
    const std::size_t count = std::min(pin.stages.size(), stages.buttonCount());
    for (std::size_t i = 0; i < count; ++i)
    {
        const QToolButton* const button = stages.button(i);
        const std::string        stage  = std::format("{} stage {}", where, i);
        d.text(stage, pin.stages[i].text, button->text());
        d.same(stage + " checked", pin.stages[i].selected ? 1 : 0, button->isChecked() ? 1 : 0);
        d.same(stage + " enabled", pin.stages[i].enabled ? 1 : 0, button->isEnabled() ? 1 : 0);
    }
    d.text(where + " configuration", pin.configuration,
           panel.configurationComboBox().currentText());
    d.text(where + " reference length", pin.referenceLength,
           panel.referenceLengthSelector().text());
    d.text(where + " reference area", pin.referenceArea, panel.referenceAreaSelector().text());
    d.same(where + " table tab", pin.analysisTab, panel.analysisTabs().currentIndex());
}

/// Whether @p actual is Java's colour @p expected within one in each channel.
[[nodiscard]] bool sameColor(const CADialogColor& expected, const QColor& actual)
{
    return std::abs(actual.red() - expected[0]) <= 1 &&
           std::abs(actual.green() - expected[1]) <= 1 &&
           std::abs(actual.blue() - expected[2]) <= 1;
}

/// The columns of @p model's row @p row whose cell @p test accepts.
template <class Predicate>
[[nodiscard]] std::vector<int> columnsWhere(const ComponentAnalysisTableModel& model, int row,
                                            const Predicate& test)
{
    std::vector<int> columns;
    for (int c = 0; c < model.columnCount(); ++c)
    {
        if (test(model.index(row, c)))
        {
            columns.push_back(c);
        }
    }
    return columns;
}

/// "[0, 3]".
[[nodiscard]] std::string columnList(const std::vector<int>& columns)
{
    std::string text = "[";
    for (std::size_t i = 0; i < columns.size(); ++i)
    {
        text += std::format("{}{}", i > 0 ? ", " : "", columns[i]);
    }
    return text + "]";
}

void compareCells(Differences& d, const std::string& where,
                  const ComponentAnalysisTableModel& model, int row, const CADialogRowPin& pin)
{
    d.same(where + " cells", static_cast<long long>(pin.texts.size()), model.columnCount());
    const std::size_t count =
        std::min(pin.texts.size(), static_cast<std::size_t>(model.columnCount()));
    for (std::size_t c = 0; c < count; ++c)
    {
        const QString shown =
            model.data(model.index(row, static_cast<int>(c)), Qt::DisplayRole).toString();
        const auto alternatives = pin.alternatives.find(static_cast<int>(c));
        if (alternatives != pin.alternatives.end() &&
            std::ranges::find(alternatives->second, QtStrings::toUtf8(shown)) !=
                alternatives->second.end())
        {
            continue;
        }
        d.text(std::format("{} column {}", where, c), pin.texts[c], shown);
    }
}

void compareCellStyles(Differences& d, const std::string& where,
                       const ComponentAnalysisTableModel& model, int row, const CADialogRowPin& pin)
{
    const QModelIndex component = model.index(row, 0);
    d.same(where + " depth", pin.depth,
           model.data(component, ComponentAnalysisTableModel::kHierarchyDepthRole).toInt());
    d.same(where + " icon", pin.icon ? 1 : 0,
           model.data(component, Qt::DecorationRole).isValid() ? 1 : 0);
    const std::vector<int> bold = columnsWhere(model, row, [&model](const QModelIndex& index) {
        const QVariant font = model.data(index, Qt::FontRole);
        return font.isValid() && font.value<QFont>().bold();
    });
    if (bold != pin.bold)
    {
        d.note(std::format("{}: bold {} where OpenRocket's are {}", where, columnList(bold),
                           columnList(pin.bold)));
    }
    const std::vector<int> striped = columnsWhere(model, row, [&model](const QModelIndex& index) {
        return model.data(index, ComponentAnalysisTableModel::kStripedRole).toBool();
    });
    if (striped != pin.striped)
    {
        d.note(std::format("{}: striped {} where OpenRocket's are {}", where, columnList(striped),
                           columnList(pin.striped)));
    }
}

void compareBackgrounds(Differences& d, const std::string& where,
                        const ComponentAnalysisTableModel& model, int row,
                        const CADialogRowPin& pin)
{
    const std::size_t count =
        std::min(pin.background.size(), static_cast<std::size_t>(model.columnCount()));
    for (std::size_t c = 0; c < count; ++c)
    {
        const QVariant background =
            model.data(model.index(row, static_cast<int>(c)), Qt::BackgroundRole);
        const std::optional<CADialogColor>& expected = pin.background[c];
        if (!expected.has_value())
        {
            if (background.isValid())
            {
                d.note(std::format("{} column {}: a background where OpenRocket's is the table's",
                                   where, c));
            }
            continue;
        }
        const auto color = background.value<QColor>();
        if (!background.isValid() || !sameColor(*expected, color))
        {
            d.note(
                std::format("{} column {}: the background ({}, {}, {}) where OpenRocket's is "
                            "({}, {}, {})",
                            where, c, color.red(), color.green(), color.blue(), (*expected)[0],
                            (*expected)[1], (*expected)[2]));
        }
    }
}

void compareTable(Differences& d, const std::string& where,
                  const ComponentAnalysisTableModel& model, const std::vector<CADialogRowPin>& rows,
                  bool withBackgrounds)
{
    d.same(where + " rows", static_cast<long long>(rows.size()), model.rowCount());
    const std::size_t count = std::min(rows.size(), static_cast<std::size_t>(model.rowCount()));
    for (std::size_t r = 0; r < count; ++r)
    {
        const std::string row = std::format("{} row {}", where, r);
        compareCells(d, row, model, static_cast<int>(r), rows[r]);
        compareCellStyles(d, row, model, static_cast<int>(r), rows[r]);
        if (withBackgrounds)
        {
            compareBackgrounds(d, row, model, static_cast<int>(r), rows[r]);
        }
    }
}

// ------------------------------------------------------------------------------- Plot / Export

void compareRange(Differences& d, const ComponentAnalysisPlotExportPanel& panel,
                  const CADialogPlotExportPin& pin)
{
    const std::array<const UnitSpinBox*, 3>  spinners{&panel.minSpinner(), &panel.maxSpinner(),
                                                      &panel.deltaSpinner()};
    const std::array<const UnitSelector*, 3> units{
        &panel.minUnitSelector(), &panel.maxUnitSelector(), &panel.deltaUnitSelector()};
    const std::array<std::string_view, 3> names{"Minimum", "Maximum", "Step size"};
    d.same("the X axis range's spinners", static_cast<long long>(pin.range.size()), 3);
    for (std::size_t i = 0; i < std::min<std::size_t>(pin.range.size(), 3); ++i)
    {
        const std::string what = std::format("Plot / Export {}", names.at(i));
        d.text(what, pin.range[i].text, spinners.at(i)->text());
        d.text(what + " unit", pin.range[i].unit, units.at(i)->text());
        d.text(what + " tip", pin.range[i].tip, spinners.at(i)->toolTip());
    }
}

void comparePlotTab(Differences& d, const CAPlotPanel& plot, const CADialogPlotExportPin& pin)
{
    // QtRocket's preset box shows the names without the HTML of Java's ("Total CD vs. Mach
    // number"; docs/gui-differences.md, Component analysis).
    d.texts("Plot presets", withoutHtml(pin.presets), itemTexts(plot.configurationSelector()));
    d.same("Plot preset", pin.preset, plot.configurationSelector().currentIndex());
    d.same("Plot rows", static_cast<long long>(pin.plotRows.size()),
           static_cast<long long>(plot.selectorCount()));
    const std::size_t count = std::min(pin.plotRows.size(), plot.selectorCount());
    for (std::size_t i = 0; i < count; ++i)
    {
        const CAPlotTypeSelector& selector = plot.caSelector(i);
        const std::string         what     = std::format("Plot row {}", i);
        d.text(what + " type", pin.plotRows[i].type, selector.typeSelector().shownText());
        d.text(what + " unit", pin.plotRows[i].unit, selector.unitSelector().text());
        d.text(what + " axis", pin.plotRows[i].axis, selector.axisSelector().currentText());
        d.text(what + " components", pin.plotRows[i].components,
               selector.componentChoice().namesText());
    }
}

void compareExportTab(Differences& d, const CAExportPanel& exportTab,
                      const CADialogPlotExportPin& pin)
{
    d.same("Export variables", static_cast<long long>(pin.exportRows.size()),
           static_cast<long long>(exportTab.rowCount()));
    const std::size_t count = std::min(pin.exportRows.size(), exportTab.rowCount());
    for (std::size_t i = 0; i < count; ++i)
    {
        const QtRocket::Test::CADialogExportRowPin& row  = pin.exportRows[i];
        const std::string                           what = std::format("Export variable {}", i);
        d.text(what, row.name, exportTab.name(i));
        d.same(what + " ticked", row.selected ? 1 : 0, exportTab.isSelected(i) ? 1 : 0);
        const UnitSelector* const unit = exportTab.unitSelector(i);
        d.text(what + " unit", row.unit, unit == nullptr ? QString() : unit->text());
        d.text(what + " components", row.components, exportTab.componentChoice(i).namesText());
    }
    const QLabel* const countLabel = exportTab.selectedCountLabel();
    d.text("Export count", pin.exportCount, countLabel == nullptr ? QString() : countLabel->text());
}

}  // namespace

CADialogDifferences caDialogFactsDifferences(const ComponentAnalysisDialog& dialog,
                                             const CADialogFactsPin&        pin)
{
    CADialogDifferences out;
    Differences         d(out);
    d.text("the title", pin.title, dialog.windowTitle());
    d.texts("the tabs", pin.tabs, tabTexts(dialog.tabs()));
    d.text("Close", pin.close, dialog.closeButton().text());
    const QPushButton* const ok = dialog.okButton();
    if (ok == nullptr)
    {
        d.note("no OK button");
    }
    else
    {
        d.text("OK", pin.ok, ok->text());
        d.same("OK shown on the General tab", pin.okVisible ? 1 : 0,
               ok->isVisibleTo(&dialog) ? 1 : 0);
    }
    const ComponentAnalysisGeneralPanel& general = dialog.generalPanel();
    d.texts("the General tab's labels", pin.labels, labelTexts(general));
    d.texts("the tables' tabs", pin.analysisTabs, tabTexts(general.analysisTabs()));
    d.texts("the tables' tabs' tips", pin.analysisTips, tabToolTips(general.analysisTabs()));
    const auto models = tableModelsOf(general);
    for (const CADialogTable table : kTables)
    {
        const auto at = static_cast<std::size_t>(table);
        compareHeaders(d, std::string(QtRocket::Test::caDialogTableName(table)), *models.at(at),
                       pin.tables.at(at));
    }
    return out;
}

CADialogDifferences caGeneralDifferences(const ComponentAnalysisGeneralPanel& panel,
                                         const CADialogSetPin&                pin)
{
    CADialogDifferences out;
    Differences         d(out);
    compareConditions(d, pin.set, panel, pin.general);
    compareSelectors(d, pin.set, panel, pin.general);
    const auto models = tableModelsOf(panel);
    for (const CADialogTable table : kTables)
    {
        compareTable(d, std::format("{} {}", pin.set, QtRocket::Test::caDialogTableName(table)),
                     *models.at(static_cast<std::size_t>(table)), pin.rows(table),
                     table == CADialogTable::DRAG);
    }
    return out;
}

CADialogDifferences caPlotExportDifferences(const ComponentAnalysisPlotExportPanel& panel,
                                            const CADialogPlotExportPin&            pin)
{
    CADialogDifferences out;
    Differences         d(out);
    d.texts("the X axis items", pin.xAxisItems, itemTexts(panel.parameterSelector()));
    d.same("the X axis", pin.xAxisSelected, panel.parameterSelector().currentIndex());
    d.text("the X axis tip", pin.xAxisTip, panel.parameterSelector().toolTip());
    compareRange(d, panel, pin);
    d.texts("the inner tabs", pin.tabs, tabTexts(panel.tabs()));
    d.same("the inner tab", pin.tab, panel.tabs().currentIndex());
    comparePlotTab(d, panel.plotTab(), pin);
    compareExportTab(d, panel.exportTab(), pin);
    return out;
}

}  // namespace QtRocket::Gui::Test
