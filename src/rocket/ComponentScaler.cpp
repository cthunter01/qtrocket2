#include "QtRocket/rocket/ComponentScaler.h"

#include <format>
#include <span>
#include <unordered_set>
#include <vector>

#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RadiusRingComponent.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/ThicknessRingComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

// Every scaler below is one of Java's: a GeneralScaler (set(get() * multiplier), skipped without
// calling the getter when its "auto" method returns true) or one of its Scaler classes, in the
// order of Java's tables. Java's table of a class is applied for every class of the component's
// chain, the superclass first; the functions below follow that chain with dynamic_cast.

// ------------------------------------------------------------------ the dimensions (Java's
// SCALERS_NO_OFFSET)

/// Java's OverrideScaler (ScaleDialog.java:724-744), which Java registers among the offsets of
/// RocketComponent (SCALERS_OFFSET, :98-99).
void scaleOverrides(RocketComponent& component, double multiplier, bool scaleMass)
{
    if (component.isCGOverridden())
    {
        component.setOverrideCGX(component.getOverrideCGX() * multiplier);
    }

    if (scaleMass && component.isMassOverridden())
    {
        component.setOverrideMass(component.getOverrideMass() * MathUtil::pow3(multiplier));
    }
}

/// BodyComponent's Length (Java registers it on BodyComponent, which QtRocket folds into
/// SymmetricComponent) and SymmetricComponent's Thickness unless isFilled.
void scaleSymmetricComponent(SymmetricComponent& component, double multiplier)
{
    component.setLength(component.getLength() * multiplier);
    if (!component.isFilled())
    {
        component.setThickness(component.getThickness() * multiplier);
    }
}

/// Java's TransitionScaler (ScaleDialog.java:746-771), then Transition's shoulder thicknesses and
/// lengths (:115-118).
void scaleTransition(Transition& transition, double multiplier)
{
    const auto foreRadius = [&transition, multiplier] {
        if (!transition.isForeRadiusAutomatic())
        {
            transition.setForeRadius(transition.getForeRadius() * multiplier);
        }
    };
    const auto aftRadius = [&transition, multiplier] {
        if (!transition.isAftRadiusAutomatic())
        {
            transition.setAftRadius(transition.getAftRadius() * multiplier);
        }
    };
    const auto shoulderRadii = [&transition, multiplier] {
        transition.setForeShoulderRadius(transition.getForeShoulderRadius() * multiplier, false);
        transition.setAftShoulderRadius(transition.getAftShoulderRadius() * multiplier, false);
    };

    // A multiplier of at least 1 scales the radii first, so that a shoulder radius does not
    // become larger than its radius; a smaller one the shoulder radii first, so that a radius
    // does not become smaller than its shoulder radius (Java's comments).
    if (multiplier >= 1)
    {
        foreRadius();
        aftRadius();
        shoulderRadii();
    }
    else
    {
        shoulderRadii();
        foreRadius();
        aftRadius();
    }

    transition.setForeShoulderThickness(transition.getForeShoulderThickness() * multiplier);
    transition.setForeShoulderLength(transition.getForeShoulderLength() * multiplier);
    transition.setAftShoulderThickness(transition.getAftShoulderThickness() * multiplier);
    transition.setAftShoulderLength(transition.getAftShoulderLength() * multiplier);
}

/// Java's NoseConeScaler (ScaleDialog.java:773-794), then NoseCone's ShoulderThickness and
/// ShoulderLength (:124-125). The shoulder radius is set with its one-argument setter, which
/// clamps it to the base radius.
void scaleNoseCone(NoseCone& noseCone, double multiplier)
{
    const auto baseRadius = [&noseCone, multiplier] {
        if (!noseCone.isBaseRadiusAutomatic())
        {
            noseCone.setBaseRadius(noseCone.getBaseRadius() * multiplier);
        }
    };
    const auto shoulderRadius = [&noseCone, multiplier] {
        noseCone.setShoulderRadius(noseCone.getShoulderRadius() * multiplier);
    };

    if (multiplier >= 1)
    {
        baseRadius();
        shoulderRadius();
    }
    else
    {
        shoulderRadius();
        baseRadius();
    }

    noseCone.setShoulderThickness(noseCone.getShoulderThickness() * multiplier);
    noseCone.setShoulderLength(noseCone.getShoulderLength() * multiplier);
}

