#pragma once

// Milestone 5's check of the decal images of the example designs in the exit suite
// OpenDesignsExitGolden (open_designs_exit_tests.cpp's OpenDesignsExitGoldenDecals, plan 12.6's E2,
// the M5 critic's C10) against OpenRocket's (OpenDesignsDecalPins.h, from the probe
// tools/openrocket-probes/decal-export): a design's decal list, the selection dialog of File > Save
// decal images... (dialogs/ExportDecalSelectionDialog) over it, and the files the item writes when
// every decal is exported (main/DecalExport, its questions answered as accepting each unchanged),
// as lines that compare with the pins' lines; the images are read back without pixels (their
// bytes, format and size: ImageReadback.h).

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class MainWindow;
class UserPrompts;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

class ScriptedUserPrompts;

/// The decal images of @p document, one line each in the order of its decal list: the name, the
/// file name (ExportDecalSelectionDialog::fileNameOf()), the bytes' count and SHA-256, and the
/// image as Qt reads its bytes (the format and size, or that it reads none).
[[nodiscard]] std::vector<std::string> decalImageLines(const OpenRocketDocument& document);

/// The lines of decalImageLines() OpenRocket gives for the example @p design (its
/// kOpenDesignsDecalImages, in their order; none for an example without decal images).
[[nodiscard]] std::vector<std::string> expectedDecalImageLines(std::string_view design);

/// What differs between the bytes of each decal image of @p document and the entry of its name in
/// the design's archive @p file; empty when every decal holds its entry's bytes.
[[nodiscard]] std::string decalArchiveDifferences(const OpenRocketDocument&    document,
                                                  const std::filesystem::path& file);

/// The selection dialog of File > Save decal images... over @p document's decal list (an
/// ExportDecalSelectionDialog made and destroyed here, never shown, its messages through
/// @p prompts) as lines: each row's text and tick, the current row, the preview's size (or that it
/// shows no picture), the decals it would export by name; none for a design without decal images
/// (whose item is disabled).
[[nodiscard]] std::vector<std::string> selectionDialogLines(const OpenRocketDocument& document,
                                                            UserPrompts&              prompts);

/// The lines of selectionDialogLines() OpenRocket's dialog gives for the example @p design (its
/// pins: every row its decal's file name, ticked, the first current, its kOpenDesignsDecalDialogs
/// preview, every decal exported in the list's order; none for an example without decal images).
[[nodiscard]] std::vector<std::string> expectedSelectionDialogLines(std::string_view design);

/// Exports every decal image of @p window's design through its File > Save decal images... as a
/// user who accepts every question as it comes: the preferences' default directory @p directory
/// (set in @p preferences first, a fresh directory, as OpenRocket's probe has it), every decal
/// ticked, and the file proposed for one decal or the directory proposed for several, answered by
/// @p prompts (the window's scripted questions); the item's export runs one turn of the event loop
/// after it is chosen, and the events are delivered until it is done. What differs in the
/// questions from OpenRocket's (the decals listed, a save question proposing the decal's file name
/// in @p directory for one decal, a directory question in @p directory for several, every answer
/// used) is returned; empty when nothing does. For a design without decal images the item is
/// disabled: choosing it must ask nothing.
[[nodiscard]] std::string exportEveryDecal(const MainWindow& window, ScriptedUserPrompts& prompts,
                                           Preferences&                 preferences,
                                           const std::filesystem::path& directory);

/// The files of @p directory, one line each in the order of their names: the name, the bytes'
/// count and SHA-256, and the image as Qt reads the file (the format and size).
[[nodiscard]] std::vector<std::string> exportedFileLines(const std::filesystem::path& directory);

/// The lines of exportedFileLines() OpenRocket's export writes for the example @p design (a file
/// per decal of kOpenDesignsDecalImages, named after the decal's file name, with its bytes).
[[nodiscard]] std::vector<std::string> expectedExportedFileLines(std::string_view design);

/// What differs between each file of @p directory, written by the export of every decal of
/// @p document, and the archive entry of its decal in the design's archive @p file (C10: each
/// export equals the archive's bytes); empty when every decal's file holds its entry's bytes.
[[nodiscard]] std::string exportedArchiveDifferences(const OpenRocketDocument&    document,
                                                     const std::filesystem::path& file,
                                                     const std::filesystem::path& directory);

}  // namespace QtRocket::Gui::Test
