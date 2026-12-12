#include "QtRocket/optimization/DefaultOptimizableParameterService.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/DeploymentVelocityParameter.h"
#include "QtRocket/optimization/GroundHitVelocityParameter.h"
#include "QtRocket/optimization/LandingDistanceParameter.h"
#include "QtRocket/optimization/MaximumAccelerationParameter.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/MaximumVelocityParameter.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/optimization/TotalFlightTimeParameter.h"
#include "QtRocket/unit/UnitGroup.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::DefaultOptimizableParameterService;
using QtRocket::OptimizableParameter;
using QtRocket::StabilityParameter;
using QtRocket::UnitGroupId;
using Parameters = std::vector<std::shared_ptr<const OptimizableParameter>>;

/// The names of @p parameters, in their order.
[[nodiscard]] std::vector<std::string> namesOf(const Parameters& parameters)
{
    std::vector<std::string> names;
    for (const std::shared_ptr<const OptimizableParameter>& parameter : parameters)
    {
        names.push_back(parameter->getName());
    }
    return names;
}

// DefaultOptimizableParameterService.java:29-37: the nine parameters, in this order.
TEST(DefaultOptimizableParameterService, GivesTheNineParametersInOpenRocketsOrder)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Parameters parameters = DefaultOptimizableParameterService::getParameters(0.3);
    EXPECT_EQ(namesOf(parameters),
              (std::vector<std::string>{"Apogee altitude", "Maximum velocity",
                                        "Maximum acceleration", "Stability (cal)", "Stability (cm)",
                                        "Ground hit speed", "Landing distance", "Total flight time",
                                        "Velocity at parachute deployment"}));
    ASSERT_EQ(parameters.size(), 9U);
    EXPECT_NE(dynamic_cast<const QtRocket::MaximumAltitudeParameter*>(parameters[0].get()),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::MaximumVelocityParameter*>(parameters[1].get()),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::MaximumAccelerationParameter*>(parameters[2].get()),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::GroundHitVelocityParameter*>(parameters[5].get()),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::LandingDistanceParameter*>(parameters[6].get()),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::TotalFlightTimeParameter*>(parameters[7].get()),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::DeploymentVelocityParameter*>(parameters[8].get()),
              nullptr);
}

// StabilityParameter(false), then StabilityParameter(true); the Mach number the service is
// given (Java reads the preferences' default Mach number at every computation).
TEST(DefaultOptimizableParameterService, MakesTheRelativeAndTheAbsoluteStabilityAtTheMachNumber)
{
    const Parameters parameters = DefaultOptimizableParameterService::getParameters(0.6);
    ASSERT_EQ(parameters.size(), 9U);
    const auto* const relative = dynamic_cast<const StabilityParameter*>(parameters[3].get());
    const auto* const absolute = dynamic_cast<const StabilityParameter*>(parameters[4].get());
    ASSERT_NE(relative, nullptr);
    ASSERT_NE(absolute, nullptr);
    EXPECT_FALSE(relative->isAbsolute());
    EXPECT_TRUE(absolute->isAbsolute());
    EXPECT_EQ(relative->getMach(), 0.6);
    EXPECT_EQ(absolute->getMach(), 0.6);
    EXPECT_EQ(relative->getUnitGroup(), UnitGroupId::STABILITY_CALIBERS);
    EXPECT_EQ(absolute->getUnitGroup(), UnitGroupId::LENGTH);
}

// "These should be new instances unless the parameter implementation is stateless"
// (OptimizableParameterService.java): new ones on every call.
TEST(DefaultOptimizableParameterService, GivesNewParametersOnEveryCall)
{
    const Parameters first  = DefaultOptimizableParameterService::getParameters(0.3);
    const Parameters second = DefaultOptimizableParameterService::getParameters(0.3);
    ASSERT_EQ(first.size(), second.size());
    for (std::size_t i = 0; i < first.size(); ++i)
    {
        EXPECT_NE(first[i].get(), second[i].get());
        EXPECT_EQ(first[i]->getNameKey(), second[i]->getNameKey());
    }
}

}  // namespace
