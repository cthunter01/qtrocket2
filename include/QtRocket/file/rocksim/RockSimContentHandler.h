#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "QtRocket/file/rocksim/RocketDesignHandler.h"
#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class OpenRocketDocument;
class Rocket;

/// Reads the content of a <RockSimDocument> (OpenRocket's RockSimContentHandler, one of the four
/// classes of file/rocksim/importt/RockSimHandler.java, :84-156): <DesignInformation> is read by
/// this same handler, as the <RocketDesign> inside it is all that matters; <FileVersion> is kept
/// (getVersion()) and not used; <RocketDesign> is the design of the document's rocket
/// (RocketDesignHandler). Everything else, the <SimulationResultsList> among it, is ignored
/// without a word: a RockSim file imports no simulation.
///
/// Deviations from OpenRocket: a context without a document is a BugError when the handler is
/// made (Java: a NullPointerException); the handler owns the handler of the design it is
/// reading.
class RockSimContentHandler final : public AbstractElementHandler
{
public:
    /// The handler of the content of a file loaded with @p context, which must outlive it.
    /// @throws BugError when @p context has no document
    explicit RockSimContentHandler(const DocumentLoadingContext& context);

    /// The document the design is read into (Java: getDocument()).
    [[nodiscard]] OpenRocketDocument& getDocument() const;

    /// The handler of @p element (see the class comment), or null.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Keeps the text of <FileVersion>; nothing else, and no warning. Never fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// The text of the file's <FileVersion>, the last one read, or nothing when there was none
    /// (Java: getVersion(), null). The value is not used currently, but could be used in the
    /// future for backward/forward compatibility reasons.
    [[nodiscard]] const std::optional<std::string>& getVersion() const noexcept
    {
        return m_version;
    }

private:
    /// The DocumentLoadingContext
    const DocumentLoadingContext* m_context;
    /// The top-level component, from which all child components are added.
    Rocket* m_rocket;
    /// The rocksim file version.
    std::optional<std::string> m_version;
    /// The handler of the design being read.
    std::unique_ptr<RocketDesignHandler> m_designHandler;
};

}  // namespace QtRocket
