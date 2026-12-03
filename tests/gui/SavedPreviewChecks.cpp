#include "SavedPreviewChecks.h"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#include <QByteArray>

#include "ImageReadback.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui::Test
{

Result<ZipArchive> savedArchiveOf(const std::filesystem::path& file)
{
    const Result<std::vector<std::byte>> bytes = readFile(file);
    if (!bytes.has_value())
    {
        return std::unexpected(bytes.error());
    }
    return ZipArchive::fromBytes(*bytes);
}

std::vector<std::string> archiveEntryNames(const ZipArchive& archive)
{
    std::vector<std::string> names;
    names.reserve(archive.entries().size());
    for (const ZipArchive::Entry& entry : archive.entries())
    {
        names.push_back(entry.name);
    }
    return names;
}

std::vector<std::string> withSavedPreviewEntry(std::vector<std::string> openRocketEntries)
{
    // GeneralRocketSaver's order: the document, then the preview.
    const auto after =
        openRocketEntries.empty() ? openRocketEntries.end() : std::next(openRocketEntries.begin());
    openRocketEntries.insert(after, std::string(DocumentFileOperations::kPreviewEntryName));
    return openRocketEntries;
}

std::string savedPreviewDifference(const ZipArchive& archive)
{
    const std::vector<ZipArchive::Entry>& entries = archive.entries();
    if (entries.size() < 2 || entries.front().name != "rocket.ork" ||
        entries.at(1).name != DocumentFileOperations::kPreviewEntryName)
    {
        std::string names;
        for (const std::string& name : archiveEntryNames(archive))
        {
            names += (names.empty() ? "" : ", ") + name;
        }
        return std::format("the archive's entries are [{}], not rocket.ork, then {}", names,
                           DocumentFileOperations::kPreviewEntryName);
    }
    const ImageReadback preview = readImageBytes(std::span(entries.at(1).data));
    if (!preview.valid)
    {
        return std::format("its {} is no image: {}", DocumentFileOperations::kPreviewEntryName,
                           QtStrings::toUtf8(preview.error));
    }
    if (preview.format != QByteArray("png"))
    {
        return std::format("its {} is a {} image, not a PNG",
                           DocumentFileOperations::kPreviewEntryName, preview.format.toStdString());
    }
    if (preview.size.width() != DesignViewImage::kPreviewWidth ||
        preview.size.height() < DesignViewImage::kPreviewMinHeight ||
        preview.size.height() > DesignViewImage::kPreviewMaxHeight)
    {
        return std::format("its {} is {} x {}, not {} x {}..{}",
                           DocumentFileOperations::kPreviewEntryName, preview.size.width(),
                           preview.size.height(), DesignViewImage::kPreviewWidth,
                           DesignViewImage::kPreviewMinHeight, DesignViewImage::kPreviewMaxHeight);
    }
    return {};
}

std::string savedPreviewDifferenceOfBytes(std::span<const std::byte> archiveBytes)
{
    const Result<ZipArchive> archive = ZipArchive::fromBytes(archiveBytes);
    if (!archive.has_value())
    {
        return "no archive: " + archive.error().toString();
    }
    return savedPreviewDifference(*archive);
}

std::string savedPreviewDifferenceOfFile(const std::filesystem::path& file)
{
    const Result<ZipArchive> archive = savedArchiveOf(file);
    if (!archive.has_value())
    {
        return "no archive: " + archive.error().toString();
    }
    return savedPreviewDifference(*archive);
}

}  // namespace QtRocket::Gui::Test
