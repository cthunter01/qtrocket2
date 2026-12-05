#pragma once

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"

namespace QtRocket
{

class Coordinate;

/// OpenRocket's figure3d/utils/VectorUtils: a core Coordinate (doubles) as figure3d's float
/// vectors, each component narrowed with Java's (float) cast (round to nearest).
namespace VectorUtils
{

/// coordinateToVector3f: ((float) x, (float) y, (float) z).
[[nodiscard]] Vector3f coordinateToVector3f(const Coordinate& coordinate) noexcept;

/// coordinateToVector4f: ((float) x, (float) y, (float) z, (float) weight).
[[nodiscard]] Vector4f coordinateToVector4f(const Coordinate& coordinate) noexcept;

}  // namespace VectorUtils

}  // namespace QtRocket
