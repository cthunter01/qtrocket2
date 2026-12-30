#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QFont>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLatin1Char>
#include <QObject>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSplitter>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextOption>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include "QtRocket/file/LandingDispersionCsvExport.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableSorter.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricsPanel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/plot/LandingDispersionPlot.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/plot/PlotExport.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The longest underline of the body's name in the summary.
constexpr qsizetype kUnderlineLength = 44;

/// Java's format(): new DecimalFormat("0.##").format(value).
[[nodiscard]] QString formatted(double value)
{
    static const DecimalFormat kFormat("0.##");
    return QtStrings::fromUtf8(kFormat.format(value));
}

/// An icon button of the chart's controls (createChartButton()): its tool tip, no focus.
[[nodiscard]] QPushButton* chartButton(QWidget* parent, Icons::Id icon, const QString& name,
                                       const QString& toolTip)
{
    auto* button = makeChild<QPushButton>(parent);
    button->setObjectName(name);
    button->setIcon(Icons::icon(icon));
    button->setToolTip(toolTip);
    button->setFocusPolicy(Qt::NoFocus);
    button->setAutoDefault(false);
    return button;
}

/// The summary's lines, built as updateSummary() appends them.
class SummaryText
{
    Q_DECLARE_TR_FUNCTIONS(LandingDispersionResultsDialog)

public:
    explicit SummaryText(const Unit& unit)
      : m_unit(&unit), m_unitSymbol(QtStrings::fromUtf8(unit.getUnit()))
    {
    }

    /// The summary of @p model's body (which it must have) in @p result.
    [[nodiscard]] QString of(const LandingDispersionPlotModel& model,
                             const MonteCarloResult&           result)
    {
        const std::optional<LandingBody>&          body       = model.body();
        const std::optional<DispersionStatistics>& statistics = model.statistics();
        if (!body.has_value())
        {
            bug("SummaryText: no body");
        }
        const QString name = QtStrings::fromUtf8(body->branchName());
        m_text += name + QLatin1Char('\n');
        // repeat('-', Math.min(44, length)), at least one.
        const qsizetype underline =
            std::max<qsizetype>(1, std::min<qsizetype>(kUnderlineLength, name.length()));
        m_text += QString(underline, QLatin1Char('-')) + QStringLiteral("\n\n");
        //: LandingDispersionResultsDlg.summary.landings
        m_text += tr("Dispersed landings: %1 / %2")
                      .arg(statistics.has_value() ? statistics->getSampleCount() : 0)
                      .arg(result.getSettings().getRunCount()) +
                  QLatin1Char('\n');
        //: LandingDispersionResultsDlg.summary.failures
        m_text += tr("Missing or failed landings: %1").arg(result.getFailureCount(body->bodyId())) +
                  QStringLiteral("\n\n");

        if (const std::optional<LandingPoint>& nominal = model.nominalLanding();
            !nominal.has_value())
        {
            //: LandingDispersionResultsDlg.summary.noNominal
            m_text += tr("Nominal trajectory has no landing point.") + QStringLiteral("\n\n");
        }
        else
        {
            //: LandingDispersionResultsDlg.summary.nominal
            m_text += tr("Nominal landing") + QLatin1Char('\n');
            appendPosition(nominal->east(), nominal->north());
            m_text += QLatin1Char('\n');
        }

        if (!statistics.has_value())
        {
            m_text += LandingDispersionResultsDialog::noSuccessfulLandingsText();
            return m_text;
        }

        //: LandingDispersionResultsDlg.summary.mean
        m_text += tr("Mean dispersed landing") + QLatin1Char('\n');
        appendPosition(statistics->getMeanEast(), statistics->getMeanNorth());
        //: LandingDispersionResultsDlg.summary.bearing
        m_text += tr("Bearing: %1\u00b0 clockwise from north")
                      .arg(formatted(MathUtil::javaToDegrees(statistics->getMeanBearing()))) +
                  QStringLiteral("\n\n");
        //: LandingDispersionResultsDlg.summary.r50
        m_text += tr("Empirical R50 about mean: %1 %2")
                      .arg(distance(statistics->getContainmentRadius(0.50)), m_unitSymbol) +
                  QLatin1Char('\n');
        //: LandingDispersionResultsDlg.summary.r90
        m_text += tr("Empirical R90 about mean: %1 %2")
                      .arg(distance(statistics->getContainmentRadius(0.90)), m_unitSymbol) +
                  QLatin1Char('\n');
        //: LandingDispersionResultsDlg.summary.r95
        m_text += tr("Empirical R95 about mean: %1 %2")
                      .arg(distance(statistics->getContainmentRadius(0.95)), m_unitSymbol) +
                  QStringLiteral("\n\n");
        //: LandingDispersionResultsDlg.summary.ellipses
        m_text += tr("Full covariance-ellipse axes") + QLatin1Char('\n');
        const QString bearing =
            formatted(MathUtil::javaToDegrees(statistics->getMajorAxisBearing()));
        for (int sigma = 1; sigma <= 3; ++sigma)
        {
            const DispersionStatistics::DispersionEllipse ellipse = statistics->getEllipse(sigma);
            //: LandingDispersionResultsDlg.summary.ellipse
            m_text += tr("%1\u03c3: %2 \u00d7 %3 %4, bearing %5\u00b0")
                          .arg(QString::number(sigma), distance(2 * ellipse.semiMajor),
                               distance(2 * ellipse.semiMinor), m_unitSymbol, bearing) +
                      QLatin1Char('\n');
        }
        //: LandingDispersionResultsDlg.summary.ellipseHelp
        m_text += QLatin1Char('\n') +
                  tr("For a bivariate normal cloud, 1\u03c3/2\u03c3/3\u03c3 ellipses contain "
                     "about 39.3%/86.5%/98.9%.\nFor non-Gaussian clouds they are descriptive; use "
                     "the empirical radii for containment.");
        return m_text;
    }

private:
    /// formatDistance(): @p value in the unit, "0.##".
    [[nodiscard]] QString distance(double value) const { return formatted(m_unit->toUnit(value)); }

