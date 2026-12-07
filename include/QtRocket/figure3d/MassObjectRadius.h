#pragma once

namespace QtRocket
{

class MassObject;

/// OpenRocket's RocketComponentUtils.getMassObjectArcHeight (core/util/RocketComponentUtils.java:
/// 31-33): the length of the rounded ends of a mass object's 3D shape, the smaller of its length
/// and its diameter times the float literal 0.35f (0.3499999940395355 as a double), in double.
///
/// MassObject's getLength() and getRadius() store what they compute (an automatic radius and the
/// length that keeps the volume): they are called in Java's order, getLength() first.
[[nodiscard]] double massObjectArcHeight(const MassObject& massObject);

/// OpenRocket's RocketComponentUtils.getMassObjectRadius (core/util/RocketComponentUtils.java:
/// 15-29): the radius of a mass object's 3D shape (a cylinder with rounded ends, which has no
/// physical meaning) at the distance @p z from its fore end, in double: 0 at both ends (z exactly
/// 0 or the length), along each end's arc of radius massObjectArcHeight() the radius less the arc
/// plus the arc's height (radius - arc + sqrt(arc^2 - (z - arc)^2) at the fore end, with
/// z - length + arc at the aft end), else the radius. MassObjectGenerator draws parachutes,
/// streamers, shock cords and mass components with it (plan 13.5: in figure3d, as OpenRocket's 3D
/// view and OBJ export are its only users).
///
/// The getters are called in Java's order: massObjectArcHeight() (getLength(), getRadius()), then
/// getRadius(), getLength() for the ends, and getLength() or getRadius() again where Java does.
[[nodiscard]] double massObjectRadius(const MassObject& massObject, double z);

}  // namespace QtRocket
