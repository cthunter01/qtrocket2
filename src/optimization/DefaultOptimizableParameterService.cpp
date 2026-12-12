#include "QtRocket/optimization/DefaultOptimizableParameterService.h"

#include <memory>
#include <vector>

#include "QtRocket/optimization/DeploymentVelocityParameter.h"
#include "QtRocket/optimization/GroundHitVelocityParameter.h"
#include "QtRocket/optimization/LandingDistanceParameter.h"
#include "QtRocket/optimization/MaximumAccelerationParameter.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/MaximumVelocityParameter.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/optimization/TotalFlightTimeParameter.h"

namespace QtRocket
{

std::vector<std::shared_ptr<const OptimizableParameter>>
DefaultOptimizableParameterService::getParameters(double mach)
{
    std::vector<std::shared_ptr<const OptimizableParameter>> list;

    list.push_back(std::make_shared<const MaximumAltitudeParameter>());
    list.push_back(std::make_shared<const MaximumVelocityParameter>());
    list.push_back(std::make_shared<const MaximumAccelerationParameter>());
    list.push_back(std::make_shared<const StabilityParameter>(false, mach));
    list.push_back(std::make_shared<const StabilityParameter>(true, mach));
    list.push_back(std::make_shared<const GroundHitVelocityParameter>());
    list.push_back(std::make_shared<const LandingDistanceParameter>());
    list.push_back(std::make_shared<const TotalFlightTimeParameter>());
    list.push_back(std::make_shared<const DeploymentVelocityParameter>());

    return list;
}

}  // namespace QtRocket
