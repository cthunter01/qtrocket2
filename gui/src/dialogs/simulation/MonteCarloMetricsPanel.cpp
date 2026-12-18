#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricsPanel.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <QAbstractItemView>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QModelIndex>
#include <QModelIndexList>
#include <QObject>
#include <QSplitter>
#include <QString>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

MonteCarloMetricsPanel::MonteCarloMetricsPanel(QString simulationName,
                                               std::shared_ptr<const MonteCarloResult> result,
                                               QWidget*                                parent)
  : QWidget(parent), m_simulationName(std::move(simulationName)), m_result(std::move(result))
{
    if (m_result == nullptr)
    {
        bug("MonteCarloMetricsPanel: no result");
    }
    m_branches = m_result->getFlightBranches();
    setObjectName(QStringLiteral("metricsPanel"));

    // BorderLayout(0, 8) with an empty border of 8: the header, then the split.
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(kPanelGap, kPanelGap, kPanelGap, kPanelGap);
    layout->setSpacing(kPanelGap);
    layout->addWidget(makeHeader());

    auto* split = makeChild<QSplitter>(this, Qt::Vertical);
    split->setObjectName(QStringLiteral("splitPane"));
    split->setChildrenCollapsible(false);
    // setContinuousLayout(true).
    split->setOpaqueResize(true);
    split->addWidget(makeTablePanel(split));
    m_plot = makeChild<MonteCarloMetricPlot>(split);
    // chartPanel.setMinimumSize(340, 260).
    m_plot->setMinimumSize(MonteCarloMetricPlot::kMinimumWidth,
                           MonteCarloMetricPlot::kMinimumHeight);
    split->addWidget(m_plot);
    // setResizeWeight(0.34).
    split->setStretchFactor(0, kTableShare);
    split->setStretchFactor(1, kChartShare);
    layout->addWidget(split, 1);

    connect(m_branchCombo, &QComboBox::currentIndexChanged, this,
            guarded([this] { updateBranch(); }, QStringLiteral("Metrics branch")));
    connect(m_plotTypeCombo, &QComboBox::currentIndexChanged, this,
            guarded([this] { updateChart(); }, QStringLiteral("Metrics plot type")));
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded(
                [this] {
                    if (!m_selectingFirstRow)
                    {
                        updateChart();
                    }
                },
                QStringLiteral("Metrics row")));
    updateBranch();
}

MonteCarloMetricsPanel::~MonteCarloMetricsPanel() = default;

QString MonteCarloMetricsPanel::plotTypeText(PlotType type)
{
    if (type == PlotType::BOX_PLOT)
    {
        //: LandingDispersionResultsDlg.metrics.plotType.boxPlot
        return tr("Box plot");
    }
    //: LandingDispersionResultsDlg.metrics.plotType.histogram
    return tr("Histogram");
}

const MonteCarloFlightBranch* MonteCarloMetricsPanel::selectedBranch() const
{
    const int index = m_branchCombo->currentIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= m_branches.size())
    {
        return nullptr;
    }
    return &m_branches[static_cast<std::size_t>(index)];
}

MonteCarloMetricsPanel::PlotType MonteCarloMetricsPanel::plotType() const
{
    return m_plotTypeCombo->currentIndex() == 1 ? PlotType::BOX_PLOT : PlotType::HISTOGRAM;
}

int MonteCarloMetricsPanel::selectedRow() const
{
    // JTable.getSelectedRow(): the first selected row, -1 for none.
    int                   first = -1;
    const QModelIndexList rows  = m_table->selectionModel()->selectedRows();
    for (const QModelIndex& index : rows)
    {
        if (first < 0 || index.row() < first)
        {
            first = index.row();
        }
    }
    return first;
}

std::string MonteCarloMetricsPanel::exportName() const
{
    const MonteCarloFlightBranch* const    branch = selectedBranch();
    const MonteCarloMetricPlotModel* const row    = m_tableModel->row(selectedRow());
    return MonteCarloMetricPlotModel::exportName(
        QtStrings::toUtf8(m_simulationName), branch == nullptr ? nullptr : &branch->branchName(),
        row == nullptr ? std::nullopt : std::optional(row->metric()));
}

