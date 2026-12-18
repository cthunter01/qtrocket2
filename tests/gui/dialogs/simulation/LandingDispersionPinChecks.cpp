#include "dialogs/simulation/LandingDispersionPinChecks.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemDelegate>
#include <QAbstractItemModel>
#include <QComboBox>
#include <QFont>
#include <QGroupBox>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QString>
#include <QStringList>
#include <QStyleOptionViewItem>
#include <QTabWidget>
#include <QTableView>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/text.h>

#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricsPanel.h"
#include "QtRocket/gui/plot/LandingDispersionPlot.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "goldens/LandingDispersionPins.h"
#include "goldens/SwingEntryPin.h"
#include "plot/PlotReadback.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::LandingDispersionBodyPin;
using QtRocket::Test::LandingDispersionBranchPin;
using QtRocket::Test::LandingDispersionParameterRowPin;
using QtRocket::Test::MonteCarloMarkerPin;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;
using PlotType = MonteCarloMetricPlotModel::PlotType;

// ==================================================================== the walks

/// @p text with its line breaks written as "\n".
[[nodiscard]] std::string clean(std::string_view text)
{
    std::string cleaned;
    for (const char c : text)
    {
        cleaned += c == '\n' ? std::string("\\n") : std::string(1, c);
    }
    return cleaned;
}

[[nodiscard]] std::string clean(const QString& text)
{
    return clean(QtStrings::toUtf8(text));
}

/// " disabled", " hidden" and " tip=<tool tip>", as the walks write them.
[[nodiscard]] std::string stateSuffix(bool enabled, bool visible, const std::string& tip)
{
    std::string suffix;
    if (!enabled)
    {
        suffix += " disabled";
    }
    if (!visible)
    {
        suffix += " hidden";
    }
    if (!tip.empty())
    {
        suffix += " tip=" + clean(tip);
    }
    return suffix;
}

/// "<kind>" or "<kind> <text>".
[[nodiscard]] std::string kindAndText(std::string_view kind, const std::string& text)
{
    return text.empty() ? std::string(kind) : std::string(kind) + " " + clean(text);
}

/// The items joined by '|'.
[[nodiscard]] std::string joined(const std::vector<std::string>& items)
{
    std::string text;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        text += (i > 0 ? "|" : "") + clean(items[i]);
    }
    return text;
}

/// Whether @p text is a signed 32-bit integer (Java's Integer.parseInt(text.trim())).
[[nodiscard]] bool isSigned32(const QString& text)
{
    bool            isNumber = false;
    const long long value    = text.trimmed().toLongLong(&isNumber);
    return isNumber && value >= std::numeric_limits<std::int32_t>::min() &&
           value <= std::numeric_limits<std::int32_t>::max();
}

/// The headers of @p model.
[[nodiscard]] std::vector<std::string> headersOf(const QAbstractItemModel& model)
{
    std::vector<std::string> headers;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        headers.push_back(QtStrings::toUtf8(
            model.headerData(column, Qt::Horizontal, Qt::DisplayRole).toString()));
    }
    return headers;
}

/// The line of @p widget without its state; nullopt for a container the walk enters.
[[nodiscard]] std::optional<std::string> describeWidget(const QWidget& widget)
{
    if (const auto* const label = qobject_cast<const QLabel*>(&widget))
    {
        // A word-wrapped label is Java's read-only JTextArea.
        if (label->wordWrap())
        {
            return kindAndText("TEXTAREA", QtStrings::toUtf8(label->text())) + " readonly";
        }
        return kindAndText("LABEL", QtStrings::toUtf8(label->text())) +
               (label->pixmap().isNull() ? "" : " icon");
    }
    if (const auto* const button = qobject_cast<const QPushButton*>(&widget))
    {
        return kindAndText("BUTTON", QtStrings::toUtf8(button->text())) +
               (button->icon().isNull() ? "" : " icon");
    }
    if (const auto* const spinner = qobject_cast<const QSpinBox*>(&widget))
    {
        return kindAndText("SPINNER", QtStrings::toUtf8(spinner->text()));
    }
    if (const auto* const combo = qobject_cast<const QComboBox*>(&widget))
    {
        std::vector<std::string> items;
        items.reserve(static_cast<std::size_t>(combo->count()));
        for (int index = 0; index < combo->count(); ++index)
        {
            items.push_back(QtStrings::toUtf8(combo->itemText(index)));
        }
        return kindAndText("COMBO", QtStrings::toUtf8(combo->currentText())) +
               " items=" + joined(items) + std::format(" selected={}", combo->currentIndex());
    }
    if (const auto* const field = qobject_cast<const QLineEdit*>(&widget))
    {
        const bool seed =
            field->objectName() == QStringLiteral("seedField") && isSigned32(field->text());
        return kindAndText("FIELD",
                           seed ? std::string(kWalkRandomSeed) : QtStrings::toUtf8(field->text())) +
               (field->isReadOnly() ? " readonly" : "");
    }
    if (const auto* const area = qobject_cast<const QPlainTextEdit*>(&widget))
    {
        return kindAndText("TEXTAREA", QtStrings::toUtf8(area->toPlainText())) +
               (area->isReadOnly() ? " readonly" : "");
    }
    if (const auto* const table = qobject_cast<const QTableView*>(&widget))
    {
        const QAbstractItemModel* const model = table->model();
        return model == nullptr ? std::string("TABLE")
                                : std::format("TABLE columns={} rows={}", joined(headersOf(*model)),
                                              model->rowCount());
    }
    return std::nullopt;
}

