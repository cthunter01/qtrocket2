#include "QtRocket/file/rocksim/RockSimLoader.h"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <utility>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/ZipFileAttachmentFactory.h"
#include "QtRocket/file/rocksim/RockSimAttachmentFactory.h"
#include "QtRocket/file/rocksim/RockSimHandler.h"
#include "QtRocket/file/simplesax/SimpleSax.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// The failure of the load for the failure @p error of reading the document.
[[nodiscard]] std::unexpected<Error> readFailure(Error error)
{
    switch (error.code)
    {
        case ErrorCode::PARSE:
            // Java: the SAXException.
            return fail(ErrorCode::PARSE, "Malformed XML in input.");
        case ErrorCode::IO:
            // Java: the IOException of an encoding the parser does not know
            // (AbstractRocketLoader.load()).
            return fail(ErrorCode::IO, "I/O error: " + error.message);
        default:
            // A handler's failure (Java: the IllegalArgumentException, which leaves the loader),
            // and the document type declaration that XmlScanner does not read.
            return std::unexpected(std::move(error));
    }
}

}  // namespace

Result<void> RockSimLoader::load(const DocumentLoadingContext& context,
                                 std::span<const std::byte> source, WarningSet& warnings)
{
    OpenRocketDocument* const document = context.getOpenRocketDocument();
    if (document == nullptr)
    {
        bug("The loading context of the RockSim loader has no document");
    }

    // OpenRocket bug 178: the images the textures of a design in an archive name are the entries
    // the archive gives, which the archive is read once for (RockSimAttachmentFactory).
    DocumentLoadingContext                  loadContext = context;
    std::optional<RockSimAttachmentFactory> archiveImages;
    if (const auto* const archive =
            dynamic_cast<const ZipFileAttachmentFactory*>(context.getAttachmentFactory()))
    {
        loadContext.setAttachmentFactory(&archiveImages.emplace(*archive));
    }

    RockSimHandler handler(loadContext);
    if (Result<void> read = SimpleSax::readXml(source, handler, warnings); !read)
    {
        return readFailure(std::move(read.error()));
    }

    document->setFile(std::nullopt);
    document->clearUndo();
    document->getDefaultStorageOptions().setFileType(StorageOptions::FileType::ROCKSIM);
    return {};
}

}  // namespace QtRocket
