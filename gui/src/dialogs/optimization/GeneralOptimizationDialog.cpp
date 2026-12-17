#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QChar>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QScreen>
#include <QScrollArea>
#include <QSize>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationPlotDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTable.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/settings/CsvOptionPreferences.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/OptimizationText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/optimization/DefaultOptimizableParameterService.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/IdentitySimulationDomain.h"
#include "QtRocket/optimization/MaximizationGoal.h"
#include "QtRocket/optimization/MinimizationGoal.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationGoal.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StabilityDomain.h"
#include "QtRocket/optimization/ValueSeekGoal.h"
#include "QtRocket/plot/OptimizationPlotModel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/StabilityUnits.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/CaliberUnit.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Rocket optimization");
}

/// A font that differs from the one it is set on in its weight only: bold or not.
[[nodiscard]] QFont weightOnly(bool bold)
{
    QFont font;
    font.setBold(bold);
    return font;
}

/// A titled box whose title is bold (GUIUtil.changeFontStyle(border, Font.BOLD)) and whose
/// content, the grid returned, is not.
[[nodiscard]] QGridLayout& makeTitledBox(QWidget& parent, const QString& title, QGroupBox*& box)
{
    box = makeChild<QGroupBox>(&parent, title);
    box->setFont(weightOnly(true));
    auto* boxLayout = makeChild<QVBoxLayout>(box);
    auto* content   = makeChild<QWidget>(box);
    content->setFont(weightOnly(false));
    boxLayout->addWidget(content);
    auto* grid = makeChild<QGridLayout>(content);
    grid->setContentsMargins(0, 0, 0, 0);
    return *grid;
}

/// Enables or disables @p widget: a number field's spin box and unit selector through
/// setFieldEnabled() (the binding's own state stays theirs), the others through setEnabled().
void setComponentEnabled(QWidget& widget, bool enabled)
{
    if (auto* const spinBox = qobject_cast<UnitSpinBox*>(&widget); spinBox != nullptr)
    {
        spinBox->setFieldEnabled(enabled);
    }
    else if (auto* const selector = qobject_cast<UnitSelector*>(&widget); selector != nullptr)
    {
        selector->setFieldEnabled(enabled);
    }
    else
    {
        widget.setEnabled(enabled);
    }
}

/// Whether @p text is Java's "^[\\[\\(].*[\\]\\)]$" (matches(): the whole text; '.' takes no
/// line terminator).
[[nodiscard]] bool isInBrackets(const QString& text)
{
    if (text.size() < 2 || (text.front() != u'[' && text.front() != u'(') ||
        (text.back() != u']' && text.back() != u')'))
    {
        return false;
    }
    // Java's line terminators: \n, \r, U+0085, U+2028, U+2029.
    return std::ranges::none_of(text, [](QChar character) {
        const char16_t code = character.unicode();
        return code == u'\n' || code == u'\r' || code == 0x0085U || code == 0x2028U ||
               code == 0x2029U;
    });
}

/// The stability that the domain measured of @p evaluation.
/// @throws BugError when it has none (Java's NullPointerException; see the class comment)
[[nodiscard]] const Value& stabilityOf(const FunctionEvaluationData& evaluation)
{
    if (!evaluation.domainReference.has_value())
    {
        bug("An evaluation of the optimization history has no stability");
    }
    return *evaluation.domainReference;
}

/// Appends the row of @p evaluation that Save path writes (Java's savePath()): each modifier's
/// value in its unit, the stability in its unit when @p stability, and the parameter's value in
/// @p goalUnit ("N/A" outside the domain), each followed by @p separator but the last, then '\n'.
void appendPathRow(std::string& text, const FunctionEvaluationData& evaluation,
                   const std::string& separator, bool stability, const Unit& goalUnit)
{
    for (const Value& value : evaluation.state)
    {
        text += Strings::doubleToString(value.getUnitValue()) + separator;
    }
    if (stability)
    {
        text += Strings::doubleToString(stabilityOf(evaluation).getUnitValue()) + separator;
    }
    if (evaluation.parameterValue.has_value())
    {
        text += Strings::doubleToString(goalUnit.toUnit(evaluation.parameterValue->getValue()));
    }
    else
    {
        text += "N/A";
    }
    text += '\n';
}

}  // namespace