void walkWidget(const QWidget& widget, const std::string& indent, std::vector<std::string>& lines);

void walkLayout(const QLayout& layout, const std::string& indent, std::vector<std::string>& lines)
{
    for (int index = 0; index < layout.count(); ++index)
    {
        QLayoutItem* const item = layout.itemAt(index);
        if (const QLayout* const inner = item->layout(); inner != nullptr)
        {
            walkLayout(*inner, indent, lines);
        }
        else if (const QWidget* const widget = item->widget(); widget != nullptr)
        {
            walkWidget(*widget, indent, lines);
        }
    }
}

/// A QTabWidget: "TABS selected=<index>", then each tab and its page, shown or not.
void walkTabs(const QTabWidget& tabs, const std::string& indent, std::vector<std::string>& lines)
{
    lines.push_back(indent + std::format("TABS selected={}", tabs.currentIndex()));
    for (int index = 0; index < tabs.count(); ++index)
    {
        lines.push_back(indent + "  " + kindAndText("TAB", QtStrings::toUtf8(tabs.tabText(index))));
        if (const QLayout* const layout = tabs.widget(index)->layout(); layout != nullptr)
        {
            walkLayout(*layout, indent + "    ", lines);
        }
    }
}

/// Whether @p widget would be visible were its parent shown (Java's own isVisible()).
[[nodiscard]] bool ownVisible(const QWidget& widget)
{
    const QWidget* const parent = widget.parentWidget();
    return parent == nullptr || widget.isVisibleTo(parent);
}

void walkWidget(const QWidget& widget, const std::string& indent, std::vector<std::string>& lines)
{
    // The charts: Java's ChartPanel gives no line.
    if (qobject_cast<const LandingDispersionPlot*>(&widget) != nullptr ||
        qobject_cast<const MonteCarloMetricPlot*>(&widget) != nullptr)
    {
        return;
    }
    const bool visible = ownVisible(widget);
    if (const std::optional<std::string> line = describeWidget(widget); line.has_value())
    {
        lines.push_back(
            indent + *line +
            stateSuffix(widget.isEnabled(), visible, QtStrings::toUtf8(widget.toolTip())));
        return;
    }
    std::string inner = indent;
    if (const auto* const box = qobject_cast<const QGroupBox*>(&widget);
        box != nullptr && !box->title().isEmpty())
    {
        lines.push_back(indent + kindAndText("BORDER", QtStrings::toUtf8(box->title())) +
                        (visible ? "" : " hidden"));
        inner += "  ";
    }
    // A hidden container is left out with its widgets (Java's hidden card).
    if (!visible)
    {
        return;
    }
    if (const auto* const tabs = qobject_cast<const QTabWidget*>(&widget))
    {
        walkTabs(*tabs, inner, lines);
        return;
    }
    if (const auto* const splitter = qobject_cast<const QSplitter*>(&widget))
    {
        for (int index = 0; index < splitter->count(); ++index)
        {
            walkWidget(*splitter->widget(index), inner, lines);
        }
        return;
    }
    if (const auto* const scrollArea = qobject_cast<const QScrollArea*>(&widget);
        scrollArea != nullptr && scrollArea->widget() != nullptr)
    {
        walkWidget(*scrollArea->widget(), inner, lines);
        return;
    }
    if (const QLayout* const layout = widget.layout(); layout != nullptr)
    {
        walkLayout(*layout, inner, lines);
    }
}

