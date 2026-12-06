#include "QtRocket/figure3d/MaterialSubject.h"

#include "QtRocket/rocket/RocketComponent.h"

namespace QtRocket
{

MaterialSubject MaterialSubject::ofComponent(const RocketComponent& component)
{
    return {.componentKind = component.kind(), .figureColor = component.getColor(), .motor = false};
}

MaterialSubject MaterialSubject::ofMotor(const RocketComponent& mount)
{
    return {.componentKind = mount.kind(), .figureColor = mount.getColor(), .motor = true};
}

}  // namespace QtRocket
