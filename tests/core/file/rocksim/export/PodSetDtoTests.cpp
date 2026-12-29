#include "QtRocket/file/rocksim/export/PodSetDto.h"

// The pods of the RockSim export, rule by rule (OpenRocket's PodSetDTO.java:68-141 and
// BodyTubeDTO.java:155-158): one <ExternalPod> for each instance of a pod set. With the ports of
// RockSimDocumentDTOTest.testPodsExport() and of
// testInstancedComponentsExportPreservesMiddleOffsets() whole (InnerBodyTubeDtoTests.cpp has its
// cluster half alone); the other expectations are the Java source's.

#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/rocket/position/RadiusMethod.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSim.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::NoseCone;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::PodSet;
using QtRocket::PodSetDto;
using QtRocket::RadiusMethod;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktDocumentOfATube;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementsNamed;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktLinesOf;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;
using QtRocket::Test::rktTubeOf;

/// The comparisons' tolerance in OpenRocket's JUnit tests of the pods.
constexpr double kJavaTolerance = 0.0001;

/// The names of the kinds of the parts attached directly to the part @p partText: the elements
/// of its own <AttachedParts>, in their order.
[[nodiscard]] std::vector<std::string> attachedKindsOf(std::string_view partText)
{
    const std::vector<std::string> attached = rktElementsNamed(partText, "AttachedParts");
    if (attached.empty())
    {
        // "<AttachedParts/>": no part.
        return {};
    }
    return rktFieldNames(attached.front());
}

/// The text of the body tube element of @p tube, a tube of a design's rocket, made with
/// @p context: its pods are made as the export makes them, and the rocket is changed.
[[nodiscard]] std::string tubeTextOf(BodyTube& tube, RockSimExportContext& context)
{
    return rktTextOf(BodyTubeDto(tube, context));
}

// ============================================================================== OpenRocket's tests

/// Port of RockSimDocumentDTOTest.makePodsRocket().
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makePodsRocket()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    AxialStage* const                   stage    = document->getRocket().getStage(0);
    if (stage == nullptr)
    {
        ADD_FAILURE() << "a new rocket has no stage";
        return document;
    }

    // Stage children
    rktAddNamed<NoseCone>(*stage, "Nose Cone");
    auto& tube = rktAddNamed<BodyTube>(*stage, "Body Tube");

    // Body tube children
    auto& pod1 = rktAddNamed<PodSet>(tube, "Pod 1");
    auto& pod2 = rktAddNamed<PodSet>(tube, "Pod 2");
    auto& pod3 = rktAddNamed<PodSet>(tube, "Pod 3");

    // Pod 1 children
    rktAddNamed<NoseCone>(pod1, "Nose Cone 1");

    // Pod 2 children
    rktAddNamed<NoseCone>(pod2, "Nose Cone 2");
    rktAddNamed<BodyTube>(pod2, "Body Tube 2");

    // Set pod parameters
    pod1.setInstanceCount(1);
    pod2.setInstanceCount(2);
    pod3.setInstanceCount(3);

    pod1.setAxialMethod(AxialMethod::ABSOLUTE);
    pod1.setAxialOffset(0.01);
    pod2.setAxialMethod(AxialMethod::TOP);
    pod2.setAxialOffset(0.02);
    pod3.setAxialMethod(AxialMethod::BOTTOM);
    pod3.setAxialOffset(0.03);

    pod1.setRadiusMethod(RadiusMethod::RELATIVE);
    pod1.setRadiusOffset(0.015);
    pod2.setRadiusMethod(RadiusMethod::FREE);
    pod2.setRadiusOffset(0.025);
    pod3.setRadiusMethod(RadiusMethod::RELATIVE);
    pod3.setRadiusOffset(0.035);

    pod1.setAngleOffset(std::numbers::pi);
    pod2.setAngleOffset(-std::numbers::pi / 2);
    pod3.setAngleOffset(std::numbers::pi / 3);

    return document;
}

/// The names of the components at the places @p indices of @p components; "?" for a place the
/// list does not have.
[[nodiscard]] std::vector<std::string> namesAt(
    const std::vector<const RocketComponent*>& components, const std::vector<std::size_t>& indices)
{
    std::vector<std::string> names;
    names.reserve(indices.size());
    for (const std::size_t index : indices)
    {
        names.push_back(index < components.size() ? components[index]->getName() : "?");
    }
    return names;
}

