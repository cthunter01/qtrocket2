#include "QtRocket/figure3d/MassObjectRadius.h"

#include <cmath>

#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

double massObjectArcHeight(const MassObject& massObject)
{
    // Math.min(o.getLength(), 2 * o.getRadius()) * 0.35f: Java evaluates the length first (the
    // getters store what they compute), and the float literal is widened to double.
    const double length    = massObject.getLength();
    const double twoRadius = 2.0 * massObject.getRadius();
    return MathUtil::javaMin(length, twoRadius) * static_cast<double>(0.35F);
}

double massObjectRadius(const MassObject& massObject, double z)
{
    const double arc = massObjectArcHeight(massObject);
    const double r   = massObject.getRadius();
    if (z == 0.0 || z == massObject.getLength())
    {
        return 0.0;
    }
    if (z < arc)
    {
        const double zz = z - arc;
        return (r - arc) + std::sqrt((arc * arc) - (zz * zz));
    }
    if (z > massObject.getLength() - arc)
    {
        const double zz = (z - massObject.getLength()) + arc;
        return (r - arc) + std::sqrt((arc * arc) - (zz * zz));
    }
    return massObject.getRadius();
}

}  // namespace QtRocket
