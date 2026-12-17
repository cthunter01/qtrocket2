#include "QtRocket/gui/dialogs/extension/AirStartConfigurator.h"

#include <QString>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket::Gui
{

bool AirStartConfigurator::supports(const SimulationExtension& extension) const
{
    return dynamic_cast<const AirStart*>(&extension) != nullptr;
}

void AirStartConfigurator::buildConfigurationComponent(
    SimulationExtension&                   extension, const Simulation& /*simulation*/,
    SimulationExtensionConfiguratorDialog& dialog) const
{
    auto&         airStart  = extensionAs<AirStart>(extension);
    BindingScope& bindings  = dialog.bindings();
    const auto    selection = bindings.keepContext(ObjectSelection::make<AirStart>(airStart));

    // Java: new DoubleModel(extension, "LaunchAltitude", UnitGroup.UNITS_DISTANCE, 0), and the
    // slider getSliderModel(0, 1000). U-M4-7: the maximum of the number's range.
    const auto altitude = bindings.make<DoubleBinding>(
        selection,
        DoubleSource::ofObject<AirStart>({
            .get = [](const AirStart& start) { return start.getLaunchAltitude(); },
            .set = [](AirStart& start, const double& value) { start.setLaunchAltitude(value); },
        }),
        unitGroup(UnitGroupId::DISTANCE),
        DoubleBinding::Options{.min = 0, .max = AirStart::kLaunchAltitudeRange.max});
    dialog.addNumberRow(0,
                        //: Hard-coded English in OpenRocket (AirStartConfigurator)
                        tr("Launch altitude:"), altitude, QStringLiteral("LaunchAltitude"),
                        SliderMapping::linear(0, kAltitudeSliderMax));

    // Java: new DoubleModel(extension, "LaunchVelocity", UnitGroup.UNITS_VELOCITY, 0), and the
    // slider getSliderModel(0, 150).
    const auto velocity = bindings.make<DoubleBinding>(
        selection,
        DoubleSource::ofObject<AirStart>({
            .get = [](const AirStart& start) { return start.getLaunchVelocity(); },
            .set = [](AirStart& start, const double& value) { start.setLaunchVelocity(value); },
        }),
        unitGroup(UnitGroupId::VELOCITY),
        DoubleBinding::Options{.min = 0, .max = AirStart::kLaunchVelocityRange.max});
    dialog.addNumberRow(1,
                        //: Hard-coded English in OpenRocket (AirStartConfigurator)
                        tr("Launch velocity:"), velocity, QStringLiteral("LaunchVelocity"),
                        SliderMapping::linear(0, kVelocitySliderMax));
}

}  // namespace QtRocket::Gui