    /// appendPosition(): the east and north of a landing and its range from the pad.
    void appendPosition(double east, double north)
    {
        //: LandingDispersionResultsDlg.summary.eastNorth
        m_text += tr("East %1 %3, north %2 %3").arg(distance(east), distance(north), m_unitSymbol) +
                  QLatin1Char('\n');
        //: LandingDispersionResultsDlg.summary.range
        m_text += tr("Range from pad: %1 %2").arg(distance(std::hypot(east, north)), m_unitSymbol) +
                  QLatin1Char('\n');
    }

    const Unit* m_unit;
    QString     m_unitSymbol;
    QString     m_text;
};

}  // namespace

LandingDispersionResultsDialog::LandingDispersionResultsDialog(
    const GuiServices& services, QString simulationName,
    std::shared_ptr<const MonteCarloResult> result, QWidget* parent)
  : QDialog(parent),
    m_services(&services),
    m_simulationName(std::move(simulationName)),
    m_result(std::move(result)),
    m_distanceUnit(&unitGroup(UnitGroupId::DISTANCE).getDefaultUnit())
{
    if (m_result == nullptr)
    {
        bug("LandingDispersionResultsDialog: no result");
    }
    m_bodies = m_result->getLandingBodies();
    setObjectName(QString::fromLatin1(kObjectName));
    setWindowTitle(title(m_simulationName));
    // ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    auto* outer = makeChild<QVBoxLayout>(this);
    outer->setContentsMargins(0, 0, 0, kButtonRowMargin);
    outer->setSpacing(kPanelGap);
    m_tabs = makeChild<QTabWidget>(this);
    m_tabs->setObjectName(QStringLiteral("resultTabs"));
    //: LandingDispersionResultsDlg.tab.landing
    m_tabs->addTab(makeLandingPanel(), tr("Landing dispersion"));
    m_metrics = makeChild<MonteCarloMetricsPanel>(this, m_simulationName, m_result);
    //: LandingDispersionResultsDlg.tab.metrics
    m_tabs->addTab(m_metrics, tr("Flight metrics"));
    outer->addWidget(m_tabs, 1);
    outer->addWidget(makeButtons());

    connect(m_bodyCombo, &QComboBox::currentIndexChanged, this,
            guarded([this] { updateSelectedBody(); }, QStringLiteral("Landing body")));
    updateSelectedBody();

    // setSize(900, 680), setMinimumSize(700, 520); Qt centres the dialog over its parent.
    setMinimumSize(kMinimumWidth, kMinimumHeight);
    resize(kWidth, kHeight);
}

