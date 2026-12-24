#include "QtRocket/file/rocksim/RockSimAttachmentFactory.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/Attachment.h"
#include "QtRocket/file/ZipFileAttachment.h"
#include "QtRocket/file/ZipFileAttachmentFactory.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "file/RawZip.h"

// RockSimAttachmentFactory: the attachments of a RockSim design in an archive, and the images
// the archive gives (OpenRocket bug 178). Every image it takes is one that
// ZipFileAttachment::getBytes() reads; the tests ask getBytes() too.

namespace
{

using QtRocket::Attachment;
using QtRocket::Result;
using QtRocket::RockSimAttachmentFactory;
using QtRocket::ZipFileAttachment;
using QtRocket::ZipFileAttachmentFactory;
using QtRocket::Test::LocalEntry;
using QtRocket::Test::stored;
using Bytes = std::vector<std::byte>;
using Names = std::vector<std::string>;

/// The names among @p names whose image @p factory takes, in order.
[[nodiscard]] Names imagesAmong(const RockSimAttachmentFactory& factory, const Names& names)
{
    Names images;
    for (const std::string& name : names)
    {
        if (factory.hasImage(name))
        {
            images.push_back(name);
        }
    }
    return images;
}

/// The names among @p names whose attachment of @p factory getBytes() reads, in order.
[[nodiscard]] Names readableAmong(const RockSimAttachmentFactory& factory, const Names& names)
{
    Names readable;
    for (const std::string& name : names)
    {
        if (factory.getAttachment(name)->getBytes().has_value())
        {
            readable.push_back(name);
        }
    }
    return readable;
}

/// The code of the failure of getBytes() of the attachment @p name of @p factory (toString()),
/// or "read" when it reads.
[[nodiscard]] std::string readFailureOf(const RockSimAttachmentFactory& factory,
                                        const std::string&              name)
{
    const Result<Bytes> bytes = factory.getAttachment(name)->getBytes();
    return bytes.has_value() ? std::string("read") : std::string(toString(bytes.error().code));
}

/// The CRC-32 of @p count zero bytes (table-driven: RawZip's bitwise CRC is slow for megabytes).
[[nodiscard]] std::uint32_t crcOfZeros(std::size_t count)
{
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i)
    {
        std::uint32_t crc = i;
        for (int bit = 0; bit < 8; ++bit)
        {
            crc = (crc & 1U) != 0 ? (crc >> 1U) ^ 0xEDB88320U : crc >> 1U;
        }
        table.at(i) = crc;
    }
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t i = 0; i < count; ++i)
    {
        crc = table.at(crc & 0xFFU) ^ (crc >> 8U);
    }
    return ~crc;
}

/// One byte more than an attachment may have.
constexpr std::size_t kTooLong = ZipFileAttachment::kMaxAttachmentBytes + 1;

/// A STORED entry named @p name of kTooLong zero bytes, whose header declares its size.
[[nodiscard]] LocalEntry declaredTooLong(std::string_view name)
{
    return {.name           = name,
            .data           = Bytes(kTooLong),
            .method         = QtRocket::Test::kStored,
            .flags          = 0,
            .crc            = crcOfZeros(kTooLong),
            .compressedSize = static_cast<std::uint32_t>(kTooLong),
            .size           = static_cast<std::uint32_t>(kTooLong),
            .extra          = {}};
}

/// A DEFLATED entry named @p name of kTooLong zero bytes, as a streaming writer makes one: its
/// sizes and CRC in a data descriptor behind its data, so that its header declares no size. The
/// deflate stream is made of stored blocks.
[[nodiscard]] LocalEntry undeclaredTooLong(std::string_view name)
{
    constexpr std::size_t kBlock = 0xFFFF;
    Bytes                 stream;
    for (std::size_t done = 0; done < kTooLong; done += kBlock)
    {
        const std::size_t length = std::min(kBlock, kTooLong - done);
        // BFINAL on the last block, BTYPE 00 (stored), then LEN and NLEN.
        stream.push_back(done + length == kTooLong ? std::byte{1} : std::byte{0});
        QtRocket::Test::put16(stream, static_cast<std::uint32_t>(length));
        QtRocket::Test::put16(stream, static_cast<std::uint32_t>(~length & 0xFFFFU));
        stream.resize(stream.size() + length);
    }
    const auto compressedSize = static_cast<std::uint32_t>(stream.size());
    LocalEntry entry{.name           = name,
                     .data           = std::move(stream),
                     .method         = QtRocket::Test::kDeflated,
                     .flags          = 0x0008,
                     .crc            = 0,
                     .compressedSize = 0,
                     .size           = 0,
                     .extra          = {}};
    QtRocket::Test::put32(entry.data, 0x08074b50);
    QtRocket::Test::put32(entry.data, crcOfZeros(kTooLong));
    QtRocket::Test::put32(entry.data, compressedSize);
    QtRocket::Test::put32(entry.data, static_cast<std::uint32_t>(kTooLong));
    return entry;
}

/// A STORED entry named @p name of the bytes "bad" whose CRC is wrong.
[[nodiscard]] LocalEntry corrupt(std::string_view name)
{
    LocalEntry entry = stored(name, "bad");
    entry.crc ^= 1U;
    return entry;
}

