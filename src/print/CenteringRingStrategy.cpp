#include "QtRocket/print/CenteringRingStrategy.h"

#include <memory>
#include <vector>

#include "QtRocket/print/PrintableCenteringRing.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::CenteringRingStrategy
{

namespace
{

/// goDeep(theRc): recurses through the components @p components.
void goDeepInto(const std::vector<const RocketComponent*>& components,
                std::vector<const CenteringRing*>&         rings)
{
    for (const RocketComponent* const rocketComponent : components)
    {
        QTROCKET_ASSERT(rocketComponent != nullptr);
        if (const auto* const ring = dynamic_cast<const CenteringRing*>(rocketComponent))
        {
            rings.push_back(ring);
        }
        else if (rocketComponent->getChildCount() > 0)
        {
            goDeepInto(rocketComponent->getChildren(), rings);
        }
    }
}

}  // namespace

std::vector<const CenteringRing*> goDeep(const RocketComponent& root)
{
    std::vector<const CenteringRing*> rings;
    goDeepInto(root.getChildren(), rings);
    return rings;
}

std::unique_ptr<PrintableCenteringRing> render(const CenteringRing& ring)
{
    const std::vector<const InnerTube*> mounts = findMotorMount(ring);
    return PrintableCenteringRing::create(ring, mounts);
}

std::vector<const InnerTube*> findMotorMount(const CenteringRing& ring)
{
    std::vector<const InnerTube*> mounts;
    const RocketComponent* const  parent = ring.getParent();
    if (parent == nullptr)
    {
        return mounts;
    }
    for (const RocketComponent* const sibling : parent->getChildren())
    {
        const auto* const tube =
            sibling != &ring ? dynamic_cast<const InnerTube*>(sibling) : nullptr;
        if (tube != nullptr && overlaps(ring, *tube))
        {
            mounts.push_back(tube);
        }
    }
    return mounts;
}

bool overlaps(const CenteringRing& one, const InnerTube& two)
{
    const double crTopPosition    = one.getAxialOffset(AxialMethod::ABSOLUTE);
    const double mmTopPosition    = two.getAxialOffset(AxialMethod::ABSOLUTE);
    const double crBottomPosition = one.getLength() + crTopPosition;
    const double mmBottomPosition = two.getLength() + mmTopPosition;

    // OpenRocket bug 198: Java returns true only when the ring's top or its bottom lies within
    // [mmTop, mmBottom] (CenteringRingStrategy.java:95-100), which misses a ring that encloses the
    // tube; the intervals intersect.
    return crTopPosition <= mmBottomPosition && crBottomPosition >= mmTopPosition;
}

}  // namespace QtRocket::CenteringRingStrategy