/// BodyTube's OuterRadius unless isOuterRadiusAutomatic, and MotorOverhang (:128-129).
void scaleBodyTube(BodyTube& bodyTube, double multiplier)
{
    if (!bodyTube.isOuterRadiusAutomatic())
    {
        bodyTube.setOuterRadius(bodyTube.getOuterRadius() * multiplier);
    }
    bodyTube.setMotorOverhang(bodyTube.getMotorOverhang() * multiplier);
}

/// The scalers of a SymmetricComponent's chain: SymmetricComponent's, then the nose cone's, the
/// transition's (not for a nose cone, ScaleDialog.java:586-589) or the body tube's.
void scaleBodyComponent(SymmetricComponent& component, double multiplier)
{
    scaleSymmetricComponent(component, multiplier);

    if (auto* noseCone = dynamic_cast<NoseCone*>(&component))
    {
        scaleNoseCone(*noseCone, multiplier);
    }
    else if (auto* transition = dynamic_cast<Transition*>(&component))
    {
        scaleTransition(*transition, multiplier);
    }
    else if (auto* bodyTube = dynamic_cast<BodyTube*>(&component))
    {
        scaleBodyTube(*bodyTube, multiplier);
    }
}

/// Java's RailButtonScaler (ScaleDialog.java:882-903): the order keeps the diameters and heights
/// from clipping one another.
void scaleRailButton(RailButton& button, double multiplier)
{
    const auto outerDiameter = [&button, multiplier] {
        button.setOuterDiameter(button.getOuterDiameter() * multiplier);
    };
    const auto innerDiameter = [&button, multiplier] {
        button.setInnerDiameter(button.getInnerDiameter() * multiplier);
    };
    const auto totalHeight = [&button, multiplier] {
        button.setTotalHeight(button.getTotalHeight() * multiplier);
    };
    const auto baseHeight = [&button, multiplier] {
        button.setBaseHeight(button.getBaseHeight() * multiplier);
    };
    const auto flangeHeight = [&button, multiplier] {
        button.setFlangeHeight(button.getFlangeHeight() * multiplier);
    };

    if (multiplier >= 1)
    {
        outerDiameter();
        innerDiameter();
        totalHeight();
        baseHeight();
        flangeHeight();
    }
    else
    {
        innerDiameter();
        outerDiameter();
        baseHeight();
        flangeHeight();
        totalHeight();
    }
}

/// LaunchLug's OuterRadius, Thickness and Length (:138-140), in this order whatever the
/// multiplier.
void scaleLaunchLug(LaunchLug& lug, double multiplier)
{
    lug.setOuterRadius(lug.getOuterRadius() * multiplier);
    lug.setThickness(lug.getThickness() * multiplier);
    lug.setLength(lug.getLength() * multiplier);
}

/// The shape of a fin set's subclass: TrapezoidFinSet's Sweep, RootChord, TipChord and Height
/// (:148-151), EllipticalFinSet's Length and Height (:154-155), or Java's FreeformFinSetScaler
/// (:833-844: every point multiplied, the weight too, then setPoints() without validating the
/// tab).
void scaleFinShape(FinSet& finSet, double multiplier)
{
    if (auto* trapezoid = dynamic_cast<TrapezoidFinSet*>(&finSet))
    {
        trapezoid->setSweep(trapezoid->getSweep() * multiplier);
        trapezoid->setRootChord(trapezoid->getRootChord() * multiplier);
        trapezoid->setTipChord(trapezoid->getTipChord() * multiplier);
        trapezoid->setHeight(trapezoid->getHeight() * multiplier);
    }
    else if (auto* elliptical = dynamic_cast<EllipticalFinSet*>(&finSet))
    {
        elliptical->setLength(elliptical->getLength() * multiplier);
        elliptical->setHeight(elliptical->getHeight() * multiplier);
    }
    else if (auto* freeform = dynamic_cast<FreeformFinSet*>(&finSet))
    {
        std::vector<Coordinate> points = freeform->getFinPoints();
        for (Coordinate& point : points)
        {
            point = point.multiply(multiplier);
        }
        freeform->setPoints(points, false);
    }
}

