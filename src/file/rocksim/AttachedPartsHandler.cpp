#include "QtRocket/file/rocksim/AttachedPartsHandler.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/FinSetHandler.h"
#include "QtRocket/file/rocksim/InnerBodyTubeHandler.h"
#include "QtRocket/file/rocksim/LaunchLugHandler.h"
#include "QtRocket/file/rocksim/MassObjectHandler.h"
#include "QtRocket/file/rocksim/NoseConeHandler.h"
#include "QtRocket/file/rocksim/ParachuteHandler.h"
#include "QtRocket/file/rocksim/PodHandler.h"
#include "QtRocket/file/rocksim/RingHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/StreamerHandler.h"
#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
#include "QtRocket/file/rocksim/TubeFinSetHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// The elements of the parts, in the order Java asks for them.
constexpr std::array<std::string_view, 13> kPartElements{
    RockSimCommonConstants::kFinSet,      RockSimCommonConstants::kCustomFinSet,
    RockSimCommonConstants::kLaunchLug,   RockSimCommonConstants::kParachute,
    RockSimCommonConstants::kStreamer,    RockSimCommonConstants::kMassObject,
    RockSimCommonConstants::kRing,        RockSimCommonConstants::kBodyTube,
    RockSimCommonConstants::kTransition,  RockSimCommonConstants::kNoseCone,
    RockSimCommonConstants::kSubassembly, RockSimCommonConstants::kTubeFinSet,
    RockSimCommonConstants::kExternalPod,
};

}  // namespace

AttachedPartsHandler::AttachedPartsHandler(const DocumentLoadingContext& context,
                                           RocketComponent& c, int depth)
  : m_context(&context), m_component(&c), m_depth(depth)
{
}

Result<ElementHandler*> AttachedPartsHandler::openElement(std::string_view element,
                                                          const Attributes& /*attributes*/,
                                                          WarningSet& warnings)
{
    // Not OpenRocket's: a part stands one level deeper than the component (see the class
    // comment).
    const int depth = m_depth + 1;
    if (isPartElement(element) && isNestedTooDeeply(depth, element, warnings))
    {
        return nullptr;
    }

    if (element == RockSimCommonConstants::kFinSet)
    {
        return keepChildHandler(std::make_unique<FinSetHandler>(*m_context, *m_component));
    }
    if (element == RockSimCommonConstants::kCustomFinSet)
    {
        return keepChildHandler(std::make_unique<FinSetHandler>(*m_context, *m_component));
    }
    if (element == RockSimCommonConstants::kLaunchLug)
    {
        return keepChildHandler(
            std::make_unique<LaunchLugHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kParachute)
    {
        return keepChildHandler(
            std::make_unique<ParachuteHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kStreamer)
    {
        return keepChildHandler(
            std::make_unique<StreamerHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kMassObject)
    {
        return keepChildHandler(
            std::make_unique<MassObjectHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kRing)
    {
        return keepChildHandler(
            std::make_unique<RingHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kBodyTube)
    {
        // Pods can have BodyTubes as attached parts, but not inner tubes. All other components
        // can't have BodyTubes as attached parts.
        if (m_component->kind() == ComponentKind::POD_SET)
        {
            return keepChildHandler(
                std::make_unique<BodyTubeHandler>(*m_context, *m_component, warnings, depth));
        }
        return keepChildHandler(
            std::make_unique<InnerBodyTubeHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kTransition)
    {
        return keepChildHandler(
            std::make_unique<TransitionHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kNoseCone)
    {
        return keepChildHandler(
            std::make_unique<NoseConeHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kSubassembly)
    {
        return keepChildHandler(
            std::make_unique<SubAssemblyHandler>(*m_context, *m_component, depth));
    }
    if (element == RockSimCommonConstants::kTubeFinSet)
    {
        return keepChildHandler(
            std::make_unique<TubeFinSetHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kExternalPod)
    {
        return keepChildHandler(
            std::make_unique<PodHandler>(*m_context, *m_component, warnings, depth));
    }
    if (element == RockSimCommonConstants::kRingTail)
    {
        warnings.add("Ring tails are not currently supported. Ignoring.");
    }
    return nullptr;
}

bool AttachedPartsHandler::isNestedTooDeeply(int depth, std::string_view element,
                                             WarningSet& warnings)
{
    if (depth > ComponentHandler::kMaxDepth)
    {
        warnings.add(LoaderWarnings::rockSimElementNestedTooDeeply(element));
        return true;
    }
    return false;
}

bool AttachedPartsHandler::isPartElement(std::string_view element) noexcept
{
    return std::ranges::find(kPartElements, element) != kPartElements.end();
}

ElementHandler* AttachedPartsHandler::keepChildHandler(std::unique_ptr<ElementHandler> handler)
{
    m_childHandler = std::move(handler);
    return m_childHandler.get();
}

}  // namespace QtRocket
