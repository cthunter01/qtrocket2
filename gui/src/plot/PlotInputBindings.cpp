#include "QtRocket/gui/plot/PlotInputBindings.h"

#include <array>
#include <cstddef>
#include <vector>

#include <Qt>

#include <rocketplot/InputBindings.h>
#include <rocketplot/Legend.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/enums.h>

namespace QtRocket::Gui
{

namespace
{

/// The modifier keys rocketplot's bindings tell apart (InputBindings::action() compares Shift,
/// Ctrl, Alt and Meta exactly).
constexpr std::array<Qt::KeyboardModifier, 4> kBindingKeys{Qt::ShiftModifier, Qt::ControlModifier,
                                                           Qt::AltModifier, Qt::MetaModifier};

/// Every combination of kBindingKeys, none held first.
[[nodiscard]] std::vector<Qt::KeyboardModifiers> allKeyCombinations()
{
    std::vector<Qt::KeyboardModifiers> combinations;
    const std::size_t                  count = std::size_t{1} << kBindingKeys.size();
    combinations.reserve(count);
    for (std::size_t subset = 0; subset < count; ++subset)
    {
        Qt::KeyboardModifiers modifiers = Qt::NoModifier;
        for (std::size_t key = 0; key < kBindingKeys.size(); ++key)
        {
            if ((subset & (std::size_t{1} << key)) != 0)
            {
                modifiers |= kBindingKeys.at(key);
            }
        }
        combinations.push_back(modifiers);
    }
    return combinations;
}

}  // namespace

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
    // OpenRocket's left drag pans and its wheel zooms both axes whatever keys are held: every
    // combination of the keys rocketplot tells apart (it matches them exactly), and no box zoom.
    for (const Qt::KeyboardModifiers modifiers : allKeyCombinations())
    {
        bindings.bind(Gesture::DRAG, Qt::LeftButton, modifiers, PlotAction::PAN);
        bindings.bind(Gesture::WHEEL, modifiers, PlotAction::ZOOM);
    }
    return bindings;
}

void PlotInputBindings::setLandingChart(rocketplot::PlotWidget& plot)
{
    plot.setInputBindings(landingChart());
    plot.setContextMenuPolicy(Qt::NoContextMenu);
}

}  // namespace QtRocket::Gui
