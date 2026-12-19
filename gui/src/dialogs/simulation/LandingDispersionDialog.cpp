#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <stop_token>
#include <string>
#include <utility>

#include <QAbstractItemDelegate>
#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QFocusEvent>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QTextCursor>
#include <QTextOption>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionDelegate.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/dialogs/simulation/RandomSeedControls.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DoubleCellDelegate.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The gap between the introduction and the controls (MigLayout's "wrap para").
constexpr int kParagraphGap = 12;

/// A new master seed (Java's ThreadLocalRandom.current().nextInt(): any signed 32-bit value).
[[nodiscard]] std::int32_t newSeed()
{
    std::random_device                          device;
    std::uniform_int_distribution<std::int32_t> distribution(
        std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max());
    return distribution(device);
}

/// A button of the dialog's rows: no default button by its focus (Swing's root pane keeps one).
[[nodiscard]] QPushButton* plainButton(QWidget* parent, const QString& name, const QString& text)
{
    auto* button = makeChild<QPushButton>(parent, text);
    button->setObjectName(name);
    button->setAutoDefault(false);
    return button;
}

/// A label named @p name.
[[nodiscard]] QLabel* namedLabel(QWidget* parent, const QString& name, const QString& text)
{
    auto* label = makeChild<QLabel>(parent, text);
    label->setObjectName(name);
    return label;
}

/// The run count's spin box with the Enter of Java's JSpinner (its JFormattedTextField's
/// CommitAction, enabled only while the field's text is edited): while the text has been edited
/// since it was last committed or set, Return (the keypad's Enter too) without a modifier commits
/// it, or refuses a text the spin box cannot take (Java's invalidEdit(): the text stays, edited),
/// and goes no further, so that the first Enter after typing never presses the default button;
/// with the text committed, it goes on to the default button. Losing the focus for good (not to
/// another window or a popup: Java ignores a temporary focus loss) commits or reverts the text
/// (Qt's spin box, Java's COMMIT_OR_REVERT), which is then no longer edited.
class RunCountSpinBox final : public QSpinBox
{
public:
    explicit RunCountSpinBox(QWidget* parent) : QSpinBox(parent) { }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
            modifiers == Qt::NoModifier && lineEdit()->isModified())
        {
            if (hasAcceptableInput())
            {
                interpretText();
                lineEdit()->setModified(false);
            }
            event->accept();
            return;
        }
        QSpinBox::keyPressEvent(event);
    }

    void focusOutEvent(QFocusEvent* event) override
    {
        QSpinBox::focusOutEvent(event);
        if (event->reason() != Qt::ActiveWindowFocusReason &&
            event->reason() != Qt::PopupFocusReason)
        {
            lineEdit()->setModified(false);
        }
    }
};

/// Opens the results dialog of @p result over @p window, the pause ended when it closes (or at
/// once when it cannot open). A free function: in a lambda nested in a member function's lambda
/// that does not capture this, MSVC refuses QObject's connect(), even qualified, as QObject has a
/// non-static connect() too (C3493).
void openResults(const GuiServices& services, QWidget& window, const QString& name,
                 const LandingDispersionDialog::PauseBackgroundRuns& pause,
                 const std::shared_ptr<const MonteCarloResult>&      result)
{
    bool opened = false;
    Guard::run(
        [&] {
            // A pointer: GCC's -Wdangling-reference takes a reference to the result of a call
            // given temporaries for one that dangles.
            const LandingDispersionResultsDialog* const results =
                &LandingDispersionResultsDialog::showResults(services, name, result, window);
            if (pause)
            {
                QObject::connect(
                    results, &QDialog::finished, &window,
                    guarded([pause] { pause(false); }, QStringLiteral("Monte Carlo results")));
            }
            opened = true;
        },
        QStringLiteral("Monte Carlo results"));
    if (!opened && pause)
    {
        Guard::run([&pause] { pause(false); }, QStringLiteral("Monte Carlo results"));
    }
}

}  // namespace

/// One run of the analysis (Java's AnalysisWorker): the analysis, the jobs it has out by
/// trajectory index, and when it began.
struct LandingDispersionDialog::Session
{
    Session(MonteCarloAnalysis made, std::chrono::steady_clock::time_point begun)
      : analysis(std::move(made)), start(begun)
    {
    }

    MonteCarloAnalysis                       analysis;
    std::chrono::steady_clock::time_point    start;
    std::map<int, SimulationExecutor::JobId> jobs;
    /// The user's Cancel: the dialog closes once every job has come back.
    bool cancelling{false};
};

