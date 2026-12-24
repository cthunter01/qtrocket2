#pragma once

// The SVG export goldens: OpenRocket's SVG parts export (File > Export as > SVG; swing
// gui/export/SVGRocketPartsExporter over core file/svg/export) of the 16 example designs and of
// synthetic designs, with QtRocket's fixes of OpenRocket bugs 187, 188 and 189 applied, which
// tools/openrocket-interchange (family svg-export) writes into
// tests/data/goldens/interchange/svg-export/ (its README.md says how they are made and what they
// hold). Test-only, Qt-free: QtRocket_test_support, so that the GUI's tests of the SVG export
// compare with the same sheets. svg_export_golden_tests.cpp (SvgExportGolden,
// SvgExportGoldenSynthetic) exports every input with SvgRocketPartsExporter and compares.
//
// manifest.json (GoldenSvgExportManifest): OpenRocket's commit, the option sets of the exports
// (the SVG Export Options dialog's defaults, "dialog", and two others), the tool fixes with the
// exports each one changes, and the inputs.
//
// <input>/export.json (GoldenSvgExportCase): the input (an example of data/examples or a
// synthetic design, saved by OpenRocket as <input>/design.ork), its sheets (the dialog's Select
// All: every component it offers, the rocket first, exported with an option set, written as
// <input>/<options>.svg), the components the dialog offers (golden path, Java class and name) and,
// for an example, the export of each of them alone with the dialog's options (its size and
// SHA-256, or none when it has no part).
//
// Every design is exported SETTLED (loadSettledGoldenSvgExportDesign(): OpenRocket's first export
// of "Dual parachute deployment" reads a stale automatic radius).
//
// The comparison (O-M8-4): an example's sheets byte for byte and its single exports by digest. The
// examples' numbers come from + - * / and sqrt, which every platform computes alike, except for
// "Clustered motors"' elliptical fin set (cos and sin) and "Tube fin rocket"'s automatic tube-fin
// radius (sin, TubeFinSet::getTouchingRadius()); see the tool's README: on Linux the nearest of
// their printed numbers is about 1e-5 mm from a '%.3f' tie, and should another platform write one
// of them a unit of the last decimal off, that sheet or single export falls back to
// svgSheetDifferences() with its reason. A synthetic design's sheets are compared by their
// structure (svgSheetDifferences(): the text outside the numbers exactly, the final line feed
// too) and each number within 0.001, one unit of its last decimal (kGoldenSvgSyntheticTolerance:
// their POWER and HAACK profiles and the elliptical fins come from libm, whose last bits differ
// between Java, glibc, Apple and the UCRT).

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The schema version of the SVG export goldens (SvgExportGoldens.SCHEMA_VERSION).
inline constexpr int kGoldenSvgExportSchemaVersion = 1;

/// The tolerance of a number of a synthetic design's sheet, in the sheet's mm: one unit of the
/// last of its three decimals (O-M8-4).
inline constexpr double kGoldenSvgSyntheticTolerance = 0.001;

/// An option set of the exports: its name ("dialog", "crosshair", "unlabelled"), what it is and
/// the options.
struct GoldenSvgOptionSet
{
    std::string      name;
    std::string      description;
    SvgExportOptions options;
};

/// A tool fix: the OpenRocket bug QtRocket fixes, what the fix does, and the exports it changes
/// ("<input>/<sheet file>" or "<input>/alone/<index of the offered component>").
struct GoldenSvgToolFix
{
    int                      bug{0};
    std::string              description;
    std::vector<std::string> changes;
};

/// What an input is.
enum class GoldenSvgInputKind
{
    EXAMPLE,    ///< "example": an example design of data/examples
    SYNTHETIC,  ///< "synthetic": a design the generator built and saved as <input>/design.ork
};

/// An input of the manifest: its name, kind and table (relative to svgExportGoldensDir()).
struct GoldenSvgInputEntry
{
    std::string        name;
    GoldenSvgInputKind kind{GoldenSvgInputKind::EXAMPLE};
    std::string        table;
};

/// manifest.json.
struct GoldenSvgExportManifest
{
    int                              schemaVersion{0};
    std::string                      openrocketCommit;
    std::string                      openrocketVersion;
    bool                             dirty{false};
    std::vector<GoldenSvgOptionSet>  options;
    std::vector<GoldenSvgToolFix>    toolFixes;
    std::vector<GoldenSvgInputEntry> inputs;

