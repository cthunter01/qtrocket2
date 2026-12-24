#pragma once

// The designs the tests of the templates print, loaded as OpenRocket's print-templates probes
// loaded them (the examples and the test files without component presets, settled:
// settleAutomaticDimensions()), and the components each template kind prints, in the order of
// OpenRocket's strategies (visitor/TransitionStrategy, FinSetPrintStrategy; the centering rings'
// is CenteringRingStrategy::goDeep()).

#include <filesystem>
#include <memory>
#include <numbers>
#include <type_traits>
#include <utility>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Test
{

/// The design file @p path (an example of data/examples or a file of tests/data) loaded without
/// component presets and settled; an Error when it does not load or settle.
[[nodiscard]] inline Result<LoadedDocument> loadSettledPrintDesign(
    const std::filesystem::path& path)
{
    const GoldenExample design{.name = "print", .file = "print", .original = path, .resave = path};
    return loadSettledGoldenExample(design, ExampleSource::ORIGINAL,
                                    DesignFileEnvironment::Presets::NONE);
}

namespace Detail
{

/// TransitionStrategy.goDeep(): a NoseCone is printed in the nose cones' pass and never entered,
/// another Transition printed in the transitions' pass, any other component's children visited.
template <class Printed>
void collectTransitionsToPrint(const RocketComponent& component, bool noseCones,
                               std::vector<const Printed*>& out)
{
    for (const RocketComponent* const child : component.getChildren())
    {
        QTROCKET_ASSERT(child != nullptr);
        if (const auto* const noseCone = dynamic_cast<const NoseCone*>(child))
        {
            if constexpr (std::is_same_v<Printed, NoseCone>)
            {
                if (noseCones)
                {
                    out.push_back(noseCone);
                }
            }
        }
        else if (const auto* const transition = dynamic_cast<const Transition*>(child);
                 transition != nullptr && !noseCones)
        {
            if constexpr (std::is_same_v<Printed, Transition>)
            {
                out.push_back(transition);
            }
        }
        else if (child->getChildCount() > 0)
        {
            collectTransitionsToPrint(*child, noseCones, out);
        }
    }
}

/// FinSetPrintStrategy.goDeep(): a FinSet printed and not entered, any other component's
/// children visited.
inline void collectFinSetsToPrint(const RocketComponent& component, std::vector<const FinSet*>& out)
{
    for (const RocketComponent* const child : component.getChildren())
    {
        QTROCKET_ASSERT(child != nullptr);
        if (const auto* const finSet = dynamic_cast<const FinSet*>(child))
        {
            out.push_back(finSet);
        }
        else if (child->getChildCount() > 0)
        {
            collectFinSetsToPrint(*child, out);
        }
    }
}

}  // namespace Detail

/// The nose cones below @p root that get a template, in TransitionStrategy's order.
[[nodiscard]] inline std::vector<const NoseCone*> noseConesToPrint(const RocketComponent& root)
{
    std::vector<const NoseCone*> cones;
    Detail::collectTransitionsToPrint(root, true, cones);
    return cones;
}

/// The transitions (not nose cones) below @p root that get a template, in TransitionStrategy's
/// order.
[[nodiscard]] inline std::vector<const Transition*> transitionsToPrint(const RocketComponent& root)
{
    std::vector<const Transition*> transitions;
    Detail::collectTransitionsToPrint(root, false, transitions);
    return transitions;
}

/// The fin sets below @p root that get a template (of every stage), in FinSetPrintStrategy's
/// order.
[[nodiscard]] inline std::vector<const FinSet*> finSetsToPrint(const RocketComponent& root)
{
    std::vector<const FinSet*> finSets;
    Detail::collectFinSetsToPrint(root, finSets);
    return finSets;
}

/// The print-templates scout's synthetic design "edge-rings" (PrintTemplatesProbe), built as it
/// builds it: a new design whose stage holds an ogive nose cone and a body tube 0.6 m long of
/// outer radius 0.04 (its rings' outer radius is its inner one, 0.038), in which, positioned
/// from the tube's top: a 3-ring cluster mount (outer radius 0.009) at 0 and "cluster ring" at
/// 0.01; "mount A" (0.012, at the radial position 0.02 in the direction 0) and "mount B" (0.009,
/// direction PI) at 0.2 and "split ring" at 0.25; "off-centre mount" (0.012, radial position
/// 0.015) at 0.4, "off-centre ring" at 0.45 and "long ring", 0.15 long, at 0.38, which encloses
/// the mount. Every inner tube is 0.1 long and every ring 0.002 but the long one.
struct EdgeRingsDesign
{
    std::unique_ptr<OpenRocketDocument> document;
    InnerTube*                          clusterMount{nullptr};
    CenteringRing*                      clusterRing{nullptr};
    InnerTube*                          mountA{nullptr};
    InnerTube*                          mountB{nullptr};
    CenteringRing*                      splitRing{nullptr};
    InnerTube*                          offCentreMount{nullptr};
    CenteringRing*                      offCentreRing{nullptr};
    CenteringRing*                      longRing{nullptr};
};

namespace Detail
{

/// An inner tube of the design "edge-rings": @p outerRadius, 0.1 long, at @p offset from its
/// parent's top.
[[nodiscard]] inline std::unique_ptr<InnerTube> edgeRingsMount(const char* name, double outerRadius,
                                                               double offset)
{
    auto mount = std::make_unique<InnerTube>();
    mount->setName(name);
    mount->setOuterRadius(outerRadius);
    mount->setLength(0.1);
    mount->setAxialMethod(AxialMethod::TOP);
    mount->setAxialOffset(offset);
    return mount;
}

/// A centering ring of the design "edge-rings", at @p offset from its parent's top.
[[nodiscard]] inline std::unique_ptr<CenteringRing> edgeRingsRing(const char* name, double offset)
{
    auto ring = std::make_unique<CenteringRing>();
    ring->setName(name);
    ring->setAxialMethod(AxialMethod::TOP);
    ring->setAxialOffset(offset);
    return ring;
}

}  // namespace Detail

/// Builds the design "edge-rings" (see EdgeRingsDesign).
[[nodiscard]] inline EdgeRingsDesign makeEdgeRingsDesign()
{
    EdgeRingsDesign design;
    design.document   = OpenRocketDocumentFactory::createNewRocket();
    AxialStage& stage = *design.document->getRocket().getStage(0);
    stage.addChild(std::make_unique<NoseCone>(TransitionShape::OGIVE, 0.1, 0.02));
    BodyTube& tube = stage.addChild(std::make_unique<BodyTube>(0.3, 0.02));
    tube.setOuterRadiusAutomatic(false);
    tube.setOuterRadius(0.04);
    tube.setLength(0.6);

    auto cluster = Detail::edgeRingsMount("cluster mount", 0.009, 0.0);
    cluster->setInnerRadius(0.0085);
    cluster->setClusterConfiguration(ClusterConfiguration::configurations()[4]);
    design.clusterMount = &tube.addChild(std::move(cluster));
    design.clusterRing  = &tube.addChild(Detail::edgeRingsRing("cluster ring", 0.01));

    auto a = Detail::edgeRingsMount("mount A", 0.012, 0.2);
    a->setRadialPosition(0.02);
    a->setRadialDirection(0);
    design.mountA = &tube.addChild(std::move(a));
    auto b        = Detail::edgeRingsMount("mount B", 0.009, 0.2);
    b->setRadialPosition(0.02);
    b->setRadialDirection(std::numbers::pi);
    design.mountB    = &tube.addChild(std::move(b));
    design.splitRing = &tube.addChild(Detail::edgeRingsRing("split ring", 0.25));

    auto c = Detail::edgeRingsMount("off-centre mount", 0.012, 0.4);
    c->setRadialPosition(0.015);
    design.offCentreMount = &tube.addChild(std::move(c));
    design.offCentreRing  = &tube.addChild(Detail::edgeRingsRing("off-centre ring", 0.45));
    auto longRing         = Detail::edgeRingsRing("long ring", 0.38);
    longRing->setLength(0.15);
    design.longRing = &tube.addChild(std::move(longRing));
    return design;
}

}  // namespace QtRocket::Test
