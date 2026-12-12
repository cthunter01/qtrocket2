#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

#include <QAbstractItemView>
#include <QColor>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMetaObject>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableDelegate.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/gui/widgets/RichTextHeaderView.h"
#include "QtRocket/gui/widgets/StageSelector.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the tab's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("Component analysis");
}

/// MigLayout's paragraph gap ("gap paragraph", "gapafter paragraph").
constexpr int kParagraphGap = 12;
/// The Component column's default width (Column.getDefaultWidth() of its column: 200).
constexpr int kComponentColumnWidth = 200;
/// Java's grey of the "No warnings." text (the HTML colour "gray").
constexpr int kNoWarningsGray = 128;
/// The roll rate slider's range: +-20 turns per second (Java: +-20 * 2 * Math.PI rad/s).
constexpr double kRollSliderRange = 20 * 2 * std::numbers::pi;

/// A source of the parameter read by @p get and written by @p set (Java: DoubleModel(parameters,
/// "<Name>"), over getName() and setName()).
[[nodiscard]] DoubleSource parameterSource(double (CAParameters::*get)() const,
                                           std::function<void(CAParameters&, double)> set)
{
    return DoubleSource::ofObject<CAParameters>({
        .get = [get](const CAParameters& parameters) { return std::invoke(get, parameters); },
        .set = [set = std::move(set)](CAParameters& parameters,
                                      const double& value) { set(parameters, value); },
    });
}

/// A source of the conditions' value read by @p get and written by @p set (Java:
/// DoubleModel(conditions, "RefLength")).
[[nodiscard]] DoubleSource conditionsSource(double (FlightConditions::*get)() const,
                                            void (FlightConditions::*set)(double))
{
    return DoubleSource::ofObject<FlightConditions>({
        .get = [get](const FlightConditions& conditions) { return std::invoke(get, conditions); },
        .set = [set](FlightConditions& conditions,
                     const double&     value) { std::invoke(set, conditions, value); },
    });
}

/// @p widget's font @p points points larger (Java's resizeFont(), StyledLabel's size).
void resizeFont(QWidget& widget, double points)
{
    QFont font = widget.font();
    font.setPointSizeF(std::max(1.0, font.pointSizeF() + points));
    widget.setFont(font);
}

/// The first selected row of @p table, -1 for none (JTable.getSelectedRow(): the selection's
/// smallest index).
[[nodiscard]] int firstSelectedRow(const QTableView& table)
{
    const QItemSelectionModel* const selection = table.selectionModel();
    if (selection == nullptr)
    {
        return -1;
    }
    int first = -1;
    for (const QModelIndex& index : selection->selectedIndexes())
    {
        first = first < 0 ? index.row() : std::min(first, index.row());
    }
    return first;
}

}  // namespace

