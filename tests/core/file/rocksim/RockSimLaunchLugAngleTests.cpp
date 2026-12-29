#include "QtRocket/file/rocksim/RockSimLaunchLugAngle.h"

#include <numbers>

#include <gtest/gtest.h>

// rockSimLaunchLugAngle(): QtRocket's own rule for the angle of a launch lug in the RockSim import
// and export (OpenRocket bugs 260, 261 and 264).

namespace
{

using QtRocket::rockSimLaunchLugAngle;

constexpr double kPi = std::numbers::pi;

// Within half a turn an angle is returned to the last bit.
TEST(RockSimLaunchLugAngle, AnAngleWithinHalfATurnStaysAsItIs)
{
    for (const double angle : {0.0, 1.25, -1.25, 3.0, -3.0, kPi - 1e-5, 1e-5 - kPi})
    {
        EXPECT_EQ(rockSimLaunchLugAngle(angle), angle);
    }
}

// Beyond half a turn it is the same place counted the other way round, whatever the turns.
TEST(RockSimLaunchLugAngle, AnAngleBeyondHalfATurnIsTheSamePlaceWithinIt)
{
    EXPECT_NEAR(rockSimLaunchLugAngle(1.5 * kPi), -0.5 * kPi, 1e-12);
    EXPECT_NEAR(rockSimLaunchLugAngle(-1.5 * kPi), 0.5 * kPi, 1e-12);
    EXPECT_NEAR(rockSimLaunchLugAngle(2.0 * kPi), 0.0, 1e-12);
    EXPECT_NEAR(rockSimLaunchLugAngle((6.0 * kPi) + 1.0), 1.0, 1e-12);
    EXPECT_NEAR(rockSimLaunchLugAngle((-6.0 * kPi) - 1.0), -1.0, 1e-12);
}

// Half a turn but for rounding is not turned over to the other sign: the lug's own clamp makes it
// exactly half a turn.
TEST(RockSimLaunchLugAngle, HalfATurnButForRoundingKeepsItsSign)
{
    for (const double angle : {kPi, -kPi, kPi + 1e-12, -kPi - 1e-12, kPi - 1e-12, 1e-12 - kPi})
    {
        EXPECT_EQ(rockSimLaunchLugAngle(angle), angle);
    }
}

}  // namespace
