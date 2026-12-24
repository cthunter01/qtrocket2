#include "QtRocket/file/rocksim/StageHandler.h"

#include <memory>
#include <string>
#include <string_view>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

StageHandler::StageHandler(const DocumentLoadingContext& context, RocketComponent& c)
  : m_context(&context), m_component(&c)
{
}

Result<ElementHandler*> StageHandler::openElement(std::string_view element,
                                                  const Attributes& /*attributes*/,
                                                  WarningSet& warnings)
{
    if (element == RockSimCommonConstants::kNoseCone ||
        element == RockSimCommonConstants::kBodyTube ||
        element == RockSimCommonConstants::kTransition)
    {
        // NoseConeHandler, BodyTubeHandler and TransitionHandler on the stage come in part R3 of
        // Milestone 8's first run; until then the element is an unknown one.
        warnings.add("Unknown element " + std::string(element) + ", ignoring.");
        return nullptr;
    }
    if (element == RockSimCommonConstants::kSubassembly)
    {
        m_childHandler = std::make_unique<SubAssemblyHandler>(*m_context, *m_component, kPartDepth);
        return m_childHandler.get();
    }
    return nullptr;
}

}  // namespace QtRocket
