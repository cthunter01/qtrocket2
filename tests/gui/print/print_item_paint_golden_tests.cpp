// The templates OpenRocket prints, painted (print/PrintItemPainter): every part of the golden
// family print-templates (tools/openrocket-print/README.md: the 16 examples and the family's
// synthetic designs) and the rule, each drawn at the origin on a recording device. Two checks: the
// drawing calls QtRocket's core makes of the part are the family's, and what is painted is those
// calls, each pen, brush, path and text in turn.

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QPainter>
#include <QSizeF>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "GuiTestSupport.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintItemPainter.h"
#include "QtRocket/print/CenteringRingStrategy.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableCenteringRing.h"
#include "QtRocket/print/PrintableFinSet.h"
#include "QtRocket/print/Rule.h"
#include "QtRocket/print/TransitionStrategy.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PaintedItems.h"
#include "print/PrintItemTranscript.h"
#include "print/PrintTemplateDesigns.h"
#include "print/PrintTemplatesGoldens.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::PrintTemplatesDesign;

using Differences = std::vector<std::string>;
using Hole        = PrintableCenteringRing::Hole;

/// A part of a design as the family lists it: its kind and name, its size and its drawing.
struct DrawnPart
{
    std::string            kind;
    std::string            name;
    QSizeF                 size;
    std::vector<PrintItem> items;
};

/// The part of @p printable, a template of @p component.
template <class Printable, class Component>
[[nodiscard]] DrawnPart partOf(std::string_view kind, const Component& component,
                               const Printable& printable)
{
    return {.kind  = std::string(kind),
            .name  = component.getName(),
            .size  = QSizeF(printable.getWidth(), printable.getHeight()),
            .items = printable.paintComponent()};
}

/// Whether hole @p a comes before hole @p b in the family's order: by centre x, centre y and
/// radius, each as Float.compare() orders them.
[[nodiscard]] bool isBefore(const Hole& a, const Hole& b)
{
    for (const auto& [first, second] :
         {std::pair{a.centerX, b.centerX}, std::pair{a.centerY, b.centerY},
          std::pair{a.radius, b.radius}})
    {
        const int order =
            MathUtil::javaDoubleCompare(static_cast<double>(first), static_cast<double>(second));
        if (order != 0)
        {
            return order < 0;
        }
    }
    return false;
}

/// The template of @p ring, its holes in the family's order (OpenRocket draws them in a HashSet's):
/// the disc's fill and outline, then a hole's fill, outline and two cross lines per hole.
[[nodiscard]] DrawnPart ringPart(const CenteringRing& ring)
{
    constexpr std::size_t                         kDisc     = 2;
    constexpr std::size_t                         kHole     = 4;
    const std::unique_ptr<PrintableCenteringRing> printable = CenteringRingStrategy::render(ring);
    DrawnPart                                     part = partOf("CENTERING_RING", ring, *printable);
    const std::vector<Hole>&                      holes = printable->getInnerCenterPoints();
    if (part.items.size() != kDisc + (kHole * holes.size()))
    {
        return part;
    }
    std::vector<std::size_t> order;
    order.reserve(holes.size());
    for (std::size_t hole = 0; hole < holes.size(); ++hole)
    {
        order.push_back(hole);
    }
    std::ranges::stable_sort(
        order, [&](std::size_t a, std::size_t b) { return isBefore(holes.at(a), holes.at(b)); });
    const std::vector<PrintItem> drawn = part.items;
    for (std::size_t place = 0; place < order.size(); ++place)
    {
        for (std::size_t item = 0; item < kHole; ++item)
        {
            part.items.at(kDisc + (kHole * place) + item) =
                drawn.at(kDisc + (kHole * order.at(place)) + item);
        }
    }
    return part;
}

/// The parts of @p rocket in the family's order: the nose cones, the transitions, the centering
/// rings, the fin sets of every stage and the fin marking guide.
[[nodiscard]] std::vector<DrawnPart> partsOf(const Rocket& rocket)
{
    std::vector<DrawnPart> parts;
    for (const NoseCone* const cone : QtRocket::Test::noseConesToPrint(rocket))
    {
        parts.push_back(partOf("NOSE_CONE", *cone, *TransitionStrategy::render(*cone)));
    }
    for (const Transition* const transition : QtRocket::Test::transitionsToPrint(rocket))
    {
        parts.push_back(
            partOf("TRANSITION", *transition, *TransitionStrategy::render(*transition)));
    }
    for (const CenteringRing* const ring : CenteringRingStrategy::goDeep(rocket))
    {
        parts.push_back(ringPart(*ring));
    }
    for (const FinSet* const fins : QtRocket::Test::finSetsToPrint(rocket))
    {
        parts.push_back(partOf("FIN_SET", *fins,
                               PrintableFinSet(*fins, PrintSettings::kDefaultTemplateFillColor,
                                               PrintSettings::kDefaultTemplateBorderColor)));
    }
    const FinMarkingGuide guide(rocket);
    parts.push_back({.kind  = "FIN_MARKING_GUIDE",
                     .name  = {},
                     .size  = QSizeF(guide.getWidth(), guide.getHeight()),
                     .items = guide.paintComponent()});
    return parts;
}

