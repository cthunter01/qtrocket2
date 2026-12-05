#include "QtRocket/figure3d/VectorUtils.h"

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket::VectorUtils
{

Vector3f coordinateToVector3f(const Coordinate& coordinate) noexcept
{
    return {static_cast<float>(coordinate.x), static_cast<float>(coordinate.y),
            static_cast<float>(coordinate.z)};
}

Vector4f coordinateToVector4f(const Coordinate& coordinate) noexcept
{
    return {static_cast<float>(coordinate.x), static_cast<float>(coordinate.y),
            static_cast<float>(coordinate.z), static_cast<float>(coordinate.weight)};
}

}  // namespace QtRocket::VectorUtils
