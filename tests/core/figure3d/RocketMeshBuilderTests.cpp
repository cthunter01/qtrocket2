#include "QtRocket/figure3d/RocketMeshBuilder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/AxesGenerator.h"
#include "QtRocket/figure3d/CapturedAppearance.h"
#include "QtRocket/figure3d/CoaxialGenerator.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/FinSetGenerator.h"
#include "QtRocket/figure3d/MassObjectGenerator.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TransitionGenerator.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DMeshPins.h"
#include "goldens/GoldenData.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
namespace
{

using ComponentInstance = RocketSceneSnapshot::ComponentInstance;
using MotorInstance     = RocketSceneSnapshot::MotorInstance;
using Problems          = std::vector<std::string>;

/// RocketMeshBuilderTest.PRIMARY_APPEARANCE.
[[nodiscard]] Appearance primaryAppearance()
{
    return Appearance{Color{220, 30, 20}, 0.2};
}

/// RocketMeshBuilderTest.SECONDARY_APPEARANCE.
[[nodiscard]] Appearance secondaryAppearance()
{
    return Appearance{Color{20, 60, 220}, 0.7};
}

/// The entries of @p snapshot of the component @p id.
[[nodiscard]] std::vector<const ComponentInstance*> entriesOf(const RocketSceneSnapshot& snapshot,
                                                              const Uuid&                id)
{
    std::vector<const ComponentInstance*> entries;
    for (const ComponentInstance& instance : snapshot.getComponentInstances())
    {
        if (instance.componentId == id)
        {
            entries.push_back(&instance);
        }
    }
    return entries;
}

/// The motor instances of @p snapshot in the mount @p id.
[[nodiscard]] std::vector<const MotorInstance*> motorsOf(const RocketSceneSnapshot& snapshot,
                                                         const Uuid&                id)
{
    std::vector<const MotorInstance*> motors;
    for (const MotorInstance& instance : snapshot.getMotorInstances())
    {
        if (instance.mountId == id)
        {
            motors.push_back(&instance);
        }
    }
    return motors;
}

/// RocketMeshBuilderTest.findPart(): the first entry of @p component with the role @p role, or
/// null.
[[nodiscard]] const ComponentInstance* findPart(const RocketSceneSnapshot& snapshot,
                                                const RocketComponent&     component,
                                                ComponentAppearanceRole    role)
{
    for (const ComponentInstance* const instance : entriesOf(snapshot, component.getId()))
    {
        if (instance->appearanceRole == role)
        {
            return instance;
        }
    }
    return nullptr;
}

/// RocketMeshBuilderTest.referencedSurfaceIds(): the surfaces of the vertices @p mesh's triangles
/// use.
[[nodiscard]] std::set<SurfaceId> referencedSurfaceIds(const Mesh& mesh)
{
    std::set<SurfaceId> surfaces;
    for (const std::uint32_t index : mesh.indices())
    {
        surfaces.insert(static_cast<SurfaceId>(mesh.vertices().at(index).surfaceId));
    }
    return surfaces;
}

/// referencedSurfaceIds() of the part @p role of @p component in @p snapshot (empty when there is
/// no such part).
[[nodiscard]] std::set<SurfaceId> partSurfaces(const RocketSceneSnapshot& snapshot,
                                               const RocketComponent&     component,
                                               ComponentAppearanceRole    role)
{
    const ComponentInstance* const part = findPart(snapshot, component, role);
    return part == nullptr ? std::set<SurfaceId>{} : referencedSurfaceIds(*part->mesh);
}

/// The entries of @p snapshot of @p rocket's InsideColorComponents (whose insides are separate)
/// whose triangles use a surface of the other role (usesSecondaryAppearance(surface,
/// @p edgesSameAsInside) against the role), as text. Every other component is one PRIMARY part of
/// every surface (a centering ring's inside too).
[[nodiscard]] Problems boundaryViolations(const RocketSceneSnapshot& snapshot, const Rocket& rocket,
                                          bool edgesSameAsInside)
{
    Problems out;
    for (const ComponentInstance& instance : snapshot.getComponentInstances())
    {
        if (dynamic_cast<const InsideColorComponent*>(rocket.findComponent(instance.componentId)) ==
            nullptr)
        {
            continue;
        }
        const bool secondary = instance.appearanceRole == ComponentAppearanceRole::SECONDARY;
        for (const SurfaceId surface : referencedSurfaceIds(*instance.mesh))
        {
            if (usesSecondaryAppearance(surface, edgesSameAsInside) != secondary)
            {
                out.push_back(std::format("{}: surface {} in the {} part",
                                          instance.componentId.toString(), surfaceIdValue(surface),
                                          secondary ? "SECONDARY" : "PRIMARY"));
            }
        }
    }
    return out;
}

/// The entries of @p entries whose mesh is not the first's (Java: assertSame()).
[[nodiscard]] std::size_t meshesNotShared(std::span<const ComponentInstance* const> entries)
{
    std::size_t out = 0;
    for (const ComponentInstance* const entry : entries)
    {
        if (entry->mesh != entries.front()->mesh)
        {
            ++out;
        }
    }
    return out;
}

/// The motor instances of @p motors whose mesh or motor is not the first's.
[[nodiscard]] std::size_t motorsNotShared(std::span<const MotorInstance* const> motors)
{
    std::size_t out = 0;
    for (const MotorInstance* const motor : motors)
    {
        if (motor->motorMesh != motors.front()->motorMesh || motor->motor != motors.front()->motor)
        {
            ++out;
        }
    }
    return out;
}

/// The entries of the first component of @p snapshot that has more than one.
[[nodiscard]] std::vector<const ComponentInstance*> firstRepeatedComponent(
    const RocketSceneSnapshot& snapshot)
{
    for (const ComponentInstance& instance : snapshot.getComponentInstances())
    {
        std::vector<const ComponentInstance*> entries = entriesOf(snapshot, instance.componentId);
        if (entries.size() > 1)
        {
            return entries;
        }
    }
    return {};
}

// Port of RocketMeshBuilderTest.snapshotReusesMeshesAcrossRepeatedComponentAndMotorInstances.
TEST(RocketMeshBuilder, SnapshotReusesMeshesAcrossRepeatedComponentAndMotorInstances)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderingConfiguration{});

    const std::vector<const ComponentInstance*> repeatedComponent =
        firstRepeatedComponent(snapshot);
    ASSERT_GT(repeatedComponent.size(), 1U);
    EXPECT_EQ(meshesNotShared(repeatedComponent), 0U);

    // The side boosters' cluster of four: one motor mesh for its twelve motors.
    const std::vector<const MotorInstance*> repeatedMotors =
        motorsOf(snapshot, made.sideMounts->getId());
    ASSERT_GT(repeatedMotors.size(), 1U);
    EXPECT_EQ(motorsNotShared(repeatedMotors), 0U);
}