/// The line of the pins' @p entry without its indentation and state.
[[nodiscard]] std::string pinLine(const SwingEntryPin& entry, bool randomSeed)
{
    const std::string text(entry.textOrEmpty());
    const std::string icon     = entry.icon ? " icon" : "";
    const std::string readonly = entry.editable.has_value() && !*entry.editable ? " readonly" : "";
    switch (entry.kind)
    {
        case SwingEntryKind::LABEL:
        case SwingEntryKind::BUTTON:
            return kindAndText(QtRocket::Test::swingEntryKindName(entry.kind), text) + icon;
        case SwingEntryKind::FIELD:
            return kindAndText("FIELD", randomSeed ? std::string(kWalkRandomSeed) : text) +
                   readonly;
        case SwingEntryKind::TEXTAREA:
            return kindAndText("TEXTAREA", text) + readonly;
        case SwingEntryKind::SPINNER:
            return kindAndText("SPINNER", text);
        case SwingEntryKind::COMBO:
            return kindAndText("COMBO", text) + " items=" + joined(entry.items) +
                   std::format(" selected={}", entry.selectedIndex.value_or(-1));
        case SwingEntryKind::TABLE:
            return std::format("TABLE columns={} rows={}", joined(entry.columns),
                               entry.rows.value_or(-1));
        case SwingEntryKind::BORDER:
            return kindAndText("BORDER", text);
        case SwingEntryKind::TABS:
            return std::format("TABS selected={}", entry.selectedTab.value_or(-1));
        case SwingEntryKind::TAB:
            return kindAndText("TAB", text);
        default:
            ADD_FAILURE() << "a widget the Monte Carlo dialogs do not have: "
                          << QtRocket::Test::swingEntryKindName(entry.kind);
            return std::string(QtRocket::Test::swingEntryKindName(entry.kind));
    }
}

/// The state suffix of the pins' @p entry (a BORDER's visibility alone, none for a tab).
[[nodiscard]] std::string pinState(const SwingEntryPin& entry)
{
    switch (entry.kind)
    {
        case SwingEntryKind::BORDER:
            return entry.visible ? "" : " hidden";
        case SwingEntryKind::TABS:
        case SwingEntryKind::TAB:
            return "";
        default:
            return stateSuffix(entry.enabled, entry.visible, entry.tip.value_or(""));
    }
}

// ==================================================================== the setup dialog's rows

/// What differs between row @p row of @p dialog's parameter table and @p pin.
void addParameterRowDifferences(const LandingDispersionDialog& dialog, int row,
                                const LandingDispersionParameterRowPin& pin,
                                std::vector<std::string>&               differences)
{
    const LandingDispersionParameterModel& model = dialog.parameterModel();
    for (int column = 0; column < model.columnCount(); ++column)
    {
        const QModelIndex index    = model.index(row, column);
        const std::string text     = QtStrings::toUtf8(index.data(Qt::DisplayRole).toString());
        const bool        bold     = index.data(Qt::FontRole).value<QFont>().bold();
        const bool        editable = (model.flags(index) & Qt::ItemIsEditable) != Qt::NoItemFlags;
        const auto        at       = static_cast<std::size_t>(column);
        if (at >= pin.cells.size() || text != pin.cells[at] || bold != pin.bold[at] ||
            editable != pin.editable[at])
        {
            differences.push_back(std::format("row {}, column {}: '{}' bold {} editable {}", row,
                                              column, text, bold, editable));
        }
    }
    dialog.parameterTable().selectRow(row);
    const std::string help = QtStrings::toUtf8(dialog.parameterDescription().toPlainText());
    if (help != pin.help)
    {
        differences.push_back(std::format("row {}: the help is '{}'", row, help));
    }
}

