#include "QtRocket/figure3d/RocketSceneSnapshot.h"

#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

namespace QtRocket
{
namespace
{

TEST(RocketSceneSnapshot, KeepsItsInstancesInOrderAndItsConfiguration)
{
    const auto mesh = std::make_shared<const Mesh>();
    const Uuid first{1, 2};
    const Uuid second{3, 4};
    Matrix4f   moved;
    moved.translate(1.0F, 2.0F, 3.0F);
    std::vector<RocketSceneSnapshot::ComponentInstance> components{
        RocketSceneSnapshot::ComponentInstance{.componentId    = first,
                                               .appearance     = {},
                                               .appearanceRole = ComponentAppearanceRole::PRIMARY,
                                               .mesh           = mesh,
                                               .modelMatrix    = moved,
                                               .subject        = {}},
        RocketSceneSnapshot::ComponentInstance{.componentId    = second,
                                               .appearance     = {},
                                               .appearanceRole = ComponentAppearanceRole::SECONDARY,
                                               .mesh           = mesh,
                                               .modelMatrix    = {},
                                               .subject        = {}}};
    const FlightConfigurationId configuration{};
    const RocketSceneSnapshot   snapshot{std::move(components), {}, configuration};

    ASSERT_EQ(snapshot.getComponentInstances().size(), 2U);
    EXPECT_EQ(snapshot.getComponentInstances()[0].componentId, first);
    EXPECT_EQ(snapshot.getComponentInstances()[0].modelMatrix, moved);
    EXPECT_EQ(snapshot.getComponentInstances()[1].componentId, second);
    EXPECT_EQ(snapshot.getComponentInstances()[1].appearanceRole,
              ComponentAppearanceRole::SECONDARY);
    EXPECT_TRUE(snapshot.getMotorInstances().empty());
    EXPECT_EQ(snapshot.getFlightConfigurationId(), configuration);
}

TEST(RocketSceneSnapshot, AnInstanceWithoutAMeshOrAMotorIsAProgrammingError)
{
    std::vector<RocketSceneSnapshot::ComponentInstance> noMesh(1);
    EXPECT_THROW(RocketSceneSnapshot(std::move(noMesh), {}, FlightConfigurationId{}), BugError);

    std::vector<RocketSceneSnapshot::MotorInstance> noMotor(1);
    noMotor[0].motorMesh = std::make_shared<const Mesh>();
    EXPECT_THROW(RocketSceneSnapshot({}, std::move(noMotor), FlightConfigurationId{}), BugError);

    std::vector<RocketSceneSnapshot::MotorInstance> noMotorMesh(1);
    noMotorMesh[0].motor = QtRocket::Test::motorC6();
    EXPECT_THROW(RocketSceneSnapshot({}, std::move(noMotorMesh), FlightConfigurationId{}),
                 BugError);
}

}  // namespace
}  // namespace QtRocket
