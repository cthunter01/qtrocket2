#pragma once

namespace QtRocket
{

/// The angle a launch lug is given for the angle @p angle of a RockSim file, or for the sum or the
/// difference of one and its pod's, in radians: the same place on its tube, within half a turn.
///
/// Not OpenRocket's (its bugs 260, 261 and 264): LaunchLug::setAngleOffset() clamps an angle to
/// [-pi, pi], as Java's does (LaunchLug.java:113), where a fin set reduces it to that range, so
/// that a lug at three quarters of a turn is put at half a turn. The RockSim import and export give
/// a lug what a fin set makes of the angle, MathUtil::reducePi(), but for an angle that is half a
/// turn within rounding (MathUtil::equals()): it is returned as it is, and the lug's clamp makes it
/// exactly pi or -pi, of its own sign.
[[nodiscard]] double rockSimLaunchLugAngle(double angle) noexcept;

}  // namespace QtRocket