/// What differs between the distributions the editor of row @p row offers and @p pin's.
void addDistributionDifferences(const LandingDispersionDialog& dialog, int row,
                                const LandingDispersionParameterRowPin& pin,
                                std::vector<std::string>&               differences)
{
    const QModelIndex index =
        dialog.parameterModel().index(row, LandingDispersionParameterModel::kDistributionColumn);
    const QAbstractItemDelegate* const delegate = dialog.parameterTable().itemDelegateForColumn(
        LandingDispersionParameterModel::kDistributionColumn);
    if (delegate == nullptr)
    {
        differences.emplace_back("no distribution editor");
        return;
    }
    // The editor the table opens (QAbstractItemView::edit()), in a parent of the test's own.
    QWidget        parent;
    QWidget* const editor = delegate->createEditor(&parent, QStyleOptionViewItem(), index);
    delegate->setEditorData(editor, index);
    const auto* const combo = qobject_cast<const MonteCarloDistributionComboBox*>(editor);
    const auto* const items =
        combo == nullptr ? nullptr : qobject_cast<const QStandardItemModel*>(combo->model());
    if (items == nullptr || std::cmp_not_equal(combo->count(), pin.distributions.size()))
    {
        differences.push_back(std::format("row {}: another distribution editor", row));
        return;
    }
    if (QtStrings::toUtf8(combo->currentText()) != pin.editor)
    {
        differences.push_back(std::format("row {}: the editor shows '{}'", row,
                                          QtStrings::toUtf8(combo->currentText())));
    }
    for (int i = 0; i < combo->count(); ++i)
    {
        const QStandardItem* const                              item = items->item(i);
        const QtRocket::Test::LandingDispersionDistributionPin& expected =
            pin.distributions[static_cast<std::size_t>(i)];
        const std::string tip = QtStrings::toUtf8(item->toolTip());
        if (QtStrings::toUtf8(item->text()) != expected.text ||
            item->isEnabled() != expected.enabled || tip != expected.tip.value_or(""))
        {
            differences.push_back(std::format("row {}: distribution {} is '{}' enabled {} tip '{}'",
                                              row, i, QtStrings::toUtf8(item->text()),
                                              item->isEnabled(), tip));
        }
    }
}

// ==================================================================== the results

/// The texts a chart draws: its title, its subtitle, its axes' labels and its legend's names.
struct DrawnChartTexts
{
    std::string              title;
    std::string              subtitle;
    std::string              xLabel;
    std::string              yLabel;
    std::vector<std::string> legend;
};

/// The only subtitle of @p subtitles, or "" (a chart of OpenRocket's with no subtitle or several).
[[nodiscard]] std::string onlySubtitle(const std::vector<std::string>& subtitles)
{
    return subtitles.size() == 1U ? subtitles.front() : std::string();
}

/// @p text as rocketplot draws a literal text (rocketplot::literalText()).
[[nodiscard]] QString drawnText(const std::string& text)
{
    return rocketplot::literalText(QtStrings::fromUtf8(text));
}

/// What differs between what @p plot draws now (PlotReadback: its title, subtitle, axis labels
/// and the names of its legend's shown entries) and @p expected, OpenRocket's texts.
void addDrawnTextDifferences(const rocketplot::PlotWidget& plot, const DrawnChartTexts& expected,
                             const std::string& where, std::vector<std::string>& differences)
{
    const PlotReadback read = readPlot(plot);
    QStringList        legend;
    for (const LegendEntryReadback& entry : readLegend(plot))
    {
        if (entry.visible)
        {
            legend.push_back(entry.name);
        }
    }
    QStringList expectedLegend;
    for (const std::string& name : expected.legend)
    {
        expectedLegend.push_back(drawnText(name));
    }
    if (read.title != drawnText(expected.title) || read.subtitle != drawnText(expected.subtitle) ||
        read.xAxis.label != drawnText(expected.xLabel) ||
        read.yAxis.label != drawnText(expected.yLabel) || legend != expectedLegend)
    {
        differences.push_back(where + ": the chart draws '" + QtStrings::toUtf8(read.title) +
                              "' | '" + QtStrings::toUtf8(read.subtitle) + "' | '" +
                              QtStrings::toUtf8(read.xAxis.label) + "' | '" +
                              QtStrings::toUtf8(read.yAxis.label) + "' | " +
                              QtStrings::toUtf8(legend.join(QStringLiteral("|"))));
    }
}

