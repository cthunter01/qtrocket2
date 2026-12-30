#pragma once

#include <memory>
#include <span>

#include <QPointer>

#include "QtRocket/gui/main/MainWindow.h"

namespace QtRocket
{
class Simulation;
}  // namespace QtRocket

/// What runs simulations for the user over a design window does to the window's background
/// estimate of the flight (figure/BackgroundSimulation, decision O-M4-16): the pause that lasts
/// while its dialog is open and the cancel that its request carries. The Simulations tab takes
/// both (SimulationPanel::BackgroundRuns, which the WindowManager fills), and so does Print design
/// info (main/PrintDesignInfo).
namespace QtRocket::Gui
{

/// A run dialog's cancel of its window's background estimate (UserPrompts::
/// RunSimulationsRequest::cancelBackgroundRuns, SimulationPanel::BackgroundRuns::cancel):
/// MainWindow::cancelBackgroundRuns(), nothing once the window is gone.
struct CancelTheEstimate
{
    QPointer<MainWindow> window;

    void operator()(std::span<const std::shared_ptr<Simulation>> simulations) const
    {
        if (const MainWindow* const shown = window.data(); shown != nullptr)
        {
            shown->cancelBackgroundRuns(simulations);
        }
    }
};

/// A dialog's pause of its window's background estimate (SimulationPanel::BackgroundRuns::pause):
/// MainWindow::pauseBackgroundRuns(), nothing once the window is gone. Each pause (true) is ended
/// (false) once, also when an exception leaves the dialog.
struct PauseTheEstimate
{
    QPointer<MainWindow> window;

    void operator()(bool paused) const
    {
        if (MainWindow* const shown = window.data(); shown != nullptr)
        {
            shown->pauseBackgroundRuns(paused);
        }
    }
};

}  // namespace QtRocket::Gui
