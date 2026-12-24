#include "QtRocket/file/rocksim/RockSimContentHandler.h"

#include <memory>
#include <string>
#include <string_view>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RocketDesignHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// The rocket of the document of @p context.
[[nodiscard]] Rocket& rocketOf(const DocumentLoadingContext& context)
{
    if (context.getOpenRocketDocument() == nullptr)
    {
        bug("The loading context of a RockSim content handler has no document");
    }
    return context.getOpenRocketDocument()->getRocket();
}

}  // namespace

RockSimContentHandler::RockSimContentHandler(const DocumentLoadingContext& context)
  : m_context(&context), m_rocket(&rocketOf(context))
{
}

OpenRocketDocument& RockSimContentHandler::getDocument() const
{
    return *m_context->getOpenRocketDocument();
}

Result<ElementHandler*> RockSimContentHandler::openElement(std::string_view element,
                                                           const Attributes& /*attributes*/,
                                                           WarningSet& /*warnings*/)
{
    if (element == RockSimCommonConstants::kDesignInformation)
    {
        // The next sub-element is "RocketDesign", which is really the only thing that matters.
        // Rather than create another handler just for that element, handle it here.
        return this;
    }
    if (element == RockSimCommonConstants::kFileVersion)
    {
        return &PlainTextHandler::instance();
    }
    if (element == RockSimCommonConstants::kRocketDesign)
    {
        m_designHandler = std::make_unique<RocketDesignHandler>(*m_context, *m_rocket);
        return m_designHandler.get();
    }
    return nullptr;
}

Result<void> RockSimContentHandler::closeElement(std::string_view element,
                                                 const Attributes& /*attributes*/,
                                                 std::string_view content, WarningSet& /*warnings*/)
{
    // SAX handler for Rocksim file version number. The value is not used currently, but could be
    // used in the future for backward/forward compatibility reasons (different lower level
    // handlers could be called via a strategy pattern).
    if (element == RockSimCommonConstants::kFileVersion)
    {
        m_version = std::string(content);
    }
    return {};
}

}  // namespace QtRocket
