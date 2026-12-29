#include "QtRocket/file/rocksim/RockSimLaunchLugAngle.h"

#include <cmath>
#include <numbers>

#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

double rockSimLaunchLugAngle(double angle) noexcept
{
    return MathUtil::equals(std::abs(angle), std::numbers::pi) ? angle : MathUtil::reducePi(angle);
}

}  // namespace QtRocket