LandingDispersionDialog::LandingDispersionDialog(const GuiServices&              services,
                                                 std::shared_ptr<Simulation>     simulation,
                                                 LandingDispersionAnalysisCache& cache,
                                                 PauseBackgroundRuns pauseBackgroundRuns,
                                                 QWidget*            window)
  : QDialog(window),
    m_services(&services),
    m_simulation(std::move(simulation)),
    m_cache(&cache),
    m_pauseBackgroundRuns(std::move(pauseBackgroundRuns)),
    m_window(window)
{
    if (m_simulation == nullptr || window == nullptr)
    {
        bug("LandingDispersionDialog: no simulation or no window");
    }
    setObjectName(QString::fromLatin1(kObjectName));
    setWindowTitle(title(QtStrings::fromUtf8(m_simulation->getName())));
    // ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    const std::shared_ptr<const MonteCarloResult> cachedResult = m_cache->get(*m_simulation);
    const std::optional<MonteCarloSettings>       initialSettings =
        selectInitialSettings(m_simulation->getLandingDispersionSettings(), cachedResult.get());
    m_parameterModel = makeChild<LandingDispersionParameterModel>(this);

    auto* content = makeChild<QVBoxLayout>(this);
    content->setContentsMargins(kContentMargin, kContentMargin, kContentMargin, kContentMargin);
    content->setSpacing(kCardGap);
    m_cards = makeChild<QStackedWidget>(this);
    m_cards->setObjectName(QStringLiteral("cards"));
    m_cards->addWidget(makeSetupPanel());
    m_cards->addWidget(makeProgressPanel());
    m_buttonCards = makeChild<QStackedWidget>(this);
    m_buttonCards->setObjectName(QStringLiteral("buttonCards"));
    m_buttonCards->addWidget(makeSetupButtons());
    m_buttonCards->addWidget(makeProgressButtons());
    content->addWidget(m_cards, 1);
    content->addWidget(m_buttonCards);
    m_cards->setCurrentIndex(kSetupCard);
    m_buttonCards->setCurrentIndex(kSetupCard);

    if (initialSettings.has_value())
    {
        loadSettings(*initialSettings);
    }
    // createParameterTable(): the first row selected (setRowSelectionInterval(0, 0)), its help
    // shown.
    m_parameterTable->setRowSelection(0);
    updateParameterDescription();

    m_settingsAtLastSave = buildSettings(false);
    // installAnalysisSettingsListeners().
    connect(m_runCount, &QSpinBox::valueChanged, this,
            guarded([this] { updateCachedAnalysisButton(); }, QStringLiteral("Dispersed runs")));
    connect(m_seedField, &QLineEdit::textChanged, this,
            guarded([this] { updateCachedAnalysisButton(); }, QStringLiteral("Master seed")));
    connect(m_parameterModel, &QAbstractItemModel::dataChanged, this,
            guarded([this] { updateCachedAnalysisButton(); }, QStringLiteral("Input spreads")));
    updateCachedAnalysisButton();

    connect(this, &QDialog::finished, this,
            guarded([this] { dialogFinished(); }, QStringLiteral("Monte Carlo analysis")));

    // pack(), setSize(800, 590), setMinimumSize(620, 470); Qt centres the dialog over its parent.
    setMinimumSize(kMinimumWidth, kMinimumHeight);
    resize(kWidth, kHeight);

    // The last step: the window's estimate pauses while the dialog (and its results) are open.
    m_paused = true;
    if (m_pauseBackgroundRuns)
    {
        m_pauseBackgroundRuns(true);
    }
}

LandingDispersionDialog::~LandingDispersionDialog()
{
    // The jobs' callbacks capture this dialog: none may come after it (the window has abandoned
    // them already when the dialog goes with it). The cache is not touched here.
    if (m_session != nullptr)
    {
        abandonJobs(*m_session);
    }
}

LandingDispersionDialog& LandingDispersionDialog::showDialog(
    const GuiServices& services, std::shared_ptr<Simulation> simulation,
    LandingDispersionAnalysisCache& cache, PauseBackgroundRuns pauseBackgroundRuns, QWidget& window)
{
    auto* dialog = makeChild<LandingDispersionDialog>(&window, services, std::move(simulation),
                                                      cache, std::move(pauseBackgroundRuns));
    // DISPOSE_ON_CLOSE (dispose()): Close, Escape and the window's close button all finish it.
    connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);
    dialog->show();
    return *dialog;
}

QString LandingDispersionDialog::title(const QString& simulationName)
{
    //: LandingDispersionDlg.title
    return tr("Monte Carlo analysis \u2014 %1").arg(simulationName);
}

std::optional<MonteCarloSettings> LandingDispersionDialog::selectInitialSettings(
    const std::optional<MonteCarloSettings>& saved, const MonteCarloResult* cached)
{
    if (saved.has_value())
    {
        return saved;
    }
    if (cached != nullptr)
    {
        return cached->getSettings();
    }
    return std::nullopt;
}

void LandingDispersionDialog::persistSettings(Simulation&               simulation,
                                              const MonteCarloSettings& settings)
{
    if (!LandingDispersionAnalysisCache::settingsMatch(simulation.getLandingDispersionSettings(),
                                                       std::optional<MonteCarloSettings>(settings)))
    {
        simulation.setLandingDispersionSettings(settings);
    }
}