/// What differs between the shown body @p pin of @p dialog (selected) and the pins.
void addBodyDifferences(const LandingDispersionResultsDialog& dialog,
                        const LandingDispersionBodyPin& pin, std::vector<std::string>& differences)
{
    const std::string where = "body " + pin.name;
    if (QtStrings::toUtf8(dialog.bodyCombo().currentText()) != pin.name)
    {
        differences.push_back(where + ": not selected");
    }
    if (QtStrings::toUtf8(dialog.summaryArea().toPlainText()) != pin.summary)
    {
        differences.push_back(where +
                              ": another summary: " + clean(dialog.summaryArea().toPlainText()));
    }
    const LandingDispersionPlotModel& model = dialog.plot().model();
    if (model.title() != pin.chart.title || pin.chart.subtitles != std::vector{model.subtitle()} ||
        model.eastAxisLabel() != pin.chart.east || model.northAxisLabel() != pin.chart.north)
    {
        differences.push_back(where + ": the chart's texts: " + model.title() + " | " +
                              model.subtitle() + " | " + model.eastAxisLabel() + " | " +
                              model.northAxisLabel());
    }
    std::vector<std::string> legend;
    std::vector<std::string> series;
    std::vector<std::string> expectedSeries;
    for (const LandingDispersionPlotModel::Series& one : model.series())
    {
        series.push_back(std::format("{} {} {}", one.name, one.points.size(), one.visibleInLegend));
        if (one.visibleInLegend)
        {
            legend.push_back(one.name);
        }
    }
    expectedSeries.reserve(pin.chart.series.size());
    for (const QtRocket::Test::LandingDispersionSeriesPin& one : pin.chart.series)
    {
        expectedSeries.push_back(std::format("{} {} {}", one.name, one.points, one.legend));
    }
    if (series != expectedSeries || legend != pin.chart.legend)
    {
        differences.push_back(where + ": the chart's series: " + joined(series));
    }
    addDrawnTextDifferences(dialog.plot().plotWidget(),
                            DrawnChartTexts{.title    = pin.chart.title,
                                            .subtitle = onlySubtitle(pin.chart.subtitles),
                                            .xLabel   = pin.chart.east,
                                            .yLabel   = pin.chart.north,
                                            .legend   = pin.chart.legend},
                            where + "'s chart", differences);
    const LandingDispersionRunTableModel& runs = dialog.runModel();
    std::vector<std::string>              tips;
    for (int column = 0; column < runs.columnCount(); ++column)
    {
        tips.push_back(QtStrings::toUtf8(LandingDispersionRunTableModel::columnToolTip(column)));
    }
    if (headersOf(runs) != pin.columns || tips != pin.columnTips)
    {
        differences.push_back(where + ": the run table's columns: " + joined(headersOf(runs)));
    }
    if (std::cmp_not_equal(runs.rowCount(), pin.rows.size()))
    {
        differences.push_back(std::format("{}: {} runs", where, runs.rowCount()));
        return;
    }
    for (int row = 0; row < runs.rowCount(); ++row)
    {
        std::vector<std::string> cells;
        for (int column = 0; column < runs.columnCount(); ++column)
        {
            cells.push_back(
                QtStrings::toUtf8(runs.index(row, column).data(Qt::DisplayRole).toString()));
        }
        if (cells != pin.rows[static_cast<std::size_t>(row)])
        {
            differences.push_back(std::format("{}: run row {}: {}", where, row, joined(cells)));
        }
    }
}

/// The markers OpenRocket draws on @p model's chart: the 5 % to 95 % interval on a histogram, then
/// the nominal value when there is one, then the mean; the interval's opacity is QtRocket's.
[[nodiscard]] std::vector<MonteCarloMarkerPin> markersOf(const MonteCarloMetricPlotModel& model,
                                                         bool                             interval)
{
    std::vector<MonteCarloMarkerPin> markers;
    if (interval)
    {
        markers.push_back(MonteCarloMarkerPin{.kind  = "interval",
                                              .start = model.p5(),
                                              .end   = model.p95(),
                                              .alpha = static_cast<double>(static_cast<float>(
                                                  MonteCarloMetricPlot::kIntervalOpacity))});
    }
    if (model.nominalMarker().has_value())
    {
        markers.push_back(MonteCarloMarkerPin{.kind = "value", .value = *model.nominalMarker()});
    }
    markers.push_back(MonteCarloMarkerPin{.kind = "value", .value = model.mean()});
    return markers;
}