ComponentAnalysisGeneralPanel::ComponentAnalysisGeneralPanel(
    RocketPanel& rocketPanel, const GuiServices& services,
    const std::optional<Settings>& initialSettings, QWidget* parent)
  : QWidget(parent),
    m_rocketPanel(&rocketPanel),
    m_physics(&rocketPanel.physics()),
    m_rocket(&rocketPanel.document().getRocket()),
    m_services(&services),
    m_calculator(std::make_unique<BarrowmanCalculator>()),
    m_conditions(m_rocket->getSelectedConfiguration()),
    m_parameters(*m_rocket, rocketPanel.figure().rotation(), services.preferences()),
    m_scope(*this, nullptr)
{
    setObjectName(QStringLiteral("generalTab"));
    // The kept values before anything listens (Java: before the design view's listener).
    if (initialSettings.has_value())
    {
        m_parameters.setTheta(initialSettings->theta);
        m_parameters.setAOA(initialSettings->aoa);
        m_parameters.setMach(initialSettings->mach);
        m_parameters.setRollRate(initialSettings->rollRate);
    }

    const std::shared_ptr<ObjectSelection> parameters =
        m_scope.keepContext(ObjectSelection::make<CAParameters>(m_parameters));
    m_aoa = m_scope.make<DoubleBinding>(
        parameters,
        parameterSource(&CAParameters::getAOA,
                        [](CAParameters& p, double value) { p.setAOA(value); }),
        unitGroup(UnitGroupId::ANGLE), DoubleBinding::Options{.min = 0, .max = std::numbers::pi});
    m_mach = m_scope.make<DoubleBinding>(
        parameters,
        parameterSource(&CAParameters::getMach,
                        [](CAParameters& p, double value) { p.setMach(value); }),
        unitGroup(UnitGroupId::COEFFICIENT), DoubleBinding::Options{.min = 0, .max = 6.0});
    m_theta = m_scope.make<DoubleBinding>(
        parameters,
        parameterSource(&CAParameters::getTheta,
                        [](CAParameters& p, double value) { p.setTheta(value); }),
        unitGroup(UnitGroupId::ANGLE),
        DoubleBinding::Options{.min = 0, .max = 2 * std::numbers::pi});
    m_roll = m_scope.make<DoubleBinding>(
        parameters,
        parameterSource(&CAParameters::getRollRate,
                        [](CAParameters& p, double value) { p.setRollRate(value); }),
        unitGroup(UnitGroupId::ROLL), DoubleBinding::Options{});
    if (initialSettings.has_value())
    {
        applyUnits(*initialSettings);
    }

    // Java: MigLayout("fill", "[120lp][70lp][50lp][]"): the rows, the warnings on their right,
    // the selectors, the tables, the references.
    auto* grid = makeChild<QGridLayout>(this);
    buildConditions();
    m_worstToggle->setChecked(!initialSettings.has_value() || initialSettings->worstSelected);
    buildSelectors();
    buildTables();
    if (initialSettings.has_value() && initialSettings->selectedTab >= 0 &&
        initialSettings->selectedTab < m_analysisTabs->count())
    {
        m_analysisTabs->setCurrentIndex(initialSettings->selectedTab);
    }
    buildReferences();
    grid->setColumnStretch(3, 1);
    grid->setColumnStretch(4, 1);
    grid->setRowStretch(5, 1);

    connectChanges();
    compute();
}

ComponentAnalysisGeneralPanel::~ComponentAnalysisGeneralPanel()
{
    m_stopped = true;
    m_scope.release();
}

void ComponentAnalysisGeneralPanel::applyUnits(const Settings& settings) const
{
    const auto apply = [](DoubleBinding& binding, const Unit* unit) {
        if (unit != nullptr)
        {
            binding.setCurrentUnit(*unit);
        }
    };
    apply(*m_theta, settings.thetaUnit);
    apply(*m_aoa, settings.aoaUnit);
    apply(*m_mach, settings.machUnit);
    apply(*m_roll, settings.rollRateUnit);
}

// ---------------------------------------------------------------------------------- the layout