// Port of RockSimDocumentDTOTest.testPodsExport(): tests exporting a rocket with pods, and
// whether importing that same file results in the same pod configuration. (Java writes the text
// to a temporary file and loads that; the import here reads the same bytes from memory.)
TEST(PodSetDto, TestPodsExport)
{
    const std::unique_ptr<OpenRocketDocument> originalDocument = makePodsRocket();
    const Rocket&                             originalRocket   = originalDocument->getRocket();

    // Convert to RockSim XML
    const RktExport result = rktExportOf(*originalDocument);
    ASSERT_EQ(result.error, "");

    // Read the file
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::rktReimport(result.text);
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    const Rocket& importedRocket = imported->loaded.document->getRocket();

    // Test children counts
    const std::vector<const RocketComponent*> originalChildren = originalRocket.getAllChildren();
    const std::vector<const RocketComponent*> importedChildren = importedRocket.getAllChildren();
    // More children because RockSim has individual podsets
    ASSERT_EQ(originalChildren.size() + 5, importedChildren.size())
        << " Number of total children doesn't match";
    ASSERT_EQ(1U, importedRocket.getChildCount()) << " Number of rocket children doesn't match";
    const auto* const stage = dynamic_cast<const AxialStage*>(&importedRocket.getChild(0));
    ASSERT_NE(stage, nullptr);
    ASSERT_EQ(2U, stage->getChildCount()) << " Number of stage children doesn't match";
    const auto* const tube = dynamic_cast<const BodyTube*>(&stage->getChild(1));
    ASSERT_NE(tube, nullptr);
    ASSERT_EQ(6U, tube->getChildCount()) << " Number of body tube children doesn't match";
    const auto* const pod1 = dynamic_cast<const PodSet*>(&tube->getChild(0));
    ASSERT_NE(pod1, nullptr);
    EXPECT_EQ(1U, pod1->getChildCount()) << " Number of pod 1 children doesn't match";
    const auto* const pod2 = dynamic_cast<const PodSet*>(&tube->getChild(1));
    ASSERT_NE(pod2, nullptr);
    EXPECT_EQ(2U, pod2->getChildCount()) << " Number of pod 2 children doesn't match";
    const auto* const pod3 = dynamic_cast<const PodSet*>(&tube->getChild(3));
    ASSERT_NE(pod3, nullptr);
    EXPECT_EQ(0U, pod3->getChildCount()) << " Number of pod 3 children doesn't match";

    // Test component names
    EXPECT_EQ(namesAt(importedChildren, {3, 5, 8, 11, 12, 13}),
              (std::vector<std::string>{"Pod 1", "Pod 2 #1", "Pod 2 #2", "Pod 3 #1", "Pod 3 #2",
                                        "Pod 3 #3"}))
        << " Name does not match";

    // Test pod parameters
    EXPECT_NEAR(-0.14, pod1->getAxialOffset(), kJavaTolerance);
    EXPECT_NEAR(0.065, pod1->getRadiusOffset(), kJavaTolerance);
    EXPECT_NEAR(std::numbers::pi, pod1->getAngleOffset(), kJavaTolerance);
    EXPECT_EQ(1, pod1->getInstanceCount());
    EXPECT_NEAR(0.02, pod2->getAxialOffset(), kJavaTolerance);
    EXPECT_NEAR(0.025, pod2->getRadiusOffset(), kJavaTolerance);
    EXPECT_NEAR(-std::numbers::pi / 2, pod2->getAngleOffset(), kJavaTolerance);
    EXPECT_EQ(1, pod2->getInstanceCount());
    EXPECT_NEAR(0.23, pod3->getAxialOffset(), kJavaTolerance);
    EXPECT_NEAR(0.06, pod3->getRadiusOffset(), kJavaTolerance);
    EXPECT_NEAR(std::numbers::pi / 3, pod3->getAngleOffset(), kJavaTolerance);
    EXPECT_EQ(1, pod3->getInstanceCount());
}

/// The parts named @p element that are attached to the body tube named @p bodyName of the export
/// @p text and whose names start with @p prefix, each as its text, in their order: Java's loop
/// over the unmarshalled parts of findBodyTubeByName()'s tube.
[[nodiscard]] std::vector<std::string> attachedPartsStartingWith(std::string_view text,
                                                                 std::string_view bodyName,
                                                                 std::string_view element,
                                                                 std::string_view prefix)
{
    const std::vector<std::string> attached =
        rktElementsNamed(rktPartNamed(text, bodyName), "AttachedParts");
    if (attached.empty())
    {
        ADD_FAILURE() << "no body tube named " << bodyName << " with parts";
        return {};
    }
    std::vector<std::string> parts;
    for (std::string& part : rktElementsNamed(attached.front(), element))
    {
        if (rktElementText(part, "Name").value_or("").starts_with(prefix))
        {
            parts.push_back(std::move(part));
        }
    }
    return parts;
}

/// The numbers of the elements @p name of the parts @p parts, each part's first.
[[nodiscard]] std::vector<double> numbersOf(const std::vector<std::string>& parts,
                                            std::string_view                name)
{
    std::vector<double> numbers;
    numbers.reserve(parts.size());
    for (const std::string& part : parts)
    {
        numbers.push_back(rktElementNumber(part, name));
    }
    return numbers;
}

