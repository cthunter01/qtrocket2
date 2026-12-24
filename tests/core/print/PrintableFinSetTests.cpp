#include "QtRocket/print/PrintableFinSet.h"

#include <array>
#include <format>
#include <span>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintItemTranscript.h"
#include "print/PrintTemplateDesigns.h"

// The fin templates against OpenRocket's (commit 5f164fd0e): "A simple model rocket" and
// "Airstart timing" (a tab through the wall) of the print-templates scout's probe
// (PrintTemplatesProbe of the Milestone 8 scouting; the golden family print-templates of
// tools/openrocket-print holds the same records), drawn at the
// origin as the tiling draws them, with the default template colours; coordinates within
// kTranscriptTolerance (4 decimals). An empty tab path is filled and outlined, which draws
// nothing, as in OpenRocket.

namespace
{

using QtRocket::Color;
using QtRocket::FinSet;
using QtRocket::LoadedDocument;
using QtRocket::PrintableFinSet;
using QtRocket::PrintItem;
using QtRocket::PrintSettings;
using QtRocket::Result;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::ExampleSource;
using QtRocket::Test::findGoldenExample;
using QtRocket::Test::finSetsToPrint;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::itemsMatchTranscript;
using QtRocket::Test::itemsNear;
using QtRocket::Test::loadSettledGoldenExample;

constexpr auto kSimpleModelRocketFins = std::to_array<std::string_view>({
    R"(fill w=1 cap=2 join=0 color=192,192,192 : M 0,0 L 72,85.0394 L 216,85.0394 L 144,0 L 144,0 L 0,0 Z)",
    R"(fill w=1 cap=2 join=0 color=192,192,192 :)",
    R"(draw w=1 cap=2 join=0 color=64,64,64 : M 0,0 L 72,85.0394 L 216,85.0394 L 144,0 L 144,0 L 0,0 Z)",
    R"(draw w=1 cap=2 join=0 color=64,64,64 :)",
});

constexpr auto kAirstartTimingFins = std::to_array<std::string_view>({
    R"(fill w=1 cap=2 join=0 color=192,192,192 : M 0,193 L 553.0756,538.6 L 967.0756,538.6 L 964.8,193 L 964.8,193 L 0,193 Z)",
    R"(fill w=1 cap=2 join=0 color=192,192,192 : M 126.9,193 L 126.9,-0.5 L 810.9,-0.5 L 810.9,193 L 126.9,193 Z)",
    R"(draw w=1 cap=2 join=0 color=64,64,64 : M 0,193 L 553.0756,538.6 L 967.0756,538.6 L 964.8,193 L 964.8,193 L 0,193 Z)",
    R"(draw w=1 cap=2 join=0 color=64,64,64 : M 126.9,193 L 126.9,-0.5 L 810.9,-0.5 L 810.9,193 L 126.9,193 Z)",
});

/// The fin template of the one fin set of the example @p file at the print offset (@p x, @p y),
/// in the default colours, compared with @p lines once moved back to the origin; its size and
/// minimum x and y with @p expected ("<width>x<height> <minX>,<minY>").
void expectExamplesFinTemplate(std::string_view file, int x, int y,
                               std::span<const std::string_view> lines, std::string_view expected)
{
    const GoldenExample* const example = findGoldenExample(file);
    ASSERT_NE(example, nullptr);
    const Result<LoadedDocument> loaded = loadSettledGoldenExample(
        *example, ExampleSource::ORIGINAL, DesignFileEnvironment::Presets::NONE);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const std::vector<const FinSet*> finSets = finSetsToPrint(loaded.value().document->getRocket());
    ASSERT_EQ(finSets.size(), 1U);
    PrintableFinSet part(*finSets.front(), PrintSettings::kDefaultTemplateFillColor,
                         PrintSettings::kDefaultTemplateBorderColor);
    EXPECT_EQ(std::format("{}x{} {},{}", part.getWidth(), part.getHeight(), part.getMinX(),
                          part.getMinY()),
              expected);
    const std::vector<PrintItem> atOrigin = part.paintComponent();
    EXPECT_TRUE(itemsMatchTranscript(atOrigin, lines));
    part.setPrintOffset(x, y);
    std::vector<PrintItem> expectedAtOffset;
    expectedAtOffset.reserve(atOrigin.size());
    for (const PrintItem& item : atOrigin)
    {
        expectedAtOffset.push_back(item.translated(x, y));
    }
    EXPECT_TRUE(itemsNear(part.print(), expectedAtOffset, 0.0));
}

TEST(PrintableFinSet, ASimpleModelRocketsIsOpenRockets)
{
    // The fin's root on top, its height down the page; no tab: an empty tab path.
    expectExamplesFinTemplate("A simple model rocket.ork", 21, 21, kSimpleModelRocketFins,
                              "217x86 0,0");
}

TEST(PrintableFinSet, ATabThroughTheWallMovesTheFinDown)
{
    // The tab reaches 193.5 points above the root: minY is (int) -193.5 = -193, and the drawing
    // moves down by 193 points (the tab's top at -0.5), from the print offset as from the origin.
    expectExamplesFinTemplate("Airstart timing.ork", 256, 21, kAirstartTimingFins,
                              "968x539 0,-193");
}

TEST(PrintableFinSet, TheTemplateColoursAreTheSettings)
{
    // TemplateProperties.getFillColor() fills, getLineColor() outlines.
    const GoldenExample* const example = findGoldenExample("A simple model rocket.ork");
    ASSERT_NE(example, nullptr);
    const Result<LoadedDocument> loaded = loadSettledGoldenExample(
        *example, ExampleSource::ORIGINAL, DesignFileEnvironment::Presets::NONE);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const std::vector<const FinSet*> finSets = finSetsToPrint(loaded.value().document->getRocket());
    ASSERT_EQ(finSets.size(), 1U);
    const Color                  fill{10, 20, 30};
    const Color                  line{40, 50, 60};
    const PrintableFinSet        part(*finSets.front(), fill, line);
    const std::vector<PrintItem> items = part.paintComponent();
    ASSERT_EQ(items.size(), 4U);
    EXPECT_EQ(items[0].kind(), PrintItem::Kind::FILL);
    EXPECT_EQ(items[0].color(), fill);
    EXPECT_EQ(items[1].color(), fill);
    EXPECT_EQ(items[2].kind(), PrintItem::Kind::STROKE);
    EXPECT_EQ(items[2].color(), line);
    EXPECT_EQ(items[3].color(), line);
    EXPECT_EQ(items[2].stroke(), PrintableFinSet::thinStroke());
}

}  // namespace
