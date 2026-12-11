#include "QtRocket/gui/plot/PlotInputBindings.h"

#include <Qt>

#include <rocketplot/InputBindings.h>
#include <rocketplot/Legend.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/enums.h>

namespace QtRocket::Gui
{

rocketplot::InputBindings PlotInputBindings::chartPanel()
{
    using rocketplot::Gesture;
    using rocketplot::PlotAction;
    rocketplot::InputBindings bindings = rocketplot::InputBindings::defaults();
    // A ChartPanel's drag draws the zoom rectangle; rocketplot's drag pans, Shift + drag zooms to
    // a box: swapped.
    bindings.bind(Gesture::DRAG, Qt::LeftButton, Qt::NoModifier, PlotAction::BOX_ZOOM);
    bindings.bind(Gesture::DRAG, Qt::LeftButton, Qt::ShiftModifier, PlotAction::PAN);
    return bindings;
}

rocketplot::InputBindings PlotInputBindings::simulationChart()
{
    rocketplot::InputBindings bindings = chartPanel();
    // A ChartPanel pans with Ctrl held (its pan mask) where its plot is pannable, as the
    // simulation plots are.
    bindings.bind(rocketplot::Gesture::DRAG, Qt::LeftButton, Qt::ControlModifier,
                  rocketplot::PlotAction::PAN);
    // OpenRocket bug 47: Ctrl and the wheel zoom the x axis alone, as chartPanel() (rocketplot's
    // defaults) binds them already; SimulationChart's wheel handler zooms both axes.
    return bindings;
}

rocketplot::InputBindings PlotInputBindings::none()
{
    return {};
}

void PlotInputBindings::setNoInteraction(rocketplot::PlotWidget& plot)
{
    plot.setInputBindings(none());
    plot.setContextMenuPolicy(Qt::NoContextMenu);
    plot.legend()->setInteractive(false);
    plot.setCrosshairEnabled(false);
}

void PlotInputBindings::setReadoutOnly(rocketplot::PlotWidget& plot)
{
    plot.setInputBindings(none());
    plot.setContextMenuPolicy(Qt::NoContextMenu);
    plot.legend()->setInteractive(false);
    // ChartPanel's tool tips: the readout follows the crosshair on the data.
    plot.setCrosshairMode(rocketplot::CrosshairMode::SNAP);
    plot.setCrosshairEnabled(true);
}

rocketplot::InputBindings PlotInputBindings::landingChart()
{
    using rocketplot::Gesture;
    using rocketplot::PlotAction;
    rocketplot::InputBindings bindings = rocketplot::InputBindings::defaults();
    // OpenRocket's left drag pans whatever keys are held: no box zoom.
    for (const Qt::KeyboardModifier modifier :
         {Qt::NoModifier, Qt::ShiftModifier, Qt::ControlModifier})
    {
        bindings.bind(Gesture::DRAG, Qt::LeftButton, modifier, PlotAction::PAN);
    }
    // Its wheel zooms both axes whatever keys are held.
    for (const Qt::KeyboardModifier modifier :
         {Qt::NoModifier, Qt::ShiftModifier, Qt::ControlModifier})
    {
        bindings.bind(Gesture::WHEEL, modifier, PlotAction::ZOOM);
    }
    return bindings;
}

void PlotInputBindings::setLandingChart(rocketplot::PlotWidget& plot)
{
    plot.setInputBindings(landingChart());
    plot.setContextMenuPolicy(Qt::NoContextMenu);
}

}  // namespace QtRocket::Gui
