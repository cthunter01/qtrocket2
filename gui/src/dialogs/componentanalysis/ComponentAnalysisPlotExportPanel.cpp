#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CADomainRange.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotPanel.h"
#include "QtRocket/gui/dialogs/plot/GenericPlotPanel.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/gui/widgets/CADataTypeAdapter.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the tab's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("Component analysis");
}

/// MigLayout's unrelated gap ("unrel"), px.
constexpr int kUnrelatedGap = 12;

/// The index of @p type in CADomainDataType::allDomainTypes().
[[nodiscard]] std::size_t domainIndex(const CADomainDataType& type)
{
    const std::span<const CADomainDataType* const> all = CADomainDataType::allDomainTypes();
    for (std::size_t index = 0; index < all.size(); ++index)
    {
        if (all[index] == &type)
        {
            return index;
        }
    }
    bug("A domain type that is none of CADomainDataType::allDomainTypes()");
}

/// Java's getValidTypes(): the types of CADataType.ALL_TYPES that have components.
[[nodiscard]] std::vector<const CADataType*> validTypes(const CAComponentChooser& chooser)
{
    std::vector<const CADataType*> types;
    for (const CADataType* const type : CADataType::allTypes())
    {
        if (!chooser.offered(*type).empty())
        {
            types.push_back(type);
        }
    }
    return types;
}

/// A source of the range's value read by @p get and written by @p set (Java: DoubleModel(type,
/// "Min") over the domain type's getMin() and setMin()).
[[nodiscard]] DoubleSource rangeSource(double (CADomainRange::*get)() const noexcept,
                                       void (CADomainRange::*set)(double) noexcept)
{
    return DoubleSource::ofObject<CADomainRange>({
        .get = [get](const CADomainRange& range) { return std::invoke(get, range); },
        .set = [set](CADomainRange& range, const double& value) { std::invoke(set, range, value); },
    });
}

/// Selects @p unit for @p binding when it is one of its group (a kept unit; null keeps it).
void applyUnit(DoubleBinding& binding, const Unit* unit)
{
    if (unit != nullptr && binding.getUnitGroup().contains(*unit))
    {
        binding.setCurrentUnit(*unit);
    }
}

/// Whether @p left and @p right are configurations of the same name, domain, domain unit and
/// rows, their components included.
[[nodiscard]] bool sameConfiguration(const CAPlotConfiguration& left,
                                     const CAPlotConfiguration& right)
{
    if (left.getName() != right.getName() || left.getNameKey() != right.getNameKey() ||
        &left.getDomainAxisType() != &right.getDomainAxisType() ||
        &left.getDomainAxisUnit() != &right.getDomainAxisUnit() ||
        left.getDataCount() != right.getDataCount())
    {
        return false;
    }
    for (std::size_t row = 0; row < left.getDataCount(); ++row)
    {
        if (&left.getType(row) != &right.getType(row) ||
            &left.getUnit(row) != &right.getUnit(row) || left.getAxis(row) != right.getAxis(row) ||
            left.getComponents(row) != right.getComponents(row))
        {
            return false;
        }
    }
    return true;
}

}  // namespace

// ------------------------------------------------------------------------------------ Ranges

ComponentAnalysisPlotExportPanel::Ranges::Ranges()
{
    for (const CADomainDataType* const type : CADomainDataType::allDomainTypes())
    {
        m_ranges.emplace_back(*type);
    }
}

const CADomainRange& ComponentAnalysisPlotExportPanel::Ranges::of(
    const CADomainDataType& type) const
{
    return m_ranges.at(domainIndex(type));
}

CADomainRange& ComponentAnalysisPlotExportPanel::Ranges::of(const CADomainDataType& type)
{
    return m_ranges.at(domainIndex(type));
}

// ---------------------------------------------------------------------------------- Settings

bool ComponentAnalysisPlotExportPanel::Settings::operator==(const Settings& other) const
{
    const bool sameConfigurations =
        plotConfiguration.has_value() == other.plotConfiguration.has_value() &&
        (!plotConfiguration.has_value() ||
         sameConfiguration(*plotConfiguration, *other.plotConfiguration));
    return selectedParameter == other.selectedParameter && selectedTab == other.selectedTab &&
           sameConfigurations && exportSettings == other.exportSettings &&
           minUnit == other.minUnit && maxUnit == other.maxUnit && deltaUnit == other.deltaUnit;
}

