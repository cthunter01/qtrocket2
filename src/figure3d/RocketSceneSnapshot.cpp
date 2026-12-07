#include "QtRocket/figure3d/RocketSceneSnapshot.h"

#include <utility>
#include <vector>

#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

RocketSceneSnapshot::RocketSceneSnapshot(std::vector<ComponentInstance> componentInstances,
                                         std::vector<MotorInstance>     motorInstances,
                                         const FlightConfigurationId&   flightConfigurationId)
  : m_componentInstances{std::move(componentInstances)},
    m_motorInstances{std::move(motorInstances)},
    m_flightConfigurationId{flightConfigurationId}
{
    for (const ComponentInstance& instance : m_componentInstances)
    {
        QTROCKET_ASSERT(instance.mesh != nullptr);
    }
    for (const MotorInstance& instance : m_motorInstances)
    {
        QTROCKET_ASSERT(instance.motorMesh != nullptr && instance.motor != nullptr);
    }
}

}  // namespace QtRocket