// Port of RocketMeshBuilderTest.separateTubeAppearancePartitionsOuterInnerAndEdgeSurfaces. Java's
// assertSame() of the appearances is the captured appearance's equality.
TEST(RocketMeshBuilder, SeparateTubeAppearancePartitionsOuterInnerAndEdgeSurfaces)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    BodyTube&                               tube = *made.body;
    tube.setAppearance(primaryAppearance());
    tube.getInsideColorComponentHandler().setInsideAppearance(secondaryAppearance());
    tube.getInsideColorComponentHandler().setSeparateInsideOutside(true);

    const RocketSceneSnapshot outsideEdges =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderingConfiguration{});
    const ComponentInstance* const primary =
        findPart(outsideEdges, tube, ComponentAppearanceRole::PRIMARY);
    const ComponentInstance* const secondary =
        findPart(outsideEdges, tube, ComponentAppearanceRole::SECONDARY);
    ASSERT_NE(primary, nullptr);
    ASSERT_NE(secondary, nullptr);
    EXPECT_EQ(primary->appearance.appearance, CapturedAppearance::of(primaryAppearance()));
    EXPECT_EQ(secondary->appearance.appearance, CapturedAppearance::of(secondaryAppearance()));
    EXPECT_EQ(referencedSurfaceIds(*primary->mesh),
              (std::set<SurfaceId>{SurfaceId::OUTSIDE, SurfaceId::FORE, SurfaceId::AFT}));
    EXPECT_EQ(referencedSurfaceIds(*secondary->mesh), (std::set<SurfaceId>{SurfaceId::INSIDE}));

    tube.getInsideColorComponentHandler().setEdgesSameAsInside(true);
    const RocketSceneSnapshot insideEdges =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderingConfiguration{});
    EXPECT_EQ(partSurfaces(insideEdges, tube, ComponentAppearanceRole::PRIMARY),
              (std::set<SurfaceId>{SurfaceId::OUTSIDE}));
    EXPECT_EQ(partSurfaces(insideEdges, tube, ComponentAppearanceRole::SECONDARY),
              (std::set<SurfaceId>{SurfaceId::INSIDE, SurfaceId::FORE, SurfaceId::AFT}));
}

/// RocketMeshBuilderTest.assertRightSideTextureCoordinatesAreMirrored(): how far the first vertex
/// of the surface RIGHT of @p primary is from having its u mirrored in @p secondary (|1.0f - u -
/// u'|), or nullopt when the mesh has no such vertex.
[[nodiscard]] std::optional<float> mirroredRightSideError(const Mesh& primary,
                                                          const Mesh& secondary)
{
    for (std::size_t i = 0; i < primary.vertices().size(); ++i)
    {
        const MeshVertex& vertex = primary.vertices()[i];
        if (vertex.surfaceId == surfaceIdValue(SurfaceId::RIGHT))
        {
            return std::abs((1.0F - vertex.uv.x) - secondary.vertices().at(i).uv.x);
        }
    }
    return std::nullopt;
}

// Port of RocketMeshBuilderTest.separateFinAppearancePartitionsLeftRightAndEdgeSurfaces.
TEST(RocketMeshBuilder, SeparateFinAppearancePartitionsLeftRightAndEdgeSurfaces)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    FinSet&                                 finSet = *made.fins;
    finSet.setAppearance(primaryAppearance());
    finSet.getInsideColorComponentHandler().setInsideAppearance(secondaryAppearance());
    finSet.getInsideColorComponentHandler().setSeparateInsideOutside(true);

    const RocketSceneSnapshot outsideEdges =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderingConfiguration{});
    const ComponentInstance* const primary =
        findPart(outsideEdges, finSet, ComponentAppearanceRole::PRIMARY);
    const ComponentInstance* const secondary =
        findPart(outsideEdges, finSet, ComponentAppearanceRole::SECONDARY);
    ASSERT_NE(primary, nullptr);
    ASSERT_NE(secondary, nullptr);
    EXPECT_EQ(primary->appearance.appearance, CapturedAppearance::of(primaryAppearance()));
    EXPECT_EQ(secondary->appearance.appearance, CapturedAppearance::of(secondaryAppearance()));
    EXPECT_EQ(referencedSurfaceIds(*primary->mesh),
              (std::set<SurfaceId>{SurfaceId::OUTSIDE, SurfaceId::EDGE}));
    EXPECT_EQ(referencedSurfaceIds(*secondary->mesh), (std::set<SurfaceId>{SurfaceId::RIGHT}));
    // "The independently styled right fin face should preserve readable decal orientation".
    const std::optional<float> error = mirroredRightSideError(*primary->mesh, *secondary->mesh);
    ASSERT_TRUE(error.has_value()) << "Fin mesh has no right-side vertex";
    EXPECT_LE(error.value_or(1.0F), 1.0e-6F);

    finSet.getInsideColorComponentHandler().setEdgesSameAsInside(true);
    const RocketSceneSnapshot insideEdges =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderingConfiguration{});
    EXPECT_EQ(partSurfaces(insideEdges, finSet, ComponentAppearanceRole::PRIMARY),
              (std::set<SurfaceId>{SurfaceId::OUTSIDE}));
    EXPECT_EQ(partSurfaces(insideEdges, finSet, ComponentAppearanceRole::SECONDARY),
              (std::set<SurfaceId>{SurfaceId::RIGHT, SurfaceId::EDGE}));
}