// Port of RockSimDocumentDTOTest.testInstancedComponentsExportPreservesMiddleOffsets(): verifies
// that instanced components (clustered inner tubes and pod sets) export MIDDLE axial offsets
// without losing position data. (Java unmarshals the text with JAXB and walks the parts of the
// main body; here the text's elements are read by their names.)
TEST(PodSetDto, TestInstancedComponentsExportPreservesMiddleOffsets)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    AxialStage* const stage = document->getRocket().getStage(0);
    ASSERT_NE(stage, nullptr);

    // Base body tube that will host instanced components.
    auto& bodyTube = rktAddNamed<BodyTube>(*stage, "Main Body");
    bodyTube.setLength(1.0);

    // Clustered inner tube: export splits into detached instances.
    auto& innerTube = rktAddNamed<QtRocket::InnerTube>(bodyTube, "Cluster Tube");
    innerTube.setLength(0.2);
    innerTube.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[1]);
    innerTube.setAxialMethod(AxialMethod::MIDDLE);
    innerTube.setAxialOffset(0.05);

    // Pod set: export uses splitInstances with parent intact.
    auto& podSet = rktAddNamed<PodSet>(bodyTube, "Pod Cluster");
    podSet.setInstanceCount(2);
    podSet.setAxialMethod(AxialMethod::MIDDLE);
    podSet.setAxialOffset(0.02);
    podSet.setRadiusMethod(RadiusMethod::RELATIVE);
    podSet.setRadiusOffset(0.02);

    rktAddNamed<NoseCone>(podSet, "Pod Nose");

    const double expectedInnerTubeXb = innerTube.getPosition().x * 1000;
    const double expectedPodXb       = podSet.getPosition().x * 1000;

    const RktExport result = rktExportOf(*document);
    ASSERT_EQ(result.error, "") << "Exported RockSim XML should not be null.";

    ASSERT_FALSE(rktPartNamed(result.text, "Main Body").empty())
        << "Main body tube not found in export.";
    const std::vector<std::string> clusteredInnerTubes =
        attachedPartsStartingWith(result.text, "Main Body", "BodyTube", "Cluster Tube");
    const std::vector<std::string> podInstances =
        attachedPartsStartingWith(result.text, "Main Body", "ExternalPod", "Pod Cluster");

    ASSERT_EQ(2U, clusteredInnerTubes.size()) << "Clustered inner tube instances missing.";
    EXPECT_EQ(numbersOf(clusteredInnerTubes, "IsInsideTube"), (std::vector<double>{1.0, 1.0}));
    const std::vector<double> innerTubeXbs = numbersOf(clusteredInnerTubes, "Xb");
    EXPECT_NEAR(expectedInnerTubeXb, innerTubeXbs[0], kJavaTolerance)
        << "Clustered inner tube Xb mismatch.";
    EXPECT_NEAR(expectedInnerTubeXb, innerTubeXbs[1], kJavaTolerance)
        << "Clustered inner tube Xb mismatch.";

    ASSERT_EQ(2U, podInstances.size()) << "Pod instances missing.";
    const std::vector<double> podXbs = numbersOf(podInstances, "Xb");
    EXPECT_NEAR(expectedPodXb, podXbs[0], kJavaTolerance) << "Pod Xb mismatch.";
    EXPECT_NEAR(expectedPodXb, podXbs[1], kJavaTolerance) << "Pod Xb mismatch.";

    // Not Java's: what the two positions are. The cluster, 200 mm long in the middle of a tube
    // of 1 m, 50 mm aft: 50 + (1000 - 200) / 2. The pod, as long as its nose cone (the default
    // 150 mm), 20 mm aft of the middle: 20 + (1000 - 150) / 2.
    EXPECT_NEAR(expectedInnerTubeXb, 450.0, kJavaTolerance);
    EXPECT_NEAR(expectedPodXb, 445.0, kJavaTolerance);
}

// ============================================================================== the pod's fields

/// A design's tube (rktDocumentOfATube(): 300 mm long, 25 mm in outer radius) with the pod set
/// "Pod" of one instance, which holds the body tube "Pod tube", 100 mm long and 10 mm in outer
/// radius.
struct TubeWithAPod
{
    std::unique_ptr<OpenRocketDocument> document{rktDocumentOfATube()};
    BodyTube*                           tube{&rktTubeOf(*document)};
    PodSet*                             pod{&rktAddNamed<PodSet>(*tube, "Pod")};
    BodyTube* podTube{&pod->addChild(std::make_unique<BodyTube>(0.1, 0.01, 0.001))};

    TubeWithAPod()
    {
        pod->setInstanceCount(1);
        podTube->setName("Pod tube");
    }

    /// The text of the pod's element in the design's export.
    [[nodiscard]] std::string podText() const
    {
        const RktExport exported = rktExportOf(*document);
        EXPECT_EQ(exported.error, "");
        return rktPartNamed(exported.text, "Pod");
    }
};

// A pod is the element <ExternalPod>: the base part's 20 fields, then the pod's five, of which
// the first four are 0 (OpenRocket always overrides the radial angle and distance, and a pod set
// is neither detachable nor ejected), and its parts (PodSetDTO.java:29-42 and :96-102).
TEST(PodSetDto, APodIsAnExternalPodWithFiveFieldsAfterTheBaseParts)
{
    const TubeWithAPod design;
    const std::string  text = design.podText();
    ASSERT_FALSE(text.empty());
    EXPECT_EQ(rktLinesOf(text).front(), "<ExternalPod>");
    EXPECT_EQ(rktLinesOf(text).back(), "</ExternalPod>");

    std::vector<std::string> fields = rktFieldNames(text);
    ASSERT_EQ(fields.size(), 25U);
    EXPECT_EQ(std::vector<std::string>(fields.end() - 5, fields.end()),
              (std::vector<std::string>{"AutoCalcRadialDistance", "AutoCalcRadialAngle",
                                        "Detachable", "Removed", "AttachedParts"}));
    fields.resize(20);
    EXPECT_EQ(fields, rktFieldNames(QtRocket::Test::rktBasePartTextOf(*design.pod)));

    EXPECT_EQ(rktElementText(text, "AutoCalcRadialDistance"), "0");
    EXPECT_EQ(rktElementText(text, "AutoCalcRadialAngle"), "0");
    EXPECT_EQ(rktElementText(text, "Detachable"), "0");
    EXPECT_EQ(rktElementText(text, "Removed"), "0");
    EXPECT_EQ(attachedKindsOf(text), std::vector<std::string>{"BodyTube"});
    // The base part's values of a component assembly: its name, the length of what it holds,
    // the pod's default line colour, and no material or finish.
    EXPECT_EQ(rktElementText(text, "Name"), "Pod");
    EXPECT_EQ(rktElementText(text, "Len"), "100.0");
    EXPECT_EQ(rktElementText(text, "Color"), "rgb(160,160,215)");
    EXPECT_EQ(rktElementText(text, "Material"), "");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
}