LandingDispersionResultsDialog::~LandingDispersionResultsDialog() = default;

LandingDispersionResultsDialog& LandingDispersionResultsDialog::showResults(
    const GuiServices& services, QString simulationName,
    std::shared_ptr<const MonteCarloResult> result, QWidget& parent)
{
    auto* dialog = makeChild<LandingDispersionResultsDialog>(
        &parent, services, std::move(simulationName), std::move(result));
    // DISPOSE_ON_CLOSE: Close, Escape and the window's close button all finish the dialog.
    connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);
    dialog->show();
    return *dialog;
}

QString LandingDispersionResultsDialog::title(const QString& simulationName)
{
    //: LandingDispersionResultsDlg.title
    return tr("Monte Carlo results \u2014 %1").arg(simulationName);
}

QString LandingDispersionResultsDialog::summaryText(const LandingDispersionPlotModel& model,
                                                    const MonteCarloResult&           result,
                                                    const Unit&                       distanceUnit)
{
    if (!model.body().has_value())
    {
        //: LandingDispersionResultsDlg.msg.noLandings
        return tr(
            "No simulated body reached a recorded ground-hit event. Inspect the run-status "
            "table and input ranges.");
    }
    SummaryText summary(distanceUnit);
    return summary.of(model, result);
}

QString LandingDispersionResultsDialog::noSuccessfulLandingsText()
{
    //: LandingDispersionResultsDlg.msg.noSuccessfulLandings
    return tr("No dispersed run produced a landing for this body.");
}

const LandingBody* LandingDispersionResultsDialog::selectedBody() const
{
    const int index = m_bodyCombo->currentIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= m_bodies.size())
    {
        return nullptr;
    }
    return &m_bodies[static_cast<std::size_t>(index)];
}

bool LandingDispersionResultsDialog::exportPlot()
{
    // The metrics tab's chart while that tab is shown (exportMetrics), else the landing chart.
    const bool        exportMetrics = m_tabs->currentIndex() == kMetricsTab;
    const std::string plotName =
        exportMetrics ? m_metrics->exportName() : m_plot->model().exportName();
    //: LandingDispersionResultsDlg.exportPlot.title
    const UserPrompts::SaveFileRequest request = PlotExport::pngRequest(
        m_services->preferences(), tr("Export Monte Carlo plot"),
        QtStrings::fromUtf8(LandingDispersionPlotModel::safeFileName(plotName)) +
            QStringLiteral(".png"));
    //: LandingDispersionResultsDlg.export.error.title
    const QString errorTitle = tr("Export failed");
    //: LandingDispersionResultsDlg.exportPlot.error
    const QString errorText = tr("Could not write the Monte Carlo plot: %1");
    if (exportMetrics)
    {
        return m_metrics->plot().exportImage(*m_services, request, errorTitle, errorText);
    }
    return m_plot->exportImage(*m_services, request, errorTitle, errorText);
}

