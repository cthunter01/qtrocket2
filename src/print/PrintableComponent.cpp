#include "QtRocket/print/PrintableComponent.h"

#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/print/PrintItem.h"

namespace QtRocket
{

using Detail::javaIntSubtract;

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
