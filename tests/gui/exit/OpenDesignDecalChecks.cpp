#include "exit/OpenDesignDecalChecks.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QAction>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>

#include "ImageReadback.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "ScriptedUserPrompts.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesignsDecalPins.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The pins of the example @p design's decal images, in their order.
[[nodiscard]] std::vector<const DecalImagePin*> imagePinsOf(std::string_view design)
{
    std::vector<const DecalImagePin*> pins;
    for (const DecalImagePin& pin : kOpenDesignsDecalImages)
    {
        if (pin.design == design)
        {
            pins.push_back(&pin);
        }
    }
    return pins;
}

/// How an image reads: "<format> <width>x<height>", or why it does not.
[[nodiscard]] std::string imageText(const ImageReadback& image)
{
    return image.valid ? std::format("{} {}x{}", image.format.toStdString(), image.size.width(),
                                     image.size.height())
                       : std::format("no image ({})", QtStrings::toUtf8(image.error));
}

/// The line of a decal image or file: its bytes' count and SHA-256, and the image they hold.
[[nodiscard]] std::string bytesText(std::span<const std::byte> bytes)
{
    return std::format("{} bytes | {} | {}", bytes.size(), sha256Hex(bytes),
                       imageText(readImageBytes(bytes)));
}

[[nodiscard]] std::string pinnedBytesText(const DecalImagePin& pin)
{
    return std::format("{} bytes | {} | {} {}x{}", pin.bytes, pin.sha256, pin.format, pin.width,
                       pin.height);
}

/// The design's archive @p file, read; an error when it cannot be.
[[nodiscard]] Result<ZipArchive> archiveOf(const std::filesystem::path& file)
{
    const Result<std::vector<std::byte>> bytes = readFile(file);
    if (!bytes.has_value())
    {
        return std::unexpected(bytes.error());
    }
    return ZipArchive::fromBytes(*bytes);
}

/// The questions of an export of every decal of @p document from the window's script in @p prompts:
/// every decal ticked (by name), then the file proposed for one decal or the directory proposed
/// for several, both in @p directory.
void answerEveryQuestion(const OpenRocketDocument& document, ScriptedUserPrompts& prompts,
                         const std::filesystem::path& directory)
{
    const std::vector<std::shared_ptr<DecalImage>> decals = document.getDecalList();
    QStringList                                    names;
    for (const std::shared_ptr<DecalImage>& decal : decals)
    {
        names.append(QtStrings::fromUtf8(decal->getName()));
    }
    prompts.answerExportDecals(names);
    if (decals.size() == 1)
    {
        prompts.answerSaveFile(UserPrompts::SaveFileAnswer{
            .file      = directory /
                         QtStrings::toPath(ExportDecalSelectionDialog::fileNameOf(*decals.front())),
            .directory = directory,
            .saveSimulationData = std::nullopt});
        return;
    }
    prompts.answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {directory}, .directory = directory});
}

/// How many questions of each kind of an export @p prompts recorded (the window's opening asked
/// for its file already).
struct ExportQuestionCounts
{
    std::size_t decals{};
    std::size_t saves{};
    std::size_t opens{};
};

[[nodiscard]] ExportQuestionCounts exportQuestionCounts(const ScriptedUserPrompts& prompts)
{
    return {.decals = prompts.exportDecalsQuestions().size(),
            .saves  = prompts.saveFileRequests().size(),
            .opens  = prompts.openFileRequests().size()};
}

/// What differs in the file question of an export of @p document's decals into @p directory from
/// OpenRocket's (SaveFileChooser.configureForTargets()), the questions recorded before the export
/// being @p before.
[[nodiscard]] std::string fileQuestionDifferences(const OpenRocketDocument&    document,
                                                  const ScriptedUserPrompts&   prompts,
                                                  const ExportQuestionCounts&  before,
                                                  const std::filesystem::path& directory)
{
    const std::vector<std::shared_ptr<DecalImage>> decals = document.getDecalList();
    const ExportQuestionCounts                     after  = exportQuestionCounts(prompts);
    const bool                                     single = decals.size() == 1;
    if (after.saves - before.saves != (single ? 1U : 0U) ||
        after.opens - before.opens != (single ? 0U : 1U))
    {
        return std::format("{} save and {} open questions, OpenRocket {} and {}\n",
                           after.saves - before.saves, after.opens - before.opens, single ? 1 : 0,
                           single ? 0 : 1);
    }
    if (single)
    {
        // SINGLE_FILE: a save dialog with the decal's file name in the default directory.
        const UserPrompts::SaveFileRequest& request = prompts.saveFileRequests().back();
        const QString expected = ExportDecalSelectionDialog::fileNameOf(*decals.front());
        return request.fileName == expected && request.directory == directory
                   ? std::string()
                   : std::format("the save question proposes '{}' in '{}'\n",
                                 QtStrings::toUtf8(request.fileName),
                                 pathToUtf8(request.directory));
    }
    // DIRECTORY: a directory question in the default directory.
    const UserPrompts::OpenFileRequest& request = prompts.openFileRequests().back();
    return request.selection == UserPrompts::OpenFileSelection::DIRECTORY &&
                   request.directory == directory
               ? std::string()
               : std::format("the directory question is no DIRECTORY question in '{}'\n",
                             pathToUtf8(request.directory));
}

