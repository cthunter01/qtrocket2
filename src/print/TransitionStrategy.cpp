#include "QtRocket/print/TransitionStrategy.h"

#include <memory>
#include <vector>

#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintableNoseCone.h"
#include "QtRocket/print/PrintableTransition.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::TransitionStrategy
{

namespace
{

/// goDeep(theRc): recurses through the components @p components.
void goDeepInto(const std::vector<const RocketComponent*>& components, bool noseCones,
                std::vector<const Transition*>& transitions)
{
    for (const RocketComponent* const rocketComponent : components)
    {
        QTROCKET_ASSERT(rocketComponent != nullptr);
        if (const auto* const noseCone = dynamic_cast<const NoseCone*>(rocketComponent))
        {
            if (noseCones)
            {
                transitions.push_back(noseCone);
            }
        }
        else if (const auto* const transition = dynamic_cast<const Transition*>(rocketComponent);
                 transition != nullptr && !noseCones)
        {
            transitions.push_back(transition);
        }
        else if (rocketComponent->getChildCount() > 0)
        {
            goDeepInto(rocketComponent->getChildren(), noseCones, transitions);
        }
    }
}

}  // namespace

std::vector<const Transition*> goDeep(const RocketComponent& root, bool noseCones)
{
    std::vector<const Transition*> transitions;
    goDeepInto(root.getChildren(), noseCones, transitions);
    return transitions;
}

std::unique_ptr<AbstractPrintable> render(const Transition& transition)
{
    if (const auto* const noseCone = dynamic_cast<const NoseCone*>(&transition))
    {
        return std::make_unique<PrintableNoseCone>(*noseCone);
    }
    return std::make_unique<PrintableTransition>(transition);
}

}  // namespace QtRocket::TransitionStrategy