/// Whether the markers @p actual are @p expected (exactly: the same quantiles of the same values,
/// and the opacity as the float Java's IntervalMarker holds).
[[nodiscard]] bool sameMarkers(const std::vector<MonteCarloMarkerPin>& actual,
                               const std::vector<MonteCarloMarkerPin>& expected)
{
    if (actual.size() != expected.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (actual[i].kind != expected[i].kind || actual[i].start != expected[i].start ||
            actual[i].end != expected[i].end || actual[i].alpha != expected[i].alpha ||
            actual[i].value != expected[i].value)
        {
            return false;
        }
    }
    return true;
}

/// The legend's names of @p model.
[[nodiscard]] std::vector<std::string> legendOf(const MonteCarloMetricPlotModel& model)
{
    std::vector<std::string> names;
    for (const MonteCarloMetricPlotModel::LegendEntry& entry : model.legend())
    {
        names.push_back(entry.name);
    }
    return names;
}

/// What differs between the histogram @p model shows and @p pin.
void addHistogramDifferences(const MonteCarloMetricPlotModel&              model,
                             const QtRocket::Test::MonteCarloHistogramPin& pin,
                             const std::string& where, std::vector<std::string>& differences)
{
    if (model.title(PlotType::HISTOGRAM) != pin.title ||
        pin.subtitles != std::vector{model.subtitle()} || model.valueAxisLabel() != pin.xLabel ||
        model.countAxisLabel() != pin.yLabel || legendOf(model) != pin.legend)
    {
        differences.push_back(where +
                              ": the histogram's texts: " + model.title(PlotType::HISTOGRAM));
    }
    bool sameBins =
        model.histogram().has_value() && model.histogram()->bins().size() == pin.bins.size();
    for (std::size_t i = 0; sameBins && i < pin.bins.size(); ++i)
    {
        const HistogramBins::Bin& bin = model.histogram()->bins()[i];
        sameBins = bin.start == pin.bins[i].start && bin.end == pin.bins[i].end &&
                   static_cast<double>(bin.count) == pin.bins[i].count;
    }
    if (!sameBins)
    {
        differences.push_back(where + ": the histogram's bins");
    }
    if (!sameMarkers(markersOf(model, true), pin.markers))
    {
        differences.push_back(where + ": the histogram's markers");
    }
}

/// What differs between the box plot @p model shows and @p pin.
void addBoxDifferences(const MonteCarloMetricPlotModel&        model,
                       const QtRocket::Test::MonteCarloBoxPin& pin, const std::string& where,
                       std::vector<std::string>& differences)
{
    if (model.title(PlotType::BOX_PLOT) != pin.title ||
        pin.subtitles != std::vector{model.subtitle()} ||
        model.valueAxisLabel() != pin.valueLabel || !pin.categoryLabel.empty() ||
        model.branchName() != pin.category || model.metricLabel() != pin.series ||
        legendOf(model) != pin.legend)
    {
        differences.push_back(where + ": the box plot's texts: " + model.title(PlotType::BOX_PLOT));
    }
    if (!model.box().has_value() || model.box()->getMean() != pin.mean ||
        model.box()->getMedian() != pin.median || model.box()->getQ1() != pin.q1 ||
        model.box()->getQ3() != pin.q3 || model.box()->getMinRegularValue() != pin.minRegular ||
        model.box()->getMaxRegularValue() != pin.maxRegular)
    {
        differences.push_back(where + ": the box");
    }
    if (!sameMarkers(markersOf(model, false), pin.markers))
    {
        differences.push_back(where + ": the box plot's markers");
    }
}

/// The texts OpenRocket's histogram @p pin draws.
[[nodiscard]] DrawnChartTexts histogramTexts(const QtRocket::Test::MonteCarloHistogramPin& pin)
{
    return DrawnChartTexts{.title    = pin.title,
                           .subtitle = onlySubtitle(pin.subtitles),
                           .xLabel   = pin.xLabel,
                           .yLabel   = pin.yLabel,
                           .legend   = pin.legend};
}

/// The texts OpenRocket's box plot @p pin draws (horizontal: the value axis is x, the category
/// axis y).
[[nodiscard]] DrawnChartTexts boxTexts(const QtRocket::Test::MonteCarloBoxPin& pin)
{
    return DrawnChartTexts{.title    = pin.title,
                           .subtitle = onlySubtitle(pin.subtitles),
                           .xLabel   = pin.valueLabel,
                           .yLabel   = pin.categoryLabel,
                           .legend   = pin.legend};
}