GeneralOptimizationDialog::GeneralOptimizationDialog(OpenRocketDocument& document,
                                                     const GuiServices& services, QWidget* parent)
  : QDialog(parent),
    m_services(services),
    m_baseDocument(&document),
    m_documentCopy(document.copy()),
    m_jobWindow(parent != nullptr ? static_cast<const QObject*>(parent->window())
                                  : static_cast<const QObject*>(this)),
    m_purgeInterval(OptimizationWorker::kPurgeInterval),
    m_bestValueUnit(&unitGroup(UnitGroupId::NONE).getDefaultUnit())
{
    // Java's checkExistingSimulations() refuses a design without one before anything else.
    if (m_documentCopy->getSimulationCount() == 0)
    {
        bug("The Rocket optimization dialog of a design without simulations");
    }
    if (services.simulationExecutor() == nullptr)
    {
        bug("The Rocket optimization dialog needs the services' SimulationExecutor");
    }
    setObjectName(QStringLiteral("generalOptimizationDialog"));
    setWindowTitle(title());
    setModal(false);

    // The table of the chosen modifiers shows the selected simulation's current values; the tree
    // follows the table.
    m_tableModel = makeChild<ParameterSelectionTableModel>(this, [this] {
        const int index = m_simulationCombo == nullptr ? -1 : m_simulationCombo->currentIndex();
        const Simulation* const simulation =
            index < 0 || static_cast<std::size_t>(index) >= m_simulations.size()
                ? nullptr
                : m_simulations[static_cast<std::size_t>(index)].get();
        return simulation;
    });
    m_treeModel  = makeChild<SimulationModifierTreeModel>(this, *m_tableModel);

    loadOptimizationParameters();

    // The stability limits: 1 and 5 calibers of the design's own rocket (Java: DoubleModel(ref,
    // UnitGroup.stabilityUnits(ref)) and 5 * ref), in a group of the caliber of that time.
    const double reference = StabilityUnits::calculateCaliber(document.getRocket());
    m_stabilityUnits       = UnitGroup::stabilityUnits(reference);
    m_minimumStability     = std::make_shared<DoubleBinding>(reference, *m_stabilityUnits);
    m_maximumStability =
        std::make_shared<DoubleBinding>(kMaximumStabilityCalibers * reference, *m_stabilityUnits);
    // The sought value (Java: DoubleModel(0, UNITS_NONE), then updateSeekValueUnits()).
    m_seekValue = std::make_shared<DoubleBinding>(0.0, unitGroup(UnitGroupId::NONE));

    // Java's JScrollPane around the panel (MigLayout "fill, w 1200").
    auto* outer = makeChild<QVBoxLayout>(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = makeChild<QScrollArea>(this);
    scroll->setObjectName(QStringLiteral("scrollPane"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto* content = makeChild<QWidget>(scroll);
    content->setObjectName(QStringLiteral("panel"));
    auto* grid = makeChild<QGridLayout>(content);
    grid->setVerticalSpacing(2 * kParagraphGap);

    grid->addWidget(makeSelectedColumn(*content), 0, 0);
    grid->addWidget(makeButtonColumn(*content), 0, 1);
    grid->addWidget(makeAvailableColumn(*content), 0, 2);
    grid->addWidget(makeOptionsBox(*content), 1, 0);
    grid->addWidget(makeStabilityBox(*content), 1, 1, 1, 2);
    grid->addWidget(makeFigureRow(*content), 2, 0, 1, 3);
    grid->addWidget(makeBottomRow(*content), 3, 0, 1, 3);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);
    grid->setRowStretch(0, 1);
    grid->setRowStretch(2, 1);
    scroll->setWidget(content);

    loadSimulationModifiers();
    populateSimulations();
    populateParameters();
    showFigureOf(selectedSimulation().getRocket());
    connectWidgets();

    // The end of Java's constructor: clearHistory(), updateComponents(), updateSeekValueUnits(),
    // pack(). The sought value's units first, so that the best value's unit is the parameter's
    // from the start (Java's stays the empty unit until the next clearHistory(): no difference
    // shows, as the best value is "N/A").
    updateSeekValueUnits();
    clearHistory();
    updateComponents();

    m_startLock.setSingleShot(true);
    m_startLock.setInterval(kStartLockInterval);
    connect(&m_startLock, &QTimer::timeout, this,
            guarded([this] { m_startButton->setEnabled(true); }, context()));

    // pack(): the contents' size (at least MigLayout's "w 1200"), at most the screen's.
    layout()->activate();
    const int frame = 2 * scroll->frameWidth();
    QSize     size(std::max(content->sizeHint().width(), kPreferredWidth) + frame,
                   content->sizeHint().height() + frame);
    if (const QScreen* const where = screen(); where != nullptr)
    {
        size = size.boundedTo(where->availableGeometry().size());
    }
    resize(size);
}

GeneralOptimizationDialog::~GeneralOptimizationDialog()
{
    end();
    // Hidden while every member is there: a spin box that has the focus commits its edit now
    // (QDialog's destructor hides the dialog only once the members are gone).
    hide();
}

GeneralOptimizationDialog* GeneralOptimizationDialog::showDialog(OpenRocketDocument& document,
                                                                 const GuiServices&  services,
                                                                 QWidget&            window)
{
    // Java's checkExistingSimulations(): the message (parent null in Java) and no dialog.
    if (document.getSimulationCount() == 0)
    {
        services.prompts().showMessage(
            &window, {.severity = UserPrompts::Severity::INFORMATION,
                      //: GeneralOptimizationDialog.info.noSims.title
                      .title = tr("No simulations"),
                      //: GeneralOptimizationDialog.info.noSims.message
                      .lines = QStringList{tr("No simulations created yet to optimize")}});
        return nullptr;
    }
    auto* dialog = makeChild<GeneralOptimizationDialog>(&window, document, services);
    // DISPOSE_ON_CLOSE.
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    return dialog;
}

QString GeneralOptimizationDialog::title()
{
    //: GeneralOptimizationDialog.title
    return tr("Rocket optimization");
}

QString GeneralOptimizationDialog::simulationName(const QString& simulationName,
                                                  const QString& configurationName)
{
    const bool inBrackets = isInBrackets(configurationName);
    QString    name       = simulationName + u' ';
    if (!inBrackets)
    {
        name += u'(';
    }
    name += configurationName;
    if (!inBrackets)
    {
        name += u')';
    }
    return name;
}

QString GeneralOptimizationDialog::startText()
{
    //: GeneralOptimizationDialog.btn.start
    return tr("Start optimization");
}

QString GeneralOptimizationDialog::stopText()
{
    //: GeneralOptimizationDialog.btn.stop
    return tr("Stop optimization");
}

// ===================================================================================== building

void GeneralOptimizationDialog::loadOptimizationParameters()
{
    // OptimizationServiceHelper.getOptimizableParameters(documentCopy), sorted by name
    // (Comparator.comparing(getName): a stable sort, String.compareTo()).
    m_parameters = DefaultOptimizableParameterService::getParameters(
        m_services.preferences().getDefaultMach());
    if (m_parameters.empty())
    {
        bug("No rocket optimization parameters found, distribution built wrong.");
    }
    std::ranges::stable_sort(m_parameters, [](const auto& first, const auto& second) {
        return OptimizationText::parameterName(*first) < OptimizationText::parameterName(*second);
    });
}

void GeneralOptimizationDialog::loadSimulationModifiers()
{
    // OptimizationServiceHelper.getSimulationModifiers(documentCopy) in the tree, which groups
    // and sorts them (SimulationModifierTreeModel::populate()).
    m_treeModel->populate(m_documentCopy->getRocket(),
                          DefaultSimulationModifierService::getModifiers(*m_documentCopy));
}

QWidget* GeneralOptimizationDialog::makeSelectedColumn(QWidget& content)
{
    // "split 3, flowy": the label, the table ("wmin 300lp, height 150lp, grow"), the description
    // ("hmin 20lp, growx").
    auto* column = makeChild<QWidget>(&content);
    auto* layout = makeChild<QVBoxLayout>(column);
    layout->setContentsMargins(0, 0, 0, 0);
    m_selectedLabel = makeChild<StyledLabel>(
        //: GeneralOptimizationDialog.lbl.paramsToOptimize
        column, tr("Parameters to optimize:"), StyledLabel::Style::BOLD);
    layout->addWidget(m_selectedLabel);
    m_table = makeChild<ParameterSelectionTable>(column, *m_tableModel);
    m_table->setMinimumSize(kTableMinWidth, kTableHeight);
    layout->addWidget(m_table, 1);
    m_description = makeChild<DescriptionArea>(column, kDescriptionRows, kDescriptionSize);
    m_description->setObjectName(QStringLiteral("selectedModifierDescription"));
    m_description->setExternalLauncher(m_services.externalLauncher());
    layout->addWidget(m_description);
    m_disableComponents.insert(m_disableComponents.end(),
                               {m_table, m_selectedLabel, m_description});
    return column;
}

QPushButton* GeneralOptimizationDialog::makeButton(QWidget& parent, const QString& text,
                                                   const QString& tip, const QString& name)
{
    auto* button = makeChild<QPushButton>(&parent, text);
    button->setObjectName(name);
    button->setToolTip(tip);
    // No default button (GUIUtil.setDisposableDialogOptions(this, null)): Enter clicks nothing.
    button->setAutoDefault(false);
    return button;
}

QWidget* GeneralOptimizationDialog::makeButtonColumn(QWidget& content)
{
    // "<- Add   " ("wrap para, sg button"), "   Delete ->" ("wrap para*2, sg button"), "Delete
    // all" ("wrap para, sg button"): one width.
    auto* column = makeChild<QWidget>(&content);
    auto* layout = makeChild<QVBoxLayout>(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_addButton       = makeButton(*column,
                                   QChar(0x2190) + QStringLiteral(" ") +
                                       //: GeneralOptimizationDialog.btn.add
                                       tr("Add") + QStringLiteral("   "),
                                   //: GeneralOptimizationDialog.btn.add.ttip
                                   tr("Add the selected parameter to the optimization"),
                                   QStringLiteral("addButton"));
    m_removeButton    = makeButton(*column,
                                   QStringLiteral("   ") +
                                       //: GeneralOptimizationDialog.btn.delete
                                       tr("Delete") + QStringLiteral(" ") + QChar(0x2192),
                                   //: GeneralOptimizationDialog.btn.delete.ttip
                                   tr("Delete the selected parameter from the optimization"),
                                   QStringLiteral("removeButton"));
    m_removeAllButton = makeButton(*column,
                                   //: GeneralOptimizationDialog.btn.deleteAll
                                   tr("Delete all"),
                                   //: GeneralOptimizationDialog.btn.deleteAll.ttip
                                   tr("Delete all parameters from the optimization"),
                                   QStringLiteral("removeAllButton"));
    const int width = std::max({m_addButton->sizeHint().width(), m_removeButton->sizeHint().width(),
                                m_removeAllButton->sizeHint().width()});
    layout->addStretch(1);
    for (QPushButton* const button : {m_addButton, m_removeButton, m_removeAllButton})
    {
        button->setMinimumWidth(width);
    }
    layout->addWidget(m_addButton);
    layout->addSpacing(kParagraphGap);
    layout->addWidget(m_removeButton);
    layout->addSpacing(2 * kParagraphGap);
    layout->addWidget(m_removeAllButton);
    layout->addStretch(1);
    m_disableComponents.insert(m_disableComponents.end(),
                               {m_addButton, m_removeButton, m_removeAllButton});
    return column;
}

QWidget* GeneralOptimizationDialog::makeAvailableColumn(QWidget& content)
{
    // "split 2, flowy": the label, the tree ("width 300lp, height 200lp, grow").
    auto* column = makeChild<QWidget>(&content);
    auto* layout = makeChild<QVBoxLayout>(column);
    layout->setContentsMargins(0, 0, 0, 0);
    m_availableLabel = makeChild<StyledLabel>(
        //: GeneralOptimizationDialog.lbl.availableParams
        column, tr("Available parameters:"), StyledLabel::Style::BOLD);
    layout->addWidget(m_availableLabel);
    m_tree = makeChild<SimulationModifierTree>(column, *m_treeModel);
    m_tree->setMinimumSize(kTreeWidth, kTreeHeight);
    layout->addWidget(m_tree, 1);
    m_disableComponents.insert(m_disableComponents.end(), {m_tree, m_availableLabel});
    return column;
}

QWidget* GeneralOptimizationDialog::makeOptionsBox(QWidget& content)
{
    QGroupBox* box = nullptr;
    //: GeneralOptimizationDialog.lbl.optimizationOpts
    QGridLayout& grid = makeTitledBox(content, tr("Optimization options"), box);
    box->setObjectName(QStringLiteral("optimizationOptions"));
    grid.setVerticalSpacing(kUnrelatedGap);
    QWidget& inner = *grid.parentWidget();

    //: GeneralOptimizationDialog.lbl.optimizeSim
    auto* simulationLabel = makeChild<QLabel>(&inner, tr("Optimize simulation:"));
    //: GeneralOptimizationDialog.lbl.optimizeSim.ttip
    const QString simulationTip = tr("Select which simulation to optimize");
    simulationLabel->setToolTip(simulationTip);
    m_simulationCombo = makeChild<QComboBox>(&inner);
    m_simulationCombo->setObjectName(QStringLiteral("simulationSelectionCombo"));
    m_simulationCombo->setToolTip(simulationTip);
    grid.addWidget(simulationLabel, 0, 0);
    grid.addWidget(m_simulationCombo, 0, 1);

    //: GeneralOptimizationDialog.lbl.optimizeValue
    auto* valueLabel = makeChild<QLabel>(&inner, tr("Optimized value:"));
    //: GeneralOptimizationDialog.lbl.optimizeValue.ttip
    const QString valueTip = tr("Select what value is to be optimized");
    valueLabel->setToolTip(valueTip);
    m_parameterCombo = makeChild<QComboBox>(&inner);
    m_parameterCombo->setObjectName(QStringLiteral("optimizationParameterCombo"));
    m_parameterCombo->setToolTip(valueTip);
    grid.addWidget(valueLabel, 1, 0);
    grid.addWidget(m_parameterCombo, 1, 1);

    //: GeneralOptimizationDialog.lbl.optimizeGoal
    m_goalLabel = makeChild<QLabel>(&inner, tr("Optimization goal:"));
    // OpenRocket bug 168: the tool tip is the label's own key's ".ttip" text, which OpenRocket
    // never reads (GeneralOptimizationDialog.java:398 gives the label's text as its tool tip).
    //: GeneralOptimizationDialog.lbl.optimizeGoal.ttip
    const QString goalTip = tr("Select the goal of the optimization");
    m_goalLabel->setToolTip(goalTip);
    m_goalCombo = makeChild<QComboBox>(&inner);
    m_goalCombo->setObjectName(QStringLiteral("optimizationGoalCombo"));
    m_goalCombo->setToolTip(goalTip);
    m_goalCombo->addItems({//: GeneralOptimizationDialog.goal.maximize
                           tr("Maximize value"),
                           //: GeneralOptimizationDialog.goal.minimize
                           tr("Minimize value"),
                           //: GeneralOptimizationDialog.goal.seek
                           tr("Seek value of")});
    grid.addWidget(m_goalLabel, 2, 0);
    grid.addWidget(m_goalCombo, 2, 1);

    // The sought value ("width 30lp"; Java's SpinnerEditor(spinner, 4) makes its editor four
    // columns wide, Qt's spin box is as wide as its values need) and its unit ("width 20lp");
    // shown only for "Seek value of", their place kept (MigLayout's hidemode 0).
    //: GeneralOptimizationDialog.lbl.optimizeGoalValue.ttip
    const QString seekTip = tr("Custom value to seek");
    m_seekSpinBox         = makeChild<UnitSpinBox>(&inner, m_seekValue);
    m_seekSpinBox->setObjectName(QStringLiteral("optimizationGoalSpinner"));
    m_seekSpinBox->setToolTip(seekTip);
    m_seekSpinBox->setMinimumWidth(kSeekSpinnerWidth);
    m_seekUnitSelector = makeChild<UnitSelector>(&inner, m_seekValue);
    m_seekUnitSelector->setObjectName(QStringLiteral("optimizationGoalUnitSelector"));
    m_seekUnitSelector->setToolTip(seekTip);
    m_seekUnitSelector->setMinimumWidth(kSeekUnitWidth);
    for (QWidget* const kept : std::initializer_list<QWidget*>{m_seekSpinBox, m_seekUnitSelector})
    {
        QSizePolicy policy = kept->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        kept->setSizePolicy(policy);
    }
    grid.addWidget(m_seekSpinBox, 2, 2);
    grid.addWidget(m_seekUnitSelector, 2, 3);
    grid.setColumnStretch(1, 1);

    m_disableComponents.insert(
        m_disableComponents.end(),
        {box, simulationLabel, m_simulationCombo, valueLabel, m_parameterCombo, m_goalLabel,
         m_goalCombo, m_seekSpinBox, m_seekUnitSelector});
    return box;
}

void GeneralOptimizationDialog::addStabilityRow(QGridLayout& grid, int row, QWidget& parent,
                                                const QString& text, const QString& tip,
                                                const std::shared_ptr<DoubleBinding>& limit,
                                                QCheckBox*& box, UnitSpinBox*& spinBox,
                                                UnitSelector*& unitSelector, const QString& name)
{
    box = makeChild<QCheckBox>(&parent, text);
    box->setObjectName(name + QStringLiteral("Selected"));
    box->setToolTip(tip);
    spinBox = makeChild<UnitSpinBox>(&parent, limit);
    spinBox->setObjectName(name + QStringLiteral("Spinner"));
    spinBox->setToolTip(tip);
    unitSelector = makeChild<UnitSelector>(&parent, limit);
    unitSelector->setObjectName(name + QStringLiteral("UnitSelector"));
    unitSelector->setToolTip(tip);
    grid.addWidget(box, row, 0);
    grid.addWidget(spinBox, row, 1);
    grid.addWidget(unitSelector, row, 2);
    m_disableComponents.insert(m_disableComponents.end(), {box, spinBox, unitSelector});
}

QWidget* GeneralOptimizationDialog::makeStabilityBox(QWidget& content)
{
    QGroupBox* box = nullptr;
    //: GeneralOptimizationDialog.lbl.requireStability
    QGridLayout& grid = makeTitledBox(content, tr("Required stability"), box);
    box->setObjectName(QStringLiteral("requiredStability"));
    grid.setVerticalSpacing(kUnrelatedGap);
    m_disableComponents.push_back(box);
    QWidget& inner = *grid.parentWidget();

    addStabilityRow(grid, 0, inner,
                    //: GeneralOptimizationDialog.lbl.requireMinStability
                    tr("Minimum stability:"),
                    //: GeneralOptimizationDialog.lbl.requireMinStability.ttip
                    tr("Require a minimum static stability margin for the design"),
                    m_minimumStability, m_minimumBox, m_minimumSpin, m_minimumUnit,
                    QStringLiteral("minimumStability"));
    m_minimumBox->setChecked(true);
    addStabilityRow(grid, 1, inner,
                    //: GeneralOptimizationDialog.lbl.requireMaxStability
                    tr("Maximum stability:"),
                    //: GeneralOptimizationDialog.lbl.requireMaxStability.ttip
                    tr("Require a maximum static stability margin for the design"),
                    m_maximumStability, m_maximumBox, m_maximumSpin, m_maximumUnit,
                    QStringLiteral("maximumStability"));
    grid.setColumnStretch(1, 1);
    // "wrap para" after the last row, at the box's bottom.
    grid.setRowStretch(2, 1);
    return box;
}

GeneralOptimizationDialog::StatusRow GeneralOptimizationDialog::addStatusRow(
    QGridLayout& grid, int row, QWidget& parent, const QString& text, const QString& tip,
    const QString& name)
{
    auto* label = makeChild<QLabel>(&parent, text);
    label->setToolTip(tip);
    auto* value = makeChild<QLabel>(&parent);
    value->setObjectName(name);
    value->setToolTip(tip);
    grid.addWidget(label, row, 0);
    grid.addWidget(value, row, 1);
    return {.label = label, .value = value};
}

QWidget* GeneralOptimizationDialog::makeFigureRow(QWidget& content)
{
    // The figure ("span, split, height 200lp, grow"), then the status panel ("wrap para*2").
    auto* row    = makeChild<QWidget>(&content);
    auto* layout = makeChild<QHBoxLayout>(row);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* holder   = makeChild<QWidget>(row);
    m_figureHolder = makeChild<QHBoxLayout>(holder);
    m_figureHolder->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(holder, 1);

    auto* status     = makeChild<QWidget>(row);
    auto* statusGrid = makeChild<QGridLayout>(status);
    statusGrid->setContentsMargins(0, 0, 0, 0);
    statusGrid->setHorizontalSpacing(kUnrelatedGap);
    statusGrid->setVerticalSpacing(kRelatedGap);
    m_bestValueLabel =
        addStatusRow(*statusGrid, 0, *status,
                     //: GeneralOptimizationDialog.status.bestValue
                     tr("Best value:"),
                     //: GeneralOptimizationDialog.status.bestValue.ttip
                     tr("Best optimization value found so far."), QStringLiteral("bestValueLabel"))
            .value;
    m_bestValueLabel->setMinimumWidth(kBestValueMinWidth);
    m_stepCountLabel = addStatusRow(*statusGrid, 1, *status,
                                    //: GeneralOptimizationDialog.status.stepCount
                                    tr("Step count:"),
                                    //: GeneralOptimizationDialog.status.stepCount.ttip
                                    tr("Number of optimization steps that have been performed."),
                                    QStringLiteral("stepCountLabel"))
                           .value;
    m_evaluationCountLabel =
        addStatusRow(*statusGrid, 2, *status,
                     //: GeneralOptimizationDialog.status.evalCount
                     tr("Evaluations:"),
                     //: GeneralOptimizationDialog.status.evalCount.ttip
                     tr("Total number of function evaluations (simulations) that have been "
                        "performed."),
                     QStringLiteral("evaluationCountLabel"))
            .value;
    m_stepSizeLabel =
        addStatusRow(*statusGrid, 3, *status,
                     //: GeneralOptimizationDialog.status.stepSize
                     tr("Step size:"),
                     //: GeneralOptimizationDialog.status.stepSize.ttip
                     tr("Current optimization step size (relative to the optimization parameter "
                        "ranges)"),
                     QStringLiteral("stepSizeLabel"))
            .value;
    statusGrid->setRowMinimumHeight(4, kParagraphGap);

    // The toggle ("span, growx, wrap para*2"), Plot path ("span, growx, wrap") and Save path.
    m_startButton = makeButton(*status, startText(), QString(), QStringLiteral("startButton"));
    m_startButton->setCheckable(true);
    statusGrid->addWidget(m_startButton, 5, 0, 1, 2);
    statusGrid->setRowMinimumHeight(6, 2 * kParagraphGap);
    m_plotButton = makeButton(*status,
                              //: GeneralOptimizationDialog.btn.plotPath
                              tr("Plot path"),
                              //: GeneralOptimizationDialog.btn.plotPath.ttip
                              tr("Plot the optimization path (one and two dimensional "
                                 "optimization only)"),
                              QStringLiteral("plotButton"));
    statusGrid->addWidget(m_plotButton, 7, 0, 1, 2);
    m_saveButton =
        makeButton(*status,
                   //: GeneralOptimizationDialog.btn.save
                   tr("Save path"),
                   //: GeneralOptimizationDialog.btn.save.ttip
                   tr("Save the results of the function evaluations (simulations) as a CSV file."),
                   QStringLiteral("saveButton"));
    statusGrid->addWidget(m_saveButton, 8, 0, 1, 2);
    statusGrid->setRowStretch(9, 1);
    layout->addWidget(status);
    m_disableComponents.insert(m_disableComponents.end(), {m_plotButton, m_saveButton});
    return row;
}

QWidget* GeneralOptimizationDialog::makeBottomRow(QWidget& content)
{
    // "span, split, gapright para, right", "gapright para, right", "right".
    auto* row    = makeChild<QWidget>(&content);
    auto* layout = makeChild<QHBoxLayout>(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addStretch(1);
    m_applyButton = makeButton(*row,
                               //: GeneralOptimizationDialog.btn.apply
                               tr("Apply optimization"),
                               //: GeneralOptimizationDialog.btn.apply.ttip
                               tr("Apply the optimization results to the rocket design"),
                               QStringLiteral("applyButton"));
    layout->addWidget(m_applyButton);
    layout->addSpacing(kParagraphGap);
    m_resetButton = makeButton(*row,
                               //: GeneralOptimizationDialog.btn.reset
                               tr("Reset"),
                               //: GeneralOptimizationDialog.btn.reset.ttip
                               tr("Reset the rocket design to the current rocket design"),
                               QStringLiteral("resetButton"));
    layout->addWidget(m_resetButton);
    layout->addSpacing(kParagraphGap);
    m_closeButton = makeButton(*row,
                               //: GeneralOptimizationDialog.btn.close
                               tr("Close"),
                               //: GeneralOptimizationDialog.btn.close.ttip
                               tr("Close the dialog without modifying the rocket design"),
                               QStringLiteral("closeButton"));
    layout->addWidget(m_closeButton);
    m_disableComponents.insert(m_disableComponents.end(), {m_applyButton, m_resetButton});
    return row;
}

void GeneralOptimizationDialog::showFigureOf(Rocket& rocket)
{
    // The figure of the rocket in a fitted scroll pane, fitted again after every change of the
    // rocket (as the design view's).
    if (m_figureScroll != nullptr)
    {
        m_figureHolder->removeWidget(m_figureScroll);
        m_figureScroll->hide();
        m_figureScroll->deleteLater();
    }
    QWidget& parent = *m_figureHolder->parentWidget();
    m_figure        = makeChild<RocketFigure>(&parent, rocket, m_services.preferences());
    m_figure->setObjectName(QStringLiteral("figure"));
    m_figureScroll = makeChild<ScaleScrollArea>(&parent, m_figure);
    m_figureScroll->setObjectName(QStringLiteral("figureScrollPane"));
    m_figureScroll->setMinimumHeight(kFigureHeight);
    m_figureScroll->setFitting(true);
    ScaleScrollArea* const scroll = m_figureScroll;
    connect(m_figure, &RocketFigure::rocketChanged, scroll,
            guarded([scroll] { scroll->updateScaling(); }, context()));
    m_figureHolder->addWidget(m_figureScroll);
}

void GeneralOptimizationDialog::connectWidgets()
{
    connect(m_addButton, &QPushButton::clicked, this,
            guarded([this] { addSelectedModifiers(); }, context()));
    connect(m_removeButton, &QPushButton::clicked, this,
            guarded([this] { removeSelectedModifiers(); }, context()));
    connect(m_removeAllButton, &QPushButton::clicked, this,
            guarded([this] { removeAllModifiers(); }, context()));
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this] { updateComponents(); }, context()));
    connect(m_tree->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this] { updateComponents(); }, context()));
    // The tree's double-click with one modifier selected adds it.
    connect(m_tree, &SimulationModifierTree::addRequested, this,
            guarded(
                [this](const std::vector<std::shared_ptr<SimulationModifier>>& modifiers) {
                    m_tableModel->addModifiers(modifiers);
                    clearHistory();
                },
                context()));
    // OpenRocket bug 164: a changed Minimum or Maximum clears the history too.
    connect(m_tableModel, &ParameterSelectionTableModel::rangeChanged, this,
            guarded([this] { clearHistory(); }, context()));

    connect(m_simulationCombo, &QComboBox::activated, this,
            guarded([this] { simulationChosen(); }, context()));
    connect(m_parameterCombo, &QComboBox::activated, this,
            guarded([this] { parameterChosen(); }, context()));
    connect(m_goalCombo, &QComboBox::activated, this, guarded([this] { goalChosen(); }, context()));

    // The stability limits' changes clear the history (Java's clearHistoryChangeListener); so do
    // the boxes' ticks (OpenRocket bug 164: Java's only update the components).
    for (const std::shared_ptr<DoubleBinding>& limit : {m_minimumStability, m_maximumStability})
    {
        m_stabilityConnections.emplace_back(limit->addChangeListener(
            [this] { Guard::run([this] { clearHistory(); }, context()); }));
        // The binding keeps its units alive: the spin box and the unit selector that share it are
        // destroyed after the dialog's members.
        static_cast<void>(limit->addChangeListener([units = m_stabilityUnits] { }));
    }
    for (const QCheckBox* const box : {m_minimumBox, m_maximumBox})
    {
        connect(box, &QCheckBox::toggled, this, guarded([this] { clearHistory(); }, context()));
    }

    connect(m_startButton, &QPushButton::clicked, this,
            guarded([this] { startButtonClicked(); }, context()));
    connect(m_plotButton, &QPushButton::clicked, this, guarded([this] { plotPath(); }, context()));
    connect(m_saveButton, &QPushButton::clicked, this, guarded([this] { savePath(); }, context()));
    connect(m_applyButton, &QPushButton::clicked, this,
            guarded([this] { applyDesign(); }, context()));
    connect(m_resetButton, &QPushButton::clicked, this,
            guarded([this] { resetDesign(); }, context()));
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
}

