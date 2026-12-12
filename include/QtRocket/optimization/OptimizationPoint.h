#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace QtRocket
{

/// An immutable point of the optimizers' n-dimensional space (OpenRocket's
/// optimization/general/Point, renamed: a "Point" in namespace QtRocket would be too generic). The
/// optimizers work in the unit cube [0, 1]^n: each coordinate is one modifier's value scaled to
/// its range (SimulationModifier's scaled value); a point outside the cube is never evaluated
/// (OptimizationCache).
///
/// Equality and hashing are Java's, which the cache needs exactly:
/// - equals(): the same dimension and MathUtil::equals() per coordinate (a relative tolerance of
///   MathUtil::kEpsilon, 1e-8; a value within kEpsilon / 2 of zero is compared to zero
///   absolutely). Like Java's it is neither symmetric nor transitive in every case, and it is no
///   operator==: tests compare coordinates() exactly. A point equals itself even with a NaN
///   coordinate (Java's `this == obj` comes first).
/// - hashCode(): n = n * 37 + (int) (d * 1000) over the coordinates from n = 0, in Java's 32-bit
///   int arithmetic (it wraps; MathUtil::javaIntCast() saturates the cast and gives 0 for NaN).
/// The two are not consistent with each other (a tolerant equals, a bucketed hash): (0.1) equals
/// (0.1 - 1e-12) but their hashes are 100 and 99, so a lookup of Java's HashMap, which needs the
/// same hash AND equals(), misses. OptimizationCache does the same.
///
/// Deviations from OpenRocket:
/// - Java's constructors Point(int dim) and Point(int dim, double value) are filled(dim, value)
///   (a point of zeros is filled(dim, 0.0)), so that a braced list always gives coordinates.
/// - add() and sub() require the other point to have the same dimension (BugError); Java's loop
///   over this point's coordinates ignores the extra ones of a longer point and throws an
///   ArrayIndexOutOfBoundsException for a shorter one.
/// - length() and length2() are computed at each call (Java caches them; the values are the same).
/// - asArray() is coordinates(), a reference instead of a copy.
class OptimizationPoint
{
public:
    /// A point with these coordinates (Java's Point(double...)).
    /// @throws BugError when there is none (Java: IllegalArgumentException "Zero-dimensional point
    ///         not allowed")
    OptimizationPoint(std::initializer_list<double> coordinates);

    /// A point with these coordinates.
    /// @throws BugError when there is none
    explicit OptimizationPoint(std::vector<double> coordinates);

    /// A point of @p dim coordinates, each @p value (Java's Point(int dim, double value)).
    /// @throws BugError when @p dim is 0 (Java: IllegalArgumentException "Invalid dimensionality")
    [[nodiscard]] static OptimizationPoint filled(std::size_t dim, double value);

    /// The number of coordinates (at least 1).
    [[nodiscard]] std::size_t dim() const noexcept { return m_coordinates.size(); }

    /// The coordinate @p i.
    /// @throws BugError when @p i is not below dim()
    [[nodiscard]] double get(std::size_t i) const;

    /// The coordinates, in order (Java's asArray()).
    [[nodiscard]] const std::vector<double>& coordinates() const noexcept { return m_coordinates; }

    /// A copy with the coordinate @p i replaced by @p value.
    /// @throws BugError when @p i is not below dim()
    [[nodiscard]] OptimizationPoint set(std::size_t i, double value) const;

    /// The coordinate-wise sum of this point and @p other.
    /// @throws BugError when the dimensions differ
    [[nodiscard]] OptimizationPoint add(const OptimizationPoint& other) const;

    /// The coordinate-wise difference of this point less @p other.
    /// @throws BugError when the dimensions differ
    [[nodiscard]] OptimizationPoint sub(const OptimizationPoint& other) const;

    /// This point with every coordinate multiplied by @p value.
    [[nodiscard]] OptimizationPoint mul(double value) const;

    /// The squared length: 0 plus the square of each coordinate, in order.
    [[nodiscard]] double length2() const noexcept;

    /// The length: MathUtil::safeSqrt(length2()).
    [[nodiscard]] double length() const noexcept;

    /// Java's equals() (see the class comment): @p other has the same dimension and each of this
    /// point's coordinates equals @p other's within MathUtil::kEpsilon, the tolerance relative to
    /// @p other's coordinate; or @p other is this very object.
    [[nodiscard]] bool equals(const OptimizationPoint& other) const noexcept;

    /// Java's hashCode() (see the class comment).
    [[nodiscard]] std::int32_t hashCode() const noexcept;

    /// Java's toString(): "Point[" and the coordinates as Java's Double.toString() writes them
    /// (Strings::javaDoubleToString()), separated by ", ", then "]".
    [[nodiscard]] std::string toString() const;

private:
    std::vector<double> m_coordinates;
};

}  // namespace QtRocket
