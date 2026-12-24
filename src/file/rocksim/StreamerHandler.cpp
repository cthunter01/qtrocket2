#include "QtRocket/file/rocksim/StreamerHandler.h"

#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RecoveryDeviceHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

StreamerHandler::StreamerHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                 WarningSet& warnings, int depth)
  : RecoveryDeviceHandler(context, depth)
{
    std::unique_ptr<Streamer> streamer = newComponent<Streamer>();
    m_streamer                         = streamer.get();
    attachOrKeep(c, std::move(streamer), warnings);
}

Result<ElementHandler*> StreamerHandler::openElement(std::string_view /*element*/,
                                                     const Attributes& /*attributes*/,
                                                     WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> StreamerHandler::closeElement(std::string_view element, const Attributes& attributes,
                                           std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            RecoveryDeviceHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeStreamerElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool StreamerHandler::closeStreamerElement(std::string_view element, std::string_view content)
{
    using Constants    = RockSimCommonConstants;
    Streamer& streamer = *m_streamer;
    if (element == Constants::kWidth)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&streamer](double width) { streamer.setStripWidth(width); });
    }
    if (element == Constants::kLen)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&streamer](double length) { streamer.setStripLength(length); });
    }
    if (element == Constants::kDragCoefficient)
    {
        return readDouble(content, [&streamer](double cd) { streamer.setCD(cd); });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    return true;
}

Streamer& StreamerHandler::getComponent()
{
    return *m_streamer;
}

}  // namespace QtRocket