void ComponentAnalysisGeneralPanel::buildConditions()
{
    auto& grid = dynamic_cast<QGridLayout&>(*layout());

    // Wind direction: the row with the slider and the Worst toggle sharing its last cell.
    const ConfigFields::NumberWidgets theta = ConfigFields::addNumberRow(
        grid, 0,
        //: ComponentAnalysisGeneralTab.lbl.winddir
        tr("Wind direction:"), m_theta, QStringLiteral("Theta"), {.unitSelector = true});
    auto* thetaCell   = makeChild<QWidget>(this);
    auto* thetaLayout = makeChild<QHBoxLayout>(thetaCell);
    thetaLayout->setContentsMargins(0, 0, 0, 0);
    auto* slider =
        makeChild<ValueSlider>(thetaCell, m_theta, SliderMapping::linear(0, 2 * std::numbers::pi));
    slider->setObjectName(QStringLiteral("Theta"));
    thetaLayout->addWidget(slider, 1);
    //: ComponentAnalysisGeneralTab.ToggleBut.worst
    m_worstToggle = makeChild<QPushButton>(thetaCell, tr("Worst"));
    m_worstToggle->setObjectName(QStringLiteral("worstToggle"));
    m_worstToggle->setCheckable(true);
    m_worstToggle->setAutoDefault(false);
    thetaLayout->addWidget(m_worstToggle);
    grid.addWidget(thetaCell, 0, 3);

    // The warnings, on the right of the four rows.
    //: ComponentAnalysisGeneralTab.TitledBorder.warnings
    auto* warnings       = makeChild<QGroupBox>(this, tr("Warnings:"));
    auto* warningsLayout = makeChild<QVBoxLayout>(warnings);
    m_warningList        = makeChild<QListWidget>(warnings);
    m_warningList->setObjectName(QStringLiteral("warningList"));
    warningsLayout->addWidget(m_warningList);
    // "gap paragraph, spany 4, w 300lp, grow, height :100lp:"
    constexpr int kWarningsWidth     = 300;
    constexpr int kWarningsMinHeight = 100;
    warnings->setMinimumSize(kWarningsWidth, kWarningsMinHeight);
    grid.addWidget(warnings, 0, 4, 4, 1);
    grid.setColumnMinimumWidth(4, kWarningsWidth + kParagraphGap);

    const ConfigFields::NumberWidgets aoa =
        ConfigFields::addNumberRow(grid, 1,
                                   //: ComponentAnalysisGeneralTab.lbl.angleofattack
                                   tr("Angle of attack:"), m_aoa, QStringLiteral("AOA"),
                                   {.slider = SliderMapping::linear(0, std::numbers::pi)});
    const ConfigFields::NumberWidgets mach =
        ConfigFields::addNumberRow(grid, 2,
                                   //: ComponentAnalysisGeneralTab.lbl.machnumber
                                   tr("Mach number:"), m_mach, QStringLiteral("Mach"),
                                   {.slider = SliderMapping::linear(0, 3)});
    const ConfigFields::NumberWidgets roll = ConfigFields::addNumberRow(
        grid, 3,
        //: ComponentAnalysisGeneralTab.lbl.rollrate
        tr("Roll rate:"), m_roll, QStringLiteral("RollRate"),
        {.slider = SliderMapping::linear(-kRollSliderRange, kRollSliderRange)});

    // The unit chosen for a row is the parameters' unit of it (Java's item listeners
    // setParameters<Name>Unit(), called once now too).
    const auto followUnit = [this](UnitSelector* selector,
                                   void (CAParameters::*set)(const Unit*) noexcept) {
        const auto setUnit = [this, selector, set] {
            std::invoke(set, m_parameters, &selector->getSelectedUnit());
        };
        setUnit();
        connect(selector, &UnitSelector::unitSelected, this, guarded(setUnit, context()));
    };
    followUnit(theta.unitSelector, &CAParameters::setThetaUnit);
    followUnit(aoa.unitSelector, &CAParameters::setAOAUnit);
    followUnit(mach.unitSelector, &CAParameters::setMachUnit);
    followUnit(roll.unitSelector, &CAParameters::setRollRateUnit);
}

void ComponentAnalysisGeneralPanel::buildSelectors()
{
    auto& grid    = dynamic_cast<QGridLayout&>(*layout());
    auto* row     = makeChild<QWidget>(this);
    auto* rowGrid = makeChild<QHBoxLayout>(row);
    rowGrid->setContentsMargins(0, 0, 0, 0);
    //: ComponentAnalysisGeneralTab.lbl.activestages
    rowGrid->addWidget(makeChild<QLabel>(row, tr("Active stages:")));
    m_stages = makeChild<StageSelector>(row, *m_rocket);
    m_stages->setObjectName(QStringLiteral("stageSelector"));
    rowGrid->addWidget(m_stages);
    rowGrid->addSpacing(kParagraphGap);
    //: ComponentAnalysisGeneralTab.lbl.motorconf
    auto* label = makeChild<QLabel>(row, tr("Motor configuration:"));
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    rowGrid->addWidget(label, 1);
    m_configurations = makeChild<ConfigurationComboBox>(row, *m_rocket, m_services->preferences());
    m_configurations->setObjectName(QStringLiteral("configComboBox"));
    rowGrid->addWidget(m_configurations);
    grid.addWidget(row, 4, 0, 1, 5);
}