// ------------------------------------------------------------------------------------- panel

ComponentAnalysisPlotExportPanel::ComponentAnalysisPlotExportPanel(
    OpenRocketDocument& document, CAParameters& parameters, AerodynamicCalculator& calculator,
    Rocket& rocket, const GuiServices& services, const std::optional<Settings>& initialSettings,
    const Ranges& ranges, QWidget* parent)
  : QWidget(parent),
    m_document(&document),
    m_parameters(&parameters),
    m_rocket(&rocket),
    m_services(services),
    m_sweep(parameters, calculator, rocket),
    m_chooser(document, parameters, services.preferences()),
    m_scope(*this, nullptr)
{
    setObjectName(QStringLiteral("plotExportTab"));
    // Java: MigLayout("fill, height 500px!").
    setMinimumHeight(kHeight);
    m_types = validTypes(m_chooser);
    for (const CADomainDataType* const type : CADomainDataType::allDomainTypes())
    {
        m_ranges.push_back(std::make_unique<RangeEditing>(ranges.of(*type)));
    }
    makeRangeBindings();

    auto* layout = makeChild<QVBoxLayout>(this);

    // ======== Top panel ========
    addTopPanel(*layout, initialSettings);

    // ======== Tabbed pane ========
    addTabbedPane(*layout, initialSettings);

    // Create the OK button
    //: SimulationConfigDialog.btn.plot
    m_okButton = makeChild<QPushButton>(this, tr("Plot"));
    m_okButton->setObjectName(QStringLiteral("okButton"));
    m_okButton->setAutoDefault(false);
    m_okButton->hide();
    connect(m_okButton, &QPushButton::clicked, this, guarded([this] { ok(); }, context()));

    // Update the OK button text based on the selected tab
    connect(m_tabs, &QTabWidget::currentChanged, this,
            guarded([this] { updateOkButton(); }, context()));
    if (initialSettings.has_value() && initialSettings->selectedTab >= 0 &&
        initialSettings->selectedTab < m_tabs->count())
    {
        m_tabs->setCurrentIndex(initialSettings->selectedTab);
    }
    updateOkButton();

    // The parameter selector's action, and the plot configuration's listener (Java's
    // addPlotConfigurationListener(this)), from now on.
    connect(m_parameterSelector, &QComboBox::activated, this,
            guarded([this] { parameterSelected(); }, context()));
    connect(m_plotTab, &GenericPlotPanel::configurationChanged, this,
            guarded([this] { plotConfigurationChanged(); }, context()));
}

ComponentAnalysisPlotExportPanel::~ComponentAnalysisPlotExportPanel()
{
    // The bindings' widgets may outlive the ranges they edit (Qt deletes the children later).
    m_scope.release();
}

void ComponentAnalysisPlotExportPanel::addTabbedPane(QVBoxLayout&                   layout,
                                                     const std::optional<Settings>& initialSettings)
{
    m_tabs = makeChild<QTabWidget>(this);
    m_tabs->setObjectName(QStringLiteral("tabbedPane"));
    layout.addWidget(m_tabs, 1);

    //// Plot data
    m_plotTab = makeChild<CAPlotPanel>(
        m_tabs, m_services, m_chooser, selectedParameter(), CADataTypeAdapter::dataTypes(m_types),
        initialSettings.has_value() ? initialSettings->plotConfiguration : std::nullopt);
    //: CAPlotExportDialog.tab.Plot
    m_tabs->addTab(m_plotTab, tr("Plot"));

    //// Export data
    m_exportTab = makeChild<CAExportPanel>(m_tabs, *this, m_types,
                                           initialSettings.has_value()
                                               ? std::optional(initialSettings->exportSettings)
                                               : std::nullopt);
    //: CAPlotExportDialog.tab.Export
    m_tabs->addTab(m_exportTab, tr("Export"));
}

