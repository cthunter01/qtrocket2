#pragma once

// The RockSim export goldens: OpenRocket's RockSim export (File > Export as > RockSim; core
// file/rocksim/export, RockSimSaver and its data transfer objects marshalled by JAXB) of the 16
// example designs, of four synthetic designs and of two trees of the data transfer objects made
// by hand, with QtRocket's nine fixes applied, which tools/openrocket-interchange (family
// rocksim-export) writes into tests/data/goldens/interchange/rocksim-export/ (its README.md says
// how they are made and what they hold). Test-only, Qt-free: QtRocket_test_support.
//
// manifest.json (GoldenRockSimExportManifest): OpenRocket's commit, the tool fixes with the
// exports each one changes, and the 21 inputs.
//
// <input>/export.json (GoldenRockSimExportCase): the input (an example of data/examples, a
// synthetic design saved by OpenRocket as <input>/design.ork, or "text-rules"), its exports
// (a design's one, <input>/export.rkt; text-rules' two, hand-made.rkt and texts.rkt: each with
// its size and SHA-256, those of OpenRocket's own text without the fixes, and the file's text)
// and what OpenRocket's own loader made of each export (its warnings and its component tree in
// pre-order): recorded, not judged.
//
// Every design is exported SETTLED (loadSettledGoldenRockSimExportDesign()), as the generator
// exports it.
//
// The comparison of a design's export (rockSimTextDifferences()): the same lines and the same
// end, a line of doubles by value within a relative 1e-9 (the masses, CGs, lengths and angles of
// an export come from libm, whose last bits differ between Java, glibc, Apple's libm and the
// UCRT) and every other line exactly. The text-rules exports hold no computed number: they are
// compared byte for byte.
//
// The warnings of a design's export (expectedRockSimExportWarnings()): QtRocket's own, what the
// format has no place for, from one table for the core's test (RockSimExportGolden, which also
// checks each of its lines against the design) and the GUI's exit (RockSimExportExitGolden).

#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The schema version of the RockSim export goldens (RockSimExportGoldens.SCHEMA_VERSION).
inline constexpr int kGoldenRockSimExportSchemaVersion = 1;

/// The tolerances of rockSimTextDifferences() for a design's export: a double agrees within
/// 1e-9 of the expected one's magnitude, and within 1e-9 where that is less.
inline constexpr double kGoldenRockSimExportRelativeTolerance = 1e-9;
inline constexpr double kGoldenRockSimExportAbsoluteFloor     = 1e-9;

/// A tool fix: its switch (RockSimExportFixes' id), the number of the OpenRocket bug it fixes
/// ("183"), the bug's title, OpenRocket's lines, what OpenRocket writes, what the fix writes, and
/// the exports whose bytes it changes ("<input>/<file>").
struct GoldenRockSimToolFix
{
    std::string              id;
    std::string              bug;
    std::string              title;
    std::string              source;
    std::string              java;
    std::string              qtrocket;
    std::vector<std::string> changes;
};

/// What an input is.
enum class GoldenRockSimInputKind
{
    EXAMPLE,     ///< "example": an example design of data/examples
    SYNTHETIC,   ///< "synthetic": a design the generator built and saved as <input>/design.ork
    TEXT_RULES,  ///< "text-rules": trees of the data transfer objects made by hand
};

/// An input of the manifest: its name, kind and table (relative to rockSimExportGoldensDir()).
struct GoldenRockSimInputEntry
{
    std::string            name;
    GoldenRockSimInputKind kind{GoldenRockSimInputKind::EXAMPLE};
    std::string            table;
};

/// manifest.json.
struct GoldenRockSimExportManifest
{
    int                                  schemaVersion{0};
    std::string                          openrocketCommit;
    std::string                          openrocketVersion;
    bool                                 dirty{false};
    std::vector<GoldenRockSimToolFix>    toolFixes;
    std::vector<GoldenRockSimInputEntry> inputs;

    /// The tool fix of the switch @p id, or nullptr.
    [[nodiscard]] const GoldenRockSimToolFix* findToolFix(std::string_view id) const;
};

