#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "QtRocket/document/Attachment.h"
#include "QtRocket/file/AttachmentFactory.h"

namespace QtRocket
{

class ZipFileAttachmentFactory;

/// The attachments of a RockSim design read from an archive (a zip whose first entry is the
/// .rkt): the archive's own (getAttachment() hands every name to its ZipFileAttachmentFactory),
/// and the answer to the question RockSimAppearanceBuilder asks of the image a texture names,
/// whether the archive gives it (hasImage()). QtRocket's own class, for OpenRocket bug 178:
/// RockSimLoader::load() puts one into the context of a load whose attachments are an archive's.
///
/// OpenRocket attaches the image of a texture only when it is a file of the current directory
/// (RockSimAppearanceBuilder.java:74: new File(value).exists()); the image of a design in an
/// archive is its entry, as the .ork loader's decal of an archive is, and the import takes it
/// only when the archive gives its contents, so that the design gets no image that a save cannot
/// write (as a missing file is passed over without a word).
///
/// The archive is read at the first hasImage(), once for the whole load, however many textures
/// name images: from its start, entry by entry, as ZipFileAttachment::getBytes() reads it. An
/// entry is an image when it is the first entry of its name (the one getBytes() finds), is no
/// directory (its name does not end with '/'), and its contents read and check within
/// ZipFileAttachment::kMaxAttachmentBytes; an entry whose header declares more is passed, and the
/// walk goes on behind it. The walk ends at the first entry that cannot be read (Java's
/// ZipInputStream: the stream is at no entry after a failure), which is no image, and so is any
/// entry behind it, though getBytes() of one of them could read past an entry that is only longer
/// than the limit without its header saying so. So every image hasImage() takes is one getBytes()
/// reads.
///
/// The factory is used during one load, on one thread, as the context it is in.
class RockSimAttachmentFactory final : public AttachmentFactory
{
public:
    /// The attachments of @p archive, which must outlive the factory.
    explicit RockSimAttachmentFactory(const ZipFileAttachmentFactory& archive) noexcept;

    /// The archive's attachment named @p name (ZipFileAttachmentFactory::getAttachment()).
    [[nodiscard]] std::shared_ptr<Attachment> getAttachment(std::string_view name) const override;

    /// False: an attachment is an entry of the archive, whatever its name.
    [[nodiscard]] bool readsFileSystem() const noexcept override { return false; }

    /// Whether the archive gives the contents of the image named @p name, its entry of that name
    /// (see the class comment).
    [[nodiscard]] bool hasImage(std::string_view name) const;

private:
    const ZipFileAttachmentFactory* m_archive;
    /// The names of the archive's images, read at the first hasImage().
    mutable std::optional<std::set<std::string, std::less<>>> m_images;
};

}  // namespace QtRocket