// A pod without a child has an empty AttachedParts.
TEST(PodSetDto, APodWithoutAChildHasNoPart)
{
    const std::unique_ptr<OpenRocketDocument> document = rktDocumentOfATube();
    rktAddNamed<PodSet>(rktTubeOf(*document), "Pod").setInstanceCount(1);
    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const std::string                   text  = rktPartNamed(exported.text, "Pod");
    const std::vector<std::string_view> lines = rktLinesOf(text);
    ASSERT_GE(lines.size(), 3U) << text;
    EXPECT_EQ(lines[lines.size() - 3], "<Removed>0</Removed>");
    EXPECT_EQ(lines[lines.size() - 2], "<AttachedParts/>");
    EXPECT_EQ(lines[lines.size() - 1], "</ExternalPod>");
    EXPECT_EQ(rktElementText(text, "Len"), "0.0");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
}

// RadialAngle is the pod's angle offset, in radians as it is (PodSetDTO.java:104-105).
TEST(PodSetDto, TheRadialAngleIsThePodsAngleOffsetInRadians)
{
    const TubeWithAPod design;
    design.pod->setAngleOffset(0.75);
    EXPECT_EQ(rktElementText(design.podText(), "RadialAngle"), "0.75");
    design.pod->setAngleOffset(-2.5);
    EXPECT_EQ(rktElementText(design.podText(), "RadialAngle"), "-2.5");
    // An angle beyond a turn is written as it is.
    design.pod->setAngleOffset(7.0);
    EXPECT_EQ(rktElementText(design.podText(), "RadialAngle"), "7.0");
}

// RadialLoc is the distance of the pod's axis from its parent's, in mm, by the pod's radius
// method (PodSetDTO.java:106-107, RadiusMethod.getRadius()): the offset itself from the parent's
// axis, or from the parent's surface with the pod's own radius, 25 mm and 10 mm here.
TEST(PodSetDto, TheRadialLocIsTheDistanceOfThePodsAxisByItsRadiusMethod)
{
    const TubeWithAPod design;
    design.pod->setRadiusMethod(RadiusMethod::FREE);
    design.pod->setRadiusOffset(0.0625);
    EXPECT_EQ(rktElementText(design.podText(), "RadialLoc"), "62.5");

    design.pod->setRadiusMethod(RadiusMethod::RELATIVE);
    design.pod->setRadiusOffset(0.015);
    EXPECT_NEAR(rktElementNumber(design.podText(), "RadialLoc"), 15.0 + 25.0 + 10.0, 1e-9);
    design.pod->setRadiusOffset(-0.005);
    EXPECT_NEAR(rktElementNumber(design.podText(), "RadialLoc"), -5.0 + 25.0 + 10.0, 1e-9);

    design.pod->setRadiusMethod(RadiusMethod::SURFACE);
    EXPECT_NEAR(rktElementNumber(design.podText(), "RadialLoc"), 25.0 + 10.0, 1e-9);

    design.pod->setRadiusMethod(RadiusMethod::COAXIAL);
    EXPECT_EQ(rktElementText(design.podText(), "RadialLoc"), "0.0");
}

// Xb is the pod's offset from the top of its parent, in mm, whatever its axial method is
// (PodSetDTO.java:108): not the base part's, which writes a BOTTOM offset with the other sign
// and an ABSOLUTE one as it is. The parent tube is 300 mm long and begins 100 mm from the tip of
// the nose; the pod is 100 mm long.
TEST(PodSetDto, TheXbIsThePodsOffsetFromTheTopOfItsParent)
{
    const TubeWithAPod design;
    design.pod->setAxialMethod(AxialMethod::TOP);
    design.pod->setAxialOffset(0.03);
    EXPECT_NEAR(rktElementNumber(design.podText(), "Xb"), 30.0, 1e-9);

    design.pod->setAxialMethod(AxialMethod::MIDDLE);
    design.pod->setAxialOffset(0.03);
    EXPECT_NEAR(rktElementNumber(design.podText(), "Xb"), 30.0 + ((300.0 - 100.0) / 2), 1e-9);

    design.pod->setAxialMethod(AxialMethod::BOTTOM);
    design.pod->setAxialOffset(-0.02);
    EXPECT_NEAR(rktElementNumber(design.podText(), "Xb"), -20.0 + 300.0 - 100.0, 1e-9);

    design.pod->setAxialMethod(AxialMethod::ABSOLUTE);
    design.pod->setAxialOffset(0.25);
    EXPECT_NEAR(rktElementNumber(design.podText(), "Xb"), 250.0 - 100.0, 1e-9);
    // The base part of the same pod would say otherwise.
    EXPECT_NEAR(rktElementNumber(QtRocket::Test::rktBasePartTextOf(*design.pod), "Xb"), 250.0,
                1e-9);
}