QString LandingDispersionDialog::distributionExplanation(MonteCarloDistribution distribution)
{
    switch (distribution)
    {
        case MonteCarloDistribution::NORMAL:
            //: LandingDispersionDlg.distribution.normal.help
            return tr("Normal spread is one standard deviation around the nominal value.");
        case MonteCarloDistribution::UNIFORM:
            //: LandingDispersionDlg.distribution.uniform.help
            return tr("Uniform spread is the maximum positive or negative deviation from nominal.");
        case MonteCarloDistribution::LOG_NORMAL:
            //: LandingDispersionDlg.distribution.lognormal.help
            return tr(
                "Log-normal spread is one standard deviation of the natural logarithm of the "
                "multiplier. The multiplier stays positive and its median is the nominal "
                "value, so the mean sits slightly above nominal. Available for relative "
                "parameters only.");
    }
    QTROCKET_UNREACHABLE();
}

std::size_t LandingDispersionDialog::jobsInFlight() const noexcept
{
    return m_session != nullptr ? m_session->analysis.jobsInFlight() : 0;
}

void LandingDispersionDialog::reject()
{
    Guard::run([this] { closeDialog(); }, QStringLiteral("Close"));
}

// ------------------------------------------------------------------------------ the parts

QWidget* LandingDispersionDialog::makeSetupPanel()
{
    auto* panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("setupPanel"));
    auto* layout = makeChild<QVBoxLayout>(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(kSetupGap);

    // The top: the introduction, then the controls a paragraph below.
    auto* top = makeChild<QWidget>(panel);
    top->setObjectName(QStringLiteral("top"));
    auto* topLayout = makeChild<QVBoxLayout>(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(kParagraphGap);
    // createIntroductionArea(): wrapped, follows the dialog's width.
    //: LandingDispersionDlg.lbl.introduction
    m_introduction = namedLabel(
        top, QStringLiteral("introduction"),
        tr("Run a nominal trajectory and a reproducible set of dispersed trajectories. Set each "
           "input\u2019s distribution and spread; zero keeps it fixed."));
    m_introduction->setWordWrap(true);
    m_introduction->setMinimumWidth(0);
    topLayout->addWidget(m_introduction);
    topLayout->addWidget(makeConfigurationControls(top));
    layout->addWidget(top);

    makeParameterTable(panel);
    layout->addWidget(m_parameterTable, 1);
    layout->addWidget(makeHelpPanel(panel));
    return panel;
}

QWidget* LandingDispersionDialog::makeConfigurationControls(QWidget* parent)
{
    auto* panel = makeChild<QWidget>(parent);
    panel->setObjectName(QStringLiteral("configurationControls"));
    auto* grid = makeChild<QGridLayout>(panel);
    grid->setContentsMargins(0, 0, 0, 0);

    // Dispersed runs.
    //: LandingDispersionDlg.lbl.runs
    m_runsLabel = namedLabel(panel, QStringLiteral("runsLabel"), tr("Dispersed runs:"));
    //: LandingDispersionDlg.lbl.runs.ttip
    const QString runsToolTip = tr(
        "<html><b>100\u2013500 runs:</b> Good for a quick, rough check of wind drift or stability "
        "spreads.<br><b>1,000\u20133,000 runs:</b> Ideal for standard rocketry analysis; output "
        "distributions and landing points become smooth and reliable.<br><b>5,000+ runs:</b> "
        "Useful for rare outlier trajectories, high-power waiver safety margins, or complex "
        "multi-variable winds.</html>");
    m_runsLabel->setToolTip(runsToolTip);
    m_runCount = makeChild<RunCountSpinBox>(panel);
    m_runCount->setObjectName(QStringLiteral("runCountSpinner"));
    m_runCount->setRange(MonteCarloSettings::kMinRunCount, MonteCarloSettings::kMaxRunCount);
    m_runCount->setSingleStep(kRunCountStep);
    m_runCount->setValue(MonteCarloSettings::kDefaultRunCount);
    // JSpinner.NumberEditor's DecimalFormat groups the thousands ("100,000").
    m_runCount->setGroupSeparatorShown(true);
    m_runCount->setFixedWidth(kRunCountWidth);
    m_runCount->setToolTip(runsToolTip);
    grid->addWidget(m_runsLabel, 0, 0);
    grid->addWidget(m_runCount, 0, 1, Qt::AlignLeft);

    // Master seed.
    //: LandingDispersionDlg.lbl.seed
    m_seedLabel = namedLabel(panel, QStringLiteral("seedLabel"), tr("Master seed:"));
    //: LandingDispersionDlg.lbl.seed.ttip
    const QString seedToolTip =
        tr("Signed 32-bit value used to reproduce the same uncertainty "
           "samples and simulation randomness");
    m_seedLabel->setToolTip(seedToolTip);
    auto* seedControls = makeChild<QWidget>(panel);
    seedControls->setObjectName(QStringLiteral("seedControls"));
    auto* seedRow = makeChild<QHBoxLayout>(seedControls);
    seedRow->setContentsMargins(0, 0, 0, 0);
    m_seedField = makeChild<QLineEdit>(seedControls, QString::number(newSeed()));
    m_seedField->setObjectName(QStringLiteral("seedField"));
    m_seedField->setFixedWidth(kSeedFieldWidth);
    m_seedField->setToolTip(seedToolTip);
    //: LandingDispersionDlg.but.newSeed
    m_newSeed = plainButton(seedControls, QStringLiteral("newSeedButton"), tr("New seed"));
    seedRow->addWidget(m_seedField);
    seedRow->addWidget(m_newSeed);
    seedRow->addStretch(1);
    grid->addWidget(m_seedLabel, 0, 2);
    grid->addWidget(seedControls, 0, 3);

    // Input spreads.
    //: LandingDispersionDlg.lbl.spreads
    m_spreadsLabel      = namedLabel(panel, QStringLiteral("spreadsLabel"), tr("Input spreads:"));
    auto* spreadActions = makeChild<QWidget>(panel);
    spreadActions->setObjectName(QStringLiteral("spreadActions"));
    auto* spreadRow = makeChild<QHBoxLayout>(spreadActions);
    spreadRow->setContentsMargins(0, 0, 0, 0);
    //: LandingDispersionDlg.but.defaultValues
    m_defaultValues =
        plainButton(spreadActions, QStringLiteral("defaultValuesButton"), tr("Reset to default"));
    //: LandingDispersionDlg.but.defaultValues.ttip
    m_defaultValues->setToolTip(
        tr("Restore practical starter spreads; replace them with "
           "characterized values when available"));
    //: LandingDispersionDlg.but.allFixed
    m_allFixed = plainButton(spreadActions, QStringLiteral("allFixedButton"), tr("All fixed"));
    //: LandingDispersionDlg.but.allFixed.ttip
    m_allFixed->setToolTip(
        tr("Set every spread to zero, leaving only the stochastic wind model "
           "to vary between runs"));
    spreadRow->addWidget(m_defaultValues);
    spreadRow->addWidget(m_allFixed);
    spreadRow->addStretch(1);
    grid->addWidget(m_spreadsLabel, 1, 0);
    grid->addWidget(spreadActions, 1, 1);
    grid->setColumnStretch(3, 1);

    connect(m_newSeed, &QPushButton::clicked, this,
            guarded([this] { m_seedField->setText(QString::number(newSeed())); },
                    QStringLiteral("New seed")));
    connect(m_defaultValues, &QPushButton::clicked, this,
            guarded([this] { m_parameterModel->setDefaultValues(); },
                    QStringLiteral("Reset to default")));
    connect(m_allFixed, &QPushButton::clicked, this,
            guarded([this] { m_parameterModel->setAllFixed(); }, QStringLiteral("All fixed")));
    return panel;
}

void LandingDispersionDialog::makeParameterTable(QWidget* parent)
{
    using Model = LandingDispersionParameterModel;
    // A plain JTable: its header without tool tips.
    m_parameterTable = makeChild<MonteCarloTableView>(parent, m_parameterModel,
                                                      HeaderToolTipTable::ToolTipProvider());
    m_parameterTable->setObjectName(QStringLiteral("parameterTable"));
    m_parameterTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_parameterTable->setSelectionMode(QAbstractItemView::SingleSelection);
    // A JTable has no row header; its rows are at least 22 high.
    m_parameterTable->verticalHeader()->hide();
    m_parameterTable->verticalHeader()->setDefaultSectionSize(
        std::max(m_parameterTable->verticalHeader()->defaultSectionSize(), kRowHeight));
    QHeaderView* const header = m_parameterTable->horizontalHeader();
    header->resizeSection(Model::kGroupColumn, kGroupColumnWidth);
    header->resizeSection(Model::kParameterColumn, kParameterColumnWidth);
    header->resizeSection(Model::kDistributionColumn, kDistributionColumnWidth);
    header->resizeSection(Model::kSpreadColumn, kSpreadColumnWidth);
    header->resizeSection(Model::kUnitColumn, kUnitColumnWidth);
    header->setStretchLastSection(true);
    // The distribution through its combo box (DistributionCellEditor), the spread as a number's
    // text (JTable's number editor).
    m_parameterTable->setItemDelegateForColumn(
        Model::kDistributionColumn, makeChild<MonteCarloDistributionDelegate>(m_parameterTable));
    m_parameterTable->setItemDelegateForColumn(Model::kSpreadColumn,
                                               makeChild<DoubleCellDelegate>(m_parameterTable));
    m_parameterTable->setEditTriggers(QAbstractItemView::DoubleClicked |
                                      QAbstractItemView::EditKeyPressed |
                                      QAbstractItemView::AnyKeyPressed);
    // A DefaultCellEditor of a JComboBox starts at one click, and BasicTableUI reposts the press
    // to the combo box, whose list drops down.
    connect(m_parameterTable, &QAbstractItemView::clicked, this,
            guarded(
                [this](const QModelIndex& index) {
                    if (index.column() != Model::kDistributionColumn)
                    {
                        return;
                    }
                    m_parameterTable->edit(index);
                    if (auto* const combo =
                            qobject_cast<QComboBox*>(m_parameterTable->indexWidget(index));
                        combo != nullptr)
                    {
                        combo->showPopup();
                    }
                },
                QStringLiteral("Distribution")));
    connect(m_parameterTable->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this] { updateParameterDescription(); }, QStringLiteral("Parameter")));
    connect(m_parameterModel, &QAbstractItemModel::dataChanged, this,
            guarded([this] { updateParameterDescription(); }, QStringLiteral("Parameter")));
}

