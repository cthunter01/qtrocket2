#pragma once

#include <array>

#include "QtRocket/rocket/TransitionShape.h"

namespace QtRocket
{

/// The profile of a RockSim nose cone or transition, the element <ShapeCode> of either
/// (OpenRocket's file/rocksim/RockSimNoseConeCode). The RockSim code of each constant is in its
/// comment; Java keeps it in a private field that only fromCode() and toCode() read, as
/// rockSimNoseConeCodeFromCode() and rockSimNoseConeCodeToCode() do here.
///
/// RockSim's parabolic and elliptical profiles both become an ellipsoid ("RockSim' PARABOLIC most
/// closely resembles an ELLIPSOID in OpenRocket"), and an unknown code is PARABOLIC, so an
/// ellipsoid too. The export writes an ellipsoid as RockSim's elliptical profile, 3.
///
/// Not ported: Java's fromShapeName() and fromShapeNameOrCode(), with the alternate names
/// ("conic", "cone") they read, which nothing in OpenRocket calls (its RockSim component file
/// loaders, which plan section 15 leaves out of QtRocket, read a shape's name in a
/// ShapeColumnParser of their own).
enum class RockSimNoseConeCode
{
    CONICAL,           ///< code 0: TransitionShape::CONICAL
    OGIVE,             ///< code 1: TransitionShape::OGIVE
    PARABOLIC,         ///< code 2: TransitionShape::ELLIPSOID
    ELLIPTICAL,        ///< code 3: TransitionShape::ELLIPSOID
    POWER_SERIES,      ///< code 4: TransitionShape::POWER
    PARABOLIC_SERIES,  ///< code 5: TransitionShape::PARABOLIC
    HAACK,             ///< code 6: TransitionShape::HAACK
};

/// Every nose cone code, in declaration order (RockSimNoseConeCode.values()).
inline constexpr std::array<RockSimNoseConeCode, 7> kAllRockSimNoseConeCodes{
    RockSimNoseConeCode::CONICAL,      RockSimNoseConeCode::OGIVE,
    RockSimNoseConeCode::PARABOLIC,    RockSimNoseConeCode::ELLIPTICAL,
    RockSimNoseConeCode::POWER_SERIES, RockSimNoseConeCode::PARABOLIC_SERIES,
    RockSimNoseConeCode::HAACK};

/// QtRocket's shape of the RockSim profile @p code (asOpenRocket()).
[[nodiscard]] TransitionShape asOpenRocket(RockSimNoseConeCode code) noexcept;

/// The nose cone code of the RockSim code @p code (RockSimNoseConeCode.fromCode()): 0 to 6 as
/// the constants' comments give them, and PARABOLIC (TransitionShape::ELLIPSOID) for any other
/// code.
[[nodiscard]] RockSimNoseConeCode rockSimNoseConeCodeFromCode(int code) noexcept;

/// The RockSim code of the shape @p shape (RockSimNoseConeCode.toCode()): the code of the first
/// constant of that shape, but 3 (ELLIPTICAL) where that is PARABOLIC's 2. So CONICAL 0, OGIVE 1,
/// ELLIPSOID 3, POWER 4, PARABOLIC 5, HAACK 6.
[[nodiscard]] int rockSimNoseConeCodeToCode(TransitionShape shape) noexcept;

}  // namespace QtRocket
