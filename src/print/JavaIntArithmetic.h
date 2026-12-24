#pragma once

// Java's int arithmetic for the templates (internal to the print/ subsystem): the sizes, offsets
// and positions of OpenRocket's templates are Java ints, whose sums, differences and negations
// wrap around where C++'s would be undefined (an int cast of an infinite or huge length saturates
// to Integer.MAX_VALUE, and the template goes on computing with it: an equal-radii transition).
// The conversion of an out-of-range value to int is modular since C++20.

#include <cstdint>

namespace QtRocket::Detail
{

/// @p a + @p b as Java's int addition, wrapping around.
[[nodiscard]] constexpr int javaIntAdd(int a, int b) noexcept
{
    return static_cast<int>(static_cast<std::int64_t>(a) + static_cast<std::int64_t>(b));
}

/// @p a - @p b as Java's int subtraction, wrapping around.
[[nodiscard]] constexpr int javaIntSubtract(int a, int b) noexcept
{
    return static_cast<int>(static_cast<std::int64_t>(a) - static_cast<std::int64_t>(b));
}

/// -@p a as Java's int negation: Integer.MIN_VALUE stays Integer.MIN_VALUE.
[[nodiscard]] constexpr int javaIntNegate(int a) noexcept
{
    return static_cast<int>(-static_cast<std::int64_t>(a));
}

}  // namespace QtRocket::Detail
