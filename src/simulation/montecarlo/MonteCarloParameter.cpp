#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

#include <string_view>

namespace QtRocket
{

bool isRelative(MonteCarloParameter parameter) noexcept
{
    switch (parameter)
    {
        case MonteCarloParameter::AIR_DENSITY:
        case MonteCarloParameter::TOTAL_MASS:
        case MonteCarloParameter::AXIAL_DRAG:
        case MonteCarloParameter::NORMAL_FORCE:
        case MonteCarloParameter::THRUST:
        case MonteCarloParameter::RECOVERY_DRAG:
            return true;
        case MonteCarloParameter::WIND_SPEED:
        case MonteCarloParameter::WIND_DIRECTION:
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
        case MonteCarloParameter::CG_AXIAL:
        case MonteCarloParameter::IGNITION_DELAY:
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            return false;
    }
    return false;  // not reached: the switch covers every parameter
}

std::string_view monteCarloParameterName(MonteCarloParameter parameter) noexcept
{
    switch (parameter)
    {
        case MonteCarloParameter::WIND_SPEED:
            return "WIND_SPEED";
        case MonteCarloParameter::WIND_DIRECTION:
            return "WIND_DIRECTION";
        case MonteCarloParameter::AIR_DENSITY:
            return "AIR_DENSITY";
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
            return "LAUNCH_GUIDE_ANGLE";
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
            return "LAUNCH_GUIDE_DIRECTION";
        case MonteCarloParameter::TOTAL_MASS:
            return "TOTAL_MASS";
        case MonteCarloParameter::CG_AXIAL:
            return "CG_AXIAL";
        case MonteCarloParameter::AXIAL_DRAG:
            return "AXIAL_DRAG";
        case MonteCarloParameter::NORMAL_FORCE:
            return "NORMAL_FORCE";
        case MonteCarloParameter::THRUST:
            return "THRUST";
        case MonteCarloParameter::IGNITION_DELAY:
            return "IGNITION_DELAY";
        case MonteCarloParameter::RECOVERY_DRAG:
            return "RECOVERY_DRAG";
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            return "DEPLOYMENT_DELAY";
    }
    return "";  // not reached
}

}  // namespace QtRocket
