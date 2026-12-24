#include "QtRocket/print/CenteringRingStrategy.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "print/PrintTemplateDesigns.h"

// The rings CenteringRingStrategy prints and the mounts it finds for them, on the synthetic design
// "edge-rings" of the print-templates scout's probe (PrintTemplatesProbe of the Milestone 8
// scouting: its "RING ... mounts=[...]" lines; the golden family print-templates of
// tools/openrocket-print holds the same mounts, OpenRocket's in its "java" records where
// QtRocket's fix of bug 198 changes them); the examples' are in print_templates_examples_tests.cpp.

namespace
{

using QtRocket::CenteringRing;
using QtRocket::InnerTube;
using QtRocket::RocketComponent;
using QtRocket::Test::EdgeRingsDesign;
using QtRocket::Test::makeEdgeRingsDesign;

namespace CenteringRingStrategy = QtRocket::CenteringRingStrategy;

/// The names of @p components, in order.
template <class Component>
[[nodiscard]] std::vector<std::string> namesOf(const std::vector<const Component*>& components)
{
    std::vector<std::string> names;
    names.reserve(components.size());
    for (const RocketComponent* const component : components)
    {
        names.push_back(component->getName());
    }
    return names;
}

TEST(CenteringRingStrategy, ItPrintsEveryRingInTreeOrder)
{
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    EXPECT_EQ(
        namesOf(CenteringRingStrategy::goDeep(design.document->getRocket())),
        (std::vector<std::string>{"cluster ring", "split ring", "off-centre ring", "long ring"}));
}

TEST(CenteringRingStrategy, ItFindsTheSiblingTubesTheRingSupports)
{
    // OpenRocket's mounts: [cluster mount], [mount A, mount B] and [off-centre mount].
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    EXPECT_EQ(namesOf(CenteringRingStrategy::findMotorMount(*design.clusterRing)),
              std::vector<std::string>{"cluster mount"});
    EXPECT_EQ(namesOf(CenteringRingStrategy::findMotorMount(*design.splitRing)),
              (std::vector<std::string>{"mount A", "mount B"}));
    EXPECT_EQ(namesOf(CenteringRingStrategy::findMotorMount(*design.offCentreRing)),
              std::vector<std::string>{"off-centre mount"});
}

TEST(CenteringRingStrategy, ARingThatEnclosesItsTubeSupportsIt)
{
    // OpenRocket bug 198: "long ring" (0.38 to 0.53 m from the tube's top) encloses "off-centre
    // mount" (0.4 to 0.5): neither of its ends lies within the tube, and OpenRocket finds no
    // mount (mounts=[]). The intervals intersect.
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    EXPECT_TRUE(CenteringRingStrategy::overlaps(*design.longRing, *design.offCentreMount));
    EXPECT_EQ(namesOf(CenteringRingStrategy::findMotorMount(*design.longRing)),
              std::vector<std::string>{"off-centre mount"});
}

TEST(CenteringRingStrategy, OverlapsAlongTheAxis)
{
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    // Rings within a tube.
    EXPECT_TRUE(CenteringRingStrategy::overlaps(*design.offCentreRing, *design.offCentreMount));
    EXPECT_TRUE(CenteringRingStrategy::overlaps(*design.splitRing, *design.mountB));
    // Rings before and after a tube.
    EXPECT_FALSE(CenteringRingStrategy::overlaps(*design.clusterRing, *design.mountA));
    EXPECT_FALSE(CenteringRingStrategy::overlaps(*design.longRing, *design.mountA));
    EXPECT_FALSE(CenteringRingStrategy::overlaps(*design.splitRing, *design.offCentreMount));
}

TEST(CenteringRingStrategy, ARingWithoutAParentHasNoMount)
{
    // Java would throw a NullPointerException; the print plan never asks.
    const CenteringRing ring;
    EXPECT_EQ(CenteringRingStrategy::findMotorMount(ring), std::vector<const InnerTube*>{});
    EXPECT_EQ(CenteringRingStrategy::goDeep(ring), std::vector<const CenteringRing*>{});
}

}  // namespace