QTableView* ComponentAnalysisGeneralPanel::makeTable(ComponentAnalysisTableModel& model,
                                                     const QString&               name)
{
    auto* table = makeChild<QTableView>(m_analysisTabs);
    table->setObjectName(name);
    table->setModel(&model);
    // A JTable's header: the HTML names drawn as HTML (O-M7-18), the columns moved and resized
    // by the user, no section highlighted or clicked.
    auto* header = makeChild<RichTextHeaderView>(table, Qt::Horizontal);
    header->setSectionsMovable(true);
    header->setSectionsClickable(false);
    header->setHighlightSections(false);
    table->setHorizontalHeader(header);
    header->setSectionResizeMode(QHeaderView::Stretch);
    if (model.table() != ComponentAnalysisTableModel::Table::ROLL)
    {
        header->setSectionResizeMode(0, QHeaderView::Interactive);
        header->resizeSection(0, kComponentColumnWidth);
    }
    table->verticalHeader()->hide();
    table->setItemDelegate(makeChild<ComponentAnalysisTableDelegate>(table));
    // ListSelectionModel.MULTIPLE_INTERVAL_SELECTION of whole rows; nothing is edited.
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setWordWrap(false);
    return table;
}

void ComponentAnalysisGeneralPanel::buildTables()
{
    auto& grid     = dynamic_cast<QGridLayout&>(*layout());
    m_analysisTabs = makeChild<QTabWidget>(this);
    m_analysisTabs->setObjectName(QStringLiteral("analysisTabbedPane"));
    m_stabilityModel =
        makeChild<ComponentAnalysisTableModel>(this, ComponentAnalysisTableModel::Table::STABILITY);
    m_dragModel =
        makeChild<ComponentAnalysisTableModel>(this, ComponentAnalysisTableModel::Table::DRAG);
    m_rollModel =
        makeChild<ComponentAnalysisTableModel>(this, ComponentAnalysisTableModel::Table::ROLL);

    m_stabilityTable = makeTable(*m_stabilityModel, QStringLiteral("stabilityTable"));
    //: ComponentAnalysisGeneralTab.TabStability
    int tab = m_analysisTabs->addTab(m_stabilityTable, tr("Stability"));
    //: ComponentAnalysisGeneralTab.TabStability.ttip
    m_analysisTabs->setTabToolTip(tab, tr("Stability information"));

    m_dragTable = makeTable(*m_dragModel, QStringLiteral("dragTable"));
    //: ComponentAnalysisGeneralTab.dragTabchar
    tab = m_analysisTabs->addTab(m_dragTable, tr("Drag characteristics"));
    //: ComponentAnalysisGeneralTab.dragTabchar.ttip
    m_analysisTabs->setTabToolTip(tab, tr("Drag characteristics"));

    m_rollTable = makeTable(*m_rollModel, QStringLiteral("rollTable"));
    //: ComponentAnalysisGeneralTab.rollTableModel
    tab = m_analysisTabs->addTab(m_rollTable, tr("Roll dynamics"));
    //: ComponentAnalysisGeneralTab.rollTableModel.ttip
    m_analysisTabs->setTabToolTip(tab, tr("Roll dynamics"));

    grid.addWidget(m_analysisTabs, 5, 0, 1, 5);
}

void ComponentAnalysisGeneralPanel::buildReferences()
{
    auto&                                  grid = dynamic_cast<QGridLayout&>(*layout());
    const std::shared_ptr<ObjectSelection> conditions =
        m_scope.keepContext(ObjectSelection::make<FlightConditions>(m_conditions));
    const auto length = m_scope.make<DoubleBinding>(
        conditions,
        conditionsSource(&FlightConditions::getRefLength, &FlightConditions::setRefLength),
        unitGroup(UnitGroupId::LENGTH), DoubleBinding::Options{});
    const auto area = m_scope.make<DoubleBinding>(
        conditions, conditionsSource(&FlightConditions::getRefArea, &FlightConditions::setRefArea),
        unitGroup(UnitGroupId::AREA), DoubleBinding::Options{});

    auto* row    = makeChild<QWidget>(this);
    auto* layout = makeChild<QHBoxLayout>(row);
    // "span, split, gapleft para, gapright rel" ... "gapright para"
    layout->setContentsMargins(kParagraphGap, 0, 0, 0);
    //: ComponentAnalysisGeneralTab.lbl.reflenght
    layout->addWidget(makeChild<StyledLabel>(row, tr("Reference length:"), -1.0));
    m_referenceLength = makeChild<UnitSelector>(row, length, UnitSelector::Display::VALUE);
    m_referenceLength->setObjectName(QStringLiteral("RefLength"));
    resizeFont(*m_referenceLength, -1.0);
    layout->addWidget(m_referenceLength);
    layout->addSpacing(kParagraphGap);
    //: ComponentAnalysisGeneralTab.lbl.refarea
    layout->addWidget(makeChild<StyledLabel>(row, tr("Reference area:"), -1.0));
    m_referenceArea = makeChild<UnitSelector>(row, area, UnitSelector::Display::VALUE);
    m_referenceArea->setObjectName(QStringLiteral("RefArea"));
    resizeFont(*m_referenceArea, -1.0);
    layout->addWidget(m_referenceArea);
    layout->addStretch(1);
    grid.addWidget(row, 6, 0, 1, 5);
}

