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

/// The Roll Control extension's configurator (OpenRocket's RollControlConfigurator, swing
/// simulation/extension/example/), bound to the extension (RollControl):
/// - "Control FinSet Name:" and a text field (finSetName, spanning the other columns) of the fin
///   set's name (RollControl::setControlFinName()), committed through a TextCommitter;
/// - the number rows (SimulationExtensionConfiguratorDialog::addNumberRow(), named after the
///   property, Java's DoubleModel names) "Start Time:" (StartTime, a short time from 0 to 1200 s),
///   "Desired Roll Rate:" (SetPoint, a roll rate from -10 to 10 rad/s), "Max Fin Turn Rate:"
///   (FinRate, a roll rate from 0 to 10 rad/s) and "Max Fin Angle:" (MaxFinAngle, an angle from 0
///   to FinSet::kMaxCantRadians, 15 degrees);
/// - "PID parameters:" a quarter of an inch below (Java: "newline 0.25in"), then the three hints
///   "At M=0.3 KP oscillation threshold ..." indented (Java: "gapbefore indent"), each over the
///   four columns;
/// - the number rows "KP (Proportional):" (KP, a coefficient from 0 to 0.02) and "KI
///   (Integrated):" (KI, a coefficient from 0 to 1).
/// The labels are OpenRocket's hard-coded English, through tr(). Each slider is linear over its
/// own row's range (the constants below).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 139: every slider of Java's configurator is getSliderModel(0, 1000), linear
///   from 0 to 1000 SI units, whatever the row's range: the start time's slider ends at 1000 s,
///   short of the row's 1200 s, every other slider sets the row's maximum from its first steps on
///   (a fin angle of 0.25 rad from its second position) and then stands near its start, and no
///   slider reaches a negative roll rate. Here each slider spans its row's range.
/// - OpenRocket bug 140: Java's Max Fin Angle row ends at 0.25 rad (14.3 degrees), below the
///   extension's default of 15 degrees, which its spin box shows beyond the maximum (its up arrow
///   lowers it to 14.3). The row ends at FinSet::kMaxCantRadians, the default and the largest cant
///   a fin set takes.
/// - The fin set name is committed by Enter, which leaves the dialog open, and when the dialog
///   closes too (TextCommitter); Java commits it when the field loses the focus only, so that a
///   click on Close keeps it, while Enter (which presses Close, the default button), Escape and
///   the window's close button lose it: close() removes the field's focus listener
///   (GUIUtil.setNullModels()) before the hidden window's focus loss reaches it.
class RollControlConfigurator final : public AbstractSimulationExtensionConfigurator
{
    Q_DECLARE_TR_FUNCTIONS(RollControlConfigurator)

public:
    /// The ranges of the number rows, in SI units, which bound the spin boxes and over which the
    /// sliders are linear (Java's DoubleModel min and max, but the Max Fin Angle's, bug 140).
    static constexpr double kStartTimeMax = 1200;
    static constexpr double kSetPointMin  = -10;
    static constexpr double kSetPointMax  = 10;
    static constexpr double kFinRateMax   = 10;
    static constexpr double kKpMax        = 0.02;
    static constexpr double kKiMax        = 1;
    /// The gap above "PID parameters:" (Java: "newline 0.25in", at 96 pixels an inch).
    static constexpr int kPidGap = 24;
    /// The indent of the three hints (Java: "gapbefore indent"), as the other dialogs take
    /// MigLayout's indent gap.
    static constexpr int kIndentGap = 12;

    /// Whether @p extension is a RollControl.
    [[nodiscard]] bool supports(const SimulationExtension& extension) const override;

protected:
    void buildConfigurationComponent(SimulationExtension& extension, const Simulation& simulation,
                                     SimulationExtensionConfiguratorDialog& dialog) const override;
};

}  // namespace QtRocket::Gui