QWidget* LandingDispersionDialog::makeHelpPanel(QWidget* parent)
{
    //: LandingDispersionDlg.border.parameterHelp
    auto* box = makeChild<QGroupBox>(parent, tr("Selected parameter"));
    box->setObjectName(QStringLiteral("parameterHelp"));
    box->setFixedHeight(kHelpHeight);
    auto* layout = makeChild<QVBoxLayout>(box);
    layout->setContentsMargins(0, 0, 0, 0);
    // createDescriptionArea(): read-only, wrapped at words, without a frame or a background of its
    // own, an empty border of 3 and 5.
    m_parameterDescription = makeChild<QPlainTextEdit>(box);
    m_parameterDescription->setObjectName(QStringLiteral("parameterDescription"));
    m_parameterDescription->setReadOnly(true);
    m_parameterDescription->setFrameShape(QFrame::NoFrame);
    m_parameterDescription->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_parameterDescription->setWordWrapMode(QTextOption::WordWrap);
    m_parameterDescription->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_parameterDescription->viewport()->setAutoFillBackground(false);
    m_parameterDescription->setContentsMargins(kHelpSideMargin, kHelpVerticalMargin,
                                               kHelpSideMargin, kHelpVerticalMargin);
    layout->addWidget(m_parameterDescription);
    m_parameterHelp = box;
    return box;
}