/// What differs in the decals @p prompts was asked to export from @p document's decal list, the
/// questions recorded before the export being @p before.
[[nodiscard]] std::string listedDifferences(const OpenRocketDocument&   document,
                                            const ScriptedUserPrompts&  prompts,
                                            const ExportQuestionCounts& before)
{
    const std::size_t asked = prompts.exportDecalsQuestions().size() - before.decals;
    if (asked != 1)
    {
        return std::format("{} decal questions, OpenRocket 1\n", asked);
    }
    QStringList names;
    for (const std::shared_ptr<DecalImage>& decal : document.getDecalList())
    {
        names.append(QtStrings::fromUtf8(decal->getName()));
    }
    return prompts.exportDecalsQuestions().back().decalNames == names
               ? std::string()
               : std::string("the decal question lists other decals\n");
}

}  // namespace

std::vector<std::string> decalImageLines(const OpenRocketDocument& document)
{
    std::vector<std::string> lines;
    for (const std::shared_ptr<DecalImage>& pointer : document.getDecalList())
    {
        const DecalImage&                    decal = *pointer;
        const Result<std::vector<std::byte>> bytes = decal.getBytes();
        const std::string                    head =
            std::format("{} | {} | ", decal.getName(),
                        QtStrings::toUtf8(ExportDecalSelectionDialog::fileNameOf(decal)));
        lines.push_back(head + (bytes.has_value()
                                    ? bytesText(*bytes)
                                    : std::format("unreadable: {}", bytes.error().message)));
    }
    return lines;
}

std::vector<std::string> expectedDecalImageLines(std::string_view design)
{
    std::vector<std::string> lines;
    for (const DecalImagePin* const pin : imagePinsOf(design))
    {
        lines.push_back(
            std::format("{} | {} | {}", pin->name, pin->fileName, pinnedBytesText(*pin)));
    }
    return lines;
}

std::string decalArchiveDifferences(const OpenRocketDocument&    document,
                                    const std::filesystem::path& file)
{
    const Result<ZipArchive> archive = archiveOf(file);
    if (!archive.has_value())
    {
        return std::format("no archive: {}\n", archive.error().message);
    }
    std::string differences;
    for (const std::shared_ptr<DecalImage>& pointer : document.getDecalList())
    {
        const DecalImage&                    decal = *pointer;
        const Result<std::vector<std::byte>> bytes = decal.getBytes();
        const std::vector<std::byte>* const  entry = archive->find(decal.getName());
        if (entry == nullptr || !bytes.has_value() || *entry != *bytes)
        {
            differences += std::format("{}: not the bytes of its archive entry\n", decal.getName());
        }
    }
    return differences;
}

std::vector<std::string> selectionDialogLines(const OpenRocketDocument& document,
                                              UserPrompts&              prompts)
{
    std::vector<std::shared_ptr<DecalImage>> decals = document.getDecalList();
    if (decals.empty())
    {
        return {};  // the item is disabled: no dialog
    }
    const ExportDecalSelectionDialog dialog(std::move(decals), prompts);
    std::vector<std::string>         lines;
    const QListWidget&               list = dialog.decalList();
    for (int row = 0; row < list.count(); ++row)
    {
        const QListWidgetItem& item = *list.item(row);
        lines.push_back(std::format("row {} '{}' {}", row, QtStrings::toUtf8(item.text()),
                                    item.checkState() == Qt::Checked ? "ticked" : "unticked"));
    }
    lines.push_back(std::format("current row {}", list.currentRow()));
    const QPixmap preview = dialog.previewLabel().pixmap();
    lines.push_back(
        preview.isNull()
            ? std::format("no preview: '{}'", QtStrings::toUtf8(dialog.previewLabel().text()))
            : std::format("preview {}x{}", preview.width(), preview.height()));
    std::string selected = "exports";
    for (const std::shared_ptr<DecalImage>& decal : dialog.selectedDecals())
    {
        selected += ' ' + decal->getName();
    }
    lines.push_back(selected);
    return lines;
}

