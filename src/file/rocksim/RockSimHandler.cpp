#include "QtRocket/file/rocksim/RockSimHandler.h"

#include <memory>
#include <string>
#include <string_view>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimContentHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

RockSimHandler::RockSimHandler(const DocumentLoadingContext& context) : m_context(&context) { }

OpenRocketDocument* RockSimHandler::getDocument() const noexcept
{
    return m_context->getOpenRocketDocument();
}

Result<ElementHandler*> RockSimHandler::openElement(std::string_view element,
                                                    const Attributes& /*attributes*/,
                                                    WarningSet& warnings)
{
    // Check for unknown elements
    if (element != RockSimCommonConstants::kRockSimDocument)
    {
        warnings.add(
            Warning::fromString("Unknown element " + std::string(element) + ", ignoring."));
        return nullptr;
    }

    // Check for first call
    if (m_handler != nullptr)
    {
        warnings.add(Warning::fromString("Multiple document elements found, ignoring later ones."));
        return nullptr;
    }

    m_handler = std::make_unique<RockSimContentHandler>(*m_context);
    return m_handler.get();
}

}  // namespace QtRocket