/// Every InsideColorComponent of @p rocket with its inside separate and its edges as the inside
/// (@p edgesSameAsInside) or the outside.
void separateEveryInside(Rocket& rocket, bool edgesSameAsInside)
{
    for (RocketComponent& component : rocket.subtree(false))
    {
        if (auto* const inside = dynamic_cast<InsideColorComponent*>(&component))
        {
            inside->getInsideColorComponentHandler().setSeparateInsideOutside(true);
            inside->getInsideColorComponentHandler().setEdgesSameAsInside(edgesSameAsInside);
        }
    }
}

/// What RocketMeshBuilderTest.allInsideCapableComponentMeshesRespectAppearanceBoundaries asserts
/// of @p rocket (with every inside separate, its edges as the outside and then as the inside: a
/// snapshot that is not empty, built without a triangle crossing the appearance boundary, which
/// would throw), and that every part's triangles are of its role's surfaces: the problems, as
/// text.
[[nodiscard]] Problems insideBoundaryProblems(Rocket& rocket)
{
    Problems out;
    for (const bool edgesSameAsInside : {false, true})
    {
        separateEveryInside(rocket, edgesSameAsInside);
        const RocketSceneSnapshot snapshot =
            RocketMeshBuilder::buildSnapshot(rocket, RenderingConfiguration{});
        if (snapshot.getComponentInstances().empty())
        {
            out.push_back(std::format("{}: an empty snapshot", rocket.getName()));
        }
        for (const std::string& violation : boundaryViolations(snapshot, rocket, edgesSameAsInside))
        {
            out.push_back(std::format("{}: {}", rocket.getName(), violation));
        }
    }
    return out;
}

/// insideBoundaryProblems() of every design of the gui-pins family figure3d-meshes (index.json's
/// 66), each loaded and settled as the pins' probe loaded it; @p visited counts them.
[[nodiscard]] Problems pinDesignsInsideBoundaryProblems(std::size_t& visited)
{
    const Result<nlohmann::json> index =
        QtRocket::Test::loadGoldenJson(QtRocket::Test::figure3DMeshPinsDirectory() / "index.json");
    if (!index.has_value())
    {
        return {index.error().message};
    }
    Problems out;
    for (const nlohmann::json& listed : index->at("designs"))
    {
        const Result<QtRocket::Test::Figure3DPinDesign> design =
            QtRocket::Test::loadFigure3DPinDesign(listed.at("design").get<std::string>(),
                                                  listed.at("kind").get<std::string>(),
                                                  listed.at("file").get<std::string>());
        if (!design.has_value())
        {
            out.push_back(design.error().message);
            continue;
        }
        for (std::string& problem : insideBoundaryProblems(design->rocket()))
        {
            out.push_back(std::move(problem));
        }
        ++visited;
    }
    return out;
}

// Port of RocketMeshBuilderTest.allInsideCapableComponentMeshesRespectAppearanceBoundaries: Java
// builds TestRockets.makeEstesAlphaIII() and new TestRockets("separate-surface-appearance")
// .makeTestRocket(), whose random rocket QtRocket does not port (TestRockets.h); the 66 designs of
// the gui-pins family figure3d-meshes, with every component class the 3D view draws, take its
// place. Beyond Java's assertions (a snapshot that is not empty, no BugError "Mesh triangle
// crosses a component appearance boundary"), each part's triangles are checked to be of its
// role's surfaces.
TEST(RocketMeshBuilder, AllInsideCapableComponentMeshesRespectAppearanceBoundaries)
{
    const QtRocket::Test::TestEstesAlphaIII alpha;
    EXPECT_EQ(insideBoundaryProblems(*alpha.rocket), Problems{});

    std::size_t visited = 0;
    EXPECT_EQ(pinDesignsInsideBoundaryProblems(visited), Problems{});
    EXPECT_EQ(visited, 66U);
}

TEST(RocketMeshBuilder, CreateComponentMeshDispatchesByClass)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    constexpr RenderQuality                 kQuality = RenderQuality::MEDIUM;
    EXPECT_FALSE(RocketMeshBuilder::createComponentMesh(*made.stage, kQuality).has_value());
    EXPECT_FALSE(RocketMeshBuilder::createComponentMesh(*made.rocket, kQuality).has_value());
    EXPECT_EQ(RocketMeshBuilder::createComponentMesh(*made.nose, kQuality),
              TransitionGenerator::create(*made.nose, kQuality));
    EXPECT_EQ(RocketMeshBuilder::createComponentMesh(*made.body, kQuality),
              CoaxialGenerator::create(*made.body, kQuality));
    EXPECT_EQ(RocketMeshBuilder::createComponentMesh(*made.inner, kQuality),
              CoaxialGenerator::create(*made.inner, kQuality));
    EXPECT_EQ(RocketMeshBuilder::createComponentMesh(*made.fins, kQuality),
              FinSetGenerator::create(*made.fins, kQuality));
    EXPECT_EQ(RocketMeshBuilder::createComponentMesh(*made.chute, kQuality),
              MassObjectGenerator::create(*made.chute, kQuality));
}

TEST(RocketMeshBuilder, BuildSnapshotTakesTheConfigurationsQuality)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    RenderingConfiguration                  configuration;
    configuration.getQuality().setQuality(RenderQuality::LOW);
    const RocketSceneSnapshot fromConfiguration =
        RocketMeshBuilder::buildSnapshot(*made.rocket, configuration);
    const RocketSceneSnapshot fromQuality =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    ASSERT_FALSE(fromQuality.getComponentInstances().empty());
    ASSERT_EQ(fromConfiguration.getComponentInstances().size(),
              fromQuality.getComponentInstances().size());
    EXPECT_EQ(*fromConfiguration.getComponentInstances()[0].mesh,
              *fromQuality.getComponentInstances()[0].mesh);
    EXPECT_EQ(fromConfiguration.getFlightConfigurationId(),
              made.rocket->getSelectedConfiguration().getId());
}

