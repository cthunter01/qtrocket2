#include "goldens/GoldenRockSim.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestPaths.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

namespace
{

using nlohmann::json;

/// The member @p key of @p load, or a PARSE failure naming @p context when it is missing or not
/// of the type @p isType accepts.
Result<const json*> memberOf(const json& load, std::string_view key, bool (json::*isType)() const,
                             std::string_view context)
{
    const auto it = load.find(key);
    if (it == load.end() || !((*it).*isType)())
    {
        return fail(ErrorCode::PARSE,
                    std::format(R"({}: "{}" is missing or of the wrong type)", context, key));
    }
    return &*it;
}

/// The list of strings @p key of @p load.
Result<std::vector<std::string>> stringsOf(const json& load, std::string_view key,
                                           std::string_view context)
{
    const Result<const json*> list = memberOf(load, key, &json::is_array, context);
    if (!list)
    {
        return std::unexpected(list.error());
    }
    std::vector<std::string> strings;
    for (const json& value : **list)
    {
        if (!value.is_string())
        {
            return fail(ErrorCode::PARSE,
                        std::format(R"({}: an entry of "{}" is not a string)", context, key));
        }
        strings.push_back(value.get<std::string>());
    }
    return strings;
}

/// The list of integers @p key of @p load.
Result<std::vector<int>> integersOf(const json& load, std::string_view key,
                                    std::string_view context)
{
    const Result<const json*> list = memberOf(load, key, &json::is_array, context);
    if (!list)
    {
        return std::unexpected(list.error());
    }
    std::vector<int> integers;
    for (const json& value : **list)
    {
        if (!value.is_number_integer())
        {
            return fail(ErrorCode::PARSE,
                        std::format(R"({}: an entry of "{}" is not an integer)", context, key));
        }
        integers.push_back(value.get<int>());
    }
    return integers;
}

/// The string @p key of @p load.
Result<std::string> stringOf(const json& load, std::string_view key, std::string_view context)
{
    const Result<const json*> value = memberOf(load, key, &json::is_string, context);
    if (!value)
    {
        return std::unexpected(value.error());
    }
    return (*value)->get<std::string>();
}

/// Checks the header of a load.json: the schema "load" of kGoldenSchemaVersion of @p input.
Result<void> checkLoadHeader(const json& load, std::string_view input, std::string_view context)
{
    const Result<std::string> schema = stringOf(load, "schema", context);
    const Result<std::string> name   = stringOf(load, "input", context);
    const auto version = memberOf(load, "schemaVersion", &json::is_number_integer, context);
    if (!schema || !name || !version || *schema != "load" || *name != input ||
        (*version)->get<int>() != kGoldenSchemaVersion)
    {
        return fail(ErrorCode::PARSE,
                    std::format(R"({}: not the schema "load" of version {} of the input {})",
                                context, kGoldenSchemaVersion, input));
    }
    return {};
}

/// Reads the lists of a load.json into @p result.
Result<void> readLoadLists(const json& load, std::string_view context, GoldenRockSimLoad& result)
{
    Result<std::vector<std::string>> warnings = stringsOf(load, "warnings", context);
    if (!warnings)
    {
        return std::unexpected(warnings.error());
    }
    Result<std::vector<std::string>> stages = stringsOf(load, "stages", context);
    if (!stages)
    {
        return std::unexpected(stages.error());
    }
    Result<std::vector<int>> active = integersOf(load, "activeStages", context);
    if (!active)
    {
        return std::unexpected(active.error());
    }
    result.warnings     = std::move(*warnings);
    result.stages       = std::move(*stages);
    result.activeStages = std::move(*active);
    return {};
}

/// The motors of an import's environment: none (a RockSim file names no motor, and an import
/// looks none up).
const ThrustCurveMotorSetDatabase& noMotors()
{
    static const ThrustCurveMotorSetDatabase kNone;
    return kNone;
}

/// The environment of an import (importRockSim()).
std::unique_ptr<DesignFileEnvironment> importEnvironment()
{
    return std::make_unique<DesignFileEnvironment>(DesignFileEnvironment::Presets::NONE,
                                                   noMotors());
}

/// @p loaded, a load with a loader of @p environment, moved out with that environment; or its
/// Error. (@p loaded is taken by reference, as GoldenResaves.cpp's asLoadedResave() takes it:
/// GCC's -Wmaybe-uninitialized, in the ci-gcc build, takes the vector of warnings of a Result
/// moved into a parameter for uninitialized.)
Result<ImportedRockSim> asImported(std::unique_ptr<DesignFileEnvironment> environment,
                                   Result<LoadedDocument>&                loaded)
{
    if (!loaded)
    {
        return std::unexpected(loaded.error());
    }
    return ImportedRockSim{.environment = std::move(environment), .loaded = std::move(*loaded)};
}

/// @p texts as one line: each in quotes, separated by ", ".
std::string quoted(const std::vector<std::string>& texts)
{
    std::string line;
    for (const std::string& text : texts)
    {
        line += std::format("{}\"{}\"", line.empty() ? "" : ", ", text);
    }
    return line;
}

}  // namespace