TEST(RockSimAttachmentFactory, TheAttachmentsAreTheArchives)
{
    const ZipFileAttachmentFactory archive(QtRocket::Test::archive(
        {stored("design.rkt", "<RockSimDocument/>"), stored("a.png", "a")}));
    const RockSimAttachmentFactory factory(archive);
    EXPECT_FALSE(factory.readsFileSystem());
    const std::shared_ptr<Attachment> attachment = factory.getAttachment("a.png");
    ASSERT_NE(dynamic_cast<const ZipFileAttachment*>(attachment.get()), nullptr);
    EXPECT_EQ(attachment->getName(), "a.png");
    const Result<Bytes> bytes = attachment->getBytes();
    ASSERT_TRUE(bytes.has_value());
    EXPECT_EQ(QtRocket::bytesToString(*bytes), "a");
}

// An image is an entry of its exact name, whatever the name is (a path of Windows as RockSim
// writes them, the design itself): the case and a leading slash count.
TEST(RockSimAttachmentFactory, TheImagesAreTheEntriesTheArchiveGives)
{
    const ZipFileAttachmentFactory archive(QtRocket::Test::archive(
        {stored("design.rkt", "<RockSimDocument/>"), stored("logo.png", "png"),
         stored("decals/a.png", "a"), QtRocket::Test::deflatedHello(R"(C:\RockSim\wood.jpg)")}));
    const RockSimAttachmentFactory factory(archive);
    const Names                    names{"logo.png",   "decals/a.png", R"(C:\RockSim\wood.jpg)",
                                         "design.rkt", "missing.png",  "LOGO.png",
                                         "/logo.png",  "decals"};
    const Names expected{"logo.png", "decals/a.png", R"(C:\RockSim\wood.jpg)", "design.rkt"};
    EXPECT_EQ(imagesAmong(factory, names), expected);
    EXPECT_EQ(readableAmong(factory, names), expected);
}

// A directory's entry reads as no bytes, and is no image.
TEST(RockSimAttachmentFactory, ADirectoryIsNoImage)
{
    const ZipFileAttachmentFactory archive(
        QtRocket::Test::archive({stored("decals/", ""), stored("decals/a.png", "a")}));
    const RockSimAttachmentFactory factory(archive);
    EXPECT_EQ(imagesAmong(factory, {"decals/", "decals/a.png"}), Names{"decals/a.png"});
    EXPECT_EQ(readFailureOf(factory, "decals/"), "read");
}

// The walk ends at an entry that cannot be read: it is no image, and nor is an entry behind it,
// which getBytes() cannot read either (it reads past the broken one). An entry of a name that
// came before is the first one, which getBytes() finds.
TEST(RockSimAttachmentFactory, AnEntryThatCannotBeReadEndsTheImages)
{
    const ZipFileAttachmentFactory archive(QtRocket::Test::archive(
        {stored("a.png", "a"), corrupt("a.png"), corrupt("bad.png"), stored("c.png", "c")}));
    const RockSimAttachmentFactory factory(archive);
    const Names                    names{"a.png", "bad.png", "c.png"};
    EXPECT_EQ(imagesAmong(factory, names), Names{"a.png"});
    EXPECT_EQ(readableAmong(factory, names), Names{"a.png"});
    EXPECT_EQ(readFailureOf(factory, "c.png"), "PARSE");
}

// An entry whose header declares more than an attachment may have is no image (getBytes() fails
// before it reads it), and the walk goes on behind it, as getBytes() of a later entry does. A later
// entry of its name is no image either: getBytes() finds the first.
TEST(RockSimAttachmentFactory, AnEntryDeclaredTooLongIsNoImage)
{
    const ZipFileAttachmentFactory archive(QtRocket::Test::archive(
        {declaredTooLong("big.png"), stored("after.png", "after"), stored("big.png", "small")}));
    const RockSimAttachmentFactory factory(archive);
    const Names                    names{"big.png", "after.png"};
    EXPECT_EQ(imagesAmong(factory, names), Names{"after.png"});
    EXPECT_EQ(readableAmong(factory, names), Names{"after.png"});
    EXPECT_EQ(readFailureOf(factory, "big.png"), "IO");
}

// An entry that turns out longer than an attachment may have, without its header saying so,
// ends the walk: the stream is at no entry after the failure. An entry behind it is no image,
// though getBytes() reads it (it reads past the long one without holding it): the one place where
// the images are fewer than getBytes() reads.
TEST(RockSimAttachmentFactory, AnEntryFoundTooLongEndsTheImages)
{
    const ZipFileAttachmentFactory archive(
        QtRocket::Test::archive({undeclaredTooLong("big.png"), stored("after.png", "after")}));
    const RockSimAttachmentFactory factory(archive);
    const Names                    names{"big.png", "after.png"};
    EXPECT_EQ(imagesAmong(factory, names), Names{});
    EXPECT_EQ(readableAmong(factory, names), Names{"after.png"});
    EXPECT_EQ(readFailureOf(factory, "big.png"), "IO");
}

}  // namespace