void ComponentAnalysisPlotExportPanel::makeRangeBindings()
{
    const std::span<const CADomainDataType* const> all = CADomainDataType::allDomainTypes();
    for (std::size_t index = 0; index < all.size(); ++index)
    {
        const CADomainDataType&                type      = *all[index];
        RangeEditing&                          editing   = *m_ranges.at(index);
        const std::shared_ptr<ObjectSelection> selection = m_scope.keepContext(
            ObjectSelection::make<CADomainRange>(editing.range, editing.changed));
        // updateModels(): Min and Max over [the type's minimum, maximum] (OpenRocket bug 130: the
        // default range, not the values written last), Delta at least the smallest step.
        editing.min = m_scope.make<DoubleBinding>(
            selection, rangeSource(&CADomainRange::getMin, &CADomainRange::setMin),
            type.getUnitGroup(),
            DoubleBinding::Options{.min = type.getMin(), .max = type.getMax()});
        editing.max = m_scope.make<DoubleBinding>(
            selection, rangeSource(&CADomainRange::getMax, &CADomainRange::setMax),
            type.getUnitGroup(),
            DoubleBinding::Options{.min = type.getMin(), .max = type.getMax()});
        editing.delta = m_scope.make<DoubleBinding>(
            selection, rangeSource(&CADomainRange::getDelta, &CADomainRange::setDelta),
            type.getUnitGroup(), DoubleBinding::Options{.min = type.getMinDelta()});
        // Set the mutual dependencies
        editing.min->setMaxBinding(editing.max);
        editing.max->setMinBinding(editing.min);
    }
}

ComponentAnalysisPlotExportPanel::RangeEditing& ComponentAnalysisPlotExportPanel::editingOf(
    const CADomainDataType& type) const
{
    return *m_ranges.at(domainIndex(type));
}

void ComponentAnalysisPlotExportPanel::addTopPanel(QVBoxLayout&                   layout,
                                                   const std::optional<Settings>& initialSettings)
{
    //: CAPlotExportDialog.XAxisConfiguration
    auto* topPanel = makeChild<QGroupBox>(this, tr("X axis configuration"));
    topPanel->setObjectName(QStringLiteral("topPanel"));
    auto* topLayout = makeChild<QHBoxLayout>(topPanel);
    topLayout->setSpacing(kUnrelatedGap);

    // Domain parameter selector ("top, split 2"; the box "top, growx")
    auto* xAxisCell   = makeChild<QWidget>(topPanel);
    auto* xAxisLayout = makeChild<QHBoxLayout>(xAxisCell);
    xAxisLayout->setContentsMargins(0, 0, 0, 0);
    //: CAPlotExportDialog.lbl.XAxis
    xAxisLayout->addWidget(makeChild<QLabel>(xAxisCell, tr("X axis:")), 0, Qt::AlignTop);
    m_parameterSelector = makeChild<QComboBox>(xAxisCell);
    m_parameterSelector->setObjectName(QStringLiteral("parameterSelector"));
    //: CAPlotExportDialog.lbl.XAxis.ttip
    m_parameterSelector->setToolTip(tr("The X axis (domain type) for the parameter sweep."));
    for (const CADomainDataType* const type : CADomainDataType::allDomainTypes())
    {
        m_parameterSelector->addItem(caDataTypeText(*type));
    }
    const CADomainDataType& initialParameter =
        initialSettings.has_value() && initialSettings->selectedParameter != nullptr
            ? *initialSettings->selectedParameter
            : CADomainDataType::get(CADataTypeId::MACH);
    m_parameterSelector->setCurrentIndex(static_cast<int>(domainIndex(initialParameter)));
    xAxisLayout->addWidget(m_parameterSelector, 1, Qt::AlignTop);
    topLayout->addWidget(xAxisCell, 1, Qt::AlignTop);

    // The spinners and unit selectors of the selected parameter's range, its units the kept ones
    // (Java: updateModels(), then setCurrentUnit() of the settings' units).
    const RangeEditing& shown = editingOf(initialParameter);
    m_minSpinner              = makeChild<UnitSpinBox>(topPanel, shown.min);
    m_maxSpinner              = makeChild<UnitSpinBox>(topPanel, shown.max);
    m_deltaSpinner            = makeChild<UnitSpinBox>(topPanel, shown.delta);
    m_minUnitSelector         = makeChild<UnitSelector>(topPanel, shown.min);
    m_maxUnitSelector         = makeChild<UnitSelector>(topPanel, shown.max);
    m_deltaUnitSelector       = makeChild<UnitSelector>(topPanel, shown.delta);
    showSelectedRange();
    if (initialSettings.has_value())
    {
        applyUnit(*shown.min, initialSettings->minUnit);
        applyUnit(*shown.max, initialSettings->maxUnit);
        applyUnit(*shown.delta, initialSettings->deltaUnit);
    }

    auto* minMaxPanel  = makeChild<QWidget>(topPanel);
    auto* minMaxLayout = makeChild<QGridLayout>(minMaxPanel);
    minMaxLayout->setContentsMargins(0, 0, 0, 0);
    // Min value
    //: CAPlotExportDialog.lbl.MinValue
    minMaxLayout->addWidget(makeChild<QLabel>(minMaxPanel, tr("Minimum:")), 0, 0);
    m_minSpinner->setObjectName(QStringLiteral("minSpinner"));
    //: CAPlotExportDialog.lbl.MinValue.ttip
    m_minSpinner->setToolTip(tr("Minimum value for the parameter sweep."));
    minMaxLayout->addWidget(m_minSpinner, 0, 1);
    m_minUnitSelector->setObjectName(QStringLiteral("minUnitSelector"));
    minMaxLayout->addWidget(m_minUnitSelector, 0, 2);
    // Max value
    //: CAPlotExportDialog.lbl.MaxValue
    minMaxLayout->addWidget(makeChild<QLabel>(minMaxPanel, tr("Maximum:")), 1, 0);
    m_maxSpinner->setObjectName(QStringLiteral("maxSpinner"));
    //: CAPlotExportDialog.lbl.MaxValue.ttip
    m_maxSpinner->setToolTip(tr("Maximum value for the parameter sweep."));
    minMaxLayout->addWidget(m_maxSpinner, 1, 1);
    m_maxUnitSelector->setObjectName(QStringLiteral("maxUnitSelector"));
    minMaxLayout->addWidget(m_maxUnitSelector, 1, 2);
    minMaxLayout->setColumnStretch(1, 1);
    topLayout->addWidget(minMaxPanel, 1, Qt::AlignTop);

    // Step size ("top, split 2"; the spinner "top, growx", the unit "top")
    auto* deltaCell   = makeChild<QWidget>(topPanel);
    auto* deltaLayout = makeChild<QHBoxLayout>(deltaCell);
    deltaLayout->setContentsMargins(0, 0, 0, 0);
    //: CAPlotExportDialog.lbl.Delta
    deltaLayout->addWidget(makeChild<QLabel>(deltaCell, tr("Step size:")), 0, Qt::AlignTop);
    m_deltaSpinner->setObjectName(QStringLiteral("deltaSpinner"));
    //: CAPlotExportDialog.lbl.Delta.ttip
    m_deltaSpinner->setToolTip(tr("Step size (increments) for the parameter sweep."));
    deltaLayout->addWidget(m_deltaSpinner, 1, Qt::AlignTop);
    m_deltaUnitSelector->setObjectName(QStringLiteral("deltaUnitSelector"));
    deltaLayout->addWidget(m_deltaUnitSelector, 0, Qt::AlignTop);
    topLayout->addWidget(deltaCell, 1, Qt::AlignTop);

    layout.addWidget(topPanel);
}

