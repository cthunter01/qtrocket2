#include "QtRocket/optimization/SimulationModifierDefinitions.h"

#include <array>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/optimization/ComponentModifierDefinition.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::SimulationModifierDefinitions
{

namespace
{

/// The texts of the key @p key: @p name and @p description, the English of messages.properties
/// for the key and for the key followed by ".desc" (Java's modifierDescriptionKey).
[[nodiscard]] SimulationModifier::Texts texts(std::string_view key, std::string_view name,
                                              std::string_view description)
{
    const std::string nameKey{key};
    return SimulationModifier::Texts{.nameKey        = nameKey,
                                     .name           = std::string{name},
                                     .descriptionKey = nameKey + ".desc",
                                     .description    = std::string{description}};
}

/// @p component as a @p T, the class the definition's kind is.
template <class T>
[[nodiscard]] const T& as(const RocketComponent& component)
{
    return dynamic_cast<const T&>(component);
}

/// @p component as a @p T, the class the definition's kind is.
template <class T>
[[nodiscard]] T& as(RocketComponent& component)
{
    return dynamic_cast<T&>(component);
}

/// A definition of the table (Java's addModifier()): @p kind's value with the key @p key.
[[nodiscard]] ComponentModifierDefinition row(SimulationModifier::Texts rowTexts,
                                              UnitGroupId unitGroup, double multiplier,
                                              ComponentKind kind,
                                              double (*getter)(const RocketComponent&),
                                              void (*setter)(RocketComponent&, double),
                                              bool (*automatic)(const RocketComponent&) = nullptr)
{
    return ComponentModifierDefinition{.texts         = std::move(rowTexts),
                                       .unitGroup     = unitGroup,
                                       .multiplier    = multiplier,
                                       .componentKind = kind,
                                       .getter        = getter,
                                       .setter        = setter,
                                       .automatic     = automatic};
}

[[nodiscard]] std::vector<ComponentModifierDefinition> noseConeRows()
{
    constexpr ComponentKind kKind = ComponentKind::NOSE_CONE;
    return {
        row(
            texts("optimization.modifier.nosecone.length", "Length",
                  "Optimize the nose cone length."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<NoseCone>(c).getLength(); },
            [](RocketComponent& c, double v) { as<NoseCone>(c).setLength(v); }),
        row(
            texts("optimization.modifier.nosecone.diameter", "Diameter",
                  "Optimize the nose cone base diameter."),
            UnitGroupId::LENGTH, 2.0, kKind,
            [](const RocketComponent& c) { return as<NoseCone>(c).getBaseRadius(); },
            [](RocketComponent& c, double v) { as<NoseCone>(c).setBaseRadius(v); },
            [](const RocketComponent& c) { return as<NoseCone>(c).isBaseRadiusAutomatic(); }),
        row(
            texts("optimization.modifier.nosecone.thickness", "Thickness",
                  "Optimize the nose cone wall thickness."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<NoseCone>(c).getThickness(); },
            [](RocketComponent& c, double v) { as<NoseCone>(c).setThickness(v); },
            [](const RocketComponent& c) { return as<NoseCone>(c).isFilled(); }),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> transitionRows()
{
    constexpr ComponentKind kKind = ComponentKind::TRANSITION;
    return {
        row(
            texts("optimization.modifier.transition.length", "Length",
                  "Optimize the transition length."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<Transition>(c).getLength(); },
            [](RocketComponent& c, double v) { as<Transition>(c).setLength(v); }),
        row(
            texts("optimization.modifier.transition.forediameter", "Fore diameter",
                  "Optimize the transition fore diameter."),
            UnitGroupId::LENGTH, 2.0, kKind,
            [](const RocketComponent& c) { return as<Transition>(c).getForeRadius(); },
            [](RocketComponent& c, double v) { as<Transition>(c).setForeRadius(v); },
            [](const RocketComponent& c) { return as<Transition>(c).isForeRadiusAutomatic(); }),
        row(
            texts("optimization.modifier.transition.aftdiameter", "Aft diameter",
                  "Optimize the transition aft diameter."),
            UnitGroupId::LENGTH, 2.0, kKind,
            [](const RocketComponent& c) { return as<Transition>(c).getAftRadius(); },
            [](RocketComponent& c, double v) { as<Transition>(c).setAftRadius(v); },
            [](const RocketComponent& c) { return as<Transition>(c).isAftRadiusAutomatic(); }),
        row(
            texts("optimization.modifier.transition.thickness", "Thickness",
                  "Optimize the transition wall thickness."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<Transition>(c).getThickness(); },
            [](RocketComponent& c, double v) { as<Transition>(c).setThickness(v); },
            [](const RocketComponent& c) { return as<Transition>(c).isFilled(); }),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> bodyTubeRows()
{
    constexpr ComponentKind kKind = ComponentKind::BODY_TUBE;
    return {
        row(
            texts("optimization.modifier.bodytube.length", "Length",
                  "Optimize the body tube length."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<BodyTube>(c).getLength(); },
            [](RocketComponent& c, double v) { as<BodyTube>(c).setLength(v); }),
        row(
            texts("optimization.modifier.bodytube.outerDiameter", "Outer diameter",
                  "Optimize the body tube outer diameter while maintaining the wall thickness."),
            UnitGroupId::LENGTH, 2.0, kKind,
            [](const RocketComponent& c) { return as<BodyTube>(c).getOuterRadius(); },
            [](RocketComponent& c, double v) { as<BodyTube>(c).setOuterRadius(v); },
            [](const RocketComponent& c) { return as<BodyTube>(c).isOuterRadiusAutomatic(); }),
        row(
            texts("optimization.modifier.bodytube.thickness", "Thickness",
                  "Optimize the body tube wall thickness."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<BodyTube>(c).getThickness(); },
            [](RocketComponent& c, double v) { as<BodyTube>(c).setThickness(v); },
            [](const RocketComponent& c) { return as<BodyTube>(c).isFilled(); }),
    };
}

/// The cant angle (FinSet's) of a fin set of @p kind: a row of the three fin set classes.
[[nodiscard]] ComponentModifierDefinition cantRow(ComponentKind kind)
{
    return row(
        texts("optimization.modifier.finset.cant", "Cant angle",
              "Optimize the cant angle of the fin set."),
        UnitGroupId::ANGLE, 1.0, kind,
        [](const RocketComponent& c) { return as<FinSet>(c).getCantAngle(); },
        [](RocketComponent& c, double v) { as<FinSet>(c).setCantAngle(v); });
}

[[nodiscard]] std::vector<ComponentModifierDefinition> trapezoidFinSetRows()
{
    constexpr ComponentKind kKind = ComponentKind::TRAPEZOID_FIN_SET;
    return {
        row(
            texts("optimization.modifier.trapezoidfinset.rootChord", "Root chord",
                  "Optimize the root chord length of the fin set (length of fin at the rocket "
                  "body)."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<TrapezoidFinSet>(c).getRootChord(); },
            [](RocketComponent& c, double v) { as<TrapezoidFinSet>(c).setRootChord(v); }),
        row(
            texts("optimization.modifier.trapezoidfinset.tipChord", "Tip chord",
                  "Optimize the tip chord length of the fin set (length of fin at outer edge)."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<TrapezoidFinSet>(c).getTipChord(); },
            [](RocketComponent& c, double v) { as<TrapezoidFinSet>(c).setTipChord(v); }),
        row(
            texts("optimization.modifier.trapezoidfinset.sweep", "Sweep",
                  "Optimize the sweep of the fin set (distance that the leading edge sweeps "
                  "backwards)."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<TrapezoidFinSet>(c).getSweep(); },
            [](RocketComponent& c, double v) { as<TrapezoidFinSet>(c).setSweep(v); }),
        row(
            texts("optimization.modifier.trapezoidfinset.height", "Height",
                  "Optimize the height (semi-span) of the fin set."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<TrapezoidFinSet>(c).getHeight(); },
            [](RocketComponent& c, double v) { as<TrapezoidFinSet>(c).setHeight(v); }),
        cantRow(kKind),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> ellipticalFinSetRows()
{
    constexpr ComponentKind kKind = ComponentKind::ELLIPTICAL_FIN_SET;
    return {
        row(
            texts("optimization.modifier.ellipticalfinset.length", "Root chord",
                  "Optimize the root chord length of the fin set."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<EllipticalFinSet>(c).getLength(); },
            [](RocketComponent& c, double v) { as<EllipticalFinSet>(c).setLength(v); }),
        row(
            texts("optimization.modifier.ellipticalfinset.height", "Height",
                  "Optimize the height (semi-span) of the fin set."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<EllipticalFinSet>(c).getHeight(); },
            [](RocketComponent& c, double v) { as<EllipticalFinSet>(c).setHeight(v); }),
        cantRow(kKind),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> launchLugRows()
{
    constexpr ComponentKind kKind = ComponentKind::LAUNCH_LUG;
    return {
        row(
            texts("optimization.modifier.launchlug.length", "Length",
                  "Optimize the launch lug length."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<LaunchLug>(c).getLength(); },
            [](RocketComponent& c, double v) { as<LaunchLug>(c).setLength(v); }),
        row(
            texts("optimization.modifier.launchlug.outerDiameter", "Outer diameter",
                  "Optimize the outer diameter of the launch lug."),
            UnitGroupId::LENGTH, 2.0, kKind,
            [](const RocketComponent& c) { return as<LaunchLug>(c).getOuterRadius(); },
            [](RocketComponent& c, double v) { as<LaunchLug>(c).setOuterRadius(v); }),
        row(
            texts("optimization.modifier.launchlug.thickness", "Thickness",
                  "Optimize the launch lug thickness while keeping the outer diameter constant."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<LaunchLug>(c).getThickness(); },
            [](RocketComponent& c, double v) { as<LaunchLug>(c).setThickness(v); }),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> massComponentRows()
{
    return {
        row(
            texts("optimization.modifier.masscomponent.mass", "Mass",
                  "Optimize the mass of the mass component."),
            UnitGroupId::MASS, 1.0, ComponentKind::MASS_COMPONENT,
            [](const RocketComponent& c) { return as<MassComponent>(c).getComponentMass(); },
            [](RocketComponent& c, double v) { as<MassComponent>(c).setComponentMass(v); }),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> parachuteRows()
{
    constexpr ComponentKind kKind = ComponentKind::PARACHUTE;
    return {
        row(
            texts("optimization.modifier.parachute.diameter", "Diameter",
                  "Optimize the parachute canopy diameter."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<Parachute>(c).getDiameter(); },
            [](RocketComponent& c, double v) { as<Parachute>(c).setDiameter(v); }),
        row(
            texts("optimization.modifier.parachute.coefficient", "Drag coefficient",
                  "Optimize the drag coefficient of the parachute.  Typical parachutes have a drag "
                  "coefficient of about 0.8."),
            UnitGroupId::NONE, 1.0, kKind,
            [](const RocketComponent& c) { return as<Parachute>(c).getCD(); },
            [](RocketComponent& c, double v) { as<Parachute>(c).setCD(v); }),
    };
}

[[nodiscard]] std::vector<ComponentModifierDefinition> streamerRows()
{
    constexpr ComponentKind kKind = ComponentKind::STREAMER;
    return {
        row(
            texts("optimization.modifier.streamer.length", "Length",
                  "Optimize the length of the streamer."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<Streamer>(c).getStripLength(); },
            [](RocketComponent& c, double v) { as<Streamer>(c).setStripLength(v); }),
        row(
            texts("optimization.modifier.streamer.width", "Width",
                  "Optimize the width of the streamer."),
            UnitGroupId::LENGTH, 1.0, kKind,
            [](const RocketComponent& c) { return as<Streamer>(c).getStripWidth(); },
            [](RocketComponent& c, double v) { as<Streamer>(c).setStripWidth(v); }),
        row(
            texts("optimization.modifier.streamer.aspectRatio", "Aspect ratio",
                  "Optimize the aspect ratio of the streamer (length/width).  You should NOT "
                  "select streamer length or width at the same time with the aspect ratio."),
            UnitGroupId::NONE, 1.0, kKind,
            [](const RocketComponent& c) { return as<Streamer>(c).getAspectRatio(); },
            [](RocketComponent& c, double v) { as<Streamer>(c).setAspectRatio(v); }),
        row(
            texts("optimization.modifier.streamer.coefficient", "Drag coefficient",
                  "Optimize the drag coefficient of the streamer."),
            UnitGroupId::NONE, 1.0, kKind,
            [](const RocketComponent& c) { return as<Streamer>(c).getCD(); },
            [](RocketComponent& c, double v) { as<Streamer>(c).setCD(v); },
            [](const RocketComponent& c) { return as<Streamer>(c).isCDAutomatic(); }),
    };
}

/// The table, indexed by ComponentKind (DefaultSimulationModifierService.java:59-97).
using Table = std::array<std::vector<ComponentModifierDefinition>, kAllComponentKinds.size()>;

[[nodiscard]] Table makeTable()
{
    Table      table;
    const auto put = [&table](ComponentKind kind, std::vector<ComponentModifierDefinition> rows) {
        table.at(static_cast<std::size_t>(kind)) = std::move(rows);
    };
    put(ComponentKind::NOSE_CONE, noseConeRows());
    put(ComponentKind::TRANSITION, transitionRows());
    put(ComponentKind::BODY_TUBE, bodyTubeRows());
    put(ComponentKind::TRAPEZOID_FIN_SET, trapezoidFinSetRows());
    put(ComponentKind::ELLIPTICAL_FIN_SET, ellipticalFinSetRows());
    put(ComponentKind::FREEFORM_FIN_SET, {cantRow(ComponentKind::FREEFORM_FIN_SET)});
    put(ComponentKind::LAUNCH_LUG, launchLugRows());
    put(ComponentKind::MASS_COMPONENT, massComponentRows());
    put(ComponentKind::PARACHUTE, parachuteRows());
    put(ComponentKind::STREAMER, streamerRows());
    return table;
}

/// A position: the axial offset (RocketComponent's AxialOffset) of a component of @p kind.
[[nodiscard]] ComponentModifierDefinition axialOffset(SimulationModifier::Texts positionTexts,
                                                      ComponentKind             kind)
{
    return row(
        std::move(positionTexts), UnitGroupId::LENGTH, 1.0, kind,
        [](const RocketComponent& c) { return c.getAxialOffset(); },
        [](RocketComponent& c, double v) { c.setAxialOffset(v); });
}

}  // namespace

std::span<const ComponentModifierDefinition> forKind(ComponentKind kind)
{
    static const Table kTable = makeTable();
    return kTable.at(static_cast<std::size_t>(kind));
}

ComponentModifierDefinition overrideMass(ComponentKind kind)
{
    return row(
        texts("optimization.modifier.rocketcomponent.overrideMass", "Override mass",
              "Optimize the overridden mass of the component."),
        UnitGroupId::MASS, 1.0, kind, [](const RocketComponent& c) { return c.getOverrideMass(); },
        [](RocketComponent& c, double v) { c.setOverrideMass(v); });
}

ComponentModifierDefinition overrideCg(ComponentKind kind)
{
    return row(
        texts("optimization.modifier.rocketcomponent.overrideCG", "Override CG",
              "Optimize the overridden center of gravity of the component."),
        UnitGroupId::LENGTH, 1.0, kind, [](const RocketComponent& c) { return c.getOverrideCGX(); },
        [](RocketComponent& c, double v) { c.setOverrideCGX(v); });
}

ComponentModifierDefinition motorOverhang(ComponentKind kind)
{
    return row(
        texts("optimization.modifier.motormount.overhang", "Motor overhang",
              "Optimize the motor overhang."),
        UnitGroupId::LENGTH, 1.0, kind,
        [](const RocketComponent& c) { return as<MotorMount>(c).getMotorOverhang(); },
        [](RocketComponent& c, double v) { as<MotorMount>(c).setMotorOverhang(v); });
}

ComponentModifierDefinition internalComponentPosition(ComponentKind kind)
{
    return axialOffset(
        texts("optimization.modifier.internalcomponent.position", "Position",
              "Optimize the position of the component relative to the parent component."),
        kind);
}

ComponentModifierDefinition finSetPosition(ComponentKind kind)
{
    return axialOffset(texts("optimization.modifier.finset.position", "Position",
                             "Optimize the fin set position along the rocket body."),
                       kind);
}

ComponentModifierDefinition launchLugPosition(ComponentKind kind)
{
    return axialOffset(texts("optimization.modifier.launchlug.position", "Position",
                             "Optimize the launch lug position along the rocket body."),
                       kind);
}

ComponentModifierDefinition shapeParameter(ComponentKind kind)
{
    // Java: "optimization.modifier." + c.getClass().getSimpleName().toLowerCase() +
    // ".shapeparameter", for a Transition (a NoseCone too).
    std::string_view prefix;
    std::string_view description;
    switch (kind)
    {
        case ComponentKind::NOSE_CONE:
            prefix      = "optimization.modifier.nosecone";
            description = "Optimize the nose cone shape parameter.";
            break;
        case ComponentKind::TRANSITION:
            prefix      = "optimization.modifier.transition";
            description = "Optimize the transition shape parameter.";
            break;
        default:
            bug(std::format("A {} has no shape parameter", className(kind)));
    }
    return row(
        texts(std::string{prefix} + ".shapeparameter", "Shape parameter", description),
        UnitGroupId::NONE, 1.0, kind,
        [](const RocketComponent& c) { return as<Transition>(c).getShapeParameter(); },
        [](RocketComponent& c, double v) { as<Transition>(c).setShapeParameter(v); });
}

}  // namespace QtRocket::SimulationModifierDefinitions