/// Java's FinSetScaler (ScaleDialog.java:810-831), then the subclass's shape (scaleFinShape()).
void scaleFinSet(FinSet& finSet, double multiplier)
{
    const AxialMethod originalTabOffsetMethod = finSet.getTabOffsetMethod();
    // The offset in its own method, for a trapezoidal fin (bug 67, below); Java reads none here.
    const double originalTabOffset = finSet.getTabOffset();
    finSet.setTabOffsetMethod(AxialMethod::ABSOLUTE);

    const double tabOffset = finSet.getTabOffset() * multiplier;

    finSet.setThickness(finSet.getThickness() * multiplier);
    finSet.setTabHeight(finSet.getTabHeight() * multiplier);
    finSet.setTabLength(finSet.getTabLength() * multiplier);

    finSet.setTabOffset(tabOffset);

    scaleFinShape(finSet, multiplier);

    // OpenRocket bug 67 (a trapezoidal fin's tab moves off the fin): Java restores the method
    // right after setTabOffset(), before the subclass's scalers, and
    // TrapezoidFinSet.setRootChord() then recomputes the tab position from the offset that the
    // method gave for the old root chord (updateTabPosition()): a tab placed from the MIDDLE
    // moves back by (multiplier - 1) * rootChord / 2, from the BOTTOM by twice that. Restored
    // after the shape, the method turns the scaled position into the offset for the new root
    // chord (and the offset of an elliptical or freeform fin's tab, whose position Java keeps,
    // is no longer the one of the old length).
    finSet.setTabOffsetMethod(originalTabOffsetMethod);
    if (dynamic_cast<const TrapezoidFinSet*>(&finSet) != nullptr)
    {
        // A trapezoidal fin's tab is placed by its offset (its setters recompute the position
        // from it): the offset in its method times the multiplier is the same place, and an
        // offset of 0 stays exactly 0 (worked out from the scaled position, it could come back
        // as a rounding residue, 1.4e-17 for a tab of 5 cm on a fin of 5.08 cm scaled by 3). An
        // elliptical or freeform fin keeps the offset of its position, as Java saves it.
        finSet.setTabOffset(originalTabOffset * multiplier);
    }
}

/// A tube fin set's dimensions, which Java never scales (OpenRocket bug 72).
void scaleTubeFinSet(TubeFinSet& tubeFins, double multiplier)
{
    // OpenRocket bug 72 (tube fin sets are never scaled): Java's tables have no scaler for
    // TubeFinSet (nor for its superclass Tube), so a scale left the tubes at their length,
    // outer radius and wall thickness. They are scaled here: the length, then the outer radius
    // (unless automatic: it follows the body) and the thickness in the order of Java's
    // ThicknessRingComponentScaler, since both setters limit the thickness to the outer radius:
    // a multiplier of at least 1 the radius first, a smaller one the thickness first.
    tubeFins.setLength(tubeFins.getLength() * multiplier);

    const auto outerRadius = [&tubeFins, multiplier] {
        if (!tubeFins.isOuterRadiusAutomatic())
        {
            tubeFins.setOuterRadius(tubeFins.getOuterRadius() * multiplier);
        }
    };
    const auto thickness = [&tubeFins, multiplier] {
        tubeFins.setThickness(tubeFins.getThickness() * multiplier);
    };

    if (multiplier >= 1)
    {
        outerRadius();
        thickness();
    }
    else
    {
        thickness();
        outerRadius();
    }
}

/// MassObject's Radius unless isRadiusAutomatic and Length (:163-164), then the subclass's:
/// Java's MassComponentScaler (:796-808), Parachute's Diameter and LineLength (:173-174),
/// Streamer's StripLength and StripWidth (:177-178) or ShockCord's CordLength (:181).
void scaleMassObject(MassObject& massObject, double multiplier, bool scaleMass)
{
    if (!massObject.isRadiusAutomatic())
    {
        massObject.setRadius(massObject.getRadius() * multiplier);
    }
    massObject.setLength(massObject.getLength() * multiplier);

    if (auto* massComponent = dynamic_cast<MassComponent*>(&massObject))
    {
        if (scaleMass)
        {
            massComponent->setComponentMass(massComponent->getComponentMass() *
                                            MathUtil::pow3(multiplier));
        }
    }
    else if (auto* parachute = dynamic_cast<Parachute*>(&massObject))
    {
        parachute->setDiameter(parachute->getDiameter() * multiplier);
        parachute->setLineLength(parachute->getLineLength() * multiplier);
    }
    else if (auto* streamer = dynamic_cast<Streamer*>(&massObject))
    {
        streamer->setStripLength(streamer->getStripLength() * multiplier);
        streamer->setStripWidth(streamer->getStripWidth() * multiplier);
    }
    else if (auto* shockCord = dynamic_cast<ShockCord*>(&massObject))
    {
        shockCord->setCordLength(shockCord->getCordLength() * multiplier);
    }
}