// ================================================================================ Java's methods

Simulation& GeneralOptimizationDialog::selectedSimulation() const
{
    const int index = m_simulationCombo->currentIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= m_simulations.size())
    {
        bug("Selected simulation is null: item count=" +
            std::to_string(m_simulationCombo->count()));
    }
    return *m_simulations[static_cast<std::size_t>(index)];
}

const OptimizableParameter& GeneralOptimizationDialog::selectedParameter() const
{
    const int index = m_parameterCombo->currentIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= m_parameters.size())
    {
        bug("No optimization parameter is selected");
    }
    return *m_parameters[static_cast<std::size_t>(index)];
}

GeneralOptimizationDialog::Goal GeneralOptimizationDialog::selectedGoal() const
{
    switch (m_goalCombo->currentIndex())
    {
        case 0:
            return Goal::MAXIMIZE;
        case 1:
            return Goal::MINIMIZE;
        case 2:
            return Goal::SEEK;
        default:
            bug("optimizationGoalCombo had invalid value: " +
                QtStrings::toUtf8(m_goalCombo->currentText()));
    }
}

const std::vector<std::shared_ptr<SimulationModifier>>&
GeneralOptimizationDialog::selectedModifiers() const
{
    return m_tableModel->modifiers();
}

void GeneralOptimizationDialog::setStartLockInterval(std::chrono::milliseconds interval)
{
    m_startLock.setInterval(interval);
}