/// The size and SHA-256 (64 lower-case hexadecimal digits) of an export's bytes.
struct GoldenRockSimDigest
{
    std::size_t size{0};
    std::string sha256;

    [[nodiscard]] bool operator==(const GoldenRockSimDigest&) const = default;
};

/// A component of a reimported tree: its depth (0 for the rocket), its Java class
/// (DocumentConfig::javaClassName()) and its name.
struct GoldenRockSimReimportedComponent
{
    int         depth{0};
    std::string javaClass;
    std::string name;

    [[nodiscard]] bool operator==(const GoldenRockSimReimportedComponent&) const = default;
};

/// What OpenRocket's GeneralRocketLoader made of an export: whether it loaded, the exception of a
/// load that failed, its warnings in the loader's order, and the tree in pre-order.
struct GoldenRockSimReimport
{
    bool                                          loads{false};
    std::optional<std::string>                    error;
    std::vector<std::string>                      warnings;
    std::vector<GoldenRockSimReimportedComponent> components;
};

/// An export: its file (relative to the input's directory), what a text-rules tree is (empty for
/// a design's export), the digest the table records, the digest of OpenRocket's own text (without
/// the tool fixes), the file's text and its reimport.
struct GoldenRockSimExportFile
{
    std::string           file;
    std::string           description;
    GoldenRockSimDigest   digest;
    GoldenRockSimDigest   openRocketDigest;
    std::string           text;
    GoldenRockSimReimport reimport;
};

/// <input>/export.json, with the texts of its exports.
struct GoldenRockSimExportCase
{
    int                    schemaVersion{0};
    std::string            input;
    GoldenRockSimInputKind kind{GoldenRockSimInputKind::EXAMPLE};
    /// An example's file in the repository ("data/examples/A simple model rocket.ork"), a
    /// synthetic design's file in its input's directory ("design.ork"); empty for text-rules.
    std::string source;
    /// What a synthetic design or text-rules is for (empty for an example).
    std::string                          description;
    std::vector<GoldenRockSimExportFile> exports;

    /// The export of the file @p file ("export.rkt", "hand-made.rkt", "texts.rkt"), or nullptr.
    [[nodiscard]] const GoldenRockSimExportFile* findExport(std::string_view file) const;
};

/// A design case of the family, by its input's name: what the export's golden tests are
/// parametrized with (rockSimExportDesignCases()).
struct RockSimExportDesignCase
{
    std::string input;
};

/// What GoogleTest prints for the case of a test: its input's name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const RockSimExportDesignCase& design, std::ostream* out);

/// tests/data/goldens/interchange/rocksim-export.
[[nodiscard]] std::filesystem::path rockSimExportGoldensDir();

/// manifest.json, read and parsed once per process: ErrorCode::IO when it cannot be read,
/// ErrorCode::PARSE when it is not what the schema says.
[[nodiscard]] const Result<GoldenRockSimExportManifest>& goldenRockSimExportManifest();

/// The table of the input @p input with the texts of its exports (read in binary mode, byte for
/// byte): ErrorCode::NOT_FOUND for an input the manifest does not list, and the errors of
/// goldenRockSimExportManifest() for its files.
[[nodiscard]] Result<GoldenRockSimExportCase> loadGoldenRockSimExportCase(std::string_view input);

/// The design of @p golden as the generator exported it: an example loaded as the goldens load it
/// (loadSettledGoldenExample()), a synthetic design's design.ork loaded in the same environment
/// (loadGoldenExampleFromBytes()), and settled. ErrorCode::NOT_FOUND for text-rules, which has no
/// design.
[[nodiscard]] Result<LoadedDocument> loadSettledGoldenRockSimExportDesign(
    const GoldenRockSimExportCase& golden);

/// The 20 design cases, in the manifest's order: the 16 examples and the four synthetic designs
/// (not text-rules). Empty when the manifest cannot be read (RockSimExportGoldenTables says why).
[[nodiscard]] std::vector<RockSimExportDesignCase> rockSimExportDesignCases();