// ============================================================================== the instances

// A set of one instance is one pod with the set's name; a set of several is one pod for each
// instance, named "<name> #<n>" by the split, each a turn divided by the count further around
// than the one before (PodSetDTO.java:68-79, RocketComponent.splitInstances()). Each instance
// takes its serial number before its children.
TEST(PodSetDto, ASetOfSeveralIsAPodForEachInstanceNamedByTheSplit)
{
    const TubeWithAPod design;
    design.pod->setAngleOffset(0.5);
    const RktExport one = rktExportOf(*design.document);
    ASSERT_EQ(one.error, "");
    EXPECT_EQ(QtRocket::Test::rktPartNames(one.text),
              (std::vector<std::string>{"Nose", "Tube", "Pod", "Pod tube"}));

    design.pod->setInstanceCount(3);
    const RktExport three = rktExportOf(*design.document);
    ASSERT_EQ(three.error, "");
    EXPECT_EQ(QtRocket::Test::rktPartNames(three.text),
              (std::vector<std::string>{"Nose", "Tube", "Pod #1", "Pod tube", "Pod #2", "Pod tube",
                                        "Pod #3", "Pod tube"}));
    EXPECT_EQ(rktElementTexts(three.text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "5", "6", "7", "8"}));
    const std::vector<std::string> pods = rktElementsNamed(three.text, "ExternalPod");
    ASSERT_EQ(pods.size(), 3U);
    const double third = 2 * std::numbers::pi / 3;
    EXPECT_EQ(rktElementText(pods[0], "RadialAngle"), "0.5");
    EXPECT_NEAR(rktElementNumber(pods[1], "RadialAngle"), 0.5 + third, 1e-12);
    EXPECT_NEAR(rktElementNumber(pods[2], "RadialAngle"), 0.5 + (2 * third), 1e-12);
    // The instances are alike but for their angles: each holds the tube, at the set's place.
    EXPECT_EQ(numbersOf(pods, "Xb"), std::vector<double>(3, rktElementNumber(pods[0], "Xb")));
    EXPECT_EQ(numbersOf(pods, "RadialLoc"),
              std::vector<double>(3, rktElementNumber(pods[0], "RadialLoc")));
    EXPECT_EQ(attachedKindsOf(pods[2]), std::vector<std::string>{"BodyTube"});
    EXPECT_EQ(three.warnings, std::vector<std::string>{});
}

// The instances of a pod set are made from the set that generatePodSetDtos() is given, which is
// taken out of its rocket for a set of several: the parts hold values and outlive it.
TEST(PodSetDto, GeneratePodSetDtosGivesAPartForEachInstanceInTheirOrder)
{
    const TubeWithAPod design;
    design.pod->setInstanceCount(2);
    RockSimExportContext                          context;
    const std::vector<std::unique_ptr<PodSetDto>> pods =
        PodSetDto::generatePodSetDtos(*design.pod, context);
    ASSERT_EQ(pods.size(), 2U);
    EXPECT_EQ(rktElementText(rktTextOf(*pods[0]), "Name"), "Pod #1");
    EXPECT_EQ(rktElementText(rktTextOf(*pods[1]), "Name"), "Pod #2");
    EXPECT_EQ(pods[0]->getSerialNumber(), 1);
    EXPECT_EQ(pods[1]->getSerialNumber(), 3);
    EXPECT_EQ(context.lastSerialNumber(), 4);
    // The set is replaced by its instances in the tube.
    ASSERT_EQ(design.tube->getChildCount(), 2U);
    EXPECT_EQ(design.tube->getChild(0).getName(), "Pod #1");
    EXPECT_EQ(design.tube->getChild(1).getName(), "Pod #2");
}

// ============================================================================== the children

// The children of a pod are its parts, in their order, each by the first of Java's tests it
// meets (PodSetDTO.java:114-126): a body tube, a nose cone (a flipped one as a transition, as
// RockSim has no nose cone that points aft) and a transition.
TEST(PodSetDto, TheChildrenOfAPodAreItsPartsByTheirKinds)
{
    const std::unique_ptr<OpenRocketDocument> document = rktDocumentOfATube();
    auto& pod = rktAddNamed<PodSet>(rktTubeOf(*document), "Pod");
    pod.setInstanceCount(1);
    rktAddNamed<NoseCone>(pod, "Pod nose");
    rktAddNamed<BodyTube>(pod, "Pod body");
    rktAddNamed<QtRocket::Transition>(pod, "Pod reducer");
    rktAddNamed<NoseCone>(pod, "Pod tail").setFlipped(true);

    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const std::string text = rktPartNamed(exported.text, "Pod");
    EXPECT_EQ(attachedKindsOf(text),
              (std::vector<std::string>{"NoseCone", "BodyTube", "Transition", "Transition"}));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Pod", "Pod nose", "Pod body", "Pod reducer", "Pod tail"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"3", "4", "5", "6", "7"}));
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
}