QWidget* LandingDispersionDialog::makeProgressPanel()
{
    auto* panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("progressPanel"));
    auto* layout = makeChild<QVBoxLayout>(panel);
    layout->setContentsMargins(kProgressMargin, kProgressMargin, kProgressMargin, kProgressMargin);
    //: LandingDispersionDlg.lbl.running
    m_heading =
        namedLabel(panel, QStringLiteral("heading"), tr("Running Monte Carlo trajectories\u2026"));
    // deriveFont(Font.BOLD, getSize2D() + 2).
    QFont font = m_heading->font();
    font.setBold(true);
    if (font.pointSizeF() > 0)
    {
        font.setPointSizeF(font.pointSizeF() + kHeadingSizeIncrease);
    }
    else
    {
        font.setPixelSize(font.pixelSize() + kHeadingSizeIncrease);
    }
    m_heading->setFont(font);
    m_progressBar = makeChild<QProgressBar>(panel);
    m_progressBar->setObjectName(QStringLiteral("progressBar"));
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    // setStringPainted(true): the percentage on the bar.
    m_progressBar->setTextVisible(true);
    m_progressBar->setMinimumWidth(kProgressBarMinimumWidth);
    m_progressLabel = namedLabel(panel, QStringLiteral("progressLabel"), QStringLiteral(" "));
    layout->addStretch(1);
    layout->addWidget(m_heading);
    layout->addSpacing(kParagraphGap);
    layout->addWidget(m_progressBar);
    layout->addWidget(m_progressLabel);
    layout->addStretch(1);
    return panel;
}

QWidget* LandingDispersionDialog::makeSetupButtons()
{
    auto* panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("setupButtons"));
    auto* row = makeChild<QHBoxLayout>(panel);
    row->setContentsMargins(0, 0, 0, 0);
    //: LandingDispersionDlg.but.plotCached
    m_plotCachedButton =
        plainButton(panel, QStringLiteral("plotCachedButton"), tr("Plot cached analysis"));
    //: LandingDispersionDlg.but.plotCached.ttip
    m_plotCachedButton->setToolTip(
        tr("Open the last completed matching analysis without rerunning trajectories"));
    //: dlg.but.close
    m_closeButton = plainButton(panel, QStringLiteral("closeButton"), tr("Close"));
    //: LandingDispersionDlg.but.run
    m_runButton = plainButton(panel, QStringLiteral("runButton"), tr("Run analysis"));
    m_runButton->setDefault(true);
    row->addStretch(1);
    row->addWidget(m_plotCachedButton);
    row->addWidget(m_closeButton);
    row->addWidget(m_runButton);

    connect(m_runButton, &QPushButton::clicked, this,
            guarded([this] { startAnalysis(); }, QStringLiteral("Run analysis")));
    connect(m_plotCachedButton, &QPushButton::clicked, this,
            guarded([this] { plotCachedAnalysis(); }, QStringLiteral("Plot cached analysis")));
    connect(m_closeButton, &QPushButton::clicked, this,
            guarded([this] { closeDialog(); }, QStringLiteral("Close")));
    return panel;
}

QWidget* LandingDispersionDialog::makeProgressButtons()
{
    auto* panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("progressButtons"));
    auto* row = makeChild<QHBoxLayout>(panel);
    row->setContentsMargins(0, 0, 0, 0);
    //: dlg.but.cancel
    m_cancelButton = plainButton(panel, QStringLiteral("cancelButton"), tr("Cancel"));
    m_cancelButton->setVisible(false);
    row->addStretch(1);
    row->addWidget(m_cancelButton);
    row->addStretch(1);
    connect(m_cancelButton, &QPushButton::clicked, this,
            guarded([this] { cancelAnalysis(); }, QStringLiteral("Cancel")));
    return panel;
}

