#include "figure3d/Figure3DDesignSupport.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/rocket/position/AnglePositionable.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "TestPaths.h"
#include "figure/DesignPinSupport.h"
#include "figure3d/Figure3DMeshPinChecks.h"
#include "figure3d/Figure3DMeshPins.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenResaves.h"
#include "motor/TestMotorDatabase.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Test
{

namespace
{

// ------------------------------------------------------------------------- the cases' setters

/// Calls @p apply with @p component as the first of @p First, @p Rest that it is (a dynamic_cast,
/// as Java's reflection finds the setter of the component's class); false when it is none of them.
template <class First, class... Rest, class Apply>
[[nodiscard]] bool applyAs(RocketComponent& component, const Apply& apply)
{
    if (auto* const target = dynamic_cast<First*>(&component))
    {
        apply(*target);
        return true;
    }
    if constexpr (sizeof...(Rest) > 0)
    {
        return applyAs<Rest...>(component, apply);
    }
    else
    {
        return false;
    }
}

/// A setter of a case's component lines taking a value of @p Value: false when the component has
/// no such setter.
template <class Value>
using CaseSetter = bool (*)(RocketComponent&, Value);

template <class Value>
struct CaseProperty
{
    std::string_view  name;
    CaseSetter<Value> set;

    /// set(@p component, @p value): whether @p component has the setter.
    [[nodiscard]] bool applyTo(RocketComponent& component, Value value) const
    {
        return set(component, value);
    }
};

// The double setters the cases use, by property (the classes in the order a dynamic_cast must try
// them: a derived class that hides its base's setter first).
constexpr auto kDoubleProperties = std::to_array<CaseProperty<double>>({
    {.name = "length",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<SymmetricComponent, RingComponent, MassObject, LaunchLug, TubeFinSet,
                            EllipticalFinSet>(c, [v](auto& t) { t.setLength(v); });
         }},
    {.name = "outerRadius",
     .set = [](RocketComponent& c,
               double v) { return applyAs<Coaxial>(c, [v](Coaxial& t) { t.setOuterRadius(v); }); }},
    {.name = "thickness",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<SymmetricComponent, RingComponent, LaunchLug, TubeFinSet, FinSet>(
                 c, [v](auto& t) { t.setThickness(v); });
         }},
    {.name = "foreRadius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setForeRadius(v); });
         }},
    {.name = "aftRadius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setAftRadius(v); });
         }},
    {.name = "shapeParameter",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setShapeParameter(v); });
         }},
    {.name = "foreShoulderRadius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setForeShoulderRadius(v); });
         }},
    {.name = "foreShoulderThickness",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setForeShoulderThickness(v); });
         }},
    {.name = "foreShoulderLength",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setForeShoulderLength(v); });
         }},
    {.name = "aftShoulderRadius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setAftShoulderRadius(v); });
         }},
    {.name = "aftShoulderThickness",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setAftShoulderThickness(v); });
         }},
    {.name = "aftShoulderLength",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<Transition>(c, [v](Transition& t) { t.setAftShoulderLength(v); });
         }},
    {.name = "baseRadius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<NoseCone>(c, [v](NoseCone& t) { t.setBaseRadius(v); });
         }},
    {.name = "shoulderRadius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<NoseCone>(c, [v](NoseCone& t) { t.setShoulderRadius(v); });
         }},
    {.name = "shoulderThickness",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<NoseCone>(c, [v](NoseCone& t) { t.setShoulderThickness(v); });
         }},
    {.name = "shoulderLength",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<NoseCone>(c, [v](NoseCone& t) { t.setShoulderLength(v); });
         }},
    {.name = "motorOverhang",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<MotorMount>(c, [v](MotorMount& t) { t.setMotorOverhang(v); });
         }},
    {.name = "cantAngle",
     .set  = [](RocketComponent& c,
                double v) { return applyAs<FinSet>(c, [v](FinSet& t) { t.setCantAngle(v); }); }},
    {.name = "rootChord",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<TrapezoidFinSet>(c, [v](TrapezoidFinSet& t) { t.setRootChord(v); });
         }},
    {.name = "tipChord",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<TrapezoidFinSet>(c, [v](TrapezoidFinSet& t) { t.setTipChord(v); });
         }},
    {.name = "sweep",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<TrapezoidFinSet>(c, [v](TrapezoidFinSet& t) { t.setSweep(v); });
         }},
    {.name = "height",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<TrapezoidFinSet, EllipticalFinSet>(c, [v](auto& t) { t.setHeight(v); });
         }},
    {.name = "tabHeight",
     .set  = [](RocketComponent& c,
                double v) { return applyAs<FinSet>(c, [v](FinSet& t) { t.setTabHeight(v); }); }},
    {.name = "tabLength",
     .set  = [](RocketComponent& c,
                double v) { return applyAs<FinSet>(c, [v](FinSet& t) { t.setTabLength(v); }); }},
    {.name = "tabOffset",
     .set  = [](RocketComponent& c,
                double v) { return applyAs<FinSet>(c, [v](FinSet& t) { t.setTabOffset(v); }); }},
    {.name = "filletRadius",
     .set  = [](RocketComponent& c,
                double v) { return applyAs<FinSet>(c, [v](FinSet& t) { t.setFilletRadius(v); }); }},
    {.name = "angleOffset",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<AnglePositionable>(c,
                                               [v](AnglePositionable& t) { t.setAngleOffset(v); });
         }},
    {.name = "radius",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<MassObject>(c, [v](MassObject& t) { t.setRadius(v); });
         }},
    {.name = "radialPosition",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<MassObject, RingComponent>(c, [v](auto& t) { t.setRadialPosition(v); });
         }},
    {.name = "radialDirection",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<MassObject, RingComponent>(c,
                                                       [v](auto& t) { t.setRadialDirection(v); });
         }},
    {.name = "baseHeight",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<RailButton>(c, [v](RailButton& t) { t.setBaseHeight(v); });
         }},
    {.name = "flangeHeight",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<RailButton>(c, [v](RailButton& t) { t.setFlangeHeight(v); });
         }},
    {.name = "totalHeight",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<RailButton>(c, [v](RailButton& t) { t.setTotalHeight(v); });
         }},
    {.name = "screwHeight",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<RailButton>(c, [v](RailButton& t) { t.setScrewHeight(v); });
         }},
    {.name = "innerDiameter",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<RailButton>(c, [v](RailButton& t) { t.setInnerDiameter(v); });
         }},
    {.name = "outerDiameter",
     .set =
         [](RocketComponent& c, double v) {
             return applyAs<RailButton>(c, [v](RailButton& t) { t.setOuterDiameter(v); });
         }},
});