/// The components of @p snapshot's entries, one per run of entries of one component.
[[nodiscard]] std::vector<Uuid> componentRuns(const RocketSceneSnapshot& snapshot)
{
    std::vector<Uuid> runs;
    for (const ComponentInstance& instance : snapshot.getComponentInstances())
    {
        if (runs.empty() || runs.back() != instance.componentId)
        {
            runs.push_back(instance.componentId);
        }
    }
    return runs;
}

/// The components of @p rocket, in tree order, that @p snapshot draws a part of.
[[nodiscard]] std::vector<Uuid> drawnInTreeOrder(const Rocket&              rocket,
                                                 const RocketSceneSnapshot& snapshot)
{
    std::vector<Uuid> drawn;
    for (const RocketComponent& component : rocket.subtree(false))
    {
        if (!entriesOf(snapshot, component.getId()).empty())
        {
            drawn.push_back(component.getId());
        }
    }
    return drawn;
}

TEST(RocketMeshBuilder, ComponentsComeInTreeOrderWithTheirInstancesTogether)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    EXPECT_EQ(componentRuns(snapshot), drawnInTreeOrder(*made.rocket, snapshot));
    // The side boosters' body tube: one entry per booster.
    EXPECT_EQ(entriesOf(snapshot, made.sideBody->getId()).size(),
              static_cast<std::size_t>(made.sideBoosters->getInstanceCount()));
}

TEST(RocketMeshBuilder, AComponentsModelMatrixPlacesItsCentredMeshInWorldUnits)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    const RocketSceneSnapshot               snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    const std::vector<const ComponentInstance*> body = entriesOf(snapshot, made.body->getId());
    ASSERT_EQ(body.size(), 1U);
    // A body tube's mesh is centred on its middle: the matrix moves it there, times 20, and scales
    // it by 20.
    const double x = made.body->getComponentLocations().front().x + (made.body->getLength() / 2.0);
    Matrix4f     expected;
    expected.translate(static_cast<float>(x) * 20.0F, 0.0F, 0.0F).scale(20.0F);
    EXPECT_EQ(body.front()->modelMatrix.data(), expected.data());
    // A fin set's mesh starts at its front: no offset.
    const std::vector<const ComponentInstance*> fins = entriesOf(snapshot, made.fins->getId());
    ASSERT_EQ(fins.size(), 3U);
    Vector3f origin{0.0F, 0.0F, 0.0F};
    fins.front()->modelMatrix.transformPosition(origin);
    EXPECT_FLOAT_EQ(origin.x,
                    static_cast<float>(made.fins->getComponentLocations().front().x) * 20.0F);
}

TEST(RocketMeshBuilder, AHiddenComponentIsNotDrawnNorItsMotor)
{
    const QtRocket::Test::TestClusterPods made;
    ASSERT_FALSE(motorsOf(RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW),
                          made.sustainerMount->getId())
                     .empty());
    made.sustainerMount->setVisible(false);
    const RocketSceneSnapshot snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    EXPECT_TRUE(entriesOf(snapshot, made.sustainerMount->getId()).empty());
    EXPECT_TRUE(motorsOf(snapshot, made.sustainerMount->getId()).empty());
    // The other mounts' motors are still drawn.
    EXPECT_FALSE(motorsOf(snapshot, made.sideMounts->getId()).empty());
}

TEST(RocketMeshBuilder, TheComponentsOfAnInactiveStageAreNotDrawn)
{
    const QtRocket::Test::TestBeta made;
    const RocketSceneSnapshot      all =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    ASSERT_FALSE(entriesOf(all, made.boosterBody->getId()).empty());
    ASSERT_FALSE(motorsOf(all, made.boosterMmt->getId()).empty());

    made.rocket->getSelectedConfiguration().setStageActive(made.boosterStage->getStageNumber(),
                                                           false);
    const RocketSceneSnapshot snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    EXPECT_TRUE(entriesOf(snapshot, made.boosterBody->getId()).empty());
    EXPECT_TRUE(entriesOf(snapshot, made.boosterFins->getId()).empty());
    EXPECT_TRUE(motorsOf(snapshot, made.boosterMmt->getId()).empty());
    EXPECT_FALSE(entriesOf(snapshot, made.body->getId()).empty());
}

// QtRocket's fix of OpenRocket bug 107: a mount whose "This component is a motor mount" box is
// unticked shows no motor, as the 2D figure (getActiveMotors()); Java draws the motor of its
// configuration all the same.
TEST(RocketMeshBuilder, AnUntickedMountShowsNoMotorBug107)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             ticked =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    const std::size_t sustainerMotors = motorsOf(ticked, made.sustainerMount->getId()).size();
    // The sustainer's cluster of two.
    EXPECT_EQ(sustainerMotors, 2U);

    made.sustainerMount->setMotorMount(false);
    ASSERT_NE(made.sustainerMount->getMotorConfig(made.fcid).getMotor(), nullptr);
    const RocketSceneSnapshot unticked =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    EXPECT_TRUE(motorsOf(unticked, made.sustainerMount->getId()).empty());
    // The mount itself is drawn as before, and the other mounts' motors too.
    EXPECT_EQ(entriesOf(unticked, made.sustainerMount->getId()).size(),
              entriesOf(ticked, made.sustainerMount->getId()).size());
    EXPECT_EQ(unticked.getMotorInstances().size(),
              ticked.getMotorInstances().size() - sustainerMotors);
}

/// The distances (metres) from the rocket's axis of the origins of @p entries' meshes (the
/// model matrices' translations, over the world scale).
[[nodiscard]] std::vector<double> distancesFromAxis(
    std::span<const ComponentInstance* const> entries)
{
    std::vector<double> distances;
    for (const ComponentInstance* const entry : entries)
    {
        Vector3f origin{0.0F, 0.0F, 0.0F};
        entry->modelMatrix.transformPosition(origin);
        distances.push_back(
            std::hypot(static_cast<double>(origin.y), static_cast<double>(origin.z)) / 20.0);
    }
    return distances;
}

