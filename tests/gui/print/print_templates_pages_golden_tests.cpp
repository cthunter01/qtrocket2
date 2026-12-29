// The template pages Print design info prints, painted (print/PrintPagePainter): for the 23 designs
// of the golden family print-templates (the 16 examples and the family's synthetic designs), each
// page layout of the design's file is planned by the core and every page painted on a recording
// device. What a page shows is its plan's drawing calls, part by part, each tile under its crop
// and nothing else; the plan is the family's (PrintTemplatesGoldenLayouts in the core), and so are
// the drawing calls (PrintTemplatesGolden, PrintItemPaintGolden).

#include <cstddef>
#include <format>
#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "GuiTestSupport.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PrintPageChecks.h"
#include "print/PrintTemplatesGoldens.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::PrintTemplatesDesign;

using Differences = std::vector<std::string>;

/// How many times @p page shows the rule.
[[nodiscard]] int rulesOn(const TemplatePrintPlan& plan, const TemplatePrintPlan::Page& page)
{
    int rules = 0;
    for (const TemplatePrintPlan::Placement& placement : page.placements)
    {
        rules +=
            plan.getParts().at(placement.part).kind == TemplatePrintPlan::PartKind::RULE ? 1 : 0;
    }
    return rules;
}

/// The differences of the painted pages of @p rocket's templates on the family's @p layout.
[[nodiscard]] Differences layoutDifferences(const Rocket& rocket, const nlohmann::json& layout)
{
    const std::string name = std::format("{} {}", layout.value("paper", std::string{}),
                                         layout.value("orientation", std::string{}));
    const Result<TemplatePrintPlan> plan  = QtRocket::Test::printTemplatesPlan(rocket, layout);
    const Result<PdfFonts>&         fonts = PdfFonts::instance();
    if (!plan.has_value() || !fonts.has_value())
    {
        return {name + ": " + (plan.has_value() ? fonts.error() : plan.error()).toString()};
    }
    const std::vector<const TemplatePrintPlan::Page*>   pages = plan->getPages();
    const std::vector<std::vector<Test::RecordedPaint>> painted =
        Test::paintedPages(*plan, PrintPagePainter(*fonts));
    Differences differences;
    int         rules = 0;
    for (std::size_t index = 0; index < pages.size(); ++index)
    {
        const TemplatePrintPlan::Page& page = *pages.at(index);
        if (const std::string difference =
                Test::templatePageDifference(painted.at(index), *plan, page);
            !difference.empty())
        {
            differences.push_back(std::format("{}, page {}: {}", name, index + 1, difference));
        }
        rules += rulesOn(*plan, page);
    }
    if (pages.size() != layout.value("pageCount", std::size_t{0}))
    {
        differences.push_back(std::format("{}: {} pages", name, pages.size()));
    }
    if (rules != 1)
    {
        differences.push_back(std::format("{}: {} rules", name, rules));
    }
    return differences;
}

/// The differences of the painted pages of @p design in every layout of its file.
[[nodiscard]] Differences designDifferences(const PrintTemplatesDesign& design)
{
    const Result<nlohmann::json> golden = QtRocket::Test::loadPrintTemplatesFile(design.file);
    const Result<LoadedDocument> loaded = QtRocket::Test::loadPrintTemplatesDesign(design);
    if (!golden.has_value() || !loaded.has_value())
    {
        return {(golden.has_value() ? loaded.error() : golden.error()).toString()};
    }
    const nlohmann::json layouts = golden->value("layouts", nlohmann::json::array());
    if (layouts.empty())
    {
        return {"no layouts"};
    }
    Differences differences;
    for (const nlohmann::json& layout : layouts)
    {
        const Differences found = layoutDifferences(loaded->document->getRocket(), layout);
        differences.insert(differences.end(), found.begin(), found.end());
    }
    return differences;
}

class PrintTemplatesPagesGolden : public Gui::Test::GuiTest,
                                  public ::testing::WithParamInterface<PrintTemplatesDesign>
{ };

TEST_P(PrintTemplatesPagesGolden, EveryPageShowsItsPartsUnderTheirCropsAndNothingElse)
{
    EXPECT_EQ(designDifferences(GetParam()), Differences{});
}

INSTANTIATE_TEST_SUITE_P(Designs, PrintTemplatesPagesGolden,
                         ::testing::ValuesIn(QtRocket::Test::printTemplatesDesigns()),
                         QtRocket::Test::printTemplatesDesignTestName);

}  // namespace

}  // namespace QtRocket::Gui