std::chrono::milliseconds GeneralOptimizationDialog::startLockInterval() const noexcept
{
    return m_startLock.intervalAsDuration();
}

void GeneralOptimizationDialog::populateSimulations()
{
    // Java's populateSimulations(): "<name> (<configuration>)" of each simulation of the copy,
    // the item of the same text as before selected again, else the first.
    const QString current = m_simulationCombo->currentText();
    m_simulations         = m_documentCopy->getSimulations();
    QStringList names;
    for (const std::shared_ptr<Simulation>& simulation : m_simulations)
    {
        names.append(simulationName(
            QtStrings::fromUtf8(simulation->getName()),
            QtStrings::fromUtf8(
                simulation->getActiveConfiguration().getName(m_services.preferences()))));
    }
    m_simulationCombo->clear();
    m_simulationCombo->addItems(names);
    m_simulationCombo->setCurrentIndex(0);
    if (!current.isEmpty())
    {
        if (const qsizetype index = names.indexOf(current); index >= 0)
        {
            m_simulationCombo->setCurrentIndex(static_cast<int>(index));
        }
    }
}

void GeneralOptimizationDialog::populateParameters()
{
    // Java's populateParameters(): the parameter of the same text as before selected again; at
    // first "Apogee altitude" (MaximumAltitudeParameter.name).
    QString current = m_parameterCombo->currentText();
    if (m_parameterCombo->currentIndex() < 0)
    {
        //: MaximumAltitudeParameter.name
        current = OptimizationText::text("MaximumAltitudeParameter.name", "Apogee altitude");
    }
    QStringList names;
    for (const std::shared_ptr<const OptimizableParameter>& parameter : m_parameters)
    {
        names.append(OptimizationText::parameterName(*parameter));
    }
    m_parameterCombo->clear();
    m_parameterCombo->addItems(names);
    if (const qsizetype index = names.indexOf(current); index >= 0)
    {
        m_parameterCombo->setCurrentIndex(static_cast<int>(index));
    }
}