// Children of a pod in RockSim use absolute angles, not angles relative to their pod: the pod's
// angle offset is added to the angle of everything below the pod that has one, here the fins and
// the launch lug on the pod's tube (PodSetDTO.java:110-112 and :129-141).
TEST(PodSetDto, ThePodsAngleIsAddedToTheAnglesBelowIt)
{
    const TubeWithAPod design;
    auto&              fins = rktAddNamed<QtRocket::TrapezoidFinSet>(*design.podTube, "Pod fins");
    fins.setAngleOffset(0.25);
    auto& lug = rktAddNamed<QtRocket::LaunchLug>(*design.podTube, "Pod lug");
    lug.setAngleOffset(0.5);

    const RktExport without = rktExportOf(*design.document);
    ASSERT_EQ(without.error, "");
    EXPECT_EQ(rktElementText(rktPartNamed(without.text, "Pod fins"), "RadialAngle"), "0.25");
    EXPECT_EQ(rktElementText(rktPartNamed(without.text, "Pod lug"), "RadialAngle"), "0.5");

    design.pod->setAngleOffset(1.0);
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Pod"), "RadialAngle"), "1.0");
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Pod fins"), "RadialAngle"), "1.25");
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Pod lug"), "RadialAngle"), "1.5");
    // The design's own components keep their angles: the export changes a copy.
    EXPECT_EQ(fins.getAngleOffset(), 0.25);
    EXPECT_EQ(lug.getAngleOffset(), 0.5);
}

// OpenRocket bug 260 (fixed): a lug's angle and its pod's that add up to more than half a turn are
// reduced to the same angle within it, as a fin set's are. OpenRocket's launch lug clamps the sum
// to [-pi, pi]: the default lug, at pi, stays at pi on every pod with an angle above 0, and a lug
// at -pi at -pi on every pod with an angle below 0. Within half a turn the sum is written as it is.
TEST(PodSetDto, ALugsAngleBeyondHalfATurnIsTheSameAngleWithinIt)
{
    const TubeWithAPod design;
    auto&              lug = rktAddNamed<QtRocket::LaunchLug>(*design.podTube, "Lug");
    EXPECT_EQ(lug.getAngleOffset(), std::numbers::pi);
    auto& fins = rktAddNamed<QtRocket::TrapezoidFinSet>(*design.podTube, "Fins");
    fins.setBaseRotation(3.0);
    design.pod->setAngleOffset(0.5);
    EXPECT_NEAR(rktElementNumber(rktPartNamed(design.podText(), "Lug"), "RadialAngle"),
                0.5 - std::numbers::pi, 0.0001);
    EXPECT_NEAR(rktElementNumber(rktPartNamed(design.podText(), "Fins"), "RadialAngle"),
                3.5 - (2 * std::numbers::pi), 0.0001);
    design.pod->setAngleOffset(-0.5);
    EXPECT_NEAR(rktElementNumber(rktPartNamed(design.podText(), "Lug"), "RadialAngle"),
                std::numbers::pi - 0.5, 0.0001);
    lug.setAngleOffset(-std::numbers::pi);
    EXPECT_NEAR(rktElementNumber(rktPartNamed(design.podText(), "Lug"), "RadialAngle"),
                std::numbers::pi - 0.5, 0.0001);
}

/// The angles <RadialAngle> of the launch lugs of the export @p xml, in their order.
[[nodiscard]] std::vector<std::string> lugAnglesOf(std::string_view xml)
{
    std::vector<std::string> angles;
    for (const std::string& lug : rktElementsNamed(xml, "LaunchLug"))
    {
        angles.push_back(rktElementText(lug, "RadialAngle").value_or(""));
    }
    return angles;
}

// OpenRocket bug 260 (fixed) in a set of four pods, at 0, 1/4, 1/2 and 3/4 of a turn, whose lugs
// are the default ones, at half a turn: the lugs are written a quarter of a turn apart, the
// sums beyond half a turn as the same angles within it, and half a turn itself as it is.
TEST(PodSetDto, TheLugsOfFourPodsAreAQuarterOfATurnApart)
{
    const TubeWithAPod design;
    design.pod->setInstanceCount(4);
    rktAddNamed<QtRocket::LaunchLug>(*design.podTube, "Lug");
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(lugAnglesOf(exported.text),
              (std::vector<std::string>{"3.141592653589793", "-1.5707963267948966", "0.0",
                                        "1.5707963267948966"}));
}

/// The angle of a launch lug on a pod in an export and after a reimport of it; NaN for one that is
/// missing.
struct LugAngles
{
    double written{std::numeric_limits<double>::quiet_NaN()};
    double readBack{std::numeric_limits<double>::quiet_NaN()};
};

/// The angles of a launch lug set to @p lugAngle on a pod at @p podAngle.
[[nodiscard]] LugAngles lugAnglesThroughTheFile(double lugAngle, double podAngle)
{
    const TubeWithAPod design;
    design.pod->setAngleOffset(podAngle);
    rktAddNamed<QtRocket::LaunchLug>(*design.podTube, "Lug").setAngleOffset(lugAngle);
    const RktExport exported = rktExportOf(*design.document);
    LugAngles       angles;
    angles.written = rktElementNumber(rktPartNamed(exported.text, "Lug"), "RadialAngle");
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::rktReimport(exported.text);
    if (imported)
    {
        const auto* const lug = dynamic_cast<const QtRocket::LaunchLug*>(
            QtRocket::Test::rktComponentNamed(imported->loaded.document->getRocket(), "Lug"));
        angles.readBack = lug != nullptr ? lug->getAngleOffset() : angles.readBack;
    }
    return angles;
}