/// Success when @p items are the drawing calls @p golden of the family.
[[nodiscard]] ::testing::AssertionResult areTheFamilys(const std::vector<PrintItem>& items,
                                                       const nlohmann::json&         golden)
{
    const std::vector<std::string>      lines = QtRocket::Test::printTemplatesLines(golden);
    const std::vector<std::string_view> views(lines.begin(), lines.end());
    return QtRocket::Test::itemsMatchTranscript(items, views,
                                                QtRocket::Test::kPrintTemplatesTolerance);
}

/// How what is painted of @p items on a page of @p size differs from them, empty for not at all.
[[nodiscard]] std::string paintingDifference(QSizeF size, const std::vector<PrintItem>& items)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        return fonts.error().toString();
    }
    const std::vector<Test::RecordedPaint> records = Test::paintedOn(
        size, [&](QPainter& painter) { PrintItemPainter(*fonts).paint(painter, items); });
    return Test::paintedItemsDifference(records, items);
}

/// The differences of @p design's parts, their drawing calls and what is painted of them, from
/// the family's file of it.
[[nodiscard]] Differences differencesOf(const PrintTemplatesDesign& design)
{
    const Result<nlohmann::json> golden = QtRocket::Test::loadPrintTemplatesFile(design.file);
    if (!golden)
    {
        return {golden.error().message};
    }
    const Result<LoadedDocument> loaded = QtRocket::Test::loadPrintTemplatesDesign(design);
    if (!loaded)
    {
        return {loaded.error().message};
    }
    const std::vector<DrawnPart> parts    = partsOf(loaded->document->getRocket());
    const nlohmann::json         expected = golden->value("parts", nlohmann::json::array());
    if (parts.size() != expected.size())
    {
        return {std::format("{} parts, the family's {}", parts.size(), expected.size())};
    }
    Differences differences;
    for (std::size_t index = 0; index < parts.size(); ++index)
    {
        const DrawnPart&      part = parts.at(index);
        const nlohmann::json& json = expected.at(index);
        const std::string name = std::format("part {} ({} \"{}\")", index, part.kind, part.name);
        if (part.kind != json.value("kind", std::string{}) ||
            part.name != json.value("name", std::string{}))
        {
            differences.push_back(name + " is another one in the family");
            continue;
        }
        if (const ::testing::AssertionResult items =
                areTheFamilys(part.items, json.value("items", nlohmann::json{}));
            !items)
        {
            differences.push_back(std::format("{}: {}", name, items.message()));
        }
        if (const std::string painting = paintingDifference(part.size, part.items);
            !painting.empty())
        {
            differences.push_back(std::format("{} painted: {}", name, painting));
        }
    }
    return differences;
}

class PrintItemPaintGolden : public Gui::Test::GuiTest,
                             public ::testing::WithParamInterface<PrintTemplatesDesign>
{ };

TEST_P(PrintItemPaintGolden, TheTemplatesArePaintedAsOpenRocketDrawsThem)
{
    EXPECT_EQ(differencesOf(GetParam()), Differences{});
}

INSTANTIATE_TEST_SUITE_P(Designs, PrintItemPaintGolden,
                         ::testing::ValuesIn(QtRocket::Test::printTemplatesDesigns()),
                         QtRocket::Test::printTemplatesDesignTestName);

using PrintItemPaintGoldenRule = Gui::Test::GuiTest;

TEST_F(PrintItemPaintGoldenRule, TheRuleIsPaintedAsOpenRocketDrawsIt)
{
    const Result<nlohmann::json> golden = QtRocket::Test::loadPrintTemplatesFile("rule.json");
    ASSERT_TRUE(golden.has_value()) << golden.error().message;
    const Rule                   rule(Rule::Orientation::BOTTOM);
    const std::vector<PrintItem> items = rule.paintComponent();
    EXPECT_TRUE(areTheFamilys(items, golden->value("items", nlohmann::json{})));
    EXPECT_EQ(paintingDifference(QSizeF(rule.getWidth(), rule.getHeight()), items), "");
}

}  // namespace

}  // namespace QtRocket::Gui