void GeneralOptimizationDialog::simulationChosen()
{
    // Java: clearHistory(); the table's current values are of the new simulation (Java's table
    // reads them at every paint).
    clearHistory();
    m_tableModel->refreshValues();
}

void GeneralOptimizationDialog::parameterChosen()
{
    // Java's two action listeners (Swing calls the later one first): updateSeekValueUnits(), then
    // clearHistory(), so that the best value's unit is the new parameter's.
    updateSeekValueUnits();
    clearHistory();
}

void GeneralOptimizationDialog::goalChosen()
{
    clearHistory();
}

void GeneralOptimizationDialog::updateSeekValueUnits()
{
    // Java: optimizationSeekValue.setUnitGroup(parameter's group), setValue(0), the unit
    // selector's model set again: here a new value of 0 in the group, its default unit current.
    m_seekValue =
        std::make_shared<DoubleBinding>(0.0, unitGroup(selectedParameter().getUnitGroup()));
    m_seekSpinBox->setBinding(m_seekValue);
    m_seekUnitSelector->setBinding(m_seekValue);
    // Java's clearHistoryChangeListener on the value: a change of the value or its unit.
    m_seekConnection = m_seekValue->addChangeListener(
        [this] { Guard::run([this] { clearHistory(); }, context()); });
}