/// The name of the test of a design case, for INSTANTIATE_TEST_SUITE_P: its input's name with
/// '_' for '-' ("example_a_simple_model_rocket", "synthetic_airframe").
[[nodiscard]] std::string rockSimExportDesignCaseTestName(
    const ::testing::TestParamInfo<RockSimExportDesignCase>& parameter);

/// A warning of a simulation's motor, as RockSimExpectedWarnings holds it: the simulation's name,
/// the name of the motor's mount, the motor's code, and the element Java files the motor under
/// though the file's stage of that element does not hold its mount; without an element, a motor
/// that never ignites and is left out of the file.
struct RockSimMotorLine
{
    std::string_view simulation;
    std::string_view mount;
    std::string_view code;
    std::string_view misfiledUnder;
};

/// The warnings of a design's export: those of its parts and stages, then those of its
/// simulations' motors, each in the export's order.
struct RockSimExpectedWarnings
{
    std::vector<std::string>      ofTheDesign;
    std::vector<RockSimMotorLine> ofTheMotors;

    /// The texts, in the export's order.
    [[nodiscard]] std::vector<std::string> texts() const;
};

/// The warnings the export of the design @p input gives, in their order; a design that is not
/// named gives none (twelve of the examples and the pods and boosters, whose heavy pod's
/// override covers no subcomponent).
/// - Four examples hold rail buttons, which the format has no place for: Chute release, Dual
///   parachute deployment and Parallel booster staging one, Two stage high power rocket two of
///   one name, which are one warning (equal texts). Dual parachute deployment's override that
///   covers subcomponents is its stage's, which the file's stage holds: no warning.
/// - Parallel booster staging has one stage, whose body tube holds the boosters, a parallel
///   stage: its stage number is 1, so Java files the boosters' motor under Stage2Engines, while
///   the boosters are parts of the file's one stage, Stage3Parts (one warning for the two
///   boosters: equal texts).
/// - Of the airframe the rocket's own mass override, for which the format has no place, the
///   overrides of the second and the third stage, which do not cover their parts and which the
///   file holds as those of the whole stages, and the fourth stage, which it cannot hold.
/// - Of the attachments, in the order of the design: the launch lug of two instances, the rail
///   button, the three components inside the payload box, a mass component, and the body tube
///   whose mass override covers its subcomponents.
/// - Of the simulations those of their engines (simulationsMotorLines() of
/// GoldenRockSimExport.cpp).
[[nodiscard]] RockSimExpectedWarnings expectedRockSimExportWarnings(std::string_view input);

/// The size and SHA-256 of @p text's bytes.
[[nodiscard]] GoldenRockSimDigest rockSimDigestOf(std::string_view text);

/// How the export @p actual differs from @p expected: the same number of lines (split at line
/// feeds) and the same end (a final line feed or none), and line by line:
/// - a line that is one element with a text, `<Name>text</Name>`, whose element is no text of the
///   design's (none of Name, Material, ShroudLineMaterial, Comments, SimulationName, EngineCode,
///   EngineMfg) and whose text is on both sides only doubles in Double.toString()'s grammar
///   (digits, '.', digits and an optional exponent "E-12"; NaN, INF and -INF too), one or several
///   between commas or bars with the same separators on both sides (a PointList "1.0,2.0|", a
///   wind table "0.0,1000.0"), is compared number by number: NaN, INF and -INF as texts; two
///   zeros agree only with the same sign; any other two agree when
///   |a - e| <= max(absoluteFloor, relativeTolerance * |e|);
/// - every other line exactly (the indentation and the element's name of a line of doubles too).
/// One string per difference, at most @p maxDifferences of them and then one that says how many
/// more there are; none when the texts agree.
[[nodiscard]] std::vector<std::string> rockSimTextDifferences(
    std::string_view actual, std::string_view expected,
    double relativeTolerance = kGoldenRockSimExportRelativeTolerance,
    double absoluteFloor = kGoldenRockSimExportAbsoluteFloor, std::size_t maxDifferences = 20);

}  // namespace QtRocket::Test
