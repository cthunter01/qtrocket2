#include "QtRocket/file/rocksim/SubAssemblyHandler.h"

#include <memory>
#include <string_view>

#include "QtRocket/file/rocksim/AttachedPartsHandler.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/NoseConeHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

SubAssemblyHandler::SubAssemblyHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                       int depth)
  : AttachedPartsHandler(context, c, depth)
{
}

Result<ElementHandler*> SubAssemblyHandler::openElement(std::string_view  element,
                                                        const Attributes& attributes,
                                                        WarningSet&       warnings)
{
    // We're already part of a subassembly, and then there are attached parts! Can't use an
    // attached parts handler in this situation because the AttachedPartsHandler assumes that all
    // body tubes are inner body tubes (Rocksim makes no distinction). OR does not allow things
    // like fins to be attached to inner body tubes - which is often what these Rocksim
    // subassemblies contain. So just return this instance which treats body tubes as external
    // body tubes.
    if (element == RockSimCommonConstants::kAttachedParts)
    {
        return this;
    }
    // The key override of this class - treat body tubes, transitions, and nose cones as external
    // components.
    // note: this will only work if the parent component is a stage.
    if (element == RockSimCommonConstants::kBodyTube ||
        element == RockSimCommonConstants::kTransition ||
        element == RockSimCommonConstants::kNoseCone)
    {
        // Not OpenRocket's: the depth (see AttachedPartsHandler).
        const int depth = getDepth() + 1;
        if (isNestedTooDeeply(depth, element, warnings))
        {
            return nullptr;
        }
        return externalPartHandler(element, depth, warnings);
    }
    return AttachedPartsHandler::openElement(element, attributes, warnings);
}

ElementHandler* SubAssemblyHandler::externalPartHandler(std::string_view element, int depth,
                                                        WarningSet& warnings)
{
    if (element == RockSimCommonConstants::kBodyTube)
    {
        return keepChildHandler(
            std::make_unique<BodyTubeHandler>(getContext(), getComponent(), warnings, depth));
    }
    if (element == RockSimCommonConstants::kTransition)
    {
        return keepChildHandler(
            std::make_unique<TransitionHandler>(getContext(), getComponent(), warnings, depth));
    }
    return keepChildHandler(
        std::make_unique<NoseConeHandler>(getContext(), getComponent(), warnings, depth));
}

}  // namespace QtRocket
