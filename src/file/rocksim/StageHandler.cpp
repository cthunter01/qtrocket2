#include "QtRocket/file/rocksim/StageHandler.h"

#include <memory>
#include <string_view>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/NoseConeHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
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
    if (element == RockSimCommonConstants::kNoseCone)
    {
        m_childHandler =
            std::make_unique<NoseConeHandler>(*m_context, *m_component, warnings, kPartDepth);
        return m_childHandler.get();
    }
    if (element == RockSimCommonConstants::kBodyTube)
    {
        m_childHandler =
            std::make_unique<BodyTubeHandler>(*m_context, *m_component, warnings, kPartDepth);
        return m_childHandler.get();
    }
    if (element == RockSimCommonConstants::kTransition)
    {
        m_childHandler =
            std::make_unique<TransitionHandler>(*m_context, *m_component, warnings, kPartDepth);
        return m_childHandler.get();
    }
    if (element == RockSimCommonConstants::kSubassembly)
    {
        m_childHandler = std::make_unique<SubAssemblyHandler>(*m_context, *m_component, kPartDepth);
        return m_childHandler.get();
    }
    return nullptr;
}

}  // namespace QtRocket