/// The chart @p panel shows, or null with a difference.
[[nodiscard]] const MonteCarloMetricPlotModel* shownChart(const MonteCarloMetricsPanel& panel,
                                                          PlotType type, const std::string& where,
                                                          std::vector<std::string>& differences)
{
    const std::optional<MonteCarloMetricPlotModel>& model = panel.plot().model();
    if (!model.has_value() || panel.plot().plotType() != type)
    {
        differences.push_back(where + ": no such chart shown");
        return nullptr;
    }
    return &*model;
}

/// What differs between the shown branch @p pin of @p panel (selected) and the pins; every row is
/// selected in turn, its histogram and box plot shown, then the first row and the histogram again.
void addBranchDifferences(const MonteCarloMetricsPanel&     panel,
                          const LandingDispersionBranchPin& pin,
                          std::vector<std::string>&         differences)
{
    const std::string where = "branch " + pin.name;
    if (QtStrings::toUtf8(panel.branchCombo().currentText()) != pin.name)
    {
        differences.push_back(where + ": not selected");
    }
    const MonteCarloMetricTableModel& table = panel.tableModel();
    std::vector<std::string>          tips;
    for (int column = 0; column < table.columnCount(); ++column)
    {
        tips.push_back(QtStrings::toUtf8(MonteCarloMetricTableModel::columnToolTip(column)));
    }
    if (headersOf(table) != pin.columns || tips != pin.columnTips)
    {
        differences.push_back(where + ": the metrics table's columns: " + joined(headersOf(table)));
    }
    if (std::cmp_not_equal(table.rowCount(), pin.rows.size()))
    {
        differences.push_back(std::format("{}: {} metrics", where, table.rowCount()));
        return;
    }
    for (int row = 0; row < table.rowCount(); ++row)
    {
        std::vector<std::string> cells;
        for (int column = 0; column < table.columnCount(); ++column)
        {
            cells.push_back(
                QtStrings::toUtf8(table.index(row, column).data(Qt::DisplayRole).toString()));
        }
        const auto        at    = static_cast<std::size_t>(row);
        const std::string label = std::format("{}, row {}", where, row);
        if (cells != pin.rows[at])
        {
            differences.push_back(label + ": " + joined(cells));
        }
        panel.metricTable().selectRow(row);
        panel.plotTypeCombo().setCurrentIndex(static_cast<int>(PlotType::HISTOGRAM));
        if (const MonteCarloMetricPlotModel* const model =
                shownChart(panel, PlotType::HISTOGRAM, label, differences))
        {
            addHistogramDifferences(*model, pin.charts[at].histogram, label, differences);
        }
        addDrawnTextDifferences(panel.plot().plotWidget(), histogramTexts(pin.charts[at].histogram),
                                label + "'s histogram", differences);
        panel.plotTypeCombo().setCurrentIndex(static_cast<int>(PlotType::BOX_PLOT));
        if (const MonteCarloMetricPlotModel* const model =
                shownChart(panel, PlotType::BOX_PLOT, label, differences))
        {
            addBoxDifferences(*model, pin.charts[at].box, label, differences);
        }
        addDrawnTextDifferences(panel.plot().plotWidget(), boxTexts(pin.charts[at].box),
                                label + "'s box plot", differences);
    }
    panel.plotTypeCombo().setCurrentIndex(static_cast<int>(PlotType::HISTOGRAM));
    if (table.rowCount() > 0)
    {
        panel.metricTable().selectRow(0);
    }
}

/// @p differences as an AssertionResult.
[[nodiscard]] testing::AssertionResult noDifferences(const std::vector<std::string>& differences)
{
    if (differences.empty())
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    for (const std::string& difference : differences)
    {
        failure << "\n  " << difference;
    }
    return failure;
}

/// The walk @p actual against OpenRocket's @p expected, line by line, into @p differences.
void addWalkDifferences(const std::vector<std::string>& actual,
                        const std::vector<std::string>& expected,
                        std::vector<std::string>&       differences)
{
    const std::size_t count = std::max(actual.size(), expected.size());
    for (std::size_t i = 0; i < count; ++i)
    {
        const std::string shown = i < actual.size() ? actual[i] : "(none)";
        const std::string pin   = i < expected.size() ? expected[i] : "(none)";
        if (shown != pin)
        {
            differences.push_back(
                std::format("walk line {}: '{}', OpenRocket's '{}'", i, shown, pin));
        }
    }
}

}  // namespace

