#include "QtRocket/print/FinSetPrintStrategy.h"

#include <memory>
#include <set>
#include <vector>

#include "QtRocket/print/AbstractPrintStrategy.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::FinSetPrintStrategy
{

namespace
{

/// goDeep(theRc): recurses through the components @p components.
void goDeepInto(const std::vector<const RocketComponent*>& components,
                std::vector<const FinSet*>&                finSets)
{
    for (const RocketComponent* const rocketComponent : components)
    {
        QTROCKET_ASSERT(rocketComponent != nullptr);
        if (const auto* const finSet = dynamic_cast<const FinSet*>(rocketComponent))
        {
            finSets.push_back(finSet);
        }
        else if (rocketComponent->getChildCount() > 0)
        {
            goDeepInto(rocketComponent->getChildren(), finSets);
        }
    }
}

}  // namespace

std::vector<const FinSet*> goDeep(const RocketComponent& root)
{
    std::vector<const FinSet*> finSets;
    goDeepInto(root.getChildren(), finSets);
    return finSets;
}

std::unique_ptr<PrintableFinSet> render(const FinSet& finSet, const std::set<int>& stages,
                                        const PrintSettings& settings)
{
    if (!AbstractPrintStrategy::shouldPrintStage(stages, finSet.getStageNumber()))
    {
        return nullptr;
    }
    return std::make_unique<PrintableFinSet>(finSet, settings.getTemplateFillColor(),
                                             settings.getTemplateBorderColor());
}

}  // namespace QtRocket::FinSetPrintStrategy