void ComponentAnalysisPlotExportPanel::showSelectedRange()
{
    // updateModels(): new models over the type's range, in the default units; the spinners and
    // unit selectors take them.
    const RangeEditing& shown = editingOf(selectedParameter());
    for (const std::shared_ptr<DoubleBinding>& binding : {shown.min, shown.max, shown.delta})
    {
        binding->setCurrentUnit(binding->getUnitGroup().getDefaultUnit());
    }
    m_minSpinner->setBinding(shown.min);
    m_maxSpinner->setBinding(shown.max);
    m_deltaSpinner->setBinding(shown.delta);
    m_minUnitSelector->setBinding(shown.min);
    m_maxUnitSelector->setBinding(shown.max);
    m_deltaUnitSelector->setBinding(shown.delta);
}

void ComponentAnalysisPlotExportPanel::parameterSelected()
{
    showSelectedRange();
    if (m_plotTab != nullptr)
    {
        m_plotTab->setXAxis(selectedParameter());
    }
}

void ComponentAnalysisPlotExportPanel::plotConfigurationChanged()
{
    // onPlotConfigurationChanged(): parameterSelector.setSelectedItem(the domain), whose action
    // Java's JComboBox fires whether the item changed or not.
    const auto* const domain = m_plotTab->getConfiguration().getDomainAxisType().asDomainType();
    QTROCKET_ASSERT(domain != nullptr);
    m_parameterSelector->setCurrentIndex(static_cast<int>(domainIndex(*domain)));
    parameterSelected();
}

