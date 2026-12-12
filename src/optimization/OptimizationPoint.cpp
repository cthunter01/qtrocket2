#include "QtRocket/optimization/OptimizationPoint.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

OptimizationPoint::OptimizationPoint(std::initializer_list<double> coordinates)
  : OptimizationPoint(std::vector<double>(coordinates))
{
}

OptimizationPoint::OptimizationPoint(std::vector<double> coordinates)
  : m_coordinates(std::move(coordinates))
{
    if (m_coordinates.empty())
    {
        bug("Zero-dimensional point not allowed");
    }
}

OptimizationPoint OptimizationPoint::filled(std::size_t dim, double value)
{
    if (dim == 0)
    {
        bug("Invalid dimensionality 0");
    }
    return OptimizationPoint(std::vector<double>(dim, value));
}

double OptimizationPoint::get(std::size_t i) const
{
    QTROCKET_ASSERT(i < m_coordinates.size());
    return m_coordinates[i];
}

OptimizationPoint OptimizationPoint::set(std::size_t i, double value) const
{
    QTROCKET_ASSERT(i < m_coordinates.size());
    OptimizationPoint point(*this);
    point.m_coordinates[i] = value;
    return point;
}

OptimizationPoint OptimizationPoint::add(const OptimizationPoint& other) const
{
    QTROCKET_ASSERT(other.dim() == dim());
    OptimizationPoint point(*this);
    for (std::size_t i = 0; i < m_coordinates.size(); ++i)
    {
        point.m_coordinates[i] += other.m_coordinates[i];
    }
    return point;
}

OptimizationPoint OptimizationPoint::sub(const OptimizationPoint& other) const
{
    QTROCKET_ASSERT(other.dim() == dim());
    OptimizationPoint point(*this);
    for (std::size_t i = 0; i < m_coordinates.size(); ++i)
    {
        point.m_coordinates[i] -= other.m_coordinates[i];
    }
    return point;
}

OptimizationPoint OptimizationPoint::mul(double value) const
{
    OptimizationPoint point(*this);
    for (double& coordinate : point.m_coordinates)
    {
        coordinate *= value;
    }
    return point;
}

double OptimizationPoint::length2() const noexcept
{
    double sum = 0;
    for (const double coordinate : m_coordinates)
    {
        sum += coordinate * coordinate;
    }
    return sum;
}

double OptimizationPoint::length() const noexcept
{
    return MathUtil::safeSqrt(length2());
}

bool OptimizationPoint::equals(const OptimizationPoint& other) const noexcept
{
    if (this == &other)
    {
        return true;
    }
    if (m_coordinates.size() != other.m_coordinates.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < m_coordinates.size(); ++i)
    {
        if (!MathUtil::equals(m_coordinates[i], other.m_coordinates[i]))
        {
            return false;
        }
    }
    return true;
}

std::int32_t OptimizationPoint::hashCode() const noexcept
{
    // Java's int arithmetic wraps: compute modulo 2^32, then take the two's complement value.
    std::uint32_t n = 0;
    for (const double coordinate : m_coordinates)
    {
        n *= 37U;
        n += static_cast<std::uint32_t>(MathUtil::javaIntCast(coordinate * 1000));
    }
    return static_cast<std::int32_t>(n);
}

std::string OptimizationPoint::toString() const
{
    std::string text = "Point[";
    for (std::size_t i = 0; i < m_coordinates.size(); ++i)
    {
        if (i > 0)
        {
            text += ", ";
        }
        text += Strings::javaDoubleToString(m_coordinates[i]);
    }
    text += ']';
    return text;
}

}  // namespace QtRocket