bool LandingDispersionResultsDialog::exportCsv()
{
    UserPrompts&       prompts     = m_services->prompts();
    const Preferences& preferences = m_services->preferences();

    // A SaveFileChooser with the CSV filter alone, in the default directory.
    UserPrompts::SaveFileRequest request;
    //: LandingDispersionResultsDlg.export.title
    request.title       = tr("Export Monte Carlo runs");
    request.nameFilters = QStringList{FileNames::csvFilter()};
    if (const std::optional<std::filesystem::path> directory = preferences.getDefaultDirectory())
    {
        request.directory = *directory;
    }
    request.fileName           = QtStrings::fromUtf8(LandingDispersionPlotModel::safeFileName(
                                     QtStrings::toUtf8(m_simulationName))) +
                                 QStringLiteral("-monte-carlo.csv");
    request.refuseIllegalNames = true;

    // A question runs an event loop, in which the dialog may go.
    const QPointer<LandingDispersionResultsDialog>   alive(this);
    const std::optional<UserPrompts::SaveFileAnswer> answer = prompts.askSaveFile(this, request);
    if (alive.isNull() || !answer.has_value())
    {
        return false;
    }
    const std::filesystem::path file =
        FileNames::forceExtension(answer->file, QStringLiteral("csv"));
    // FileHelper.confirmWrite().
    std::error_code error;
    if (std::filesystem::exists(file, error))
    {
        const bool overwrite = prompts.askOverwrite(this, QtStrings::fromPath(file.filename()));
        if (alive.isNull() || !overwrite)
        {
            return false;
        }
    }

    if (const Result<void> written = LandingDispersionCsvExport::write(file, *m_result);
        !written.has_value())
    {
        prompts.showMessage(this,
                            {.severity = UserPrompts::Severity::ERROR,
                             //: LandingDispersionResultsDlg.export.error.title
                             .title = tr("Export failed"),
                             //: LandingDispersionResultsDlg.export.error
                             .lines = {tr("Could not write the Monte Carlo CSV: %1")
                                           .arg(QtStrings::fromUtf8(written.error().message))}});
        return false;
    }
    return true;
}

QWidget* LandingDispersionResultsDialog::makeLandingPanel()
{
    auto* panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("landingPanel"));
    auto* layout = makeChild<QVBoxLayout>(panel);
    layout->setContentsMargins(kPanelGap, kPanelGap, kPanelGap, kPanelGap);
    layout->setSpacing(kPanelGap);
    layout->addWidget(makeHeader(panel));

    auto* split = makeChild<QSplitter>(panel, Qt::Horizontal);
    split->setObjectName(QStringLiteral("splitPane"));
    split->setChildrenCollapsible(false);
    // setContinuousLayout(true).
    split->setOpaqueResize(true);
    split->addWidget(makeChartContainer(split));
    split->addWidget(makeSummaryPanel(split));
    // setResizeWeight(0.7).
    split->setStretchFactor(0, kChartShare);
    split->setStretchFactor(1, kSummaryShare);
    layout->addWidget(split, 1);
    layout->addWidget(makeRunPanel(panel));
    return panel;
}

QWidget* LandingDispersionResultsDialog::makeHeader(QWidget* parent)
{
    auto* header = makeChild<QWidget>(parent);
    header->setObjectName(QStringLiteral("header"));
    auto* row = makeChild<QHBoxLayout>(header);
    row->setContentsMargins(0, 0, 0, 0);
    //: LandingDispersionResultsDlg.lbl.body
    auto* label = makeChild<QLabel>(header, tr("Landing body:"));
    label->setObjectName(QStringLiteral("bodyLabel"));
    row->addWidget(label);

    m_bodyCombo = makeChild<QComboBox>(header);
    m_bodyCombo->setObjectName(QStringLiteral("bodyCombo"));
    for (const LandingBody& body : m_bodies)
    {
        // LandingBody.toString(): the branch's name.
        m_bodyCombo->addItem(QtStrings::fromUtf8(body.toString()));
    }
    m_bodyCombo->setEnabled(m_bodyCombo->count() > 0);
    m_bodyCombo->setMinimumWidth(kBodyComboMinimumWidth);
    label->setBuddy(m_bodyCombo);
    row->addWidget(m_bodyCombo, 1);

    //: LandingDispersionResultsDlg.lbl.seed
    m_seed = makeChild<QLabel>(header, tr("Seed: %1").arg(m_result->getSettings().getSeed()));
    m_seed->setObjectName(QStringLiteral("seedLabel"));
    row->addWidget(m_seed);
    return header;
}