void GeneralOptimizationDialog::clearHistory()
{
    // Reset the current optimization history and values. This does not reset the design.
    m_evaluationHistory.clear();
    m_optimizationPath.clear();
    m_bestValue       = std::numeric_limits<double>::quiet_NaN();
    m_bestValueUnit   = &m_seekUnitSelector->getSelectedUnit();
    m_stepCount       = 0;
    m_evaluationCount = 0;
    m_stepSize        = 0.5;
    updateCounters();
    updateComponents();
}

void GeneralOptimizationDialog::updateCounters()
{
    m_bestValueLabel->setText(QtStrings::fromUtf8(m_bestValueUnit->toStringUnit(m_bestValue)));
    m_stepCountLabel->setText(QString::number(m_stepCount));
    m_evaluationCountLabel->setText(QString::number(m_evaluationCount));
    m_stepSizeLabel->setText(QtStrings::defaultUnitText(UnitGroupId::RELATIVE, m_stepSize));
}

void GeneralOptimizationDialog::updateComponents()
{
    // Java's updateComponents(): every component enabled, the particular states, then every
    // component disabled while a run goes on.
    if (m_updating)
    {
        return;
    }
    m_updating = true;
    if (!m_running)
    {
        for (QWidget* const component : m_disableComponents)
        {
            setComponentEnabled(*component, true);
        }
    }

    // "Add": a modifier of the tree's selection not chosen yet.
    const std::vector<std::shared_ptr<SimulationModifier>> available = m_tree->selectedModifiers();
    m_addButton->setEnabled(!available.empty() && !m_tableModel->containsAll(available));
    // "Delete": a row of the table selected (Java: getSelectedRow() >= 0).
    const std::vector<std::shared_ptr<SimulationModifier>> chosen = m_table->selectedModifiers();
    m_removeButton->setEnabled(!chosen.empty());
    // "Delete all": a modifier chosen.
    m_removeAllButton->setEnabled(!m_tableModel->modifiers().empty());

    // The sought value: shown for "Seek value of".
    const bool seek = selectedGoal() == Goal::SEEK;
    m_seekSpinBox->setVisible(seek);
    m_seekUnitSelector->setVisible(seek);

    // The stability limits: as their boxes are ticked.
    m_minimumSpin->setFieldEnabled(m_minimumBox->isChecked());
    m_minimumUnit->setFieldEnabled(m_minimumBox->isChecked());
    m_maximumSpin->setFieldEnabled(m_maximumBox->isChecked());
    m_maximumUnit->setFieldEnabled(m_maximumBox->isChecked());

    // Plot path: a path of one or two dimensions; Save path: an evaluation.
    const std::size_t dimensions = m_tableModel->modifiers().size();
    m_plotButton->setEnabled(!m_optimizationPath.empty() && (dimensions == 1 || dimensions == 2));
    m_saveButton->setEnabled(!m_evaluationHistory.empty());

    if (m_running)
    {
        for (QWidget* const component : m_disableComponents)
        {
            setComponentEnabled(*component, false);
        }
    }

    // The description of the one selected row.
    m_description->setDescription(
        chosen.size() == 1 ? OptimizationText::modifierDescription(*chosen.front()) : QString());
    m_updating = false;
}

void GeneralOptimizationDialog::addSelectedModifiers()
{
    // The open editor committed first (Java stops the editing after the add; here the add resets
    // the table, which would drop the edit).
    m_table->commitEdit();
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers = m_tree->selectedModifiers();
    if (!modifiers.empty())
    {
        m_tableModel->addModifiers(modifiers);
        clearHistory();
    }
}

void GeneralOptimizationDialog::removeSelectedModifiers()
{
    const std::vector<std::shared_ptr<SimulationModifier>> modifiers = m_table->selectedModifiers();
    if (modifiers.empty())
    {
        return;
    }
    m_table->commitEdit();
    m_tableModel->removeModifiers(modifiers);
    clearHistory();
}

void GeneralOptimizationDialog::removeAllModifiers()
{
    m_tableModel->removeAll();
    clearHistory();
}

void GeneralOptimizationDialog::setStartButton(bool running)
{
    m_startButton->setChecked(running);
    m_startButton->setText(running ? stopText() : startText());
}

void GeneralOptimizationDialog::startButtonClicked()
{
    if (m_updating)
    {
        return;
    }
    if (m_running)
    {
        stopOptimization();
    }
    else
    {
        startOptimization();
    }
}

std::shared_ptr<const SimulationDomain> GeneralOptimizationDialog::stabilityDomain() const
{
    const bool minimumSelected = m_minimumBox->isChecked();
    const bool maximumSelected = m_maximumBox->isChecked();
    if (!minimumSelected && !maximumSelected)
    {
        return std::make_shared<IdentitySimulationDomain>();
    }
    // "Make minAbsolute/maxAbsolute consistent with each other to produce reasonable result in
    // plot tool tips." A limit in calibers is relative, any other absolute (SI).
    const auto limitOf = [](const DoubleBinding& limit, double& value, bool& absolute) {
        const Unit& unit = limit.getCurrentUnit();
        if (dynamic_cast<const CaliberUnit*>(&unit) != nullptr)
        {
            value    = unit.toUnit(limit.value());
            absolute = false;
        }
        else
        {
            value    = limit.value();
            absolute = true;
        }
    };
    double minimum     = 0.0;
    double maximum     = 0.0;
    bool   minAbsolute = false;
    bool   maxAbsolute = false;
    limitOf(*m_minimumStability, minimum, minAbsolute);
    limitOf(*m_maximumStability, maximum, maxAbsolute);
    if (!minimumSelected)
    {
        minimum     = std::numeric_limits<double>::quiet_NaN();
        minAbsolute = maxAbsolute;
    }
    if (!maximumSelected)
    {
        maximum     = std::numeric_limits<double>::quiet_NaN();
        maxAbsolute = minAbsolute;
    }
    return std::make_shared<StabilityDomain>(minimum, minAbsolute, maximum, maxAbsolute,
                                             m_services.preferences().getDefaultMach());
}

void GeneralOptimizationDialog::startOptimization()
{
    if (m_running)
    {
        return;
    }
    if (m_tableModel->modifiers().empty())
    {
        // A question runs an event loop, in which the dialog may go with its window.
        const QPointer<GeneralOptimizationDialog> self(this);
        m_services.prompts().showMessage(
            this, {.severity = UserPrompts::Severity::ERROR,
                   //: GeneralOptimizationDialog.error.selectParams.title
                   .title = tr("Select optimization parameters"),
                   //: GeneralOptimizationDialog.error.selectParams.text
                   .lines = QStringList{tr("First select some parameters to optimize from the "
                                           "available parameters.")}});
        if (self.isNull() || m_closed)
        {
            return;
        }
        setStartButton(false);
        return;
    }

    m_running = true;
    setStartButton(true);

    std::shared_ptr<const OptimizableParameter> parameter =
        m_parameters[static_cast<std::size_t>(m_parameterCombo->currentIndex())];
    std::shared_ptr<const OptimizationGoal> goal;
    switch (selectedGoal())
    {
        case Goal::MAXIMIZE:
            goal = std::make_shared<MaximizationGoal>();
            break;
        case Goal::MINIMIZE:
            goal = std::make_shared<MinimizationGoal>();
            break;
        case Goal::SEEK:
            goal = std::make_shared<ValueSeekGoal>(m_seekValue->value());
            break;
    }

    // The background worker over the chosen modifiers; it lets each of them initialize the
    // selected simulation of the copy and freezes its base (OpenRocket bug 163).
    auto* const worker = makeChild<OptimizationWorker>(
        this, *m_services.simulationExecutor(), m_jobWindow, std::move(parameter), std::move(goal),
        stabilityDomain(), std::span(m_tableModel->modifiers()));
    worker->setPurgeInterval(m_purgeInterval);
    // What a stopped worker hands over at its end is kept while no other run started (Java's
    // stopOptimization() leaves its worker's last hand-over to the dialog), never in a new run's
    // history, path and counters (see the class comment).
    connect(worker, &OptimizationWorker::functionEvaluated, this,
            guarded(
                [this, worker](const std::vector<FunctionEvaluationData>& evaluations) {
                    if (isOfAnotherRun(*worker))
                    {
                        return;
                    }
                    functionEvaluated(evaluations);
                },
                context()));
    connect(worker, &OptimizationWorker::optimizationStepTaken, this,
            guarded(
                [this, worker](const std::vector<OptimizationStepData>& steps) {
                    if (isOfAnotherRun(*worker))
                    {
                        return;
                    }
                    optimizationStepTaken(*worker, steps);
                },
                context()));
    connect(
        worker, &OptimizationWorker::done, this,
        guarded([this, worker](const std::optional<Error>& error) { workerDone(*worker, error); },
                context()));
    try
    {
        worker->start(selectedSimulation());
    }
    catch (...)
    {
        // A modifier that cannot initialize the simulation (Java: the button reset, then a
        // BugException); the run is reset too.
        disconnect(worker, nullptr, this, nullptr);
        worker->deleteLater();
        m_running = false;
        setStartButton(false);
        updateComponents();
        throw;
    }
    m_worker = worker;

    clearHistory();
    updateComponents();
}

