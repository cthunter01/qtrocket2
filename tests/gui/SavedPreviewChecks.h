#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

// The checks of the preview image every .ork archive QtRocket's GUI saves holds (plan 12.6 E6:
// DocumentFileOperations::previewImage(), BasicFrame.generatePreviewImage()): its entry
// "preview.png" right after "rocket.ork", a PNG image (its format found from its content)
// DesignViewImage::kPreviewWidth wide and kPreviewMinHeight to kPreviewMaxHeight high. The
// image holds text, so its size, its validity and its entry are what a test checks, never its
// pixels. OpenRocket's own saves in the goldens (the GUI reference's archives) hold no preview:
// withSavedPreviewEntry() gives what QtRocket's GUI save of the same design holds.

/// The archive file @p file (a design QtRocket saved, or any .ork archive), read; the error of
/// reading the file or of reading its bytes as an archive when it cannot be.
[[nodiscard]] Result<ZipArchive> savedArchiveOf(const std::filesystem::path& file);

/// The names of the entries of @p archive, in their order.
[[nodiscard]] std::vector<std::string> archiveEntryNames(const ZipArchive& archive);

/// The entries @p openRocketEntries of an archive OpenRocket saved without a preview (the GUI
/// reference's archiveEntries: its first is "rocket.ork") with the preview QtRocket's GUI save
/// holds: DocumentFileOperations::kPreviewEntryName inserted right after the first entry.
[[nodiscard]] std::vector<std::string> withSavedPreviewEntry(
    std::vector<std::string> openRocketEntries);

/// What is wrong with the preview of @p archive, an archive QtRocket's GUI saved: its second
/// entry is not "preview.png" (after "rocket.ork"), or that entry is no PNG image of
/// DesignViewImage::kPreviewWidth x kPreviewMinHeight..kPreviewMaxHeight; empty when nothing is.
[[nodiscard]] std::string savedPreviewDifference(const ZipArchive& archive);

/// savedPreviewDifference() of the bytes @p archiveBytes of an archive (a failure to read it as
/// one is the difference).
[[nodiscard]] std::string savedPreviewDifferenceOfBytes(std::span<const std::byte> archiveBytes);

/// savedPreviewDifference() of the archive file @p file (a failure to read it is the
/// difference).
[[nodiscard]] std::string savedPreviewDifferenceOfFile(const std::filesystem::path& file);

}  // namespace QtRocket::Gui::Test