std::vector<std::string> expectedSelectionDialogLines(std::string_view design)
{
    const std::vector<const DecalImagePin*> pins = imagePinsOf(design);
    if (pins.empty())
    {
        return {};
    }
    std::vector<std::string> lines;
    std::string              selected = "exports";
    for (std::size_t row = 0; row < pins.size(); ++row)
    {
        lines.push_back(std::format("row {} '{}' ticked", row, pins[row]->fileName));
        selected += std::format(" {}", pins[row]->name);
    }
    lines.emplace_back("current row 0");
    std::string preview = "no pinned dialog";
    for (const DecalDialogPin& dialog : kOpenDesignsDecalDialogs)
    {
        if (dialog.design == design)
        {
            preview = std::format("preview {}x{}", dialog.previewWidth, dialog.previewHeight);
        }
    }
    lines.push_back(preview);
    lines.push_back(selected);
    return lines;
}

std::string exportEveryDecal(const MainWindow& window, ScriptedUserPrompts& prompts,
                             Preferences& preferences, const std::filesystem::path& directory)
{
    const OpenRocketDocument& document = window.document();
    preferences.setDefaultDirectory(directory);
    const std::size_t          asked   = prompts.prompts().size();
    const ExportQuestionCounts before  = exportQuestionCounts(prompts);
    const bool                 exports = !document.getDecalList().empty();
    if (exports)
    {
        answerEveryQuestion(document, prompts, directory);
    }
    // A design without decal images: the item is disabled, and choosing it does nothing.
    window.menus().exportDecalAction()->trigger();
    settleWindows();
    if (!exports)
    {
        return prompts.prompts().size() == asked ? std::string()
                                                 : std::string("the disabled item asked\n");
    }
    std::string differences = listedDifferences(document, prompts, before) +
                              fileQuestionDifferences(document, prompts, before, directory);
    if (prompts.unusedAnswers() != 0)
    {
        differences += std::format("{} answers not asked for\n", prompts.unusedAnswers());
    }
    return differences;
}

std::vector<std::string> exportedFileLines(const std::filesystem::path& directory)
{
    std::vector<std::filesystem::path> files;
    std::error_code                    error;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory, error))
    {
        files.push_back(entry.path());
    }
    std::ranges::sort(files);
    std::vector<std::string> lines;
    for (const std::filesystem::path& file : files)
    {
        const Result<std::vector<std::byte>> bytes = readFile(file);
        lines.push_back(std::format("{} | {}", pathToUtf8(file.filename()),
                                    bytes.has_value()
                                        ? bytesText(*bytes)
                                        : std::format("unreadable: {}", bytes.error().message)));
    }
    return lines;
}

std::vector<std::string> expectedExportedFileLines(std::string_view design)
{
    std::vector<const DecalImagePin*> pins = imagePinsOf(design);
    std::ranges::sort(pins, {}, &DecalImagePin::fileName);
    std::vector<std::string> lines;
    lines.reserve(pins.size());
    for (const DecalImagePin* const pin : pins)
    {
        lines.push_back(std::format("{} | {}", pin->fileName, pinnedBytesText(*pin)));
    }
    return lines;
}

std::string exportedArchiveDifferences(const OpenRocketDocument&    document,
                                       const std::filesystem::path& file,
                                       const std::filesystem::path& directory)
{
    const Result<ZipArchive> archive = archiveOf(file);
    if (!archive.has_value())
    {
        return std::format("no archive: {}\n", archive.error().message);
    }
    std::string differences;
    for (const std::shared_ptr<DecalImage>& pointer : document.getDecalList())
    {
        const DecalImage&           decal = *pointer;
        const std::filesystem::path written =
            directory / QtStrings::toPath(ExportDecalSelectionDialog::fileNameOf(decal));
        const Result<std::vector<std::byte>> bytes = readFile(written);
        const std::vector<std::byte>* const  entry = archive->find(decal.getName());
        if (entry == nullptr || !bytes.has_value() || *entry != *bytes)
        {
            differences += std::format("{}: the file is not its archive entry\n", decal.getName());
        }
    }
    return differences;
}

}  // namespace QtRocket::Gui::Test
