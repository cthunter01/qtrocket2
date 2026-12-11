#pragma once

// The component analysis goldens: what OpenRocket's component analysis computes for the 16
// example designs and the 13 test rockets, which tools/openrocket-analysis writes into
// tests/data/goldens/analysis/component-analysis/ (its README.md says how they are made and what
// they hold). Test-only, Qt-free: QtRocket_test_support, so that the GUI's tests of the component
// analysis dialog can compare with the same tables. GoldenComponentAnalysisChecks.h compares
// QtRocket's analyses with them; component_analysis_golden_tests.cpp (ComponentAnalysisGolden)
// compares every input.
//
// manifest.json (GoldenCAManifest): OpenRocket's commit, the three sets of conditions (the dialog
// as it opens, with Worst on; fixed conditions and supersonic ones with Worst off), the five
// sweeps (their ranges, the points whose values are written and the domain values of every
// point), the export's options, the bugs the tool fixes (128, 129) and the inputs, in the order of
// the goldens' manifest.
//
// <input>.json (GoldenCAInput), per flight configuration of the design (in the order of
// Rocket::getFlightConfigurationByIndex(i, true), the default first): the General tab's three
// tables at the wind direction OpenRocket's Worst found and at the fixed conditions; for the
// selected configuration the tables at the supersonic conditions (where the force analysis warns)
// and, at the fixed conditions, the columns of the five sweeps (a component by its golden path,
// "/0/1", and its name) and the export of one sweep, byte for byte.
//
// Numbers are OpenRocket's to the last bit (Double.toString(), which reads back as the same
// double); NaN and the infinities are the strings "NaN", "Infinity" and "-Infinity".

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The schema version of the component analysis goldens (ComponentAnalysisGoldens.SCHEMA_VERSION).
inline constexpr int kGoldenCASchemaVersion = 1;

/// The conditions of a set of tables, in SI units (rad, rad/s).
struct GoldenCAConditions
{
    double theta{0.0};
    double aoa{0.0};
    double mach{0.0};
    double rollRate{0.0};
};

/// A sweep the inputs hold: its domain and range, the points whose values are written (every
/// stride-th of a component's column, every rocketStride-th of the rocket's, from the first, and
/// the last) and which components' columns.
struct GoldenCASweepDefinition
{
    std::string  name;
    CADataTypeId domain{CADataTypeId::MACH};
    double       min{0.0};
    double       max{0.0};
    double       delta{0.0};
    std::size_t  stride{1};
    /// The stride of the rocket's columns (1: every point).
    std::size_t rocketStride{1};
    /// Every component's columns ("all"), or those of the rocket and its other assemblies (the
    /// stages, booster sets and pod sets: "assemblies").
    bool allComponents{false};
    /// The domain values of every point, OpenRocket's (CAParameterSweep's rounding).
    std::vector<double> values;

    /// The stride of the column of the component at the golden path @p path: rocketStride for
    /// the rocket ("/"), stride for any other component.
    [[nodiscard]] std::size_t strideOf(std::string_view path) const;

    /// The indices of the points whose values the column of the component at the golden path
    /// @p path holds: 0, strideOf(path), 2 strideOf(path), ... below the number of points, and the
    /// last point.
    [[nodiscard]] std::vector<std::size_t> storedIndices(std::string_view path) const;
};

/// The export of the inputs: of which sweep, which fields (each the rocket's, in the default unit
/// of its unit group) and the options (CsvExport::ComponentAnalysisOptions).
struct GoldenCAExport
{
    std::string               sweep;
    std::vector<CADataTypeId> fields;
    std::string               fieldSeparator;
    int                       decimalPlaces{0};
    bool                      exponentialNotation{false};
    std::string               commentStarter;
    bool                      analysisComments{false};
    bool                      fieldDescriptions{false};
};

/// An input of the manifest and its file.
struct GoldenCAInputEntry
{
    std::string name;  ///< the goldens' input: "example-a-simple-model-rocket"
    std::string kind;  ///< "example" or "testrocket"
    std::string file;  ///< relative to componentAnalysisGoldensDir()
};

/// manifest.json.
struct GoldenCAManifest
{
    int         schemaVersion{0};
    std::string openrocketCommit;
    std::string openrocketVersion;
    bool        dirty{false};
    /// The conditions as the dialog opens (Worst on; theta the figure's rotation, 0).
    GoldenCAConditions worst;
    /// The fixed conditions (Worst off), also those of every sweep.
    GoldenCAConditions fixed;
    /// The supersonic conditions of the selected configuration's third set of tables (Worst off).
    GoldenCAConditions                   supersonic;
    std::vector<GoldenCASweepDefinition> sweeps;
    GoldenCAExport                       csv;
    /// The OpenRocket bugs whose fixes the tool applies ("toolFixes": 128, 129).
    std::vector<int>                toolFixes;
    std::vector<GoldenCAInputEntry> inputs;