void ComponentAnalysisPlotExportPanel::updateOkButton()
{
    switch (m_tabs->currentIndex())
    {
        case kPlotIndex:
            //: SimulationConfigDialog.btn.plot
            m_okButton->setText(tr("Plot"));
            break;
        case kExportIndex:
            //: SimulationConfigDialog.btn.export
            m_okButton->setText(tr("Export"));
            break;
        default:
            break;
    }
}

const CADomainDataType& ComponentAnalysisPlotExportPanel::selectedParameter() const
{
    const std::span<const CADomainDataType* const> all   = CADomainDataType::allDomainTypes();
    const int                                      index = m_parameterSelector->currentIndex();
    QTROCKET_ASSERT(index >= 0 && static_cast<std::size_t>(index) < all.size());
    return *all[static_cast<std::size_t>(index)];
}

const std::shared_ptr<DoubleBinding>& ComponentAnalysisPlotExportPanel::minBinding() const
{
    return editingOf(selectedParameter()).min;
}

const std::shared_ptr<DoubleBinding>& ComponentAnalysisPlotExportPanel::maxBinding() const
{
    return editingOf(selectedParameter()).max;
}

const std::shared_ptr<DoubleBinding>& ComponentAnalysisPlotExportPanel::deltaBinding() const
{
    return editingOf(selectedParameter()).delta;
}

std::optional<CADataBranch> ComponentAnalysisPlotExportPanel::runParameterSweep()
{
    const CADomainDataType& domainType = selectedParameter();
    const CADomainRange&    range      = editingOf(domainType).range;
    Result<CADataBranch>    branch     = [this, &domainType, &range] {
        const WaitCursor wait;
        return m_sweep.sweep(domainType, range.getMin(), range.getMax(), range.getDelta());
    }();
    if (!branch.has_value())
    {
        // A stage selection the force analysis cannot handle (OpenRocket bug 135).
        m_services.prompts().showMessage(this,
                                         {.severity = UserPrompts::Severity::ERROR,
                                          //: ComponentAnalysisDialog.componentanalysis
                                          .title = tr("Component analysis"),
                                          .lines = {QtStrings::fromUtf8(branch.error().message)}});
        return std::nullopt;
    }
    return std::move(*branch);
}

void ComponentAnalysisPlotExportPanel::doPlot()
{
    std::optional<CADataBranch> branch = runParameterSweep();
    if (!branch.has_value())
    {
        return;
    }
    // OpenRocket bug 132: the components removed or made inactive since they were chosen go.
    m_plotTab->retainValidComponents();
    CAPlotDialog::showPlot(
        m_services,
        CAPlotDialog::plotModel(std::move(*branch), m_plotTab->getConfiguration(), *m_rocket),
        *window());
}

bool ComponentAnalysisPlotExportPanel::doExport()
{
    return m_exportTab->doExport();
}

void ComponentAnalysisPlotExportPanel::ok()
{
    // A spinner's pending edit, which Java's focus loss commits when the button is clicked.
    m_scope.commitAll();
    if (m_tabs->currentIndex() == kPlotIndex)
    {
        doPlot();
    }
    else if (m_tabs->currentIndex() == kExportIndex)
    {
        static_cast<void>(doExport());
    }
}

ComponentAnalysisPlotExportPanel::Settings ComponentAnalysisPlotExportPanel::settings() const
{
    const RangeEditing& shown = editingOf(selectedParameter());
    return Settings{.selectedParameter = &selectedParameter(),
                    .selectedTab       = m_tabs->currentIndex(),
                    .plotConfiguration = m_plotTab->getConfiguration(),
                    .exportSettings    = m_exportTab->settings(),
                    .minUnit           = &shown.min->getCurrentUnit(),
                    .maxUnit           = &shown.max->getCurrentUnit(),
                    .deltaUnit         = &shown.delta->getCurrentUnit()};
}

ComponentAnalysisPlotExportPanel::Ranges ComponentAnalysisPlotExportPanel::ranges() const
{
    Ranges kept;
    for (const CADomainDataType* const type : CADomainDataType::allDomainTypes())
    {
        kept.of(*type) = editingOf(*type).range;
    }
    return kept;
}

void ComponentAnalysisPlotExportPanel::storePreferences() const
{
    m_exportTab->storePreferences(m_services.preferences());
}

}  // namespace QtRocket::Gui