// The boolean setters the cases use.
constexpr auto kBooleanProperties =
    std::to_array<CaseProperty<bool>>({
        {.name = "outerRadiusAutomatic",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<BodyTube, TubeFinSet, Bulkhead, EngineBlock, CenteringRing,
                                TubeCoupler>(c, [v](auto& t) { t.setOuterRadiusAutomatic(v); });
             }},
        {.name = "foreRadiusAutomatic",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<Transition>(c, [v](Transition& t) { t.setForeRadiusAutomatic(v); });
             }},
        {.name = "aftRadiusAutomatic",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<Transition>(c, [v](Transition& t) { t.setAftRadiusAutomatic(v); });
             }},
        {.name = "baseRadiusAutomatic",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<NoseCone>(c, [v](NoseCone& t) { t.setBaseRadiusAutomatic(v); });
             }},
        {.name = "filled",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<SymmetricComponent>(c,
                                                    [v](SymmetricComponent& t) { t.setFilled(v); });
             }},
        {.name = "foreShoulderCapped",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<Transition>(c, [v](Transition& t) { t.setForeShoulderCapped(v); });
             }},
        {.name = "aftShoulderCapped",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<Transition>(c, [v](Transition& t) { t.setAftShoulderCapped(v); });
             }},
        {.name = "shoulderCapped",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<NoseCone>(c, [v](NoseCone& t) { t.setShoulderCapped(v); });
             }},
        {.name = "motorMount",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<MotorMount>(c, [v](MotorMount& t) { t.setMotorMount(v); });
             }},
        {.name = "visible",
         .set =
             [](RocketComponent& c, bool v) {
                 c.setVisible(v);
                 return true;
             }},
        {.name = "radiusAutomatic",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<MassObject>(c, [v](MassObject& t) { t.setRadiusAutomatic(v); });
             }},
        {.name = "insideColorComponentHandler.separateInsideOutside",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<InsideColorComponent>(c, [v](InsideColorComponent& t) {
                     t.getInsideColorComponentHandler().setSeparateInsideOutside(v);
                 });
             }},
        {.name = "insideColorComponentHandler.edgesSameAsInside",
         .set =
             [](RocketComponent& c, bool v) {
                 return applyAs<InsideColorComponent>(c, [v](InsideColorComponent& t) {
                     t.getInsideColorComponentHandler().setEdgesSameAsInside(v);
                 });
             }},
    });