void GeneralOptimizationDialog::stopOptimization()
{
    if (!m_running)
    {
        return;
    }
    // The first stop of a run stops its worker; its done() comes later and stops again.
    if (m_worker != nullptr && m_worker->isRunning())
    {
        m_worker->stop();
        m_worker = nullptr;
        return;
    }
    m_running = false;
    setStartButton(false);
    updateComponents();
}

// ========================================================================= the worker's hand-overs

void GeneralOptimizationDialog::functionEvaluated(
    const std::vector<FunctionEvaluationData>& evaluations)
{
    for (const FunctionEvaluationData& evaluation : evaluations)
    {
        // Java's LinkedHashMap.put(): a point already there keeps its place, its data replaced.
        const FunctionEvaluationData* const found =
            OptimizationPlotModel::findEvaluation(m_evaluationHistory, evaluation.point);
        const auto place = std::ranges::find_if(
            m_evaluationHistory,
            [found](const FunctionEvaluationData& kept) { return &kept == found; });
        if (place != m_evaluationHistory.end())
        {
            *place = evaluation;
        }
        else
        {
            m_evaluationHistory.push_back(evaluation);
        }
        ++m_evaluationCount;
    }
    updateCounters();
}

void GeneralOptimizationDialog::optimizationStepTaken(
    const OptimizationWorker& worker, const std::vector<OptimizationStepData>& steps)
{
    // The starting point, then every new point, on the path.
    if (m_optimizationPath.empty())
    {
        m_optimizationPath.push_back(steps.front().oldPoint);
    }
    for (const OptimizationStepData& step : steps)
    {
        m_optimizationPath.push_back(step.newPoint);
    }

    // The best value: the parameter's value at the newest point.
    const OptimizationStepData&         latest   = steps.back();
    const OptimizationPoint&            newPoint = latest.newPoint;
    const FunctionEvaluationData* const value =
        OptimizationPlotModel::findEvaluation(m_evaluationHistory, newPoint);
    m_bestValue = value != nullptr && value->parameterValue.has_value()
                      ? value->parameterValue->getValue()
                      : std::numeric_limits<double>::quiet_NaN();

    // The newest point written into the selected simulation of the copy (its figure, the table's
    // current values and Apply follow it; the run reads its frozen base).
    Simulation&                                             simulation = selectedSimulation();
    const std::vector<std::shared_ptr<SimulationModifier>>& modifiers  = worker.modifiers();
    for (std::size_t i = 0; i < newPoint.dim() && i < modifiers.size(); ++i)
    {
        if (const Result<void> modified = modifiers[i]->modify(simulation, newPoint.get(i));
            !modified.has_value())
        {
            bug("Simulation modifier failed to modify the base simulation modifier=" +
                modifiers[i]->getName() + ": " + modified.error().message);
        }
    }
    m_figure->refresh();
    m_tableModel->refreshValues();

    m_stepCount += static_cast<int>(steps.size());
    m_stepSize = latest.stepSize;
    updateCounters();
}

bool GeneralOptimizationDialog::isOfAnotherRun(const OptimizationWorker& worker) const noexcept
{
    return m_worker != nullptr && m_worker != &worker;
}

void GeneralOptimizationDialog::workerDone(OptimizationWorker&         worker,
                                           const std::optional<Error>& error)
{
    if (isOfAnotherRun(worker))
    {
        // A stopped run, whose successor runs (see the class comment).
        dropWorker(worker);
        return;
    }
    if (error.has_value())
    {
        const QPointer<GeneralOptimizationDialog> self(this);
        m_services.prompts().showMessage(
            this, {.severity = UserPrompts::Severity::ERROR,
                   //: GeneralOptimizationDialog.error.optimizationFailure.title
                   .title = tr("Optimization failed"),
                   //: GeneralOptimizationDialog.error.optimizationFailure.text
                   .lines = QStringList{tr("The optimization failed to run:"),
                                        QtStrings::fromUtf8(error->message)}});
        if (self.isNull() || m_closed)
        {
            return;
        }
    }
    m_worker = nullptr;
    stopOptimization();
    dropWorker(worker);

    // "Disable the start/stop button for a short while after ending the simulation to prevent
    // accidentally starting a new optimization when trying to stop it."
    m_startButton->setEnabled(false);
    m_startLock.start();
    updateComponents();
}

void GeneralOptimizationDialog::dropWorker(OptimizationWorker& worker)
{
    disconnect(&worker, nullptr, this, nullptr);
    worker.stop();
    worker.deleteLater();
}

void GeneralOptimizationDialog::end()
{
    if (m_closed)
    {
        return;
    }
    m_closed = true;
    m_startLock.stop();
    // OpenRocket bug 160: whatever closes the dialog stops its run, and nothing of the run reaches
    // the closed dialog (Java's Escape and close button left the worker running into a disposed
    // dialog). Every worker: the run's and a stopped one not done yet.
    for (OptimizationWorker* const worker :
         findChildren<OptimizationWorker*>(Qt::FindDirectChildrenOnly))
    {
        dropWorker(*worker);
    }
    m_worker  = nullptr;
    m_running = false;
}

void GeneralOptimizationDialog::done(int result)
{
    // Inside an event handler (Close, Escape, the window's close): a failure is reported, and the
    // dialog closes all the same.
    Guard::run([this] { end(); }, context());
    QDialog::done(result);
}

void GeneralOptimizationDialog::closeEvent(QCloseEvent* event)
{
    Guard::run([this] { end(); }, context());
    QDialog::closeEvent(event);
}

// ================================================================================== the results

void GeneralOptimizationDialog::plotPath()
{
    // Java: new OptimizationPlotDialog(path, history, selectedModifiers, the parameter, the goal's
    // unit, the stability units (unused there), this).setVisible(true).
    OptimizationPlotDialog::showPlot(
        m_services,
        OptimizationPlotDialog::plotModel(
            m_optimizationPath, m_evaluationHistory, m_tableModel->modifiers(), selectedParameter(),
            m_seekUnitSelector->getSelectedUnit(), selectedSimulation().getRocket()),
        *this);
}

