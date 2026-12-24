#include "print/PrintTemplatesGoldens.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "goldens/GoldenData.h"
#include "print/PrintTemplateDesigns.h"

namespace QtRocket::Test
{

namespace
{

/// The designs of the manifest (empty when it cannot be read).
[[nodiscard]] std::vector<PrintTemplatesDesign> readPrintTemplatesDesigns()
{
    std::vector<PrintTemplatesDesign> designs;
    const Result<nlohmann::json>      manifest = loadPrintTemplatesFile("manifest.json");
    if (!manifest || !manifest->contains("designs") || !(*manifest)["designs"].is_array())
    {
        return designs;
    }
    for (const nlohmann::json& entry : (*manifest)["designs"])
    {
        designs.push_back(PrintTemplatesDesign{.name   = entry.value("name", std::string{}),
                                               .kind   = entry.value("kind", std::string{}),
                                               .source = entry.value("source", std::string{}),
                                               .file   = entry.value("file", std::string{})});
    }
    return designs;
}

}  // namespace

std::filesystem::path printTemplatesGoldenDir()
{
    return goldensDir() / "print" / "print-templates";
}

Result<nlohmann::json> loadPrintTemplatesFile(std::string_view file)
{
    return loadGoldenJson(std::filesystem::path{"print"} / "print-templates" / std::string{file});
}

const std::vector<PrintTemplatesDesign>& printTemplatesDesigns()
{
    static const std::vector<PrintTemplatesDesign> kDesigns = readPrintTemplatesDesigns();
    return kDesigns;
}

std::string printTemplatesDesignTestName(const ::testing::TestParamInfo<PrintTemplatesDesign>& info)
{
    std::string name = info.param.name;
    for (char& c : name)
    {
        if (c == '-')
        {
            c = '_';
        }
    }
    return name;
}

std::filesystem::path printTemplatesDesignPath(const PrintTemplatesDesign& design)
{
    // The sources are "data/..." (the shipped examples) or "tests/data/..." (the family's own).
    constexpr std::string_view kShipped = "data/";
    constexpr std::string_view kTests   = "tests/data/";
    const std::string_view     source   = design.source;
    if (source.starts_with(kTests))
    {
        return testDataDir() / std::filesystem::path{std::string{source.substr(kTests.size())}};
    }
    if (source.starts_with(kShipped))
    {
        return dataDir() / std::filesystem::path{std::string{source.substr(kShipped.size())}};
    }
    return std::filesystem::path{design.source};
}

Result<LoadedDocument> loadPrintTemplatesDesign(const PrintTemplatesDesign& design)
{
    return loadSettledPrintDesign(printTemplatesDesignPath(design));
}

std::vector<std::string> printTemplatesLines(const nlohmann::json& items)
{
    std::vector<std::string> lines;
    if (!items.is_array())
    {
        return lines;
    }
    for (const nlohmann::json& item : items)
    {
        lines.push_back(item.is_string() ? item.get<std::string>() : std::string{});
    }
    return lines;
}

}  // namespace QtRocket::Test
