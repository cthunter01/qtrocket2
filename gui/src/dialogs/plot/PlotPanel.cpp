#include "QtRocket/gui/dialogs/plot/PlotPanel.h"

#include <utility>

#include <QWidget>

#include "QtRocket/gui/dialogs/plot/GenericPlotPanel.h"
#include "QtRocket/gui/dialogs/plot/TypedPlotPanel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/widgets/FlightDataTypeAdapter.h"
#include "QtRocket/plot/SimulationPlotConfiguration.h"

namespace QtRocket::Gui
{

namespace
{

/// @p types, checked: FlightDataTypes (or null, which GenericPlotPanel refuses).
/// @throws BugError when one is of another kind
[[nodiscard]] GenericPlotPanel::DataTypes flightTypes(GenericPlotPanel::DataTypes types)
{
    static_cast<void>(FlightDataTypeAdapter::flightDataTypes(types));
    return types;
}

}  // namespace

PlotPanel::PlotPanel(const GuiServices& services, DataTypes typesX, DataTypes typesY,
                     Configurations                     presets,
                     const SimulationPlotConfiguration& defaultConfiguration, QWidget* parent)
  : PlotPanel(DeferredBuild{}, services, std::move(typesX), std::move(typesY), std::move(presets),
              defaultConfiguration, parent)
{
    build({});
}

PlotPanel::PlotPanel(DeferredBuild deferred, const GuiServices& services, DataTypes typesX,
                     DataTypes typesY, Configurations presets,
                     const SimulationPlotConfiguration& defaultConfiguration, QWidget* parent)
  : TypedPlotPanel(deferred, services, FlightDataTypeAdapter::instance(), XAxisLine::SHOWN,
                   flightTypes(std::move(typesX)), flightTypes(std::move(typesY)),
                   std::move(presets), defaultConfiguration, parent)
{
}

PlotPanel::~PlotPanel() = default;

}  // namespace QtRocket::Gui