void GeneralOptimizationDialog::savePath()
{
    if (m_evaluationHistory.empty())
    {
        bug("evaluation history is empty");
    }
    UserPrompts& prompts     = m_services.prompts();
    Preferences& preferences = m_services.preferences();

    // A SaveFileChooser with the CSV filter (and the accept-all filter it keeps) in the default
    // directory, and the CsvOptionPanel of GeneralOptimizationDialog with its comment option.
    UserPrompts::SaveFileRequest request;
    request.nameFilters = QStringList{FileNames::csvFilter(), FileNames::allFilesFilter()};
    if (const std::optional<std::filesystem::path> directory = preferences.getDefaultDirectory())
    {
        request.directory = *directory;
    }
    request.refuseIllegalNames = true;
    request.csvOptions =
        CsvOptionPreferences::load(preferences, CsvOptionPreferences::kGeneralOptimizationDialog,
                                   CsvOptionPreferences::kGeneralOptimizationDialogOptionCount);
    request.csvBaseClassName  = std::string(CsvOptionPreferences::kGeneralOptimizationDialog);
    request.csvCommentOptions = {
        {//: GeneralOptimizationDialog.export.header
         .text = tr("Include header line"),
         //: GeneralOptimizationDialog.export.header.ttip
         .toolTip = tr("Include a header line as the first line containing the field "
                       "descriptions.")}};

    // A question runs an event loop, in which the dialog may go with its window.
    const QPointer<GeneralOptimizationDialog>        alive(this);
    const std::optional<UserPrompts::SaveFileAnswer> answer = prompts.askSaveFile(this, request);
    if (alive.isNull() || !answer.has_value())
    {
        return;
    }
    if (!answer->csvOptions.has_value())
    {
        bug("The file question of Save path answered no CSV options");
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
            return;
        }
    }
    const CsvOptionValues& options = *answer->csvOptions;
    if (options.commentOptions.size() !=
        CsvOptionPreferences::kGeneralOptimizationDialogOptionCount)
    {
        bug("The file question of Save path answered another number of comment options");
    }
    const bool includeHeader =
        options.commentOptions[CsvOptionPreferences::kOptimizationHeaderOption];
    // csvOptions.storePreferences(); Java's Save path stores no default directory.
    CsvOptionPreferences::store(preferences, CsvOptionPreferences::kGeneralOptimizationDialog,
                                options);

    if (const Result<void> written = writeTextFile(file, pathText(options, includeHeader));
        !written.has_value())
    {
        // FileHelper.errorWriting().
        prompts.showMessage(this, {.severity = UserPrompts::Severity::ERROR,
                                   //: error.writing.title
                                   .title = tr("Error writing file"),
                                   //: error.writing.desc
                                   .lines = {tr("An error occurred while writing to the file:"),
                                             QtStrings::fromUtf8(written.error().message)}});
    }
}

std::string GeneralOptimizationDialog::pathText(const CsvOptionValues& options,
                                                bool                   includeHeader) const
{
    if (m_evaluationHistory.empty())
    {
        bug("evaluation history is empty");
    }
    const std::string separator = QtStrings::toUtf8(options.fieldSeparator);
    const bool        stability = m_minimumBox->isChecked() || m_maximumBox->isChecked();
    const Unit&       goalUnit  = m_seekUnitSelector->getSelectedUnit();

    std::string text;
    if (includeHeader)
    {
        // Write header
        text += QtStrings::toUtf8(options.commentCharacter);
        for (int row = 0; row < m_tableModel->rowCount(); ++row)
        {
            // getRelatedObject().toString() + ": " + getName(): the table's Parameter column.
            const QModelIndex parameter =
                m_tableModel->index(row, ParameterSelectionTableModel::kParameterColumn);
            text += QtStrings::toUtf8(parameter.data().toString()) + " / " +
                    m_tableModel->unitOf(row).getUnit() + separator;
        }
        if (stability)
        {
            //: GeneralOptimizationDialog.export.stability
            text += QtStrings::toUtf8(tr("Stability")) + " / " +
                    stabilityOf(m_evaluationHistory.front()).getUnit().getUnit() + separator;
        }
        text += QtStrings::toUtf8(OptimizationText::parameterName(selectedParameter())) + " / " +
                goalUnit.getUnit() + '\n';
    }
    for (const FunctionEvaluationData& evaluation : m_evaluationHistory)
    {
        appendPathRow(text, evaluation, separator, stability, goalUnit);
    }
    return text;
}

void GeneralOptimizationDialog::applyDesign()
{
    // "TODO: MEDIUM: Apply also potential changes to simulations": the rocket alone.
    const std::unique_ptr<Rocket> source =
        selectedSimulation().getRocket().copyRocketWithOriginalId();
    Rocket& destination = m_baseDocument->getRocket();
    // The replaced components live until the change event has been heard (as Rocket::
    // loadFrom()): its listeners let go of them then. Declared before the undo step: they go
    // after it.
    std::vector<std::unique_ptr<RocketComponent>> replaced;
    //: GeneralOptimizationDialog.undoText
    m_baseDocument->startUndo(QtStrings::toUtf8(tr("Apply optimization")));
    destination.freeze();
    try
    {
        // Remove all children
        while (destination.getChildCount() > 0)
        {
            replaced.push_back(destination.removeChild(0));
        }
        // Move all children to the destination rocket
        while (source->getChildCount() > 0)
        {
            destination.addChild(source->removeChild(0));
        }
    }
    catch (...)
    {
        endApply(destination);
        throw;
    }
    // Java's figure.repaint() repaints the working copy's figure, which Apply does not change.
    endApply(destination);
}

void GeneralOptimizationDialog::endApply(Rocket& destination)
{
    try
    {
        destination.thaw();
    }
    catch (...)
    {
        // Java's finally skips stopUndo() then; the undo step is ended all the same here (an
        // undo step left open refuses every later one).
        m_baseDocument->stopUndo();
        throw;
    }
    m_baseDocument->stopUndo();
}

void GeneralOptimizationDialog::resetDesign()
{
    // A Minimum or a Maximum being typed goes to the new copy's modifier (Java: the click takes
    // the focus, terminateEditOnFocusLost).
    m_table->commitEdit();
    clearHistory();

    // The previous copy lives as long as the figure that showed it, which goes later (a queued
    // update of it may still come; and the figure stays should anything below fail): the
    // connection to the figure's destruction holds the copy.
    const std::shared_ptr<const OpenRocketDocument> previous(
        std::exchange(m_documentCopy, m_baseDocument->copy()));
    connect(m_figure, &QObject::destroyed, m_figure, [previous] { });

    loadOptimizationParameters();
    // Replace selected modifiers with corresponding new modifiers: the equal one of the new
    // copy's tree (Java: indexOf() in the list of the component, which is gone when the design no
    // longer has it), with the Minimum and the Maximum of the old one.
    const std::vector<std::shared_ptr<SimulationModifier>> originals = m_tableModel->modifiers();
    loadSimulationModifiers();
    std::vector<std::shared_ptr<SimulationModifier>> selected;
    for (const std::shared_ptr<SimulationModifier>& original : originals)
    {
        if (std::shared_ptr<SimulationModifier> updated = m_treeModel->findModifier(*original);
            updated != nullptr)
        {
            updated->setMinValue(original->getMinValue());
            updated->setMaxValue(original->getMaxValue());
            selected.push_back(std::move(updated));
        }
    }
    m_tableModel->setModifiers(std::move(selected));

    // Update selectable simulations and parameters; Java's setSelectedIndex() answers each
    // choice (the history cleared, the table's current values of the new copy; the sought value
    // 0 in the parameter's unit group).
    populateSimulations();
    simulationChosen();
    populateParameters();
    parameterChosen();

    // OpenRocket bug 165: the figure shows the new working copy. Java's, made once, kept showing
    // the previous copy, which no later run changed.
    showFigureOf(selectedSimulation().getRocket());
}

}  // namespace QtRocket::Gui