std::vector<std::string> monteCarloDialogWalk(const QWidget& root)
{
    std::vector<std::string> lines;
    if (const QLayout* const layout = root.layout(); layout != nullptr)
    {
        walkLayout(*layout, std::string(), lines);
    }
    return lines;
}

std::vector<std::string> monteCarloPinWalk(const std::vector<SwingEntryPin>& walk,
                                           std::optional<std::size_t>        randomSeedEntry)
{
    std::vector<std::string> lines;
    lines.reserve(walk.size());
    for (std::size_t i = 0; i < walk.size(); ++i)
    {
        const SwingEntryPin& entry = walk[i];
        std::string          indent;
        for (std::optional<std::size_t> parent = entry.parent; parent.has_value();
             parent                            = walk[*parent].parent)
        {
            indent += "  ";
        }
        lines.push_back(indent + pinLine(entry, randomSeedEntry == i) + pinState(entry));
    }
    return lines;
}

testing::AssertionResult landingDispersionSetupMatchesPins(
    const LandingDispersionDialog& dialog, const QtRocket::Test::LandingDispersionSetupPin& setup,
    const QtRocket::Test::LandingDispersionDesignPin& design)
{
    std::vector<std::string> differences;
    if (QtStrings::toUtf8(dialog.windowTitle()) != design.title)
    {
        differences.push_back("the title is " + QtStrings::toUtf8(dialog.windowTitle()));
    }
    if (dialog.windowModality() != Qt::ApplicationModal || design.modality != "APPLICATION_MODAL")
    {
        differences.emplace_back("not modal to the application");
    }
    addWalkDifferences(monteCarloDialogWalk(dialog),
                       monteCarloPinWalk(setup.walk, setup.randomSeedEntry), differences);
    if (std::cmp_not_equal(dialog.parameterModel().rowCount(), setup.rows.size()))
    {
        differences.push_back(std::format("{} rows", dialog.parameterModel().rowCount()));
        return noDifferences(differences);
    }
    for (int row = 0; row < dialog.parameterModel().rowCount(); ++row)
    {
        const LandingDispersionParameterRowPin& pin = setup.rows[static_cast<std::size_t>(row)];
        addParameterRowDifferences(dialog, row, pin, differences);
        addDistributionDifferences(dialog, row, pin, differences);
    }
    dialog.parameterTable().selectRow(0);
    return noDifferences(differences);
}

testing::AssertionResult landingDispersionResultsMatchPins(
    const LandingDispersionResultsDialog&              dialog,
    const QtRocket::Test::LandingDispersionResultsPin& pin)
{
    std::vector<std::string> differences;
    if (QtStrings::toUtf8(dialog.windowTitle()) != pin.title)
    {
        differences.push_back("the title is " + QtStrings::toUtf8(dialog.windowTitle()));
    }
    if (dialog.windowModality() != Qt::ApplicationModal || pin.modality != "APPLICATION_MODAL")
    {
        differences.emplace_back("not modal to the application");
    }
    addWalkDifferences(monteCarloDialogWalk(dialog), monteCarloPinWalk(pin.walk), differences);
    if (std::cmp_not_equal(dialog.bodyCombo().count(), pin.bodies.size()))
    {
        differences.push_back(std::format("{} bodies", dialog.bodyCombo().count()));
    }
    else
    {
        for (const LandingDispersionBodyPin& body : pin.bodies)
        {
            dialog.bodyCombo().setCurrentIndex(body.index);
            addBodyDifferences(dialog, body, differences);
        }
        dialog.bodyCombo().setCurrentIndex(0);
    }
    const MonteCarloMetricsPanel& panel = dialog.metricsPanel();
    if (std::cmp_not_equal(panel.branchCombo().count(), pin.branches.size()))
    {
        differences.push_back(std::format("{} branches", panel.branchCombo().count()));
    }
    else
    {
        for (const LandingDispersionBranchPin& branch : pin.branches)
        {
            panel.branchCombo().setCurrentIndex(branch.index);
            addBranchDifferences(panel, branch, differences);
        }
        panel.branchCombo().setCurrentIndex(0);
    }
    return noDifferences(differences);
}

}  // namespace QtRocket::Gui::Test