// A lug's angle and its pod's that make up half a turn, but for a rounding to a little more, are
// written as half a turn of the same sign. The import subtracts the pod's angle: so the lug comes
// back at its own angle, and not at half a turn.
TEST(PodSetDto, ALugsAngleOfHalfATurnButForRoundingKeepsItsSign)
{
    constexpr double kDegree = std::numbers::pi / 180.0;
    constexpr double kLug    = 172.0 * kDegree;
    constexpr double kPod    = 8.0 * kDegree;
    static_assert(kLug + kPod > std::numbers::pi);

    const LugAngles positive = lugAnglesThroughTheFile(kLug, kPod);
    EXPECT_EQ(positive.written, std::numbers::pi);
    EXPECT_NEAR(positive.readBack, kLug, 1e-9);
    const LugAngles negative = lugAnglesThroughTheFile(-kLug, -kPod);
    EXPECT_EQ(negative.written, -std::numbers::pi);
    EXPECT_NEAR(negative.readBack, -kLug, 1e-9);
}

// OpenRocket bug 261 (fixed in the import, PodHandler): a lug whose angle and its pod's add up to
// more than half a turn is written at the same angle within it, and comes back at its own angle.
// OpenRocket's import clamps the angle less the pod's, -5.28 here, to half a turn.
TEST(PodSetDto, ALugsAngleBeyondHalfATurnComesBackAsItWas)
{
    const LugAngles positive = lugAnglesThroughTheFile(1.0, 2.5);
    EXPECT_NEAR(positive.written, 3.5 - (2.0 * std::numbers::pi), 1e-9);
    EXPECT_NEAR(positive.readBack, 1.0, 1e-9);
    const LugAngles negative = lugAnglesThroughTheFile(-1.0, -2.5);
    EXPECT_NEAR(negative.written, (2.0 * std::numbers::pi) - 3.5, 1e-9);
    EXPECT_NEAR(negative.readBack, -1.0, 1e-9);
}

// A component assembly below a pod takes the pod's angle itself, and what is below that assembly
// takes the assembly's angle alone, which by then includes the pod's: the pod's angle is not
// added twice (PodSetDTO.java:134-138).
TEST(PodSetDto, ThePodsAngleIsNotAddedBelowAPodOfThePod)
{
    const TubeWithAPod design;
    design.pod->setAngleOffset(1.0);
    auto& nested = rktAddNamed<PodSet>(*design.podTube, "Nested pod");
    nested.setInstanceCount(1);
    nested.setAngleOffset(0.5);
    auto& nestedTube = rktAddNamed<BodyTube>(nested, "Nested tube");
    rktAddNamed<QtRocket::TrapezoidFinSet>(nestedTube, "Nested fins").setAngleOffset(0.125);

    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Pod"), "RadialAngle"), "1.0");
    // 0.5 + 1.0.
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Nested pod"), "RadialAngle"), "1.5");
    // 0.125 + 1.5, not 0.125 + 1.0 + 1.5.
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Nested fins"), "RadialAngle"), "1.625");
}

// A pod set on the tube of a pod set: each instance of the outer set holds its own copy of the
// inner set, which is split there, so two sets of two give four inner pods, two in the tube of
// each outer pod. A motor mount and a recovery device inside have a part in each of the four,
// and all four serial numbers are filed under the ids of the design's components, through both
// splits (RockSimExportContext::registerSplitComponentTree()).
TEST(PodSetDto, APodSetOnAPodIsSplitInEachInstanceOfThePod)
{
    const std::unique_ptr<OpenRocketDocument> document = rktDocumentOfATube();
    BodyTube&                                 tube     = rktTubeOf(*document);
    auto&                                     outer    = rktAddNamed<PodSet>(tube, "Outer");
    auto& outerTube                                    = rktAddNamed<BodyTube>(outer, "Outer tube");
    auto& inner                                        = rktAddNamed<PodSet>(outerTube, "Inner");
    auto& innerTube                                    = rktAddNamed<BodyTube>(inner, "Inner tube");
    innerTube.setMotorMount(true);
    const auto& chute = rktAddNamed<QtRocket::Parachute>(innerTube, "Chute");
    ASSERT_EQ(outer.getInstanceCount(), 2);
    ASSERT_EQ(inner.getInstanceCount(), 2);
    const QtRocket::Uuid mountId = innerTube.getId();
    const QtRocket::Uuid chuteId = chute.getId();

    RockSimExportContext context;
    const std::string    text = tubeTextOf(tube, context);
    EXPECT_EQ(rktElementTexts(text, "Name"), (std::vector<std::string>{
                                                 "Tube",
                                                 "Outer #1",
                                                 "Outer tube",
                                                 "Inner #1",
                                                 "Inner tube",
                                                 "Chute",
                                                 "Inner #2",
                                                 "Inner tube",
                                                 "Chute",
                                                 "Outer #2",
                                                 "Outer tube",
                                                 "Inner #1",
                                                 "Inner tube",
                                                 "Chute",
                                                 "Inner #2",
                                                 "Inner tube",
                                                 "Chute",
                                             }));
    const std::vector<std::string> pods = rktElementsNamed(text, "ExternalPod");
    ASSERT_EQ(pods.size(), 6U);
    // The outer pods hold their tube, and that tube holds the two inner pods.
    EXPECT_EQ(attachedKindsOf(pods[0]), std::vector<std::string>{"BodyTube"});
    EXPECT_EQ(attachedKindsOf(rktPartNamed(pods[0], "Outer tube")),
              (std::vector<std::string>{"ExternalPod", "ExternalPod"}));
    EXPECT_EQ(attachedKindsOf(rktPartNamed(pods[3], "Outer tube")),
              (std::vector<std::string>{"ExternalPod", "ExternalPod"}));
    // The serial numbers run in the order of the names above, from the tube's 1.
    EXPECT_EQ(context.lastSerialNumber(), 17);
    EXPECT_EQ(context.getMotorMountSerialNumbers(mountId), (std::vector<int>{5, 8, 13, 16}));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(chuteId), (std::vector<int>{6, 9, 14, 17}));
    EXPECT_TRUE(context.warnings().empty());
}

