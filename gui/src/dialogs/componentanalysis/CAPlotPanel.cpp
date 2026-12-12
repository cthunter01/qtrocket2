#include "QtRocket/gui/dialogs/componentanalysis/CAPlotPanel.h"

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChoice.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotTypeSelector.h"
#include "QtRocket/gui/dialogs/plot/PlotTypeSelector.h"
#include "QtRocket/gui/dialogs/plot/TypedPlotPanel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/CADataTypeAdapter.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the panel's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("Component analysis");
}

/// The presets of the preset box: CAPlotConfiguration.DEFAULT_CONFIGURATIONS, then the custom
/// configuration (CAPlotPanel.PRESET_ARRAY).
[[nodiscard]] std::vector<CAPlotConfiguration> caPresets()
{
    std::vector<CAPlotConfiguration> presets = CAPlotConfiguration::defaultConfigurations();
    presets.push_back(CAPlotConfiguration::customConfiguration());
    return presets;
}

/// The first configuration: the one kept, else the preset (Java's DEFAULT_CONFIGURATION, never
/// updated: CAPlotPanel.setDefaultConfiguration() has no caller).
[[nodiscard]] CAPlotConfiguration firstConfiguration(
    const std::optional<CAPlotConfiguration>& initialConfiguration)
{
    if (initialConfiguration.has_value())
    {
        return *initialConfiguration;
    }
    return CAPlotConfiguration::defaultConfigurations().front();
}

/// @p type as the CADataType it is.
[[nodiscard]] const CADataType& caType(const DataType& type)
{
    const auto* const result = dynamic_cast<const CADataType*>(&type);
    QTROCKET_ASSERT(result != nullptr);
    return *result;
}

/// The components of @p components, none for none chosen.
[[nodiscard]] std::span<const Uuid> chosen(const CAPlotConfiguration::Components& components)
{
    if (!components.has_value())
    {
        return {};
    }
    return *components;
}

}  // namespace

CAPlotPanel::CAPlotPanel(const GuiServices& services, const CAComponentChooser& chooser,
                         const CADomainDataType& domainType, DataTypes typesY,
                         const std::optional<CAPlotConfiguration>& initialConfiguration,
                         QWidget*                                  parent)
  : TypedPlotPanel(DeferredBuild{}, services, CADataTypeAdapter::instance(), XAxisLine::NONE,
                   DataTypes{&domainType}, std::move(typesY), caPresets(),
                   firstConfiguration(initialConfiguration), parent),
    m_chooser(&chooser)
{
    setObjectName(QStringLiteral("plotTab"));
    build({});
    // The preset's name holds HTML ("<html>Total C<sub>D</sub> vs. Mach number</html>"), which
    // Java's combo box renders; here, as in the other combo boxes, its tags are removed
    // (decision O-M7-18).
    QComboBox& presets = configurationSelector();
    for (int index = 0; index < presets.count(); ++index)
    {
        presets.setItemText(index, QtStrings::fromUtf8(Strings::removeHtmlTags(
                                       QtStrings::toUtf8(presets.itemText(index)))));
    }
    // The panel's buttons click nothing on Enter in the component analysis dialog.
    newYAxisButton().setAutoDefault(false);
    updatePlots();
}

CAPlotPanel::~CAPlotPanel() = default;

void CAPlotPanel::setXAxis(const CADomainDataType& type)
{
    if (isModifying())
    {
        return;
    }
    configuration().setDomainAxisType(type);
    setToCustom();
}

void CAPlotPanel::retainValidComponents()
{
    CAPlotConfiguration& plotted = configuration();
    for (std::size_t row = 0; row < plotted.getDataCount(); ++row)
    {
        const CADataType& type = plotted.getType(row);
        std::vector<Uuid> kept = m_chooser->retainValid(type, chosen(plotted.getComponents(row)));
        if (row < selectorCount())
        {
            caSelector(row).componentChoice().setChoice(type, kept);
        }
        plotted.setPlotDataComponents(row, std::move(kept));
    }
}

CAPlotTypeSelector& CAPlotPanel::caSelector(std::size_t index) const
{
    auto* const row = dynamic_cast<CAPlotTypeSelector*>(&selector(index));
    QTROCKET_ASSERT(row != nullptr);
    return *row;
}

PlotTypeSelector* CAPlotPanel::createSelector(std::size_t index, const DataType& type,
                                              const Unit& unit, int axis, QWidget* parent)
{
    // CAPlotTypeSelector's constructor: updateSelectedComponents() of the row's components
    // (retainValidComponentsOrRocket() for the components of the type), written into the
    // configuration.
    const CADataType& rowType = caType(type);
    std::vector<Uuid> components =
        m_chooser->retainValid(rowType, chosen(configuration().getComponents(index)));
    configuration().setPlotDataComponents(index, components);
    return makeChild<CAPlotTypeSelector>(parent, index, rowType, &unit, axis, typesY(), *m_chooser,
                                         std::move(components));
}

void CAPlotPanel::addSelectionListeners(PlotTypeSelector& selector, std::size_t index)
{
    TypedPlotPanel::addSelectionListeners(selector, index);
    auto* const row = dynamic_cast<CAPlotTypeSelector*>(&selector);
    QTROCKET_ASSERT(row != nullptr);
    // The selector's own ActionListener on its type box (CAPlotTypeSelector's constructor), which
    // Swing calls after the panel's ItemListener: the components the new type keeps.
    connect(&row->typeSelector(), &DataTypeComboBox::selectedTypeChanged, row,
            guarded([row] { row->typeChanged(); }, context()));
    // addSelectionListeners(): the row's components into the configuration, unless modifying.
    connect(row, &CAPlotTypeSelector::componentsSelected, this,
            guarded(
                [this, row, index] {
                    if (isModifying())
                    {
                        return;
                    }
                    configuration().setPlotDataComponents(index, row->selectedComponents());
                },
                context()));
}

}  // namespace QtRocket::Gui