// The int setters the cases use.
constexpr auto kIntProperties = std::to_array<CaseProperty<int>>({
    {.name = "finCount",
     .set =
         [](RocketComponent& c, int v) {
             return applyAs<FinSet, TubeFinSet>(c, [v](auto& t) { t.setFinCount(v); });
         }},
    {.name = "instanceCount",
     .set =
         [](RocketComponent& c, int v) {
             c.setInstanceCount(v);
             return true;
         }},
});

/// The setter @p name of @p properties, or null.
template <class Value, std::size_t N>
[[nodiscard]] const CaseProperty<Value>* findProperty(
    const std::array<CaseProperty<Value>, N>& properties, std::string_view name)
{
    for (const CaseProperty<Value>& property : properties)
    {
        if (property.name == name)
        {
            return &property;
        }
    }
    return nullptr;
}

/// TestRockets.generateMotor_<name>().
[[nodiscard]] std::shared_ptr<const ThrustCurveMotor> testRocketMotor(std::string_view name)
{
    using Maker = std::shared_ptr<const ThrustCurveMotor> (*)();
    constexpr std::array<std::pair<std::string_view, Maker>, 7> kMakers{{
        {"M1350_75mm", &motorM1350},
        {"G77_29mm", &motorG77},
        {"A8_18mm", &motorA8},
        {"A10_13mm", &motorA10},
        {"B4_18mm", &motorB4},
        {"C6_18mm", &motorC6},
        {"D21_18mm", &motorD21},
    }};
    for (const auto& [motorName, maker] : kMakers)
    {
        if (motorName == name)
        {
            return maker();
        }
    }
    return nullptr;
}

/// A refused line: ErrorCode::INVALID_ARGUMENT.
[[nodiscard]] std::unexpected<Error> refused(std::string_view what, std::string_view property,
                                             std::string_view value)
{
    return fail(ErrorCode::INVALID_ARGUMENT, std::format("{} {}={}", what, property, value));
}

/// "motor=<name>": the mount's motor configuration for @p fcid, as MeshCases.set() makes it.
[[nodiscard]] Result<void> setMotor(RocketComponent& component, std::string_view value,
                                    const FlightConfigurationId& fcid)
{
    auto* const mount = dynamic_cast<MotorMount*>(&component);
    if (mount == nullptr)
    {
        return refused("no motor mount for", "motor", value);
    }
    std::shared_ptr<const ThrustCurveMotor> motor = testRocketMotor(value);
    if (motor == nullptr)
    {
        return refused("no motor", "motor", value);
    }
    MotorConfiguration configuration{*mount, fcid};
    configuration.setMotor(std::move(motor));
    mount->setMotorConfig(std::move(configuration), fcid);
    return {};
}

