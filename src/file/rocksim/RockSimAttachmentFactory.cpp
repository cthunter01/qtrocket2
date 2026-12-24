#include "QtRocket/file/rocksim/RockSimAttachmentFactory.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/document/Attachment.h"
#include "QtRocket/file/ZipFileAttachment.h"
#include "QtRocket/file/ZipFileAttachmentFactory.h"
#include "QtRocket/file/ZipInputStream.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

using Names = std::set<std::string, std::less<>>;

/// The names of the images of the archive @p archive (see the class comment).
[[nodiscard]] Names imagesOf(const std::vector<std::byte>& archive)
{
    Names          images;
    Names          seen;
    ZipInputStream zip(archive);
    while (true)
    {
        Result<std::optional<ZipInputStream::Entry>> next = zip.nextEntry();
        const std::optional<ZipInputStream::Entry>   entry =
            next.has_value() ? std::move(*next) : std::nullopt;
        if (!entry.has_value())
        {
            // The end of the entries, or an entry that cannot be read.
            return images;
        }
        // getBytes() finds the first entry of a name; a directory is no image; an entry that
        // declares more than the limit fails getBytes() before it is read, and nextEntry()
        // reads past it.
        if (!seen.insert(entry->name).second || entry->directory ||
            std::cmp_greater(entry->size, ZipFileAttachment::kMaxAttachmentBytes))
        {
            continue;
        }
        if (!zip.readEntry(ZipFileAttachment::kMaxAttachmentBytes).has_value())
        {
            // The stream is at no entry after a failure.
            return images;
        }
        images.insert(entry->name);
    }
}

}  // namespace

RockSimAttachmentFactory::RockSimAttachmentFactory(const ZipFileAttachmentFactory& archive) noexcept
  : m_archive(&archive)
{
}

std::shared_ptr<Attachment> RockSimAttachmentFactory::getAttachment(std::string_view name) const
{
    return m_archive->getAttachment(name);
}

bool RockSimAttachmentFactory::hasImage(std::string_view name) const
{
    if (!m_images.has_value())
    {
        return m_images.emplace(imagesOf(*m_archive->getArchive())).contains(name);
    }
    return m_images->contains(name);
}

}  // namespace QtRocket
