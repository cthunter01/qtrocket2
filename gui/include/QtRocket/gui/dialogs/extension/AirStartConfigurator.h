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

/// The Air-start extension's configurator (OpenRocket's AirStartConfigurator, swing
/// simulation/extension/example/): two number rows bound to the extension (AirStart), each a label,
/// a spin box, a unit selector and a slider
/// (SimulationExtensionConfiguratorDialog::addNumberRow()), named after the property (Java's
/// DoubleModel names):
/// - "Launch altitude:" (LaunchAltitude), a distance from 0, its slider from 0 to 1000 m;
/// - "Launch velocity:" (LaunchVelocity), a velocity from 0, its slider from 0 to 150 m/s.
/// The labels are OpenRocket's hard-coded English, through tr().
///
/// Deviation from OpenRocket: each spin box ends at its number's range (AirStart::
/// kLaunchAltitudeRange, 1000000 m, and kLaunchVelocityRange, 10000 m/s: the user's decision
/// U-M4-7, Java's minima with the maxima of QtRocket's ranges); Java's has no maximum, and a run of
/// a number beyond the range is refused (Simulation::validateInputs()).
class AirStartConfigurator final : public AbstractSimulationExtensionConfigurator
{
    Q_DECLARE_TR_FUNCTIONS(AirStartConfigurator)

public:
    /// The ends of the sliders (Java: getSliderModel(0, 1000) and getSliderModel(0, 150)), SI
    /// units.
    static constexpr double kAltitudeSliderMax = 1000;
    static constexpr double kVelocitySliderMax = 150;

    /// Whether @p extension is an AirStart.
    [[nodiscard]] bool supports(const SimulationExtension& extension) const override;

protected:
    void buildConfigurationComponent(SimulationExtension& extension, const Simulation& simulation,
                                     SimulationExtensionConfiguratorDialog& dialog) const override;
};

}  // namespace QtRocket::Gui