/// "points=x:y,x:y,...": a freeform fin set's points (FreeformFinSet.setPoints(CoordinateIF[])).
[[nodiscard]] Result<void> setPoints(RocketComponent& component, std::string_view value)
{
    auto* const fins = dynamic_cast<FreeformFinSet*>(&component);
    if (fins == nullptr)
    {
        return refused("no freeform fin set for", "points", value);
    }
    std::vector<Coordinate> points;
    for (const std::string_view pair : Strings::split(value, ','))
    {
        const std::size_t colon = pair.find(':');
        if (colon == std::string_view::npos)
        {
            return refused("not a point in", "points", value);
        }
        const std::optional<double> x = Strings::javaParseDouble(pair.substr(0, colon));
        const std::optional<double> y = Strings::javaParseDouble(pair.substr(colon + 1));
        if (!x.has_value() || !y.has_value())
        {
            return refused("not a point in", "points", value);
        }
        points.emplace_back(*x, *y);
    }
    fins->setPoints(points);
    return {};
}

/// "shapeType" and "axialMethod": an enum constant's name.
[[nodiscard]] Result<void> setEnum(RocketComponent& component, std::string_view property,
                                   std::string_view value)
{
    if (property == "shapeType")
    {
        const std::optional<TransitionShape> shape      = transitionShapeFromName(value);
        auto* const                          transition = dynamic_cast<Transition*>(&component);
        if (!shape.has_value() || transition == nullptr)
        {
            return refused("no", property, value);
        }
        transition->setShapeType(*shape);
        return {};
    }
    for (const AxialMethod method : kAllAxialMethods)
    {
        if (axialMethodName(method) == value)
        {
            component.setAxialMethod(method);
            return {};
        }
    }
    return refused("no", property, value);
}

/// A setter of a double, an int or a boolean, by its name.
[[nodiscard]] Result<void> setValue(RocketComponent& component, std::string_view property,
                                    std::string_view value)
{
    if (const auto* const setter = findProperty(kDoubleProperties, property))
    {
        const std::optional<double> number = Strings::javaParseDouble(value);
        if (!number.has_value() || !setter->applyTo(component, *number))
        {
            return refused("no", property, value);
        }
        return {};
    }
    if (const auto* const setter = findProperty(kBooleanProperties, property))
    {
        if ((value != "true" && value != "false") || !setter->applyTo(component, value == "true"))
        {
            return refused("no", property, value);
        }
        return {};
    }
    if (const auto* const setter = findProperty(kIntProperties, property))
    {
        const std::optional<int> number = Strings::parseInt(value);
        if (!number.has_value() || !setter->applyTo(component, *number))
        {
            return refused("no", property, value);
        }
        return {};
    }
    return refused("an unknown setter", property, value);
}

/// MeshCases.set(): one property of a component line.
[[nodiscard]] Result<void> setProperty(RocketComponent& component, std::string_view property,
                                       std::string_view value, const FlightConfigurationId& fcid)
{
    if (property == "motor")
    {
        return setMotor(component, value, fcid);
    }
    if (property == "points")
    {
        return setPoints(component, value);
    }
    if (property == "shapeType" || property == "axialMethod")
    {
        return setEnum(component, property, value);
    }
    return setValue(component, property, value);
}

/// The kind whose Java class is @p className.
[[nodiscard]] std::optional<ComponentKind> kindOfClass(std::string_view className)
{
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (QtRocket::className(kind) == className && ComponentFactory::isCreatable(kind))
        {
            return kind;
        }
    }
    return std::nullopt;
}