/// Java's ThicknessRingComponentScaler (ScaleDialog.java:865-880), then InnerTube's
/// MotorOverhang (:193).
void scaleThicknessRing(ThicknessRingComponent& ring, double multiplier)
{
    const auto outerRadius = [&ring, multiplier] {
        if (!ring.isOuterRadiusAutomatic())
        {
            ring.setOuterRadius(ring.getOuterRadius() * multiplier);
        }
    };
    const auto thickness = [&ring, multiplier] {
        ring.setThickness(ring.getThickness() * multiplier);
    };

    if (multiplier >= 1)
    {
        outerRadius();
        thickness();
    }
    else
    {
        thickness();
        outerRadius();
    }

    if (auto* innerTube = dynamic_cast<InnerTube*>(&ring))
    {
        innerTube->setMotorOverhang(innerTube->getMotorOverhang() * multiplier);
    }
}

/// Java's RadiusRingComponentScaler (ScaleDialog.java:846-863).
void scaleRadiusRing(RadiusRingComponent& ring, double multiplier)
{
    const auto outerRadius = [&ring, multiplier] {
        if (!ring.isOuterRadiusAutomatic())
        {
            ring.setOuterRadius(ring.getOuterRadius() * multiplier);
        }
    };
    const auto innerRadius = [&ring, multiplier] {
        if (!ring.isInnerRadiusAutomatic())
        {
            ring.setInnerRadius(ring.getInnerRadius() * multiplier);
        }
    };

    if (multiplier >= 1)
    {
        outerRadius();
        innerRadius();
    }
    else
    {
        innerRadius();
        outerRadius();
    }
}

/// RingComponent's Length (:184), then the thickness ring's or the radius ring's scaler. (Java's
/// Sleeve, a RingComponent with neither, has no counterpart in QtRocket.)
void scaleRingComponent(RingComponent& ring, double multiplier)
{
    ring.setLength(ring.getLength() * multiplier);

    if (auto* thicknessRing = dynamic_cast<ThicknessRingComponent*>(&ring))
    {
        scaleThicknessRing(*thicknessRing, multiplier);
    }
    else if (auto* radiusRing = dynamic_cast<RadiusRingComponent*>(&ring))
    {
        scaleRadiusRing(*radiusRing, multiplier);
    }
}

// ------------------------------------------------------------------ the collection

/// Java's addChildrenToSelection(): appends every subcomponent of @p component in pre-order to
/// @p components unless it is present (@p present holds what @p components holds).
void addSubcomponents(RocketComponent& component, std::vector<RocketComponent*>& components,
                      std::unordered_set<const RocketComponent*>& present)
{
    for (RocketComponent* child : component.getChildren())
    {
        if (present.insert(child).second)
        {
            components.push_back(child);
        }
        addSubcomponents(*child, components, present);
    }
}

/// The components of Scope::SUBSELECTION (Java's doScale() over a copy of the selection).
std::vector<RocketComponent*> withSubcomponents(std::span<RocketComponent* const> selection)
{
    std::vector<RocketComponent*>              components(selection.begin(), selection.end());
    std::unordered_set<const RocketComponent*> present(selection.begin(), selection.end());
    for (RocketComponent* component : selection)
    {
        addSubcomponents(*component, components, present);
    }
    return components;
}

/// Java's check at the start of doScale(), !(SCALE_MIN <= mul && mul <= SCALE_MAX), which a NaN
/// fails too; Java shows handleErrorCondition("Illegal multiplier value, mul=...").
void requireMultiplierInRange(double multiplier)
{
    const bool inRange =
        ComponentScaler::kScaleMin <= multiplier && multiplier <= ComponentScaler::kScaleMax;
    if (!inRange)
    {
        bug(std::format("Illegal multiplier value, mul={}", multiplier));
    }
}

}  // namespace

bool ComponentScaler::isIdentity(double multiplier) noexcept
{
    return MathUtil::equals(multiplier, 1.0);
}

std::vector<RocketComponent*> ComponentScaler::components(
    Rocket& rocket, Scope scope, std::span<RocketComponent* const> selection)
{
    for (const RocketComponent* component : selection)
    {
        QTROCKET_ASSERT(component != nullptr);
        QTROCKET_ASSERT(&component->getRoot() == &rocket);
    }

    switch (scope)
    {
        case Scope::ROCKET:
        {
            std::vector<RocketComponent*>       components{&rocket};
            const std::vector<RocketComponent*> children = rocket.getAllChildren();
            components.insert(components.end(), children.begin(), children.end());
            return components;
        }
        case Scope::SUBSELECTION:
            return withSubcomponents(selection);
        case Scope::SELECTION:
            return {selection.begin(), selection.end()};
    }
    QTROCKET_UNREACHABLE();
}

