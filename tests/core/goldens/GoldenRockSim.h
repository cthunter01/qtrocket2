#pragma once

// The imports of the RockSim design files of tests/data/rkt in the golden data (OpenRocket's ten
// RockSim test files and its old export apocdecals.rkt): tools/openrocket-goldens' GoldenDumper
// imports each with OpenRocket's GeneralRocketLoader and writes tests/data/goldens/rocksim-<file>/
// (its README, "RockSim imports"): load.json (what the import gave besides the design),
// OpenRocket's re-save of the imported design and the design documents geometry.json, mass.json,
// aero.json and figure.json of the settled design. The manifest lists them under "rocksim.inputs",
// a list of its own (GoldenManifest::rockSimImports, each a GoldenInput of the kind kRockSimKind);
// the readers of the design documents find them by name (GoldenManifest::findDesign()). Test-only.
//
// rocksim_import_golden_tests.cpp (RockSimImportGolden) compares QtRocket's import of each file
// with load.json, the re-save and the design documents, figure_golden_tests.cpp
// (FigureGoldenRockSimImports) with figure.json, and goldens_schema_tests.cpp checks the files.

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

/// What OpenRocket's import of a RockSim design file gave besides the design: the load.json of
/// its RockSim import (GoldenDumper.rockSimLoad()).
struct GoldenRockSimLoad
{
    /// The texts of the warnings of the import (Warning.toString()), in their order.
    std::vector<std::string> warnings;
    /// The file type of the document's default storage options, by its constant's name
    /// ("ROCKSIM").
    std::string fileType;
    /// The name of the rocket.
    std::string rocketName;
    /// The names of the rocket's stages, by stage number.
    std::vector<std::string> stages;
    /// The stage numbers of the active stages of the rocket's selected flight configuration, in
    /// ascending order.
    std::vector<int> activeStages;
    /// The number of the document's simulations (an import brings none).
    int simulationCount{0};

    [[nodiscard]] bool operator==(const GoldenRockSimLoad&) const = default;
};

/// Interprets a parsed load.json of the RockSim import @p input: ErrorCode::PARSE when it is not
/// the schema "load" of kGoldenSchemaVersion of that input, or a field is missing or of the wrong
/// type.
[[nodiscard]] Result<GoldenRockSimLoad> parseGoldenRockSimLoad(const nlohmann::json& load,
                                                               std::string_view      input);

/// The load.json of the RockSim import @p input: what loadGoldenJson() and
/// parseGoldenRockSimLoad() fail with.
[[nodiscard]] Result<GoldenRockSimLoad> loadGoldenRockSimLoad(const GoldenInput& input);

/// What QtRocket's import @p loaded gives of what load.json holds, in its form.
[[nodiscard]] GoldenRockSimLoad rockSimLoadOf(const LoadedDocument& loaded);

/// "warnings: [...]; fileType: ...", one field per line, for the messages of the tests.
[[nodiscard]] std::string toText(const GoldenRockSimLoad& load);

/// The RockSim design file of the import @p input: its "source" (tests/data/rkt/<file>) in the
/// repository.
[[nodiscard]] std::filesystem::path rockSimFileOf(const GoldenInput& input);

/// The RockSim import named @p name of manifest.json: ErrorCode::NOT_FOUND when it has none, else
/// what loadGoldenManifest() fails with.
[[nodiscard]] Result<GoldenInput> goldenRockSimImport(std::string_view name);

/// The names of the RockSim imports of manifest.json, in its order; none when it cannot be read
/// (which GoldenSchema.ManifestDescribesItsSource reports).
[[nodiscard]] std::vector<std::string> rockSimImportNames();

/// The name of the test of a RockSim import, for INSTANTIATE_TEST_SUITE_P over
/// rockSimImportNames(): its name without the "rocksim-" in front and with '_' for '-'
/// ("podtest").
[[nodiscard]] std::string rockSimImportTestName(const ::testing::TestParamInfo<std::string>& info);

/// A RockSim design file imported, with the environment of the import, which the document keeps
/// (the preference store of its simulations): declared first, and so destroyed last.
struct ImportedRockSim
{
    std::unique_ptr<DesignFileEnvironment> environment;
    LoadedDocument                         loaded;
};

/// Imports the RockSim design file of @p input as the harness imported it: with
/// GeneralRocketLoader::load() of the file, in an environment of its own (DesignFileEnvironment:
/// OpenRocket's test preferences and its materials; no component preset and no motor, which an
/// import never looks up). Fails as the load does.
[[nodiscard]] Result<ImportedRockSim> importRockSim(const GoldenInput& input);

/// Imports the RockSim design @p bytes hold (the contents of a design file: a .rkt, or one packed
/// as a gzip stream) as importRockSim() imports a file, from memory and without a directory
/// (GeneralRocketLoader::load(bytes)).
[[nodiscard]] Result<ImportedRockSim> importRockSimBytes(std::vector<std::byte> bytes);

}  // namespace QtRocket::Test
