#include "QtRocket/print/PrintableComponent.h"

#include <cstdint>
#include <vector>

#include "QtRocket/print/PrintItem.h"

namespace QtRocket
{

namespace
{

/// @p a - @p b in Java's int arithmetic, which wraps around (the conversion of an out-of-range
/// value to int is modular since C++20).
[[nodiscard]] int javaIntSubtract(int a, int b) noexcept
{
    return static_cast<int>(static_cast<std::int64_t>(a) - static_cast<std::int64_t>(b));
}

}  // namespace

int PrintableComponent::compareTo(const PrintableComponent& other) const noexcept
{
    const int widthDiff = javaIntSubtract(other.getWidth(), getWidth());
    if (widthDiff > 0)
    {
        return 1;
    }
    if (widthDiff < 0)
    {
        return -1;
    }
    return javaIntSubtract(other.getHeight(), getHeight());
}

std::vector<PrintItem> PrintableComponent::print() const
{
    // JComponent.paint(): "if ((getWidth() <= 0) || (getHeight() <= 0)) return;"
    if (m_width <= 0 || m_height <= 0)
    {
        return {};
    }
    return paintComponent();
}

}  // namespace QtRocket