// ----------------------------------------------------------------------------------- changes

void ComponentAnalysisGeneralPanel::connectChanges()
{
    // The design view's CP conditions (Java: parameters.addListener(rocketPanel)).
    const QPointer<DesignPhysics> physics   = m_physics;
    const auto                    toPhysics = [this, physics](void (DesignPhysics::*set)(double),
                                                              Signal<double>& signal) {
        m_scope.keepConnection(signal.connect(guarded(
            [physics, set](double value) {
                if (DesignPhysics* const shown = physics.data(); shown != nullptr)
                {
                    std::invoke(set, *shown, value);
                }
            },
            context())));
    };
    toPhysics(&DesignPhysics::setCPTheta, m_parameters.thetaChanged());
    toPhysics(&DesignPhysics::setCPAOA, m_parameters.aoaChanged());
    toPhysics(&DesignPhysics::setCPMach, m_parameters.machChanged());
    toPhysics(&DesignPhysics::setCPRoll, m_parameters.rollRateChanged());

    // A computation after every change of the rocket, of a parameter and of Worst.
    m_scope.keepConnection(m_rocket->addComponentChangeListener(
        guarded([this] { scheduleComputation(); }, context())));
    m_scope.keepConnection(m_parameters.changed().connect(guarded(
        [this] {
            // The worst wind direction a computation sets: its tables are those already.
            if (!m_fakeChange)
            {
                scheduleComputation();
            }
        },
        context())));
    connect(m_worstToggle, &QPushButton::clicked, this,
            guarded([this] { scheduleComputation(); }, context()));

    // Any change of the wind direction but the computation's own turns Worst off (Java: the
    // slider's change listener, which hears every change of the theta model).
    m_scope.keepConnection(m_theta->addChangeListener(guarded(
        [this] {
            if (!m_fakeChange)
            {
                m_worstToggle->setChecked(false);
            }
        },
        context())));

    // A row chosen in a table selects its component in the window (CAListSelectionListener).
    const auto followSelection = [this](QTableView*                        table,
                                        const ComponentAnalysisTableModel* model) {
        connect(
            table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this, table, model] { tableSelectionChanged(*table, *model); }, context()));
    };
    followSelection(m_stabilityTable, m_stabilityModel);
    followSelection(m_dragTable, m_dragModel);
    followSelection(m_rollTable, m_rollModel);
}

void ComponentAnalysisGeneralPanel::scheduleComputation()
{
    if (m_computationPending || m_stopped)
    {
        return;
    }
    m_computationPending = true;
    QMetaObject::invokeMethod(
        this, [this] { Guard::run([this] { compute(); }, context()); }, Qt::QueuedConnection);
}

void ComponentAnalysisGeneralPanel::compute()
{
    m_computationPending = false;
    if (m_stopped)
    {
        return;
    }
    ComponentAnalysisTables tables =
        ComponentAnalysisTables::compute(m_rocket->getSelectedConfiguration(), *m_calculator,
                                         m_parameters, m_worstToggle->isChecked(), m_conditions);
    if (const std::optional<double>& worst = tables.worstTheta(); worst.has_value())
    {
        // Java's fakeChange: the theta model takes the worst direction (clamped), Worst stays on.
        const QScopedValueRollback<bool> fakeChange(m_fakeChange, true);
        m_theta->setValue(*worst);
    }
    m_tables = std::move(tables);
    showTables();
    Q_EMIT tablesComputed();
}