// ------------------------------------------------------------------------------ the settings

void LandingDispersionDialog::updateParameterDescription()
{
    const QModelIndexList selected = m_parameterTable->selectionModel()->selectedRows();
    const int             row      = selected.isEmpty() ? -1 : selected.front().row();
    if (row < 0 || row >= m_parameterModel->rowCount())
    {
        m_parameterDescription->setPlainText(QString());
        return;
    }
    const LandingDispersionParameterModel::Row& shown = m_parameterModel->row(row);
    m_parameterDescription->setPlainText(shown.description + QStringLiteral("  ") +
                                         distributionExplanation(shown.distribution));
    // setCaretPosition(0).
    m_parameterDescription->moveCursor(QTextCursor::Start);
}

std::optional<MonteCarloSettings> LandingDispersionDialog::readSettings(bool showErrors)
{
    commitTableEdit();
    // runCountSpinner.commitEdit(): a text the spin box cannot take is refused.
    if (!m_runCount->hasAcceptableInput())
    {
        if (showErrors)
        {
            //: LandingDispersionDlg.msg.invalidRuns
            showInputError(tr("Enter a valid number of runs."));
        }
        return std::nullopt;
    }
    m_runCount->interpretText();
    return buildSettings(showErrors);
}

std::optional<MonteCarloSettings> LandingDispersionDialog::buildSettings(bool showErrors)
{
    const std::optional<int> seed = RandomSeedControls::parseRandomSeed(m_seedField->text());
    if (!seed.has_value())
    {
        if (showErrors)
        {
            //: LandingDispersionDlg.msg.invalidSeed
            showInputError(
                tr("Enter a signed 32-bit master seed between -2,147,483,648 and "
                   "2,147,483,647."));
        }
        return std::nullopt;
    }
    MonteCarloSettings::Builder builder = MonteCarloSettings::builder(*seed);
    builder.runCount(m_runCount->value());
    for (const LandingDispersionParameterModel::Row& row : m_parameterModel->rows())
    {
        const double internalSpread = row.spread * row.internalUnitsPerDisplayUnit;
        // Java checks the spread shown; its product with the unit's multiplier is checked too, so
        // that a spread too large for the SI units is refused rather than a bug of the builder.
        if (!std::isfinite(row.spread) || row.spread < 0 ||
            !UncertaintySpec::isValidSpread(internalSpread))
        {
            if (showErrors)
            {
                //: LandingDispersionDlg.msg.invalidSpread
                showInputError(tr("Enter a finite, non-negative spread for %1.").arg(row.name));
            }
            return std::nullopt;
        }
        builder.uncertainty(row.parameter, row.distribution, internalSpread);
    }
    Result<MonteCarloSettings> built = builder.build();
    if (!built.has_value())
    {
        if (showErrors)
        {
            //: LandingDispersionDlg.msg.invalidRuns
            showInputError(tr("Enter a valid number of runs."));
        }
        return std::nullopt;
    }
    return std::move(*built);
}

void LandingDispersionDialog::loadSettings(const MonteCarloSettings& settings)
{
    m_runCount->setValue(settings.getRunCount());
    m_seedField->setText(QString::number(settings.getSeed()));
    m_parameterModel->loadSettings(settings);
}

void LandingDispersionDialog::commitTableEdit()
{
    // Java's parameterTable.getCellEditor().stopCellEditing(): what the delegate does when the
    // editor loses the focus, the value committed and the editor closed.
    const QModelIndex current = m_parameterTable->currentIndex();
    if (!current.isValid())
    {
        return;
    }
    const QPointer<QWidget> editor(m_parameterTable->indexWidget(current));
    if (editor.isNull())
    {
        return;
    }
    QAbstractItemDelegate* const delegate = m_parameterTable->itemDelegateForIndex(current);
    QTROCKET_ASSERT(delegate != nullptr);
    Q_EMIT delegate->commitData(editor.data());
    if (!editor.isNull())
    {
        Q_EMIT delegate->closeEditor(editor.data(), QAbstractItemDelegate::NoHint);
    }
}

void LandingDispersionDialog::updateCachedAnalysisButton()
{
    const std::optional<MonteCarloSettings> settings = buildSettings(false);
    m_plotCachedButton->setVisible(settings.has_value() &&
                                   m_cache->get(*m_simulation, *settings) != nullptr);
}

void LandingDispersionDialog::showInputError(const QString& message)
{
    m_services->prompts().showMessage(this, {.severity = UserPrompts::Severity::ERROR,
                                             //: LandingDispersionDlg.msg.invalidInput.title
                                             .title = tr("Invalid Monte Carlo input"),
                                             .lines = QStringList{message}});
}

void LandingDispersionDialog::showFailure(const QString& message)
{
    m_services->prompts().showMessage(this, {.severity = UserPrompts::Severity::ERROR,
                                             //: LandingDispersionDlg.msg.failed.title
                                             .title = tr("Monte Carlo analysis failed"),
                                             .lines = QStringList{message}});
}