/// The largest difference between @p values and @p expected.
[[nodiscard]] double largestDifference(std::span<const double> values, double expected)
{
    double largest = 0.0;
    for (const double value : values)
    {
        largest = std::max(largest, std::abs(value - expected));
    }
    return largest;
}

// QtRocket's fix of OpenRocket bug 104: a tube fin's tube touches the body, its axis at the body's
// radius plus the tube's outer radius, as the 2D figure draws it; Java draws its axis at the
// body's radius, half inside the body.
TEST(RocketMeshBuilder, ATubeFinTouchesTheBodyBug104)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    auto                                    tubeFins = std::make_unique<TubeFinSet>();
    tubeFins->setFinCount(3);
    tubeFins->setLength(0.05);
    tubeFins->setOuterRadiusAutomatic(false);
    tubeFins->setOuterRadius(0.008);
    const TubeFinSet&         added = made.body->addChild(std::move(tubeFins));
    const RocketSceneSnapshot snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    const std::vector<double> distances = distancesFromAxis(entriesOf(snapshot, added.getId()));
    ASSERT_EQ(distances.size(), 3U);
    EXPECT_LT(largestDifference(distances, made.body->getOuterRadius() + added.getOuterRadius()),
              1e-6);
}

/// The angles (radians) between the rocket's axis and the x axis of @p entries' meshes.
[[nodiscard]] std::vector<double> anglesFromAxis(std::span<const ComponentInstance* const> entries)
{
    std::vector<double> angles;
    for (const ComponentInstance* const entry : entries)
    {
        Vector3f direction{1.0F, 0.0F, 0.0F};
        entry->modelMatrix.transformDirection(direction);
        angles.push_back(
            std::acos(static_cast<double>(direction.x) / static_cast<double>(direction.length())));
    }
    return angles;
}

// QtRocket's fix of OpenRocket bug 108: canted fins are drawn turned by their cant, as the 2D
// figure draws them; Java draws them uncanted (their chord along the rocket's axis).
TEST(RocketMeshBuilder, ACantedFinIsDrawnTurnedByItsCantBug108)
{
    const QtRocket::Test::TestEstesAlphaIII made;
    made.fins->setCantAngle(0.1);
    const std::vector<double> canted = anglesFromAxis(entriesOf(
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW), made.fins->getId()));
    ASSERT_EQ(canted.size(), 3U);
    EXPECT_LT(largestDifference(canted, 0.1), 1e-6);

    made.fins->setCantAngle(0.0);
    const std::vector<double> uncanted = anglesFromAxis(entriesOf(
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW), made.fins->getId()));
    ASSERT_EQ(uncanted.size(), 3U);
    EXPECT_LT(largestDifference(uncanted, 0.0), 1e-6);
}

/// The differences between the scene objects @p objects and the entries of @p snapshot they were
/// made of (RocketMeshBuilder::prepareSnapshotObjects()'s rules), read from the snapshot alone.
[[nodiscard]] Problems snapshotObjectProblems(std::span<const SceneObject> objects,
                                              const RocketSceneSnapshot&   snapshot)
{
    Problems                                 out;
    const std::span<const ComponentInstance> parts  = snapshot.getComponentInstances();
    const std::span<const MotorInstance>     motors = snapshot.getMotorInstances();
    if (objects.size() != parts.size() + motors.size())
    {
        return {std::format("{} objects", objects.size())};
    }
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        const SceneObject& object = objects[i];
        if (object.getKind() != SceneObjectKind::COMPONENT ||
            object.getComponentId() != parts[i].componentId ||
            object.getAppearanceRole() != parts[i].appearanceRole ||
            object.getMesh() != parts[i].mesh ||
            !(object.getModelMatrix() == parts[i].modelMatrix) ||
            !(object.getMaterialSubject() == parts[i].subject) ||
            !(object.getMaterial() == Material3DFactory::createFrom(parts[i].appearance)) ||
            !object.isSelectable() || object.isRenderOnTop())
        {
            out.push_back(std::format("component object {}", i));
        }
    }
    for (std::size_t i = 0; i < motors.size(); ++i)
    {
        const SceneObject& object = objects[parts.size() + i];
        if (object.getKind() != SceneObjectKind::MOTOR ||
            object.getComponentId() != motors[i].mountId ||
            object.getAppearanceRole().has_value() || object.getMotor() != motors[i].motor ||
            object.getMesh() != motors[i].motorMesh ||
            !(object.getModelMatrix() == motors[i].modelMatrix) ||
            !(object.getMaterialSubject() == motors[i].subject) ||
            !(object.getMaterial() == Material3DFactory::createFrom(*motors[i].motor)) ||
            !object.isSelectable() || object.isRenderOnTop())
        {
            out.push_back(std::format("motor object {}", i));
        }
    }
    return out;
}

/// snapshotObjectProblems() of @p objects, and those of its motor objects whose subject is not
/// their mount's in @p rocket, the snapshot's (MaterialSubject::ofMotor()).
[[nodiscard]] Problems objectProblems(std::span<const SceneObject> objects,
                                      const RocketSceneSnapshot& snapshot, const Rocket& rocket)
{
    Problems out = snapshotObjectProblems(objects, snapshot);
    if (!out.empty())
    {
        return out;
    }
    const std::span<const ComponentInstance> parts  = snapshot.getComponentInstances();
    const std::span<const MotorInstance>     motors = snapshot.getMotorInstances();
    for (std::size_t i = 0; i < motors.size(); ++i)
    {
        const RocketComponent* const mount = rocket.findComponent(motors[i].mountId);
        if (mount == nullptr ||
            !(objects[parts.size() + i].getMaterialSubject() == MaterialSubject::ofMotor(*mount)))
        {
            out.push_back(std::format("motor object {}", i));
        }
    }
    return out;
}

/// The distinct ids of @p objects.
[[nodiscard]] std::set<Uuid> objectIds(std::span<const SceneObject> objects)
{
    std::set<Uuid> ids;
    for (const SceneObject& object : objects)
    {
        ids.insert(object.getId());
    }
    return ids;
}

