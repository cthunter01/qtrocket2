#pragma once

#include <QObject>
#include <QWidget>

#include "QtRocket/gui/dialogs/plot/TypedPlotPanel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/plot/SimulationPlotConfiguration.h"

namespace QtRocket::Gui
{

/// The plot configuration panel of the simulations' plot tab (OpenRocket's PlotPanel<
/// FlightDataType, FlightDataBranch, FlightDataTypeGroup, SimulationPlotConfiguration,
/// SimulationPlotTypeSelector>, swing gui/plot/): GenericPlotPanel over a
/// SimulationPlotConfiguration (TypedPlotPanel) of flight data types (FlightDataTypeAdapter), with
/// the X axis line. Its controls and edits are GenericPlotPanel's (see its class comment);
/// SimulationPlotPanel is the tab itself, with the flight events and the rows' looks.
///
/// Its X and Y types are FlightDataTypes, given as the DataTypes the generic panel holds
/// (typesX(), typesY(); FlightDataTypeAdapter::dataTypes() converts a vector of them); its domain
/// type combo box (domainTypeSelector()) and rows (PlotTypeSelector) are those of the flight data
/// types, with their convenience selectedType().
///
/// Deviations from OpenRocket: those of GenericPlotPanel.
class PlotPanel : public TypedPlotPanel<SimulationPlotConfiguration>
{
    Q_OBJECT

public:
    /// The panel of Java's PlotPanel(typesX, typesY, customConfiguration, presets,
    /// defaultConfiguration, null, null), built at once without extra widgets: the X axis types
    /// @p typesX and the Y axis types @p typesY (FlightDataTypes, in the order the
    /// DataTypeComboBoxes take them), the preset box's @p presets, the last of them the custom
    /// configuration, and the configuration to start from, @p defaultConfiguration
    /// (setConfiguration()). Its questions (the limit of the rows) go through @p services'
    /// prompts. No row is shown before updatePlots() (Java's PlotPanel calls it only from its
    /// subclass).
    /// @throws BugError when @p typesX, @p typesY or @p presets is empty, or holds a null type or
    /// a type that is no FlightDataType
    PlotPanel(const GuiServices& services, DataTypes typesX, DataTypes typesY,
              Configurations presets, const SimulationPlotConfiguration& defaultConfiguration,
              QWidget* parent = nullptr);
    ~PlotPanel() override;
    PlotPanel(const PlotPanel&)            = delete;
    PlotPanel& operator=(const PlotPanel&) = delete;
    PlotPanel(PlotPanel&&)                 = delete;
    PlotPanel& operator=(PlotPanel&&)      = delete;

protected:
    /// The panel of the public constructor, its controls made but not laid out: the subclass makes
    /// its extra widgets, then calls build().
    PlotPanel(DeferredBuild deferred, const GuiServices& services, DataTypes typesX,
              DataTypes typesY, Configurations presets,
              const SimulationPlotConfiguration& defaultConfiguration, QWidget* parent);
};

}  // namespace QtRocket::Gui
