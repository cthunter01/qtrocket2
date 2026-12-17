#include "QtRocket/gui/util/OptimizationText.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <QString>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/SimulationModifier.h"

namespace QtRocket::Gui
{

QString OptimizationText::text(std::string_view key, std::string_view englishText)
{
    for (const Entry& entry : entries())
    {
        if (entry.key == key)
        {
            return entry.text;
        }
    }
    return QtStrings::fromUtf8(englishText);
}

bool OptimizationText::hasText(std::string_view key)
{
    const std::vector<Entry> table = entries();
    return std::ranges::any_of(table, [key](const Entry& entry) { return entry.key == key; });
}

QString OptimizationText::modifierName(const SimulationModifier& modifier)
{
    return text(modifier.getNameKey(), modifier.getName());
}

QString OptimizationText::modifierDescription(const SimulationModifier& modifier)
{
    return text(modifier.getDescriptionKey(), modifier.getDescription());
}

QString OptimizationText::parameterName(const OptimizableParameter& parameter)
{
    // Java: trans.get(key), followed by StabilityParameter's " (" + the default unit + ")". The
    // core's English name is the key's English text followed by that suffix.
    const std::string      suffix  = parameter.getNameSuffix();
    const std::string      english = parameter.getName();
    const std::string_view base    = std::string_view(english).substr(
        0, english.size() - std::min(english.size(), suffix.size()));
    return text(parameter.getNameKey(), base) + QtStrings::fromUtf8(suffix);
}

std::vector<OptimizationText::Entry> OptimizationText::entries()
{
    return {
        // The simulation modifiers (messages.properties, "! Modifiers").
        //: optimization.modifier.nosecone.length
        {.key = "optimization.modifier.nosecone.length", .text = OptimizationText::tr("Length")},
        //: optimization.modifier.nosecone.length.desc
        {.key  = "optimization.modifier.nosecone.length.desc",
         .text = OptimizationText::tr("Optimize the nose cone length.")},
        //: optimization.modifier.nosecone.diameter
        {.key  = "optimization.modifier.nosecone.diameter",
         .text = OptimizationText::tr("Diameter")},
        //: optimization.modifier.nosecone.diameter.desc
        {.key  = "optimization.modifier.nosecone.diameter.desc",
         .text = OptimizationText::tr("Optimize the nose cone base diameter.")},
        //: optimization.modifier.nosecone.thickness
        {.key  = "optimization.modifier.nosecone.thickness",
         .text = OptimizationText::tr("Thickness")},
        //: optimization.modifier.nosecone.thickness.desc
        {.key  = "optimization.modifier.nosecone.thickness.desc",
         .text = OptimizationText::tr("Optimize the nose cone wall thickness.")},
        //: optimization.modifier.nosecone.shapeparameter
        {.key  = "optimization.modifier.nosecone.shapeparameter",
         .text = OptimizationText::tr("Shape parameter")},
        //: optimization.modifier.nosecone.shapeparameter.desc
        {.key  = "optimization.modifier.nosecone.shapeparameter.desc",
         .text = OptimizationText::tr("Optimize the nose cone shape parameter.")},
        //: optimization.modifier.transition.length
        {.key = "optimization.modifier.transition.length", .text = OptimizationText::tr("Length")},
        //: optimization.modifier.transition.length.desc
        {.key  = "optimization.modifier.transition.length.desc",
         .text = OptimizationText::tr("Optimize the transition length.")},
        //: optimization.modifier.transition.forediameter
        {.key  = "optimization.modifier.transition.forediameter",
         .text = OptimizationText::tr("Fore diameter")},
        //: optimization.modifier.transition.forediameter.desc
        {.key  = "optimization.modifier.transition.forediameter.desc",
         .text = OptimizationText::tr("Optimize the transition fore diameter.")},
        //: optimization.modifier.transition.aftdiameter
        {.key  = "optimization.modifier.transition.aftdiameter",
         .text = OptimizationText::tr("Aft diameter")},
        //: optimization.modifier.transition.aftdiameter.desc
        {.key  = "optimization.modifier.transition.aftdiameter.desc",
         .text = OptimizationText::tr("Optimize the transition aft diameter.")},
        //: optimization.modifier.transition.thickness
        {.key  = "optimization.modifier.transition.thickness",
         .text = OptimizationText::tr("Thickness")},
        //: optimization.modifier.transition.thickness.desc
        {.key  = "optimization.modifier.transition.thickness.desc",
         .text = OptimizationText::tr("Optimize the transition wall thickness.")},
        //: optimization.modifier.transition.shapeparameter
        {.key  = "optimization.modifier.transition.shapeparameter",
         .text = OptimizationText::tr("Shape parameter")},
        //: optimization.modifier.transition.shapeparameter.desc
        {.key  = "optimization.modifier.transition.shapeparameter.desc",
         .text = OptimizationText::tr("Optimize the transition shape parameter.")},
        //: optimization.modifier.bodytube.length
        {.key = "optimization.modifier.bodytube.length", .text = OptimizationText::tr("Length")},
        //: optimization.modifier.bodytube.length.desc
        {.key  = "optimization.modifier.bodytube.length.desc",
         .text = OptimizationText::tr("Optimize the body tube length.")},
        //: optimization.modifier.bodytube.outerDiameter
        {.key  = "optimization.modifier.bodytube.outerDiameter",
         .text = OptimizationText::tr("Outer diameter")},
        //: optimization.modifier.bodytube.outerDiameter.desc
        {.key  = "optimization.modifier.bodytube.outerDiameter.desc",
         .text = OptimizationText::tr(
             "Optimize the body tube outer diameter while maintaining the wall thickness.")},
        //: optimization.modifier.bodytube.thickness
        {.key  = "optimization.modifier.bodytube.thickness",
         .text = OptimizationText::tr("Thickness")},
        //: optimization.modifier.bodytube.thickness.desc
        {.key  = "optimization.modifier.bodytube.thickness.desc",
         .text = OptimizationText::tr("Optimize the body tube wall thickness.")},
        //: optimization.modifier.trapezoidfinset.rootChord
        {.key  = "optimization.modifier.trapezoidfinset.rootChord",
         .text = OptimizationText::tr("Root chord")},
        //: optimization.modifier.trapezoidfinset.rootChord.desc
        {.key  = "optimization.modifier.trapezoidfinset.rootChord.desc",
         .text = OptimizationText::tr(
             "Optimize the root chord length of the fin set (length of fin at the rocket body).")},
        //: optimization.modifier.trapezoidfinset.tipChord
        {.key  = "optimization.modifier.trapezoidfinset.tipChord",
         .text = OptimizationText::tr("Tip chord")},
        //: optimization.modifier.trapezoidfinset.tipChord.desc
        {.key  = "optimization.modifier.trapezoidfinset.tipChord.desc",
         .text = OptimizationText::tr(
             "Optimize the tip chord length of the fin set (length of fin at outer edge).")},
        //: optimization.modifier.trapezoidfinset.sweep
        {.key  = "optimization.modifier.trapezoidfinset.sweep",
         .text = OptimizationText::tr("Sweep")},
        //: optimization.modifier.trapezoidfinset.sweep.desc
        {.key  = "optimization.modifier.trapezoidfinset.sweep.desc",
         .text = OptimizationText::tr(
             "Optimize the sweep of the fin set (distance that the leading edge "
             "sweeps backwards).")},
        //: optimization.modifier.trapezoidfinset.height
        {.key  = "optimization.modifier.trapezoidfinset.height",
         .text = OptimizationText::tr("Height")},
        //: optimization.modifier.trapezoidfinset.height.desc
        {.key  = "optimization.modifier.trapezoidfinset.height.desc",
         .text = OptimizationText::tr("Optimize the height (semi-span) of the fin set.")},
        //: optimization.modifier.ellipticalfinset.length
        {.key  = "optimization.modifier.ellipticalfinset.length",
         .text = OptimizationText::tr("Root chord")},
        //: optimization.modifier.ellipticalfinset.length.desc
        {.key  = "optimization.modifier.ellipticalfinset.length.desc",
         .text = OptimizationText::tr("Optimize the root chord length of the fin set.")},
        //: optimization.modifier.ellipticalfinset.height
        {.key  = "optimization.modifier.ellipticalfinset.height",
         .text = OptimizationText::tr("Height")},
        //: optimization.modifier.ellipticalfinset.height.desc
        {.key  = "optimization.modifier.ellipticalfinset.height.desc",
         .text = OptimizationText::tr("Optimize the height (semi-span) of the fin set.")},
        //: optimization.modifier.finset.cant
        {.key = "optimization.modifier.finset.cant", .text = OptimizationText::tr("Cant angle")},
        //: optimization.modifier.finset.cant.desc
        {.key  = "optimization.modifier.finset.cant.desc",
         .text = OptimizationText::tr("Optimize the cant angle of the fin set.")},
        //: optimization.modifier.finset.position
        {.key = "optimization.modifier.finset.position", .text = OptimizationText::tr("Position")},
        //: optimization.modifier.finset.position.desc
        {.key  = "optimization.modifier.finset.position.desc",
         .text = OptimizationText::tr("Optimize the fin set position along the rocket body.")},
        //: optimization.modifier.launchlug.length
        {.key = "optimization.modifier.launchlug.length", .text = OptimizationText::tr("Length")},
        //: optimization.modifier.launchlug.length.desc
        {.key  = "optimization.modifier.launchlug.length.desc",
         .text = OptimizationText::tr("Optimize the launch lug length.")},
        //: optimization.modifier.launchlug.outerDiameter
        {.key  = "optimization.modifier.launchlug.outerDiameter",
         .text = OptimizationText::tr("Outer diameter")},
        //: optimization.modifier.launchlug.outerDiameter.desc
        {.key  = "optimization.modifier.launchlug.outerDiameter.desc",
         .text = OptimizationText::tr("Optimize the outer diameter of the launch lug.")},
        //: optimization.modifier.launchlug.thickness
        {.key  = "optimization.modifier.launchlug.thickness",
         .text = OptimizationText::tr("Thickness")},
        //: optimization.modifier.launchlug.thickness.desc
        {.key  = "optimization.modifier.launchlug.thickness.desc",
         .text = OptimizationText::tr(
             "Optimize the launch lug thickness while keeping the outer diameter constant.")},
        //: optimization.modifier.launchlug.position
        {.key  = "optimization.modifier.launchlug.position",
         .text = OptimizationText::tr("Position")},
        //: optimization.modifier.launchlug.position.desc
        {.key  = "optimization.modifier.launchlug.position.desc",
         .text = OptimizationText::tr("Optimize the launch lug position along the rocket body.")},
        //: optimization.modifier.internalcomponent.position
        {.key  = "optimization.modifier.internalcomponent.position",
         .text = OptimizationText::tr("Position")},
        //: optimization.modifier.internalcomponent.position.desc
        {.key  = "optimization.modifier.internalcomponent.position.desc",
         .text = OptimizationText::tr(
             "Optimize the position of the component relative to the parent component.")},
        //: optimization.modifier.masscomponent.mass
        {.key = "optimization.modifier.masscomponent.mass", .text = OptimizationText::tr("Mass")},
        //: optimization.modifier.masscomponent.mass.desc
        {.key  = "optimization.modifier.masscomponent.mass.desc",
         .text = OptimizationText::tr("Optimize the mass of the mass component.")},
        //: optimization.modifier.parachute.diameter
        {.key  = "optimization.modifier.parachute.diameter",
         .text = OptimizationText::tr("Diameter")},
        //: optimization.modifier.parachute.diameter.desc
        {.key  = "optimization.modifier.parachute.diameter.desc",
         .text = OptimizationText::tr("Optimize the parachute canopy diameter.")},
        //: optimization.modifier.parachute.coefficient
        {.key  = "optimization.modifier.parachute.coefficient",
         .text = OptimizationText::tr("Drag coefficient")},
        //: optimization.modifier.parachute.coefficient.desc
        {.key  = "optimization.modifier.parachute.coefficient.desc",
         .text = OptimizationText::tr(
             "Optimize the drag coefficient of the parachute.  Typical parachutes "
             "have a drag coefficient of about 0.8.")},
        //: optimization.modifier.streamer.length
        {.key = "optimization.modifier.streamer.length", .text = OptimizationText::tr("Length")},
        //: optimization.modifier.streamer.length.desc
        {.key  = "optimization.modifier.streamer.length.desc",
         .text = OptimizationText::tr("Optimize the length of the streamer.")},
        //: optimization.modifier.streamer.width
        {.key = "optimization.modifier.streamer.width", .text = OptimizationText::tr("Width")},
        //: optimization.modifier.streamer.width.desc
        {.key  = "optimization.modifier.streamer.width.desc",
         .text = OptimizationText::tr("Optimize the width of the streamer.")},
        //: optimization.modifier.streamer.aspectRatio
        {.key  = "optimization.modifier.streamer.aspectRatio",
         .text = OptimizationText::tr("Aspect ratio")},
        //: optimization.modifier.streamer.aspectRatio.desc
        {.key  = "optimization.modifier.streamer.aspectRatio.desc",
         .text = OptimizationText::tr(
             "Optimize the aspect ratio of the streamer (length/width).  You should NOT select "
             "streamer length or width at the same time with the aspect ratio.")},
        //: optimization.modifier.streamer.coefficient
        {.key  = "optimization.modifier.streamer.coefficient",
         .text = OptimizationText::tr("Drag coefficient")},
        //: optimization.modifier.streamer.coefficient.desc
        {.key  = "optimization.modifier.streamer.coefficient.desc",
         .text = OptimizationText::tr("Optimize the drag coefficient of the streamer.")},
        //: optimization.modifier.recoverydevice.deployDelay
        {.key  = "optimization.modifier.recoverydevice.deployDelay",
         .text = OptimizationText::tr("Deployment delay")},
        //: optimization.modifier.recoverydevice.deployDelay.desc
        {.key  = "optimization.modifier.recoverydevice.deployDelay.desc",
         .text = OptimizationText::tr("Optimize the deployment delay of the recovery device.")},
        //: optimization.modifier.recoverydevice.deployAltitude
        {.key  = "optimization.modifier.recoverydevice.deployAltitude",
         .text = OptimizationText::tr("Deployment altitude")},
        //: optimization.modifier.recoverydevice.deployAltitude.desc
        {.key  = "optimization.modifier.recoverydevice.deployAltitude.desc",
         .text = OptimizationText::tr("Optimize the deployment altitude of the recovery device.")},
        //: optimization.modifier.rocketcomponent.overrideMass
        {.key  = "optimization.modifier.rocketcomponent.overrideMass",
         .text = OptimizationText::tr("Override mass")},
        //: optimization.modifier.rocketcomponent.overrideMass.desc
        {.key  = "optimization.modifier.rocketcomponent.overrideMass.desc",
         .text = OptimizationText::tr("Optimize the overridden mass of the component.")},
        //: optimization.modifier.rocketcomponent.overrideCG
        {.key  = "optimization.modifier.rocketcomponent.overrideCG",
         .text = OptimizationText::tr("Override CG")},
        //: optimization.modifier.rocketcomponent.overrideCG.desc
        {.key = "optimization.modifier.rocketcomponent.overrideCG.desc",
         .text =
             OptimizationText::tr("Optimize the overridden center of gravity of the component.")},
        //: optimization.modifier.motormount.overhang
        {.key  = "optimization.modifier.motormount.overhang",
         .text = OptimizationText::tr("Motor overhang")},
        //: optimization.modifier.motormount.overhang.desc
        {.key  = "optimization.modifier.motormount.overhang.desc",
         .text = OptimizationText::tr("Optimize the motor overhang.")},
        //: optimization.modifier.motormount.delay
        {.key  = "optimization.modifier.motormount.delay",
         .text = OptimizationText::tr("Motor ignition delay")},
        //: optimization.modifier.motormount.delay.desc
        {.key  = "optimization.modifier.motormount.delay.desc",
         .text = OptimizationText::tr("Optimize the motor ignition delay.")},
        // The optimizable parameters ("! Optimization parameters").
        //: MaximumAltitudeParameter.name
        {.key = "MaximumAltitudeParameter.name", .text = OptimizationText::tr("Apogee altitude")},
        //: MaximumVelocityParameter.name
        {.key = "MaximumVelocityParameter.name", .text = OptimizationText::tr("Maximum velocity")},
        //: MaximumAccelerationParameter.name
        {.key  = "MaximumAccelerationParameter.name",
         .text = OptimizationText::tr("Maximum acceleration")},
        //: StabilityParameter.name
        {.key = "StabilityParameter.name", .text = OptimizationText::tr("Stability")},
        //: GroundHitVelocityParameter.name
        {.key  = "GroundHitVelocityParameter.name",
         .text = OptimizationText::tr("Ground hit speed")},
        //: LandingDistanceParameter.name
        {.key = "LandingDistanceParameter.name", .text = OptimizationText::tr("Landing distance")},
        //: TotalFlightTimeParameter.name
        {.key = "TotalFlightTimeParameter.name", .text = OptimizationText::tr("Total flight time")},
        //: DeploymentVelocityParameter.name
        {.key  = "DeploymentVelocityParameter.name",
         .text = OptimizationText::tr("Velocity at parachute deployment")},
    };
}

}  // namespace QtRocket::Gui