TEST(RocketMeshBuilder, PrepareSnapshotObjectsMakesComponentPartsThenMotors)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    ASSERT_FALSE(snapshot.getMotorInstances().empty());
    const std::vector<SceneObject> objects =
        RocketMeshBuilder::prepareSnapshotObjects(snapshot, {});
    EXPECT_EQ(objectProblems(objects, snapshot, *made.rocket), Problems{});
    EXPECT_EQ(objectIds(objects).size(), objects.size());
}

// prepareSnapshot() is prepareSnapshotObjects() and then Java's origin axes: with "Show origin
// axes" off, the rocket's objects alone, in the same order.
TEST(RocketMeshBuilder, PrepareSnapshotGivesTheRocketsObjectsWithoutAxesWhenTheyAreOff)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    RenderingConfiguration configuration;
    configuration.getVisualEffects().setOriginAxesVisible(false);
    const std::vector<SceneObject> objects =
        RocketMeshBuilder::prepareSnapshot(snapshot, configuration, {});
    EXPECT_EQ(objectProblems(objects, snapshot, *made.rocket), Problems{});
}

/// A TextureLoadCheck that counts its calls in @p calls and refuses every image.
[[nodiscard]] Material3DFactory::TextureLoadCheck refusingCounter(std::size_t& calls)
{
    return [&calls](const TextureSource& /*source*/) {
        ++calls;
        return false;
    };
}

/// How many times a check is asked when each component role's material of @p snapshot is made
/// once and each motor instance's for itself (prepareSnapshotObjects()'s rule).
[[nodiscard]] std::size_t expectedLoadChecks(const RocketSceneSnapshot& snapshot)
{
    std::size_t                                        calls = 0;
    std::set<std::pair<Uuid, ComponentAppearanceRole>> materials;
    for (const ComponentInstance& instance : snapshot.getComponentInstances())
    {
        if (materials.emplace(instance.componentId, instance.appearanceRole).second)
        {
            static_cast<void>(
                Material3DFactory::createFrom(instance.appearance, refusingCounter(calls)));
        }
    }
    for (const MotorInstance& instance : snapshot.getMotorInstances())
    {
        static_cast<void>(Material3DFactory::createFrom(*instance.motor, refusingCounter(calls)));
    }
    return calls;
}

/// How many of @p objects have a textured material.
[[nodiscard]] std::size_t texturedObjects(std::span<const SceneObject> objects)
{
    std::size_t textured = 0;
    for (const SceneObject& object : objects)
    {
        if (object.getMaterial().getStyle() == Material3D::RenderStyle::TEXTURED)
        {
            ++textured;
        }
    }
    return textured;
}

TEST(RocketMeshBuilder, PrepareSnapshotObjectsAsksTheLoadCheckOncePerComponentRoleAndMotor)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    const std::size_t expected = expectedLoadChecks(snapshot);
    // The default appearances' built-in textures (the body tubes' and the motors').
    ASSERT_GT(expected, 0U);

    std::size_t                    calls = 0;
    const std::vector<SceneObject> objects =
        RocketMeshBuilder::prepareSnapshotObjects(snapshot, refusingCounter(calls));
    EXPECT_EQ(calls, expected);
    // Refused, no material is textured; loaded, some are.
    EXPECT_EQ(texturedObjects(objects), 0U);
    EXPECT_GT(texturedObjects(RocketMeshBuilder::prepareSnapshotObjects(snapshot, {})), 0U);
}

/// @p snapshot with copies of its meshes (its motors, immutable, stay shared).
[[nodiscard]] RocketSceneSnapshot withCopiedMeshes(const RocketSceneSnapshot& snapshot)
{
    std::vector<ComponentInstance> components(snapshot.getComponentInstances().begin(),
                                              snapshot.getComponentInstances().end());
    for (ComponentInstance& component : components)
    {
        component.mesh = std::make_shared<const Mesh>(*component.mesh);
    }
    std::vector<MotorInstance> motors(snapshot.getMotorInstances().begin(),
                                      snapshot.getMotorInstances().end());
    for (MotorInstance& motor : motors)
    {
        motor.motorMesh = std::make_shared<const Mesh>(*motor.motorMesh);
    }
    return {std::move(components), std::move(motors), snapshot.getFlightConfigurationId()};
}

/// The entries of @p actual that differ from @p expected's: their ids, roles, appearances,
/// meshes (by value), matrices and subjects, and their motors' designations.
[[nodiscard]] Problems snapshotEntryDifferences(const RocketSceneSnapshot& actual,
                                                const RocketSceneSnapshot& expected)
{
    const std::span<const ComponentInstance> parts          = actual.getComponentInstances();
    const std::span<const ComponentInstance> expectedParts  = expected.getComponentInstances();
    const std::span<const MotorInstance>     motors         = actual.getMotorInstances();
    const std::span<const MotorInstance>     expectedMotors = expected.getMotorInstances();
    const FlightConfigurationId&             configuration  = actual.getFlightConfigurationId();
    if (parts.size() != expectedParts.size() || motors.size() != expectedMotors.size() ||
        configuration != expected.getFlightConfigurationId())
    {
        return {std::format("{} component and {} motor entries", parts.size(), motors.size())};
    }
    Problems out;
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        const ComponentInstance& part = parts[i];
        const ComponentInstance& same = expectedParts[i];
        if (part.componentId != same.componentId || part.appearanceRole != same.appearanceRole ||
            !(part.appearance == same.appearance) || !(*part.mesh == *same.mesh) ||
            !(part.modelMatrix == same.modelMatrix) || !(part.subject == same.subject))
        {
            out.push_back(std::format("component entry {}", i));
        }
    }
    for (std::size_t i = 0; i < motors.size(); ++i)
    {
        const MotorInstance& motor = motors[i];
        const MotorInstance& same  = expectedMotors[i];
        // The motor bound to a reference (misc-include-cleaner does not see a member used through
        // a std::shared_ptr<const Motor>).
        const Motor& motorItself = *motor.motor;
        const Motor& sameMotor   = *same.motor;
        if (motor.mountId != same.mountId || !(*motor.motorMesh == *same.motorMesh) ||
            motorItself.getDesignation() != sameMotor.getDesignation() ||
            !(motor.modelMatrix == same.modelMatrix) || !(motor.subject == same.subject))
        {
            out.push_back(std::format("motor entry {}", i));
        }
    }
    return out;
}