void ComponentAnalysisGeneralPanel::showTables()
{
    // Java's fireTableDataChanged() on the three models: each JTable clears its selection (its
    // lead and anchor too: JTable.tableChanged()'s clearSelectionAndLeadAnchor()), and a table
    // that had selected rows tells the window through CAListSelectionListener, whose
    // getComponentForRow(-1) is null: RocketPanel.setSelectedComponent(null).
    const std::array<const QTableView*, 3> tables{m_stabilityTable, m_dragTable, m_rollTable};
    const bool                             hadSelection = std::ranges::any_of(
        tables, [](const QTableView* table) { return table->selectionModel()->hasSelection(); });
    {
        const QScopedValueRollback<bool> updating(m_updatingTables, true);
        m_stabilityModel->setTables(m_tables);
        m_dragModel->setTables(m_tables);
        m_rollModel->setTables(m_tables);
        for (const QTableView* const table : tables)
        {
            table->selectionModel()->clear();
        }
    }
    if (hadSelection)
    {
        selectInWindow(std::nullopt);
    }

    m_warningList->clear();
    if (m_tables.warnings().empty())
    {
        //: ComponentAnalysisGeneralTab.noWarnings
        const QString text = tr("<html><i><font color=\"gray\">No warnings.</font></i>");
        // The HTML's italic grey text (a QListWidget shows no HTML).
        m_warningList->addItem(
            QtStrings::fromUtf8(Strings::removeHtmlTags(QtStrings::toUtf8(text))));
        QListWidgetItem* const item = m_warningList->item(0);
        QFont                  font = item->font();
        font.setItalic(true);
        item->setFont(font);
        item->setForeground(QColor(kNoWarningsGray, kNoWarningsGray, kNoWarningsGray));
        return;
    }
    for (const Warning& warning : m_tables.warnings())
    {
        m_warningList->addItem(QtStrings::fromUtf8(warning.toString()));
    }
}

QStringList ComponentAnalysisGeneralPanel::warningTexts() const
{
    QStringList texts;
    for (int row = 0; row < m_warningList->count(); ++row)
    {
        texts.append(m_warningList->item(row)->text());
    }
    return texts;
}

void ComponentAnalysisGeneralPanel::tableSelectionChanged(const QTableView&                  table,
                                                          const ComponentAnalysisTableModel& model)
{
    if (m_updatingTables || m_stopped)
    {
        return;
    }
    selectInWindow(model.componentIdAt(firstSelectedRow(table)));
}

void ComponentAnalysisGeneralPanel::selectInWindow(const std::optional<Uuid>& id) const
{
    const RocketPanel* const panel = m_rocketPanel.data();
    if (panel == nullptr || panel->selectionModel() == nullptr)
    {
        return;
    }
    DocumentSelectionModel&      selection = *panel->selectionModel();
    const RocketComponent* const component =
        id.has_value() ? m_rocket->findComponent(*id) : nullptr;
    // RocketPanel.setSelectedComponent(): the component alone, or nothing.
    if (component != nullptr)
    {
        selection.setSelectedComponent(*component);
    }
    else
    {
        selection.clearComponentSelection();
    }
}

// ----------------------------------------------------------------------------------- settings

ComponentAnalysisGeneralPanel::Settings ComponentAnalysisGeneralPanel::captureSettings() const
{
    return Settings{.theta         = m_parameters.getTheta(),
                    .aoa           = m_parameters.getAOA(),
                    .mach          = m_parameters.getMach(),
                    .rollRate      = m_parameters.getRollRate(),
                    .thetaUnit     = &m_theta->getCurrentUnit(),
                    .aoaUnit       = &m_aoa->getCurrentUnit(),
                    .machUnit      = &m_mach->getCurrentUnit(),
                    .rollRateUnit  = &m_roll->getCurrentUnit(),
                    .worstSelected = m_worstToggle->isChecked(),
                    .selectedTab   = m_analysisTabs->currentIndex()};
}

ComponentAnalysisGeneralPanel::Settings ComponentAnalysisGeneralPanel::settings() const
{
    if (m_closedSettings.has_value())
    {
        return *m_closedSettings;
    }
    return captureSettings();
}

void ComponentAnalysisGeneralPanel::stop()
{
    if (m_stopped)
    {
        return;
    }
    m_closedSettings = captureSettings();
    m_stopped        = true;
    m_scope.release();
}

}  // namespace QtRocket::Gui
