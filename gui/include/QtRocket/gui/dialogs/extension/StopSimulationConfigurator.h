#pragma once

#include <QCoreApplication>

#include "QtRocket/gui/dialogs/extension/AbstractSimulationExtensionConfigurator.h"

namespace QtRocket
{
class Simulation;
class SimulationExtension;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SimulationExtensionConfiguratorDialog;

/// The Stop Simulation extension's configurator (OpenRocket's StopSimulationConfigurator, swing
/// simulation/extension/example/): three count rows bound to the extension (StopSimulation), each a
/// label, an integer spin box showing the locale's group separators ("5,000") and a slider over the
/// row's bounds (SimulationExtensionConfiguratorDialog::addCountRow()), named after the property
/// (Java's IntegerModel names): "Report Rate:" (ReportRate, 0 to 1000), "Stop Step:" (StopStep, 0
/// to 50000) and "Stop Time:" (StopTime, 0 to 1000 s). The labels are OpenRocket's hard-coded
/// English, through tr().
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 170: a stored count outside its row's bounds (a design file's, which the
///   extension takes as it is: a Report Rate of 2000, a Stop Step of 60000) opens the dialog with
///   the spin box showing the count and the slider at the bound it passed (IntSlider), and a move
///   or a step brings the count in. Java's slider model refuses such a value
///   (IllegalArgumentException "invalid range properties"), and the configurator cannot be opened.
/// - The extension's setters emit changed() (StopSimulation; Java's fire nothing), so that the
///   fields follow a change made elsewhere, as Air-start's and Roll Control's do.
class StopSimulationConfigurator final : public AbstractSimulationExtensionConfigurator
{
    Q_DECLARE_TR_FUNCTIONS(StopSimulationConfigurator)

public:
    /// The rows' bounds (Java: addRow(prompt, fieldName, min, max)).
    static constexpr int kReportRateMax = 1000;
    static constexpr int kStopStepMax   = 50000;
    static constexpr int kStopTimeMax   = 1000;

    /// Whether @p extension is a StopSimulation.
    [[nodiscard]] bool supports(const SimulationExtension& extension) const override;

protected:
    void buildConfigurationComponent(SimulationExtension& extension, const Simulation& simulation,
                                     SimulationExtensionConfiguratorDialog& dialog) const override;
};

}  // namespace QtRocket::Gui