// A snapshot holds captured values and shared meshes and motors, never the rocket's components
// (RocketSceneSnapshot.h; O-M6-7, the M6 critic's G2 and G4): after its rocket is gone (as a TREE
// or UNDO event replaces every component), its entries read as before, a decal and a separate
// inside among them, and prepareSnapshotObjects() makes their objects from it alone (under ASan a
// read of a component that is gone fails). That the objects outlive their components is
// SceneObject's (SceneObject.OutlivesItsComponent and MotorOutlivesItsMount).
TEST(RocketMeshBuilder, TheSnapshotOutlivesItsRocket)
{
    QtRocket::Test::TestClusterPods made;
    BodyTube&                       body = *made.sustainerBody;
    body.setAppearance(
        Appearance(Color{220, 30, 20}, 0.2,
                   Decal(Coordinate(0.1, 0.2), Coordinate(0.3, 0.4), Coordinate(2.0, 3.0), 0.5,
                         "decals/body.png", Decal::EdgeMode::MIRROR),
                   false));
    body.getInsideColorComponentHandler().setInsideAppearance(secondaryAppearance());
    body.getInsideColorComponentHandler().setSeparateInsideOutside(true);
    const RocketSceneSnapshot snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    const RocketSceneSnapshot copied = withCopiedMeshes(snapshot);
    ASSERT_NE(findPart(snapshot, body, ComponentAppearanceRole::SECONDARY), nullptr);
    ASSERT_FALSE(snapshot.getMotorInstances().empty());

    made.rocket.reset();

    EXPECT_EQ(snapshotEntryDifferences(snapshot, copied), Problems{});
    const std::vector<SceneObject> objects =
        RocketMeshBuilder::prepareSnapshotObjects(snapshot, {});
    EXPECT_EQ(snapshotObjectProblems(objects, snapshot), Problems{});
    EXPECT_EQ(objectIds(objects).size(), objects.size());
}

// ---- the origin axes (Milestone 6 run 4, O2)

/// How @p model turns a direction along +x (an arrow's): its first column.
[[nodiscard]] Vector3f arrowDirectionOf(const Matrix4f& model)
{
    Vector3f direction(1.0F, 0.0F, 0.0F);
    model.transformDirection(direction);
    return direction;
}

/// The ids of @p objects, in their order.
[[nodiscard]] std::vector<Uuid> idsInOrder(std::span<const SceneObject> objects)
{
    std::vector<Uuid> ids;
    for (const SceneObject& object : objects)
    {
        ids.push_back(object.getId());
    }
    return ids;
}

/// Whether @p actual and @p expected are within @p tolerance on each axis.
[[nodiscard]] ::testing::AssertionResult nearVector(const Vector3f& actual,
                                                    const Vector3f& expected, float tolerance)
{
    if (std::abs(actual.x - expected.x) <= tolerance &&
        std::abs(actual.y - expected.y) <= tolerance &&
        std::abs(actual.z - expected.z) <= tolerance)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << std::format("({}, {}, {}) is not ({}, {}, {})", actual.x, actual.y, actual.z,
                          expected.x, expected.y, expected.z);
}

/// The problems of @p axes against createOriginAxes()'s three arrows of OpenRocket's coordinate
/// system (@p useOR) or the engine's, on top as @p onTop.
[[nodiscard]] Problems originAxesProblems(std::span<const SceneObject> axes, bool useOR, bool onTop)
{
    Problems problems;
    if (axes.size() != 3)
    {
        return {std::format("{} axes", axes.size())};
    }
    const Mesh arrow = AxesGenerator::createArrowMesh(0.8F, 0.01F, 0.2F, 0.04F);
    // The arrows of OR's x, y and z, scaled by 2, and their unlit sRGB colours. Without OR's
    // coordinate system Java turns the third arrow about x, along which it lies: it stays along x
    // (a branch Java never takes: its one caller passes true).
    const std::array<Vector3f, 3> directions{
        Vector3f(2.0F, 0.0F, 0.0F), Vector3f(0.0F, 2.0F, 0.0F),
        useOR ? Vector3f(0.0F, 0.0F, -2.0F) : Vector3f(2.0F, 0.0F, 0.0F)};
    const std::array<Vector3f, 3> colors{Vector3f(1.0F, 0.3F, 0.3F), Vector3f(0.3F, 1.0F, 0.3F),
                                         Vector3f(0.3F, 0.3F, 1.0F)};
    for (std::size_t i = 0; i < axes.size(); ++i)
    {
        const SceneObject& axis = axes[i];
        Material3D         material(colors.at(i));
        material.setUnlit(true);
        if (axis.getKind() != SceneObjectKind::ORIGIN_AXIS || !axis.isOriginAxis() ||
            axis.isRocketObject() || axis.isSelectable() || axis.isRenderOnTop() != onTop ||
            axis.getMaterial() != material || axis.getMeshKey() != axes[0].getMeshKey() ||
            *axis.getMesh() != arrow)
        {
            problems.push_back(std::format("axis {}: not an origin axis as Java's", i));
        }
        if (!nearVector(arrowDirectionOf(axis.getModelMatrix()), directions.at(i), 1.0e-6F))
        {
            problems.push_back(std::format("axis {}: points elsewhere", i));
        }
        Vector3f origin;
        axis.getModelMatrix().transformPosition(origin);
        if (origin.x != 0.0F || origin.y != 0.0F || origin.z != 0.0F)
        {
            problems.push_back(std::format("axis {}: not at the origin", i));
        }
    }
    return problems;
}