/// The component lines added to @p replayed's stages, their setters called (the loop of
/// MeshCases.build()).
[[nodiscard]] Result<void> addCaseComponents(Figure3DPinCase&                      replayed,
                                             std::span<const MeshCaseComponentPin> components)
{
    std::vector<RocketComponent*> parents;
    std::size_t                   stageOfParents = replayed.stages.size();
    for (const MeshCaseComponentPin& line : components)
    {
        const std::optional<ComponentKind> kind = kindOfClass(line.className);
        if (!kind.has_value() || line.stage >= replayed.stages.size())
        {
            return refused("a component line of", "class", line.className);
        }
        if (line.stage != stageOfParents)
        {
            parents.assign(1, replayed.stages.at(line.stage));
            stageOfParents = line.stage;
        }
        while (parents.size() > line.depth)
        {
            parents.pop_back();
        }
        // MeshCases.read() refuses a line deeper than the one above it plus one.
        if (parents.empty() || line.depth > parents.size() || !parents.back()->isCompatible(*kind))
        {
            return refused("a component line below nothing it fits of", "class", line.className);
        }
        RocketComponent& component =
            parents.back()->addChild(ComponentFactory::createWithBuiltinMaterials(*kind));
        parents.push_back(&component);
        replayed.components.push_back(&component);
        for (const auto& [property, value] : line.properties)
        {
            if (Result<void> set = setProperty(component, property, value, replayed.configuration);
                !set.has_value())
            {
                return set;
            }
        }
    }
    return {};
}

// ------------------------------------------------------------------------------- the designs

/// The differences between a design's pinned document and the design at every quality the index
/// lists: the snapshot there, its configuration and its components.
[[nodiscard]] std::vector<std::string> designDifferences(
    const MeshIndexDesignPin& listed, const MeshDesignPin& pins, const Rocket& rocket,
    std::span<const RocketComponent* const> components)
{
    std::vector<std::string> out;
    for (const MeshPinQuality quality : listed.qualities)
    {
        const MeshSnapshotPin* const snapshot = pins.at(quality);
        if (snapshot == nullptr)
        {
            out.push_back(std::format("no snapshot at {}", meshPinQualityName(quality)));
            continue;
        }
        const std::string selected = rocket.getSelectedConfiguration().getId().toString();
        if (snapshot->configuration != selected)
        {
            out.push_back(std::format("{}: the configuration {} is selected, not {}",
                                      meshPinQualityName(quality), selected,
                                      snapshot->configuration));
        }
        for (std::string& difference : pinnedComponentDifferences(snapshot->components, components))
        {
            out.push_back(std::format("{}: {}", meshPinQualityName(quality), difference));
        }
    }
    return out;
}

/// visitFigure3DPinDesigns() of the one design @p listed, whose document @p pins holds: true when
/// it was visited.
bool visitListedDesign(const Figure3DMeshPins& pins, const MeshIndexDesignPin& listed,
                       const std::function<void(const Figure3DPinDesignVisit&)>& visitor)
{
    const MeshDesignPin* const document = pins.design(listed.design);
    SCOPED_TRACE(listed.design);
    const Result<Figure3DPinDesign> design = loadFigure3DPinDesign(listed);
    if (!design.has_value())
    {
        ADD_FAILURE() << listed.design << ": " << design.error().message;
        return false;
    }
    const std::vector<const RocketComponent*> components = design->components();
    const std::vector<std::string>            problems =
        designDifferences(listed, *document, design->rocket(), components);
    if (!problems.empty())
    {
        ADD_FAILURE() << listed.design << ": " << problems.front() << " (and "
                      << problems.size() - 1 << " more)";
        return false;
    }
    visitor(Figure3DPinDesignVisit{
        .listed = &listed, .pins = document, .design = &*design, .components = components});
    return true;
}