QWidget* MonteCarloMetricsPanel::makeHeader()
{
    // MigLayout "[][grow][][][]": the branch's label and combo box (which grows), the kind of
    // chart's label and combo box, the seed.
    auto* header = makeChild<QWidget>(this);
    header->setObjectName(QStringLiteral("header"));
    auto* row = makeChild<QHBoxLayout>(header);
    row->setContentsMargins(0, 0, 0, 0);

    //: LandingDispersionResultsDlg.metrics.branch
    auto* branchLabel = makeChild<QLabel>(header, tr("Flight branch:"));
    branchLabel->setObjectName(QStringLiteral("branchLabel"));
    row->addWidget(branchLabel);
    m_branchCombo = makeChild<QComboBox>(header);
    m_branchCombo->setObjectName(QStringLiteral("branchCombo"));
    for (const MonteCarloFlightBranch& branch : m_branches)
    {
        // MonteCarloFlightBranch.toString(): the branch's name.
        m_branchCombo->addItem(QtStrings::fromUtf8(branch.toString()));
    }
    m_branchCombo->setEnabled(m_branchCombo->count() > 0);
    m_branchCombo->setMinimumWidth(kBranchComboMinimumWidth);
    branchLabel->setBuddy(m_branchCombo);
    row->addWidget(m_branchCombo, 1);

    //: LandingDispersionResultsDlg.metrics.plotType
    auto* plotTypeLabel = makeChild<QLabel>(header, tr("Plot:"));
    plotTypeLabel->setObjectName(QStringLiteral("plotTypeLabel"));
    row->addWidget(plotTypeLabel);
    m_plotTypeCombo = makeChild<QComboBox>(header);
    m_plotTypeCombo->setObjectName(QStringLiteral("plotTypeCombo"));
    // MetricPlotType.values().
    m_plotTypeCombo->addItem(plotTypeText(PlotType::HISTOGRAM));
    m_plotTypeCombo->addItem(plotTypeText(PlotType::BOX_PLOT));
    plotTypeLabel->setBuddy(m_plotTypeCombo);
    row->addWidget(m_plotTypeCombo);

    //: LandingDispersionResultsDlg.lbl.seed
    m_seed = makeChild<QLabel>(header, tr("Seed: %1").arg(m_result->getSettings().getSeed()));
    m_seed->setObjectName(QStringLiteral("seedLabel"));
    row->addWidget(m_seed);
    return header;
}

QWidget* MonteCarloMetricsPanel::makeTablePanel(QWidget* parent)
{
    //: LandingDispersionResultsDlg.metrics.summary
    auto* panel = makeChild<QGroupBox>(parent, tr("Output summary"));
    panel->setObjectName(QStringLiteral("tableScrollPane"));
    // tableScrollPane.setMinimumSize(0, 150).
    panel->setMinimumHeight(kTableMinimumHeight);
    auto* layout = makeChild<QVBoxLayout>(panel);

    m_tableModel =
        makeChild<MonteCarloMetricTableModel>(this, m_result, QtStrings::toUtf8(m_simulationName));
    // A JTable's keys (MonteCarloTableView).
    m_table = makeChild<MonteCarloTableView<HeaderToolTipTable>>(
        panel, m_tableModel, HeaderToolTipTable::ToolTipProvider([](int column) {
            return MonteCarloMetricTableModel::columnToolTip(column);
        }));
    m_table->setObjectName(QStringLiteral("metricTable"));
    // SINGLE_SELECTION of whole rows, nothing editable, no sorting, no row header.
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(false);
    m_table->verticalHeader()->setVisible(false);
    // The preferred widths: the metric 175, the valid runs 75, the others a TableColumn's 75.
    QHeaderView& header = *m_table->horizontalHeader();
    header.setDefaultSectionSize(kColumnWidth);
    header.resizeSection(MonteCarloMetricTableModel::kMetricColumn, kMetricColumnWidth);
    header.setStretchLastSection(true);
    layout->addWidget(m_table);
    return panel;
}

void MonteCarloMetricsPanel::updateBranch()
{
    const MonteCarloFlightBranch* const branch = selectedBranch();
    m_tableModel->setBranch(branch == nullptr ? std::nullopt : std::optional(*branch));
    // The first row selected (setRowSelectionInterval(0, 0), whose selection event updates the
    // chart), else the chart of no row; the chart updated once either way.
    if (m_tableModel->rowCount() > 0)
    {
        m_selectingFirstRow = true;
        m_table->setRowSelection(0);
        m_selectingFirstRow = false;
    }
    updateChart();
}

void MonteCarloMetricsPanel::updateChart()
{
    // Java's updateChart(): the placeholder without a row or without statistics, else the chart
    // of the kind chosen.
    const MonteCarloMetricPlotModel* const row = m_tableModel->row(selectedRow());
    if (row == nullptr || !row->statistics().has_value())
    {
        m_plot->showPlaceholder();
        return;
    }
    m_plot->setChart(*row, plotType());
}

}  // namespace QtRocket::Gui
