// MonteCarloParameter, the uncertainty inputs of the landing-dispersion analysis. No JUnit test
// exists for the enum: its order and its relative flags are those of OpenRocket's source
// (core simulation/montecarlo/MonteCarloParameter.java:8-21).

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

#include <cstddef>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace
{

using QtRocket::kAllMonteCarloParameters;
using QtRocket::kMonteCarloParameterCount;
using QtRocket::MonteCarloParameter;

/// The names of every parameter in kAllMonteCarloParameters' order.
[[nodiscard]] std::vector<std::string> parameterNames()
{
    std::vector<std::string> names;
    names.reserve(kAllMonteCarloParameters.size());
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        names.emplace_back(QtRocket::monteCarloParameterName(parameter));
    }
    return names;
}

/// The names of the relative parameters in kAllMonteCarloParameters' order.
[[nodiscard]] std::vector<std::string> relativeParameterNames()
{
    std::vector<std::string> names;
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (QtRocket::isRelative(parameter))
        {
            names.emplace_back(QtRocket::monteCarloParameterName(parameter));
        }
    }
    return names;
}

/// Whether ordinal() of every parameter is its position in kAllMonteCarloParameters.
[[nodiscard]] bool ordinalsArePositions()
{
    for (std::size_t i = 0; i < kAllMonteCarloParameters.size(); ++i)
    {
        if (QtRocket::ordinal(kAllMonteCarloParameters.at(i)) != i)
        {
            return false;
        }
    }
    return true;
}

TEST(MonteCarloParameter, TheThirteenAreInJavasOrder)
{
    EXPECT_EQ(kMonteCarloParameterCount, 13U);
    EXPECT_EQ(parameterNames(),
              (std::vector<std::string>{
                  "WIND_SPEED", "WIND_DIRECTION", "AIR_DENSITY", "LAUNCH_GUIDE_ANGLE",
                  "LAUNCH_GUIDE_DIRECTION", "TOTAL_MASS", "CG_AXIAL", "AXIAL_DRAG", "NORMAL_FORCE",
                  "THRUST", "IGNITION_DELAY", "RECOVERY_DRAG", "DEPLOYMENT_DELAY"}));
    EXPECT_TRUE(ordinalsArePositions());
    EXPECT_EQ(QtRocket::ordinal(MonteCarloParameter::WIND_SPEED), 0U);
    EXPECT_EQ(QtRocket::ordinal(MonteCarloParameter::DEPLOYMENT_DELAY), 12U);
}

TEST(MonteCarloParameter, TheSixMultipliersAreRelative)
{
    EXPECT_EQ(relativeParameterNames(),
              (std::vector<std::string>{"AIR_DENSITY", "TOTAL_MASS", "AXIAL_DRAG", "NORMAL_FORCE",
                                        "THRUST", "RECOVERY_DRAG"}));
}

}  // namespace