/// The components of @p design's every listed quality handed to @p visitor: how many.
std::size_t visitComponentsOf(const Figure3DPinDesignVisit&                                design,
                              const std::function<void(const Figure3DPinComponentVisit&)>& visitor)
{
    std::size_t visited = 0;
    for (const MeshPinQuality quality : design.listed->qualities)
    {
        const MeshSnapshotPin* const snapshot = design.pins->at(quality);
        for (const MeshComponentPin& pin : snapshot->components)
        {
            visitor(Figure3DPinComponentVisit{.design    = &design,
                                              .quality   = quality,
                                              .snapshot  = snapshot,
                                              .pin       = &pin,
                                              .component = design.components[pin.tree]});
            ++visited;
        }
    }
    return visited;
}

}  // namespace

std::filesystem::path figure3DRepositoryDir()
{
    return dataDir().parent_path();
}

const ThrustCurveMotorSetDatabase& figure3DPinDesignMotors(std::string_view kind)
{
    return kind == "testrocket" ? testRocketMotors() : bundledMotorDatabase();
}

RenderQuality renderQualityOf(MeshPinQuality quality) noexcept
{
    switch (quality)
    {
        case MeshPinQuality::LOW:
            return RenderQuality::LOW;
        case MeshPinQuality::MEDIUM:
            return RenderQuality::MEDIUM;
        case MeshPinQuality::HIGH:
            return RenderQuality::HIGH;
    }
    return RenderQuality::HIGH;
}

MeshValues meshValuesOf(const Mesh& mesh)
{
    MeshValues values;
    values.indices = mesh.indices();
    values.vertices.reserve(mesh.vertices().size());
    for (const MeshVertex& vertex : mesh.vertices())
    {
        values.vertices.push_back(
            MeshVertexValues{.position = {vertex.position.x, vertex.position.y, vertex.position.z},
                             .normal   = {vertex.normal.x, vertex.normal.y, vertex.normal.z},
                             .uv       = {vertex.uv.x, vertex.uv.y},
                             .surface  = vertex.surfaceId});
    }
    return values;
}

std::vector<const RocketComponent*> Figure3DPinDesign::components() const
{
    return treeOrder(rocket());
}

Result<Figure3DPinDesign> loadFigure3DPinDesign(std::string_view name, std::string_view kind,
                                                const std::filesystem::path& file)
{
    Figure3DPinDesign design;
    design.name        = std::string(name);
    design.kind        = std::string(kind);
    design.file        = file.is_absolute() ? file : figure3DRepositoryDir() / file;
    design.environment = std::make_unique<DesignFileEnvironment>(
        DesignFileEnvironment::Presets::EXAMPLES, figure3DPinDesignMotors(kind));
    const GeneralRocketLoader loader(design.environment->context());
    Result<LoadedDocument>    loaded = loader.load(design.file);
    if (!loaded.has_value())
    {
        return std::unexpected(std::move(loaded.error()));
    }
    design.document = std::move(loaded->document);
    if (const Result<int> settled = settleAutomaticDimensions(design.rocket()); !settled)
    {
        return std::unexpected(settled.error());
    }
    return design;
}

Result<Figure3DPinDesign> loadFigure3DPinDesign(const MeshIndexDesignPin& listed)
{
    return loadFigure3DPinDesign(listed.design, listed.kind, std::filesystem::path(listed.file));
}

std::vector<std::string> pinnedComponentDifferences(
    std::span<const MeshComponentPin> pinned, std::span<const RocketComponent* const> components)
{
    std::vector<std::string> out;
    for (const MeshComponentPin& pin : pinned)
    {
        if (pin.tree >= components.size())
        {
            out.push_back(std::format("component {} ({} {}): the design has {} components",
                                      pin.tree, pin.className, pin.name, components.size()));
            continue;
        }
        const RocketComponent& component = *components[pin.tree];
        if (QtRocket::className(component.kind()) != pin.className ||
            component.getName() != pin.name)
        {
            out.push_back(std::format("component {}: {} {}, not {} {}", pin.tree,
                                      QtRocket::className(component.kind()), component.getName(),
                                      pin.className, pin.name));
        }
    }
    return out;
}