QWidget* LandingDispersionResultsDialog::makeChartContainer(QWidget* parent)
{
    auto* container = makeChild<QWidget>(parent);
    container->setObjectName(QStringLiteral("chartContainer"));
    container->setMinimumSize(kChartMinimumWidth, kChartMinimumHeight);
    auto* layout = makeChild<QVBoxLayout>(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(kChartGap);
    m_plot = makeChild<LandingDispersionPlot>(container, modelOf(nullptr));
    layout->addWidget(m_plot, 1);

    // createChartControls(): the help, then the three buttons without gaps.
    auto* controls = makeChild<QWidget>(container);
    controls->setObjectName(QStringLiteral("chartControls"));
    auto* row = makeChild<QHBoxLayout>(controls);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    //: LandingDispersionResultsDlg.chart.controls
    auto* help =
        makeChild<QLabel>(controls, tr("Drag to pan; use the mouse wheel or buttons to zoom."));
    help->setObjectName(QStringLiteral("chartHelp"));
    row->addWidget(help, 1);
    //: LandingDispersionResultsDlg.chart.zoomIn
    m_zoomIn = chartButton(controls, Icons::Id::ZOOM_IN, QStringLiteral("zoomIn"), tr("Zoom in"));
    //: LandingDispersionResultsDlg.chart.fit
    m_fit =
        chartButton(controls, Icons::Id::ZOOM_RESET, QStringLiteral("fit"), tr("Fit all landings"));
    //: LandingDispersionResultsDlg.chart.zoomOut
    m_zoomOut =
        chartButton(controls, Icons::Id::ZOOM_OUT, QStringLiteral("zoomOut"), tr("Zoom out"));
    connect(m_zoomIn, &QPushButton::clicked, this,
            guarded([this] { m_plot->zoomIn(); }, QStringLiteral("Zoom in")));
    connect(m_fit, &QPushButton::clicked, this,
            guarded([this] { m_plot->fitAllLandings(); }, QStringLiteral("Fit all landings")));
    connect(m_zoomOut, &QPushButton::clicked, this,
            guarded([this] { m_plot->zoomOut(); }, QStringLiteral("Zoom out")));
    row->addWidget(m_zoomIn);
    row->addWidget(m_fit);
    row->addWidget(m_zoomOut);
    layout->addWidget(controls);
    return container;
}

QWidget* LandingDispersionResultsDialog::makeSummaryPanel(QWidget* parent)
{
    //: LandingDispersionResultsDlg.border.summary
    auto* panel = makeChild<QGroupBox>(parent, tr("Dispersion summary"));
    panel->setObjectName(QStringLiteral("summaryPanel"));
    panel->setMinimumSize(kSummaryMinimumWidth, kSummaryMinimumHeight);
    auto* layout = makeChild<QVBoxLayout>(panel);

    // createSummaryArea(): read-only, wrapped at words, in a fixed-width font of the dialog's
    // size, an empty border of 6.
    m_summary = makeChild<QPlainTextEdit>(panel);
    m_summary->setObjectName(QStringLiteral("summaryArea"));
    m_summary->setReadOnly(true);
    m_summary->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_summary->setWordWrapMode(QTextOption::WordWrap);
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (const QFont dialogFont = this->font(); dialogFont.pointSizeF() > 0)
    {
        font.setPointSizeF(dialogFont.pointSizeF());
    }
    m_summary->setFont(font);
    m_summary->document()->setDocumentMargin(kSummaryMargin);
    layout->addWidget(m_summary);
    return panel;
}

QWidget* LandingDispersionResultsDialog::makeRunPanel(QWidget* parent)
{
    //: LandingDispersionResultsDlg.border.runs
    auto* panel = makeChild<QGroupBox>(parent, tr("Trajectory outcomes"));
    panel->setObjectName(QStringLiteral("runScrollPane"));
    panel->setMinimumHeight(kRunsMinimumHeight);
    auto* layout = makeChild<QVBoxLayout>(panel);

    m_runModel  = makeChild<LandingDispersionRunTableModel>(this, m_result, *m_distanceUnit);
    m_runSorter = makeChild<LandingDispersionRunTableSorter>(this, *m_runModel);
    // A JTable's keys (MonteCarloTableView).
    m_runTable = makeChild<MonteCarloTableView>(
        panel, m_runSorter, HeaderToolTipTable::ToolTipProvider([](int column) {
            return LandingDispersionRunTableModel::columnToolTip(column);
        }));
    m_runTable->setObjectName(QStringLiteral("runTable"));
    m_runSorter->connectHeader(*m_runTable->horizontalHeader());
    m_runTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_runTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_runTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_runTable->verticalHeader()->setVisible(false);
    m_runTable->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(m_runTable);
    return panel;
}

QWidget* LandingDispersionResultsDialog::makeButtons()
{
    auto* buttons = makeChild<QWidget>(this);
    buttons->setObjectName(QStringLiteral("buttons"));
    auto* row = makeChild<QHBoxLayout>(buttons);
    row->setContentsMargins(kButtonRowMargin, 0, kButtonRowMargin, 0);

    //: LandingDispersionResultsDlg.lbl.runtime
    m_runtime = makeChild<QLabel>(
        buttons, tr("Analysis runtime: %1 s")
                     .arg(QtStrings::fromUtf8(Strings::formatFixed(
                         static_cast<double>(m_result->getElapsedMillis()) / 1000.0, 1))));
    m_runtime->setObjectName(QStringLiteral("runtimeLabel"));
    //: LandingDispersionResultsDlg.lbl.runtime.ttip
    m_runtime->setToolTip(tr("Wall-clock time for the nominal trajectory and all %1 dispersed "
                             "trajectories")
                              .arg(m_result->getSettings().getRunCount()));
    row->addWidget(m_runtime, 1);

    //: LandingDispersionResultsDlg.but.exportPlot
    m_exportPlot = makeChild<QPushButton>(buttons, tr("Export plot\u2026"));
    m_exportPlot->setObjectName(QStringLiteral("exportPlotButton"));
    m_exportPlot->setAutoDefault(false);
    connect(m_exportPlot, &QPushButton::clicked, this,
            guarded([this] { static_cast<void>(exportPlot()); }, QStringLiteral("Export plot")));
    row->addWidget(m_exportPlot);

    //: LandingDispersionResultsDlg.but.export
    m_exportRuns = makeChild<QPushButton>(buttons, tr("Export all runs as CSV\u2026"));
    m_exportRuns->setObjectName(QStringLiteral("exportRunsButton"));
    //: LandingDispersionResultsDlg.but.export.ttip
    m_exportRuns->setToolTip(
        tr("Export the nominal and dispersed runs, sampled inputs, flight "
           "metrics, branch details, failures, and seeds to a CSV file."));
    m_exportRuns->setAutoDefault(false);
    connect(m_exportRuns, &QPushButton::clicked, this,
            guarded([this] { static_cast<void>(exportCsv()); },
                    QStringLiteral("Export all runs as CSV")));
    row->addWidget(m_exportRuns);

    //: dlg.but.close
    m_close = makeChild<QPushButton>(buttons, tr("Close"));
    m_close->setObjectName(QStringLiteral("closeButton"));
    m_close->setDefault(true);
    connect(m_close, &QPushButton::clicked, this, &QDialog::reject);
    row->addWidget(m_close);
    return buttons;
}

LandingDispersionPlotModel LandingDispersionResultsDialog::modelOf(const LandingBody* body) const
{
    return {
        LandingDispersionPlotModel::inputOf(*m_result, body, QtStrings::toUtf8(m_simulationName)),
        *m_distanceUnit, LandingDispersionPlot::texts()};
}

void LandingDispersionResultsDialog::updateSelectedBody()
{
    const LandingBody* const body = selectedBody();
    m_runModel->setBody(body == nullptr ? std::nullopt : std::optional(*body));
    m_plot->setModel(modelOf(body));
    m_summary->setPlainText(summaryText(m_plot->model(), *m_result, *m_distanceUnit));
    // setCaretPosition(0).
    m_summary->moveCursor(QTextCursor::Start);
}

}  // namespace QtRocket::Gui