// createOriginAxes(): nothing while "Show origin axes" is off; else three arrows of one mesh at
// the world's origin, OpenRocket's coordinate system (x along the rocket, y up, z towards the
// viewer: the engine's -z), unlit in red, green and blue, not selectable, on top as asked.
TEST(RocketMeshBuilder, CreateOriginAxesMakesJavasThreeArrowsWhileTheyShow)
{
    RenderingConfiguration configuration;
    EXPECT_TRUE(RocketMeshBuilder::createOriginAxes(configuration, true, true).empty());
    configuration.getVisualEffects().setOriginAxesVisible(true);
    EXPECT_EQ(originAxesProblems(RocketMeshBuilder::createOriginAxes(configuration, true, true),
                                 true, true),
              Problems{});
    EXPECT_EQ(originAxesProblems(RocketMeshBuilder::createOriginAxes(configuration, false, false),
                                 false, false),
              Problems{});
    // Each a new object of its own id.
    const std::vector<SceneObject> axes =
        RocketMeshBuilder::createOriginAxes(configuration, true, true);
    EXPECT_EQ(objectIds(axes).size(), 3U);
    // The y arrow: Java's rotate((float) Math.toRadians(90), 0, 0, 1).scale(2) of the translated
    // identity, to the bit.
    Matrix4f expected;
    expected.translate(0.0F, 0.0F, 0.0F)
        .rotate(static_cast<float>(MathUtil::javaToRadians(90.0)), 0.0F, 0.0F, 1.0F)
        .scale(2.0F);
    EXPECT_EQ(axes[1].getModelMatrix(), expected);
}

// prepareSnapshot() with "Show origin axes" on: the rocket's objects as without them, then the
// three axes (RocketMeshBuilder.java:127-139).
TEST(RocketMeshBuilder, PrepareSnapshotAppendsTheOriginAxesAfterTheRocketsObjects)
{
    const QtRocket::Test::TestClusterPods made;
    const RocketSceneSnapshot             snapshot =
        RocketMeshBuilder::buildSnapshot(*made.rocket, RenderQuality::LOW);
    RenderingConfiguration configuration;
    configuration.getVisualEffects().setOriginAxesVisible(true);
    const std::vector<SceneObject> objects =
        RocketMeshBuilder::prepareSnapshot(snapshot, configuration, {});
    const std::size_t rocketObjects =
        snapshot.getComponentInstances().size() + snapshot.getMotorInstances().size();
    ASSERT_EQ(objects.size(), rocketObjects + 3);
    const std::vector<SceneObject> rocket(
        objects.begin(), std::next(objects.begin(), static_cast<std::ptrdiff_t>(rocketObjects)));
    EXPECT_EQ(objectProblems(rocket, snapshot, *made.rocket), Problems{});
    EXPECT_EQ(originAxesProblems(std::span(objects).subspan(rocketObjects), true, true),
              Problems{});
}

// Port of RocketMeshBuilderTest.rebuildingOriginAxesRemovesOnlyTaggedAxesAndCleansTheirResources:
// with "Show origin axes" off, rebuildOriginAxes() removes the scene's origin axis and leaves the
// other overlay (a light visualizer's part) alone. Java's mock verifies removeObject() and
// cleanup() of the axis and neither of the other; here the scene's objects tell it (the axis gone,
// the other kept with its id), and the axis' GPU mesh, which QtRocket's renderer releases once no
// object draws it, is RealisticRendererOpenGl.TheOriginAxesComeAndGoWithTheirSetting's.
TEST(RocketMeshBuilder, RebuildingOriginAxesRemovesOnlyTaggedAxesAndCleansTheirResources)
{
    const OpenRocketDocument  document(std::move(QtRocket::Test::TestEstesAlphaIII().rocket));
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       scene(document.getRocket(), preferences, 800, 400, 800, 400);
    const auto                mesh =
        std::make_shared<const Mesh>(AxesGenerator::createArrowMesh(0.8F, 0.01F, 0.2F, 0.04F));
    scene.addObject(SceneObject::originAxis(mesh, Material3D{}, true));
    scene.addObject(
        SceneObject::lightVisualizer(mesh, Vector3f(1.0F, 2.0F, 3.0F), Material3D{}, false));
    ASSERT_EQ(scene.getObjects().size(), 2U);
    const Uuid             otherOverlay = scene.getObjects()[1].getId();
    RenderingConfiguration configuration;
    configuration.getVisualEffects().setOriginAxesVisible(false);

    RocketMeshBuilder::rebuildOriginAxes(scene, configuration, true, true);

    ASSERT_EQ(scene.getObjects().size(), 1U);
    EXPECT_EQ(scene.getObjects()[0].getId(), otherOverlay);
    EXPECT_FALSE(scene.getObjects()[0].isOriginAxis());
}

// With "Show origin axes" on, rebuildOriginAxes() puts three new axes after the objects that stay
// (the rocket's and the visualizers', their ids and order kept).
TEST(RocketMeshBuilder, RebuildingOriginAxesReplacesTheAxesAndKeepsTheRest)
{
    const OpenRocketDocument  document(std::move(QtRocket::Test::TestEstesAlphaIII().rocket));
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       scene(document.getRocket(), preferences, 800, 400, 800, 400);
    RenderingConfiguration    configuration;
    configuration.getVisualEffects().setOriginAxesVisible(true);
    scene.replaceRocketObjects(RocketMeshBuilder::prepareSnapshot(
        RocketMeshBuilder::buildSnapshot(document.getRocket(), RenderQuality::LOW), configuration,
        {}));
    const std::vector<Uuid> before = idsInOrder(scene.getObjects());
    ASSERT_GT(before.size(), 3U);

    RocketMeshBuilder::rebuildOriginAxes(scene, configuration, true, true);
    const std::vector<Uuid> after = idsInOrder(scene.getObjects());
    ASSERT_EQ(after.size(), before.size());
    EXPECT_TRUE(std::equal(before.begin(), std::prev(before.end(), 3), after.begin()));
    EXPECT_EQ(std::ranges::count_if(after,
                                    [&before](const Uuid& id) {
                                        return std::ranges::find(before, id) != before.end();
                                    }),
              static_cast<std::ptrdiff_t>(before.size() - 3));
    EXPECT_EQ(originAxesProblems(scene.getObjects().subspan(before.size() - 3), true, true),
              Problems{});
}

}  // namespace
}  // namespace QtRocket