std::vector<const RocketComponent*> Figure3DPinCase::treeComponents() const
{
    return treeOrder(*rocket);
}

Result<Figure3DPinCase> replayFigure3DPinCase(std::span<const MeshCaseComponentPin> components,
                                              const std::vector<bool>&              stagesActive)
{
    Figure3DPinCase replayed;
    replayed.rocket = std::make_unique<Rocket>();
    for (std::size_t i = 0; i < stagesActive.size(); ++i)
    {
        replayed.stages.push_back(&replayed.rocket->addChild(std::make_unique<AxialStage>()));
    }
    replayed.configuration =
        replayed.rocket->createFlightConfiguration(FlightConfigurationId{}).getId();
    replayed.rocket->setSelectedConfiguration(replayed.configuration);

    if (Result<void> added = addCaseComponents(replayed, components); !added.has_value())
    {
        return std::unexpected(std::move(added.error()));
    }

    replayed.rocket->enableEvents();
    replayed.rocket->getSelectedConfiguration().update();
    for (std::size_t i = 0; i < replayed.stages.size(); ++i)
    {
        if (!stagesActive[i])
        {
            // The stage (and its sub-stages) inactive in the case's configuration, as the flight
            // configuration table's stage toggles make it (Java's _setStageActive(n, false)).
            replayed.rocket->getSelectedConfiguration().setStageActive(
                replayed.stages[i]->getStageNumber(), false);
        }
    }
    replayed.rocket->getSelectedConfiguration().update();

    if (const Result<int> settled = settleAutomaticDimensions(*replayed.rocket); !settled)
    {
        return std::unexpected(settled.error());
    }
    return replayed;
}

Result<Figure3DPinCase> replayFigure3DPinCase(const MeshCasePin& pin)
{
    if (pin.kind != "case")
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("{} is a {}, not a case", pin.name, pin.kind));
    }
    return replayFigure3DPinCase(pin.components, pin.stagesActive);
}

std::size_t visitFigure3DPinDesigns(
    const Figure3DMeshPins& pins, const std::function<void(const Figure3DPinDesignVisit&)>& visitor)
{
    std::size_t visited = 0;
    for (const MeshIndexDesignPin& listed : pins.index)
    {
        if (pins.design(listed.design) != nullptr && visitListedDesign(pins, listed, visitor))
        {
            ++visited;
        }
    }
    return visited;
}

bool visitFigure3DPinDesign(const Figure3DMeshPins& pins, std::string_view design,
                            const std::function<void(const Figure3DPinDesignVisit&)>& visitor)
{
    const auto listed = std::ranges::find(pins.index, design, &MeshIndexDesignPin::design);
    if (listed == pins.index.end() || pins.design(design) == nullptr)
    {
        ADD_FAILURE() << "no pins of the design " << design;
        return false;
    }
    return visitListedDesign(pins, *listed, visitor);
}

std::size_t visitFigure3DPinComponents(
    const Figure3DMeshPins&                                      pins,
    const std::function<void(const Figure3DPinComponentVisit&)>& visitor)
{
    std::size_t visited = 0;
    static_cast<void>(visitFigure3DPinDesigns(pins, [&](const Figure3DPinDesignVisit& design) {
        visited += visitComponentsOf(design, visitor);
    }));
    return visited;
}

std::size_t visitFigure3DPinComponents(
    const Figure3DMeshPins& pins, std::string_view design,
    const std::function<void(const Figure3DPinComponentVisit&)>& visitor)
{
    std::size_t visited = 0;
    static_cast<void>(
        visitFigure3DPinDesign(pins, design, [&](const Figure3DPinDesignVisit& designVisit) {
            visited += visitComponentsOf(designVisit, visitor);
        }));
    return visited;
}

}  // namespace QtRocket::Test
