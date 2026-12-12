#pragma once

#include <cstddef>
#include <optional>

#include <QObject>
#include <QWidget>

#include "QtRocket/gui/dialogs/plot/TypedPlotPanel.h"
#include "QtRocket/plot/CAPlotConfiguration.h"

namespace QtRocket
{
class CADomainDataType;
class DataType;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CAComponentChooser;
class CAPlotTypeSelector;
class GuiServices;
class PlotTypeSelector;

/// The Plot tab of the component analysis' Plot / Export tab (OpenRocket's CAPlotPanel, swing
/// gui/dialogs/componentanalysis/): the plot configuration panel (GenericPlotPanel through
/// TypedPlotPanel<CAPlotConfiguration>, over CADataTypeAdapter) of what the component analysis'
/// plot shows, without the X axis line (Java's addXAxisSelector() adds nothing: the Plot / Export
/// tab's "X axis configuration" box chooses the domain, setXAxis()).
///
/// - The X types: the domain parameter selected when the panel is made (Java:
///   CAPlotPanel.create(): { parent.getSelectedParameter() }), the Y types those the Plot / Export
///   tab offers (the data types that have components).
/// - The presets: CAPlotConfiguration::defaultConfigurations() ("Total CD vs. Mach number") and
///   the custom configuration (CAPlotConfiguration::customConfiguration(), "Custom"). The first
///   configuration is the one kept from the last dialog of the design, else the preset. OpenRocket
///   keeps a default configuration that its plots update (DEFAULT_CONFIGURATION,
///   setDefaultConfiguration()), but nothing calls CAPlotPanel.setDefaultConfiguration(), so the
///   default is always the preset; so here (no PlotDefaults entry).
/// - The rows: CAPlotTypeSelectors, each made with the row's components retained for its type
///   (CAComponentChooser::retainValid(); a row without components gets the rocket), which the
///   configuration takes (Java's selector writes them into the configuration from its
///   constructor). A row's components chosen in the chooser, or kept when its type changes, go
///   into the configuration (Java's addSelectionListeners() override, unless modifying).
///
/// Deviations from OpenRocket: as GenericPlotPanel's; doPlot() is the Plot / Export tab's
/// (ComponentAnalysisPlotExportPanel::doPlot(): it owns the sweep), which takes the configuration
/// with retainValidComponents() first (OpenRocket bug 132); the presets' names are shown without
/// their HTML ("Total CD vs. Mach number", decision O-M7-18), where Java's combo box renders the
/// subscript (the rows' type boxes show their names without it in both: CADataTypeAdapter, Java's
/// CAPlotTypeSelector.getDisplayString()).
class CAPlotPanel final : public TypedPlotPanel<CAPlotConfiguration>
{
    Q_OBJECT

public:
    /// The panel of the domain parameter @p domainType (the X type) and the Y types @p typesY,
    /// starting from @p initialConfiguration (nullopt: the preset), its components chosen with
    /// @p chooser (which, with @p services, must outlive it). Shows the configuration at once.
    CAPlotPanel(const GuiServices& services, const CAComponentChooser& chooser,
                const CADomainDataType& domainType, DataTypes typesY,
                const std::optional<CAPlotConfiguration>& initialConfiguration, QWidget* parent);
    ~CAPlotPanel() override;
    CAPlotPanel(const CAPlotPanel&)            = delete;
    CAPlotPanel& operator=(const CAPlotPanel&) = delete;
    CAPlotPanel(CAPlotPanel&&)                 = delete;
    CAPlotPanel& operator=(CAPlotPanel&&)      = delete;

    /// The plot's domain becomes @p type and the configuration "Custom" (Java: setXAxis(), the
    /// X axis box's choice); nothing while the panel sets its controls itself.
    void setXAxis(const CADomainDataType& type);

    /// Every row's components retained for its type now (CAComponentChooser::retainValid():
    /// a component removed or made inactive since it was chosen is dropped, a row left with none
    /// gets the rocket; OpenRocket bug 132), in the configuration and the rows' names.
    void retainValidComponents();

    /// Row @p index as the CAPlotTypeSelector it is.
    /// @throws BugError when there is no row @p index
    [[nodiscard]] CAPlotTypeSelector& caSelector(std::size_t index) const;

protected:
    [[nodiscard]] PlotTypeSelector* createSelector(std::size_t index, const DataType& type,
                                                   const Unit& unit, int axis,
                                                   QWidget* parent) override;
    void addSelectionListeners(PlotTypeSelector& selector, std::size_t index) override;

private:
    const CAComponentChooser* m_chooser;
};

}  // namespace QtRocket::Gui