// ============================================================================== the overrides

// A set whose mass override covers its subcomponents gives the export's warning once, by the
// set's name: the chain that holds the set asks before the set is split, and never for the
// instances "<name> #<n>". Without the warning this test fails.
TEST(PodSetDto, ACoveringOverrideOfASetOfTwoGivesOneWarningNamingTheSet)
{
    const TubeWithAPod design;
    design.pod->setInstanceCount(2);
    design.pod->setOverrideMass(0.06);
    design.pod->setMassOverridden(true);
    design.pod->setSubcomponentsOverriddenMass(false);
    const RktExport own = rktExportOf(*design.document);
    ASSERT_EQ(own.error, "");
    EXPECT_EQ(own.warnings, std::vector<std::string>{});

    design.pod->setSubcomponentsOverriddenMass(true);
    const RktExport covering = rktExportOf(*design.document);
    ASSERT_EQ(covering.error, "");
    EXPECT_EQ(covering.warnings,
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Pod")});
    // The file is the same: the warning alone tells.
    EXPECT_EQ(covering.text, own.text);
}

// The split divides the set's override mass among the instances
// (RocketComponent.splitInstances()): each pod of a set of two with an override of 60 g has a
// known mass of 30 g, and says that it is known.
TEST(PodSetDto, TheSplitDividesTheSetsOverrideMassAmongTheInstances)
{
    const TubeWithAPod design;
    design.pod->setOverrideMass(0.06);
    design.pod->setMassOverridden(true);
    const std::string one = design.podText();
    EXPECT_EQ(rktElementText(one, "KnownMass"), "60.0");
    EXPECT_EQ(rktElementText(one, "UseKnownCG"), "1");

    design.pod->setInstanceCount(2);
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    const std::vector<std::string> pods = rktElementsNamed(exported.text, "ExternalPod");
    ASSERT_EQ(pods.size(), 2U);
    EXPECT_EQ(numbersOf(pods, "KnownMass"), (std::vector<double>{30.0, 30.0}));
    EXPECT_EQ(numbersOf(pods, "UseKnownCG"), (std::vector<double>{1.0, 1.0}));
}

// ============================================================================== the document

/// What an export must leave as it was, of a design with a pod set.
struct PodDesignState
{
    QtRocket::ModId             rocketModId;
    QtRocket::ModId             treeModId;
    std::vector<std::string>    names;
    std::vector<QtRocket::Uuid> ids;
    int                         instanceCount{0};
    double                      podAngle{0.0};
    double                      finAngle{0.0};

    [[nodiscard]] bool operator==(const PodDesignState&) const = default;
};

[[nodiscard]] PodDesignState stateOf(const OpenRocketDocument& document, const PodSet& pod,
                                     const QtRocket::TrapezoidFinSet& fins)
{
    PodDesignState state;
    state.rocketModId   = document.getRocket().getModId();
    state.treeModId     = document.getRocket().getTreeModId();
    state.instanceCount = pod.getInstanceCount();
    state.podAngle      = pod.getAngleOffset();
    state.finAngle      = fins.getAngleOffset();
    for (const RocketComponent* const component : document.getRocket().getAllChildren())
    {
        state.names.push_back(component->getName());
        state.ids.push_back(component->getId());
    }
    return state;
}

// The export splits the pod sets of a copy of the rocket (RockSimSaver.java:100): the design
// keeps its set of several instances, its components and their angles, and a second export
// gives the same text.
TEST(PodSetDto, TheExportLeavesTheDesignsPodSetAsItWas)
{
    const TubeWithAPod design;
    design.pod->setInstanceCount(3);
    design.pod->setAngleOffset(1.0);
    const auto&          fins = rktAddNamed<QtRocket::TrapezoidFinSet>(*design.podTube, "Pod fins");
    const PodDesignState before = stateOf(*design.document, *design.pod, fins);

    const RktExport first  = rktExportOf(*design.document);
    const RktExport second = rktExportOf(*design.document);
    ASSERT_EQ(first.error, "");
    EXPECT_EQ(first.text, second.text);
    EXPECT_EQ(rktElementsNamed(first.text, "ExternalPod").size(), 3U);
    EXPECT_TRUE(stateOf(*design.document, *design.pod, fins) == before);
    EXPECT_EQ(before.names,
              (std::vector<std::string>{"Stage", "Nose", "Tube", "Pod", "Pod tube", "Pod fins"}));
}

}  // namespace
