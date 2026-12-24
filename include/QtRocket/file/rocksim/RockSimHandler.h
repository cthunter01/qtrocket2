#pragma once

#include <memory>
#include <string_view>

#include "QtRocket/file/rocksim/RockSimContentHandler.h"
#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class OpenRocketDocument;

/// The root handler of a RockSim design file, a .rkt (OpenRocket's
/// file/rocksim/importt/RockSimHandler, the first of the four classes of RockSimHandler.java,
/// :33-79): the document element must be <RockSimDocument>, whose content a
/// RockSimContentHandler reads into the document of the context. Any other document element is
/// ignored with "Unknown element <element>, ignoring.", which leaves the rocket as it was (the
/// loader's empty one, without a stage); a second <RockSimDocument>, which XML does not allow,
/// would be ignored with "Multiple document elements found, ignoring later ones.".
///
/// The import is a best effort: OpenRocket's comment calls it a SAX handler for RockSim version 9
/// design files, and its RockSimLoader says that version 8 may work for most components.
/// RockSim's flight simulations are not imported, nor are its motors or anything of a flight
/// configuration.
///
/// Deviation from OpenRocket: the handler owns the content handler.
class RockSimHandler final : public AbstractElementHandler
{
public:
    /// The handler of a file loaded with @p context, which must outlive it.
    explicit RockSimHandler(const DocumentLoadingContext& context);

    /// The document read from the file, or null when the context has none (Java:
    /// getDocument()).
    [[nodiscard]] OpenRocketDocument* getDocument() const noexcept;

    /// A RockSimContentHandler for the first <RockSimDocument>, or null (see the class
    /// comment).
    /// @throws BugError when the context has no document (RockSimContentHandler)
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

private:
    /// The main content handler.
    std::unique_ptr<RockSimContentHandler> m_handler;
    const DocumentLoadingContext*          m_context;
};

}  // namespace QtRocket