    /// The sweep named @p name, or null.
    [[nodiscard]] const GoldenCASweepDefinition* findSweep(std::string_view name) const;
};

/// A row of the Stability table: a component's (by its golden path) or a motor's (the path of its
/// mount, the motor's designation as the name).
struct GoldenCAStabilityRow
{
    std::string path;
    std::string name;
    int         depth{0};
    bool        motor{false};
    double      eachMass{0.0};
    double      aggregateMass{0.0};
    double      cg{0.0};
    double      cp{0.0};
    double      cna{0.0};
};

/// A row of the Drag characteristics table.
struct GoldenCADragRow
{
    std::string path;
    std::string name;
    double      pressureCD{0.0};
    double      baseCD{0.0};
    double      frictionCD{0.0};
    double      perInstanceCD{0.0};
    double      totalCD{0.0};
};

/// A row of the Roll dynamics table.
struct GoldenCARollRow
{
    std::string path;
    std::string name;
    double      rollForcing{0.0};
    double      rollDamping{0.0};
    double      totalRoll{0.0};
};

/// The General tab's tables at one set of conditions.
struct GoldenCATables
{
    /// The wind direction the tables were computed at (the conditions').
    double                            theta{0.0};
    double                            referenceLength{0.0};
    double                            referenceArea{0.0};
    std::vector<GoldenCAStabilityRow> stability;
    std::vector<GoldenCADragRow>      drag;
    std::vector<GoldenCARollRow>      roll;
    /// The texts of the force analysis' warnings (none at the dialog's first and the fixed
    /// conditions: the dialog shows "No warnings."; at the supersonic ones the bodies' warning).
    std::vector<std::string> warnings;
};

/// A flight configuration's tables.
struct GoldenCAConfiguration
{
    int         index{0};
    std::string id;
    bool        isDefault{false};
    std::string name;
    /// The wind direction OpenRocket's Worst found (clamped to [0, 2 pi]), and whether it differed
    /// from the dialog's first one so that the dialog computed again.
    double worstTheta{0.0};
    bool   worstRecomputed{false};
    /// The tables as the dialog opens: at worstTheta.
    GoldenCATables worst;
    /// The tables at the fixed conditions.
    GoldenCATables fixed;
};

/// A column of a sweep: a data type of a component.
struct GoldenCAColumn
{
    std::string  path;
    std::string  name;
    CADataTypeId type{CADataTypeId::CP_X};
    /// The running minimum and maximum of every value the sweep wrote to the column.
    double minimum{0.0};
    double maximum{0.0};
    /// The values at GoldenCASweepDefinition::storedIndices(path).
    std::vector<double> values;
};

/// The columns of one sweep of an input.
struct GoldenCASweep
{
    std::string                 name;
    std::size_t                 points{0};
    std::vector<GoldenCAColumn> columns;
};

/// <input>.json.
struct GoldenCAInput
{
    int                                schemaVersion{0};
    std::string                        input;
    int                                selectedIndex{0};
    std::vector<GoldenCAConfiguration> configurations;
    /// The tables of the selected configuration at the manifest's supersonic conditions.
    GoldenCATables             supersonic;
    std::vector<GoldenCASweep> sweeps;
    /// The export of the manifest's GoldenCAExport::sweep, the bytes of the file.
    std::string csv;

    /// The sweep named @p name, or null.
    [[nodiscard]] const GoldenCASweep* findSweep(std::string_view name) const;
};

/// tests/data/goldens/analysis/component-analysis in the source tree.
[[nodiscard]] std::filesystem::path componentAnalysisGoldensDir();

/// Reads a parsed manifest.json (ErrorCode::PARSE when a member is missing or of the wrong
/// type, or a data type is unknown).
[[nodiscard]] Result<GoldenCAManifest> parseGoldenCAManifest(const nlohmann::json& document);

/// Reads a parsed <input>.json (ErrorCode::PARSE as parseGoldenCAManifest()).
[[nodiscard]] Result<GoldenCAInput> parseGoldenCAInput(const nlohmann::json& document);

/// manifest.json, read once per process.
[[nodiscard]] const Result<GoldenCAManifest>& goldenCAManifest();

/// The file of the input @p input of the manifest, read and parsed (ErrorCode::NOT_FOUND when the
/// manifest has no such input).
[[nodiscard]] Result<GoldenCAInput> loadGoldenCAInput(std::string_view input);

/// The data type a golden file names @p name ("CP_X", "MACH": the names of CADataTypeId), or
/// nullopt.
[[nodiscard]] std::optional<CADataTypeId> goldenCADataType(std::string_view name);

/// The name of @p id as the golden files write it.
[[nodiscard]] std::string_view goldenCADataTypeName(CADataTypeId id);

}  // namespace QtRocket::Test