void LandingDispersionDialog::saveSettings(const MonteCarloSettings& settings)
{
    persistSettings(*m_simulation, settings);
    m_settingsAtLastSave = settings;
}

// ------------------------------------------------------------------------------ the actions

void LandingDispersionDialog::startAnalysis()
{
    if (m_session != nullptr)
    {
        return;
    }
    const std::optional<MonteCarloSettings> settings = readSettings(true);
    if (!settings.has_value())
    {
        return;
    }
    if (settings->getUncertainties().empty() &&
        !m_services->prompts().askYesNo(
            this, {.severity = UserPrompts::Severity::WARNING,
                   //: LandingDispersionDlg.msg.noUncertainties.title
                   .title = tr("No explicit uncertainties"),
                   //: LandingDispersionDlg.msg.noUncertainties
                   .text = tr("Every spread is zero. Different random seeds may still vary "
                              "stochastic wind, but deterministic models will produce identical "
                              "flight metrics and landing points. Continue?")}))
    {
        return;
    }
    saveSettings(*settings);

    const SimulationExecutor* const executor = m_services->simulationExecutor();
    if (executor == nullptr)
    {
        bug("LandingDispersionDialog: the services have no simulation executor");
    }
    // Java's elapsed time runs from before its nominal run: here from before the template and the
    // samples are made.
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(*m_simulation, *settings);
    if (!analysis.has_value())
    {
        // validateExtensions()'s UnsafeSimulationExtensionException, which Java's done() shows.
        showFailure(QtStrings::fromUtf8(analysis.error().message));
        return;
    }
    const auto session = std::make_shared<Session>(std::move(*analysis), start);

    m_progressBar->setValue(0);
    updateProgress(*session);
    m_cards->setCurrentIndex(kProgressCard);
    m_buttonCards->setCurrentIndex(kProgressCard);
    m_runButton->setVisible(false);
    m_plotCachedButton->setVisible(false);
    m_closeButton->setVisible(false);
    m_cancelButton->setVisible(true);
    m_cancelButton->setEnabled(true);
    m_runButton->setDefault(false);
    m_cancelButton->setDefault(true);

    m_session = session;
    submitMore(session);
}

void LandingDispersionDialog::plotCachedAnalysis()
{
    const std::optional<MonteCarloSettings> settings = readSettings(true);
    if (!settings.has_value())
    {
        updateCachedAnalysisButton();
        return;
    }
    std::shared_ptr<const MonteCarloResult> result = m_cache->get(*m_simulation, *settings);
    if (result == nullptr)
    {
        updateCachedAnalysisButton();
        return;
    }
    saveSettings(*settings);
    showResultsLater(std::move(result));
}

void LandingDispersionDialog::cancelAnalysis()
{
    if (m_session == nullptr)
    {
        return;
    }
    m_cancelButton->setEnabled(false);
    //: LandingDispersionDlg.lbl.cancelling
    m_progressLabel->setText(tr("Cancelling after the current simulation step\u2026"));
    if (m_session->cancelling)
    {
        return;
    }
    m_session->cancelling = true;
    m_session->analysis.cancel();
    // Every job still out comes back through its finished() (cancelled), counted back.
    SimulationExecutor&                            executor = *m_services->simulationExecutor();
    const std::map<int, SimulationExecutor::JobId> jobs     = m_session->jobs;
    for (const auto& [index, job] : jobs)
    {
        executor.cancel(job);
    }
    if (m_session->analysis.jobsInFlight() == 0)
    {
        cancellationDone();
    }
}

void LandingDispersionDialog::closeDialog()
{
    if (m_session != nullptr)
    {
        cancelAnalysis();
        return;
    }
    const std::optional<MonteCarloSettings> settings = readSettings(false);
    if (settings.has_value() &&
        !LandingDispersionAnalysisCache::settingsMatch(m_settingsAtLastSave, settings))
    {
        saveSettings(*settings);
    }
    dispose(QDialog::Rejected);
}

// ------------------------------------------------------------------------------ the analysis

void LandingDispersionDialog::submitMore(const std::shared_ptr<Session>& session)
{
    SimulationExecutor& executor = *m_services->simulationExecutor();
    const std::size_t   cap      = MonteCarloAnalysis::maxJobsInFlight(executor.threadCount());
    while (session->analysis.jobsInFlight() < cap)
    {
        std::optional<MonteCarloAnalysis::Job> job = session->analysis.nextJob();
        if (!job.has_value())
        {
            break;
        }
        const int                            index = job->index;
        const std::shared_ptr<SimulationRun> run   = job->run;
        const SimulationExecutor::JobId      id    = executor.submit(
            m_window.data(), run, nullptr, job->extraListeners(), std::stop_source(),
            {.progressed = {},
             .finished   = [this, session, index, run](const std::exception_ptr& exception) {
                 trajectoryEnded(session, index, *run, exception);
             }});
        session->jobs.emplace(index, id);
    }
}

