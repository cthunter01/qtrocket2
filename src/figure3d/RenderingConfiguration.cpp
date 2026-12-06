#include "QtRocket/figure3d/RenderingConfiguration.h"

namespace QtRocket
{

void RenderingConfiguration::notifyListeners() const
{
    m_changed.emit(*this);
}

}  // namespace QtRocket
