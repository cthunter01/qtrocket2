#include "print/PrintTemplatesGoldens.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/Rocket.h"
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

/// Every template of @p rocket, as printTemplatesPlan() says.
[[nodiscard]] PrintSelection everyTemplateOf(const Rocket& rocket)
{
    PrintSelection selection;
    selection.add(std::nullopt, PrintableKind::NOSE_CONE_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::TRANSITION_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::CENTERING_RING_TEMPLATE);
    for (const AxialStage* const stage : rocket.getStageList())
    {
        selection.add(stage->getStageNumber(), PrintableKind::FIN_TEMPLATE);
    }
    selection.add(std::nullopt, PrintableKind::FIN_MARKING_GUIDE);
    return selection;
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

Result<TemplatePrintPlan> printTemplatesPlan(const Rocket& rocket, const nlohmann::json& layout)
{
    const std::optional<PaperSize> paper = paperSizeFromName(layout.value("paper", std::string{}));
    const std::optional<PaperOrientation> orientation =
        paperOrientationFromName(layout.value("orientation", std::string{}));
    if (!paper || !orientation)
    {
        return fail(ErrorCode::PARSE, "not a paper");
    }
    PrintSettings settings(*paper);
    settings.setPaperOrientation(*orientation);
    return TemplatePrintPlan::create(rocket, everyTemplateOf(rocket), settings);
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