void LandingDispersionDialog::trajectoryEnded(const std::shared_ptr<Session>& session, int index,
                                              const SimulationRun&      run,
                                              const std::exception_ptr& exception)
{
    // The header's submitMore() sketch: every job comes back here, also after the end.
    QTROCKET_ASSERT(session == m_session);
    session->jobs.erase(index);
    const bool wasRunning = !session->analysis.isFinished();
    session->analysis.complete(index, run, exception);
    if (!session->analysis.isFinished())
    {
        updateProgress(*session);
        submitMore(session);
        return;
    }
    if (!wasRunning)
    {
        // A job after the end (the user's Cancel): counted back.
        if (session->cancelling && session->analysis.jobsInFlight() == 0)
        {
            cancellationDone();
        }
        return;
    }
    // The end, once (Java's done()).
    switch (session->analysis.getState())
    {
        case MonteCarloAnalysis::State::SUCCEEDED:
            updateProgress(*session);
            analysisSucceeded(*session);
            return;
        case MonteCarloAnalysis::State::CANCELLED:
        case MonteCarloAnalysis::State::FAILED:
            analysisFailed(*session);
            return;
        case MonteCarloAnalysis::State::RUNNING:
            break;
    }
}

void LandingDispersionDialog::updateProgress(const Session& session)
{
    const int completed = session.analysis.completedTrajectories();
    const int total     = session.analysis.trajectoryCount();
    // setProgress((int) Math.round(100.0 * completed / total)).
    m_progressBar->setValue(
        static_cast<int>(MathUtil::javaRound(100.0 * completed / static_cast<double>(total))));
    //: LandingDispersionDlg.lbl.progress
    m_progressLabel->setText(tr("Completed trajectory %1 of %2").arg(completed).arg(total));
}

void LandingDispersionDialog::analysisSucceeded(Session& session)
{
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - session.start);
    auto result =
        std::make_shared<const MonteCarloResult>(session.analysis.takeResult(elapsed.count()));
    m_session.reset();
    m_cache->put(m_simulation, result);
    showResultsLater(std::move(result));
}

void LandingDispersionDialog::analysisFailed(Session& session)
{
    abandonJobs(session);
    const MonteCarloAnalysis::State state        = session.analysis.getState();
    const std::optional<Error>      cancellation = session.analysis.getCancellation();
    const std::exception_ptr        exception    = session.analysis.getException();
    restoreSetupAfterFailure();
    if (state == MonteCarloAnalysis::State::CANCELLED)
    {
        // Java: the ExecutionException of a trajectory's CancellationException, whose message (or
        // its class's simple name when the message is blank) it shows.
        const std::string message =
            cancellation.has_value() ? cancellation->message : std::string();
        showFailure(Strings::javaIsBlank(message) ? QStringLiteral("CancellationException")
                                                  : QtStrings::fromUtf8(message));
        return;
    }
    // An exception that left a trajectory: a defect, reported as an internal error.
    Guard::report(Guard::failureOf(exception, QStringLiteral("Monte Carlo analysis")));
}

void LandingDispersionDialog::cancellationDone()
{
    m_session.reset();
    dispose(QDialog::Rejected);
}

void LandingDispersionDialog::abandonJobs(Session& session)
{
    SimulationExecutor* const                      executor = m_services->simulationExecutor();
    const std::map<int, SimulationExecutor::JobId> jobs     = std::exchange(session.jobs, {});
    if (executor == nullptr)
    {
        return;
    }
    for (const auto& [index, job] : jobs)
    {
        executor->abandon(job);
    }
}

void LandingDispersionDialog::restoreSetupAfterFailure()
{
    m_session.reset();
    m_cards->setCurrentIndex(kSetupCard);
    m_buttonCards->setCurrentIndex(kSetupCard);
    m_runButton->setVisible(true);
    m_closeButton->setVisible(true);
    m_cancelButton->setVisible(false);
    updateCachedAnalysisButton();
    m_cancelButton->setDefault(false);
    m_runButton->setDefault(true);
}

void LandingDispersionDialog::showResultsLater(std::shared_ptr<const MonteCarloResult> result)
{
    // dispose(); new LandingDispersionResultsDialog(owner, name, result).setVisible(true): the
    // results open in a turn of the event loop of their own, over the window (never inside the
    // executor's callback), and end the pause when they close.
    m_resultsFollow                    = true;
    const GuiServices* const  services = m_services;
    QWidget* const            window   = m_window.data();
    const QString             name     = QtStrings::fromUtf8(m_simulation->getName());
    const PauseBackgroundRuns pause    = m_pauseBackgroundRuns;
    QTROCKET_ASSERT(window != nullptr);
    dispose(QDialog::Accepted);
    QTimer::singleShot(0, window, [services, window, name, pause, result = std::move(result)] {
        openResults(*services, *window, name, pause, result);
    });
}

void LandingDispersionDialog::dispose(int result)
{
    QDialog::done(result);
}

void LandingDispersionDialog::dialogFinished()
{
    if (!m_paused)
    {
        return;
    }
    m_paused = false;
    // With the results dialog to follow, its close ends the pause.
    if (!m_resultsFollow && m_pauseBackgroundRuns)
    {
        m_pauseBackgroundRuns(false);
    }
}

}  // namespace QtRocket::Gui