    /// The option set named @p name, or nullptr.
    [[nodiscard]] const GoldenSvgOptionSet* findOptions(std::string_view name) const;
    /// The tool fix of OpenRocket bug @p bug, or nullptr.
    [[nodiscard]] const GoldenSvgToolFix* findToolFix(int bug) const;
};

/// The size and SHA-256 (64 lower-case hexadecimal digits) of an export's bytes.
struct GoldenSvgDigest
{
    std::size_t size{0};
    std::string sha256;

    [[nodiscard]] bool operator==(const GoldenSvgDigest&) const = default;
};

/// A sheet: its option set, its file (relative to the input's directory), the digest the table
/// records and the file's text.
struct GoldenSvgSheet
{
    std::string     options;
    std::string     file;
    GoldenSvgDigest digest;
    std::string     text;
};

/// A component the dialog offers: its golden path ("/" for the rocket), its Java class
/// (DocumentConfig::javaClassName()) and its name, and for an example the export of it alone:
/// its digest, or none when it has no part (Java's "No exportable components found.").
struct GoldenSvgOfferedComponent
{
    std::string                    path;
    std::string                    javaClass;
    std::string                    name;
    std::optional<GoldenSvgDigest> alone;
};

/// <input>/export.json, with the texts of its sheets.
struct GoldenSvgExportCase
{
    int                schemaVersion{0};
    std::string        input;
    GoldenSvgInputKind kind{GoldenSvgInputKind::EXAMPLE};
    /// An example's file in the repository ("data/examples/A simple model rocket.ork"), a
    /// synthetic design's file in its input's directory ("design.ork").
    std::string source;
    /// What a synthetic design is for (empty for an example).
    std::string                 description;
    std::vector<GoldenSvgSheet> sheets;
    /// The option set of the single exports: "dialog" for an example, none for a synthetic
    /// design (whose components have no "alone").
    std::optional<std::string>             singles;
    std::vector<GoldenSvgOfferedComponent> offered;

    /// The sheet of the option set @p options, or nullptr.
    [[nodiscard]] const GoldenSvgSheet* findSheet(std::string_view options) const;
};

/// tests/data/goldens/interchange/svg-export.
[[nodiscard]] std::filesystem::path svgExportGoldensDir();

/// manifest.json, read and parsed once per process: ErrorCode::IO when it cannot be read,
/// ErrorCode::PARSE when it is not what the schema says.
[[nodiscard]] const Result<GoldenSvgExportManifest>& goldenSvgExportManifest();

/// The table of the input @p input with the texts of its sheets: ErrorCode::NOT_FOUND for an input
/// the manifest does not list, and the errors of goldenSvgExportManifest() for its files.
[[nodiscard]] Result<GoldenSvgExportCase> loadGoldenSvgExportCase(std::string_view input);

/// The design of @p golden as the generator exported it: an example loaded as the goldens load it
/// (loadSettledGoldenExample()), a synthetic design's design.ork loaded in the same environment
/// (loadGoldenExampleFromBytes()), and settled.
[[nodiscard]] Result<LoadedDocument> loadSettledGoldenSvgExportDesign(
    const GoldenSvgExportCase& golden);

/// The size and SHA-256 of @p text's bytes.
[[nodiscard]] GoldenSvgDigest svgDigestOf(std::string_view text);

/// How the sheet @p actual differs from @p expected: line by line (the same number of lines, the
/// last one ending with a line feed when the expected one does), each line's text outside its
/// numbers exactly and its numbers within @p tolerance. A number is what
/// SvgBuilder writes for one (Strings::formatFixed(v, 3)): an optional '-', digits, '.' and three
/// digits, not inside a longer run of digits and dots. One line per difference, at most
/// @p maxDifferences of them and then one that says how many more there are; none when the sheets
/// agree.
[[nodiscard]] std::vector<std::string> svgSheetDifferences(std::string_view actual,
                                                           std::string_view expected,
                                                           double           tolerance,
                                                           std::size_t      maxDifferences = 20);

}  // namespace QtRocket::Test