Result<GoldenRockSimLoad> parseGoldenRockSimLoad(const nlohmann::json& load, std::string_view input)
{
    const std::string context = std::format("{}/load.json", input);
    if (!load.is_object())
    {
        return fail(ErrorCode::PARSE, std::format("{}: not an object", context));
    }
    if (Result<void> header = checkLoadHeader(load, input, context); !header)
    {
        return std::unexpected(header.error());
    }
    GoldenRockSimLoad result;
    if (Result<void> lists = readLoadLists(load, context, result); !lists)
    {
        return std::unexpected(lists.error());
    }
    Result<std::string> fileType   = stringOf(load, "fileType", context);
    Result<std::string> rocketName = stringOf(load, "rocketName", context);
    const auto simulations = memberOf(load, "simulationCount", &json::is_number_integer, context);
    if (!fileType || !rocketName || !simulations)
    {
        return fail(ErrorCode::PARSE,
                    std::format(R"({}: "fileType", "rocketName" or "simulationCount" is missing )"
                                R"(or of the wrong type)",
                                context));
    }
    result.fileType        = std::move(*fileType);
    result.rocketName      = std::move(*rocketName);
    result.simulationCount = (*simulations)->get<int>();
    return result;
}

Result<GoldenRockSimLoad> loadGoldenRockSimLoad(const GoldenInput& input)
{
    const Result<nlohmann::json> load = loadGoldenJson(input.load);
    if (!load)
    {
        return std::unexpected(load.error());
    }
    return parseGoldenRockSimLoad(*load, input.name);
}

GoldenRockSimLoad rockSimLoadOf(const LoadedDocument& loaded)
{
    GoldenRockSimLoad load;
    for (const Warning& warning : loaded.warnings)
    {
        load.warnings.push_back(warning.toString());
    }
    const OpenRocketDocument& document = *loaded.document;
    load.fileType        = std::string{name(document.getDefaultStorageOptions().getFileType())};
    const Rocket& rocket = document.getRocket();
    load.rocketName      = rocket.getName();
    std::vector<AxialStage*> stages = rocket.getStageList();
    std::ranges::sort(stages, {}, &AxialStage::getStageNumber);
    for (const AxialStage* stage : stages)
    {
        load.stages.push_back(stage->getName());
    }
    for (const AxialStage* stage : rocket.getSelectedConfiguration().getActiveStages())
    {
        load.activeStages.push_back(stage->getStageNumber());
    }
    std::ranges::sort(load.activeStages);
    load.simulationCount = static_cast<int>(document.getSimulationCount());
    return load;
}

std::string toText(const GoldenRockSimLoad& load)
{
    std::string active;
    for (const int stage : load.activeStages)
    {
        active += std::format("{}{}", active.empty() ? "" : ", ", stage);
    }
    return std::format(
        "warnings: [{}]\nfileType: {}\nrocketName: \"{}\"\nstages: [{}]\nactiveStages: [{}]\n"
        "simulationCount: {}\n",
        quoted(load.warnings), load.fileType, load.rocketName, quoted(load.stages), active,
        load.simulationCount);
}

std::filesystem::path rockSimFileOf(const GoldenInput& input)
{
    constexpr std::string_view kTestData = "tests/data/";
    const std::string_view     source    = input.source;
    return testDataDir() /
           pathFromUtf8(source.starts_with(kTestData) ? source.substr(kTestData.size()) : source);
}

Result<GoldenInput> goldenRockSimImport(std::string_view name)
{
    const Result<GoldenManifest> manifest = loadGoldenManifest();
    if (!manifest)
    {
        return std::unexpected(manifest.error());
    }
    const GoldenInput* input = manifest->findRockSimImport(name);
    if (input == nullptr)
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no RockSim import named {}", name));
    }
    return *input;
}

std::vector<std::string> rockSimImportNames()
{
    std::vector<std::string>     names;
    const Result<GoldenManifest> manifest = loadGoldenManifest();
    if (manifest)
    {
        for (const GoldenInput& input : manifest->rockSimImports)
        {
            names.push_back(input.name);
        }
    }
    return names;
}

std::string rockSimImportTestName(const ::testing::TestParamInfo<std::string>& info)
{
    constexpr std::string_view kPrefix = "rocksim-";
    std::string                name =
        info.param.starts_with(kPrefix) ? info.param.substr(kPrefix.size()) : info.param;
    std::ranges::replace(name, '-', '_');
    return name;
}

Result<ImportedRockSim> importRockSim(const GoldenInput& input)
{
    auto                      environment = importEnvironment();
    const GeneralRocketLoader loader(environment->context());
    Result<LoadedDocument>    loaded = loader.load(rockSimFileOf(input));
    return asImported(std::move(environment), loaded);
}

Result<ImportedRockSim> importRockSimBytes(std::vector<std::byte> bytes)
{
    auto                      environment = importEnvironment();
    const GeneralRocketLoader loader(environment->context());
    Result<LoadedDocument>    loaded = loader.load(std::move(bytes));
    return asImported(std::move(environment), loaded);
}

}  // namespace QtRocket::Test