void ComponentScaler::scaleAll(std::span<RocketComponent* const> components, double multiplier,
                               bool scaleMass, bool scaleOffsets)
{
    requireMultiplierInRange(multiplier);
    if (isIdentity(multiplier))
    {
        return;
    }

    // The offsets of every component first, then the dimensions of every one (doScale()).
    if (scaleOffsets)
    {
        for (RocketComponent* component : components)
        {
            scaleOffset(*component, multiplier);
        }
    }
    for (RocketComponent* component : components)
    {
        scale(*component, multiplier, scaleMass);
    }
}

void ComponentScaler::scaleDesign(Rocket& rocket, Scope scope,
                                  std::span<RocketComponent* const> selection, double multiplier,
                                  bool scaleMass, bool scaleOffsets)
{
    // The order of Java's doScale(): the range first, then the multiplier of 1, then the
    // components.
    requireMultiplierInRange(multiplier);
    if (isIdentity(multiplier))
    {
        return;
    }
    const std::vector<RocketComponent*> scaled = components(rocket, scope, selection);
    scaleAll(scaled, multiplier, scaleMass, scaleOffsets);
}

void ComponentScaler::scale(RocketComponent& component, double multiplier, bool scaleMass)
{
    // RocketComponent. OpenRocket bug 70 ("Update explicit mass values" leaves override masses and
    // CG overrides unscaled unless "Scale component offsets" is ticked): Java registers its
    // OverrideScaler among RocketComponent's offset scalers (SCALERS_OFFSET), which run only with
    // the offsets. The overrides are the component's own dimensions (the CG override is in its
    // own frame), so they are scaled here, with the other dimensions, whatever the offsets.
    scaleOverrides(component, multiplier, scaleMass);

    if (auto* symmetric = dynamic_cast<SymmetricComponent*>(&component))
    {
        scaleBodyComponent(*symmetric, multiplier);
    }
    else if (auto* finSet = dynamic_cast<FinSet*>(&component))
    {
        scaleFinSet(*finSet, multiplier);
    }
    else if (auto* railButton = dynamic_cast<RailButton*>(&component))
    {
        scaleRailButton(*railButton, multiplier);
    }
    else if (auto* lug = dynamic_cast<LaunchLug*>(&component))
    {
        scaleLaunchLug(*lug, multiplier);
    }
    else if (auto* tubeFins = dynamic_cast<TubeFinSet*>(&component))
    {
        scaleTubeFinSet(*tubeFins, multiplier);
    }
    else if (auto* massObject = dynamic_cast<MassObject*>(&component))
    {
        scaleMassObject(*massObject, multiplier, scaleMass);
    }
    else if (auto* ring = dynamic_cast<RingComponent*>(&component))
    {
        scaleRingComponent(*ring, multiplier);
    }
}

void ComponentScaler::scaleOffset(RocketComponent& component, double multiplier)
{
    // RocketComponent's AxialOffset (ScaleDialog.java:98; its OverrideScaler, :99, is a dimension
    // here: bug 70, see scale()).
    component.setAxialOffset(component.getAxialOffset() * multiplier);

    // ParallelStage's and PodSet's RadiusOffset (:102-103), RailButton's InstanceSeparation
    // (:135), MassObject's and RingComponent's RadialPosition (:165, :185).
    if (auto* boosters = dynamic_cast<ParallelStage*>(&component))
    {
        boosters->setRadiusOffset(boosters->getRadiusOffset() * multiplier);
    }
    else if (auto* pods = dynamic_cast<PodSet*>(&component))
    {
        pods->setRadiusOffset(pods->getRadiusOffset() * multiplier);
    }
    else if (auto* railButton = dynamic_cast<RailButton*>(&component))
    {
        railButton->setInstanceSeparation(railButton->getInstanceSeparation() * multiplier);
    }
    else if (auto* massObject = dynamic_cast<MassObject*>(&component))
    {
        massObject->setRadialPosition(massObject->getRadialPosition() * multiplier);
    }
    else if (auto* ring = dynamic_cast<RingComponent*>(&component))
    {
        ring->setRadialPosition(ring->getRadialPosition() * multiplier);
    }
}

}  // namespace QtRocket
