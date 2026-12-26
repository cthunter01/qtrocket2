#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/CenteringRingStrategy.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/FinSetPrintStrategy.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableCenteringRing.h"
#include "QtRocket/print/PrintableComponent.h"
#include "QtRocket/print/PrintableFinSet.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/PrintableNoseCone.h"
#include "QtRocket/print/PrintableTransition.h"
#include "QtRocket/print/Rule.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/print/TransitionStrategy.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintItemTranscript.h"
#include "print/PrintTemplatesGoldens.h"

// The golden family print-templates (tools/openrocket-print/README.md): QtRocket's templates of
// the 16 examples and of the family's synthetic designs (PrintTemplatesGolden), their page layouts
// (PrintTemplatesGoldenLayouts: the examples on Letter, A4 and Letter landscape, the synthetic
// designs on Letter) and the rule against OpenRocket's, made with OpenRocket's own code and
// QtRocket's fixes of OpenRocket bugs 192-198 (the generator applies them: tool fixes). Sizes,
// fields that are ints and the page plans exactly; coordinates within kPrintTemplatesTolerance
// (decision O-M8-4); a centering ring's holes in the family's order (by centre and radius:
// OpenRocket draws them in a HashSet's order, which follows identity hashes).

namespace
{

using QtRocket::CenteringRing;
using QtRocket::FinMarkingGuide;
using QtRocket::FinSet;
using QtRocket::InnerTube;
using QtRocket::IntRectangle;
using QtRocket::LoadedDocument;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::PaperSize;
using QtRocket::PrintableCenteringRing;
using QtRocket::PrintableComponent;
using QtRocket::PrintableFinSet;
using QtRocket::PrintableKind;
using QtRocket::PrintableNoseCone;
using QtRocket::PrintableTransition;
using QtRocket::PrintItem;
using QtRocket::PrintSelection;
using QtRocket::PrintSettings;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::Rule;
using QtRocket::TemplatePrintPlan;
using QtRocket::Transition;
using QtRocket::Test::itemsMatchTranscript;
using QtRocket::Test::kPrintTemplatesTolerance;
using QtRocket::Test::loadPrintTemplatesDesign;
using QtRocket::Test::loadPrintTemplatesFile;
using QtRocket::Test::PrintTemplatesDesign;
using QtRocket::Test::printTemplatesDesigns;
using QtRocket::Test::printTemplatesDesignTestName;
using QtRocket::Test::printTemplatesLines;

namespace CenteringRingStrategy = QtRocket::CenteringRingStrategy;
namespace FinSetPrintStrategy   = QtRocket::FinSetPrintStrategy;
namespace TransitionStrategy    = QtRocket::TransitionStrategy;

using Differences = std::vector<std::string>;

/// The offset the family's "printed" drawings are made at (its manifest's constants).
struct PrintedOffset
{
    int x{0};
    int y{0};
};

[[nodiscard]] PrintedOffset printedOffset()
{
    const Result<nlohmann::json> manifest = loadPrintTemplatesFile("manifest.json");
    if (!manifest)
    {
        return {};
    }
    const nlohmann::json constants = manifest->value("constants", nlohmann::json::object());
    return {.x = constants.value("printedX", 0), .y = constants.value("printedY", 0)};
}

/// "<what>: <difference>" when @p result failed.
void addFailure(Differences& differences, std::string_view what,
                const ::testing::AssertionResult& result)
{
    if (!result)
    {
        differences.push_back(std::format("{}: {}", what, result.message()));
    }
}

/// Whether @p items are the drawing calls of the family's @p lines.
[[nodiscard]] ::testing::AssertionResult itemsAreTheFamilys(const std::vector<PrintItem>& items,
                                                            const nlohmann::json&         lines)
{
    const std::vector<std::string>      text = printTemplatesLines(lines);
    const std::vector<std::string_view> views(text.begin(), text.end());
    return itemsMatchTranscript(items, views, kPrintTemplatesTolerance);
}

// ------------------------------------------------------------------------------------------------
// The parts

/// Whether hole @p a comes before hole @p b in the family's order: by centre x, centre y and
/// radius, each as Float.compare() orders them.
[[nodiscard]] bool holeBefore(const PrintableCenteringRing::Hole& a,
                              const PrintableCenteringRing::Hole& b) noexcept
{
    using QtRocket::MathUtil::javaDoubleCompare;
    if (const int x =
            javaDoubleCompare(static_cast<double>(a.centerX), static_cast<double>(b.centerX));
        x != 0)
    {
        return x < 0;
    }
    if (const int y =
            javaDoubleCompare(static_cast<double>(a.centerY), static_cast<double>(b.centerY));
        y != 0)
    {
        return y < 0;
    }
    return javaDoubleCompare(static_cast<double>(a.radius), static_cast<double>(b.radius)) < 0;
}

/// A ring's drawing (the disc's fill and outline, then a hole's fill, outline and two cross lines
/// per hole in @p ring's order) with the holes in the family's order (holeBefore()).
[[nodiscard]] std::vector<PrintItem> inFamilyOrder(const PrintableCenteringRing& ring,
                                                   std::vector<PrintItem>        items)
{
    const std::vector<PrintableCenteringRing::Hole>& holes = ring.getInnerCenterPoints();
    constexpr std::size_t                            kDisc = 2;
    constexpr std::size_t                            kHole = 4;
    if (items.size() != kDisc + (kHole * holes.size()))
    {
        // Nothing drawn, or another drawing: compared as it is.
        return items;
    }
    std::vector<std::size_t> order(holes.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::ranges::stable_sort(
        order, [&](std::size_t a, std::size_t b) { return holeBefore(holes.at(a), holes.at(b)); });
    std::vector<PrintItem> sorted(items.begin(),
                                  items.begin() + static_cast<std::ptrdiff_t>(kDisc));
    for (const std::size_t hole : order)
    {
        const auto first = items.begin() + static_cast<std::ptrdiff_t>(kDisc + (kHole * hole));
        sorted.insert(sorted.end(), first, first + kHole);
    }
    return sorted;
}

/// QtRocket's part of a design, as the family lists them.
struct MadePart
{
    std::string                         kind;
    const RocketComponent*              component{nullptr};
    std::unique_ptr<PrintableComponent> printable;
    /// A centering ring's printable and its mounts (CenteringRingStrategy::findMotorMount()).
    const PrintableCenteringRing*    ring{nullptr};
    std::vector<const InnerTube*>    mounts;
    std::unique_ptr<FinMarkingGuide> guide;
};

/// The parts of @p rocket in the family's order: the nose cones, transitions and centering rings
/// in the strategies' orders, the fin sets of every stage in FinSetPrintStrategy's, the guide.
[[nodiscard]] std::vector<MadePart> madeParts(const Rocket& rocket)
{
    std::vector<MadePart> parts;
    for (const Transition* const cone : TransitionStrategy::goDeep(rocket, true))
    {
        parts.push_back(MadePart{.kind      = "NOSE_CONE",
                                 .component = cone,
                                 .printable = TransitionStrategy::render(*cone),
                                 .mounts    = {},
                                 .guide     = nullptr});
    }
    for (const Transition* const transition : TransitionStrategy::goDeep(rocket, false))
    {
        parts.push_back(MadePart{.kind      = "TRANSITION",
                                 .component = transition,
                                 .printable = TransitionStrategy::render(*transition),
                                 .mounts    = {},
                                 .guide     = nullptr});
    }
    for (const CenteringRing* const ring : CenteringRingStrategy::goDeep(rocket))
    {
        std::unique_ptr<PrintableCenteringRing> printable = CenteringRingStrategy::render(*ring);
        const PrintableCenteringRing* const     made      = printable.get();
        parts.push_back(MadePart{.kind      = "CENTERING_RING",
                                 .component = ring,
                                 .printable = std::move(printable),
                                 .ring      = made,
                                 .mounts    = CenteringRingStrategy::findMotorMount(*ring),
                                 .guide     = nullptr});
    }
    for (const FinSet* const finSet : FinSetPrintStrategy::goDeep(rocket))
    {
        parts.push_back(MadePart{.kind      = "FIN_SET",
                                 .component = finSet,
                                 .printable = std::make_unique<PrintableFinSet>(
                                     *finSet, PrintSettings::kDefaultTemplateFillColor,
                                     PrintSettings::kDefaultTemplateBorderColor),
                                 .mounts = {},
                                 .guide  = nullptr});
    }
    parts.push_back(MadePart{.kind      = "FIN_MARKING_GUIDE",
                             .printable = nullptr,
                             .mounts    = {},
                             .guide     = std::make_unique<FinMarkingGuide>(rocket)});
    return parts;
}

/// The difference of a number field from the family's, empty when it has none (@p tolerance 0:
/// exactly).
[[nodiscard]] std::string numberFieldDifference(std::string_view name, double actual,
                                                const nlohmann::json& fields, double tolerance)
{
    const std::optional<double> expected =
        fields.contains(name) ? QtRocket::Test::goldenNumber(fields[std::string{name}])
                              : std::nullopt;
    if (!expected || !(std::abs(actual - *expected) <= tolerance))
    {
        return std::format("field {} is {}, the family's {}", name, actual,
                           fields.value(std::string{name}, nlohmann::json{}).dump());
    }
    return {};
}

/// The differences of a nose cone's or transition's fields.
void addTransitionFieldDifferences(const MadePart& part, const nlohmann::json& fields,
                                   Differences& differences)
{
    std::vector<std::string> found;
    if (const auto* const cone = dynamic_cast<const PrintableNoseCone*>(part.printable.get()))
    {
        found.push_back(numberFieldDifference("xOffset", cone->getXOffset(), fields, 0.0));
        found.push_back(
            numberFieldDifference("yOffset", cone->getYOffset(), fields, kPrintTemplatesTolerance));
    }
    else if (const auto* const t = dynamic_cast<const PrintableTransition*>(part.printable.get()))
    {
        // A float: the family's double is the float's value.
        found.push_back(
            numberFieldDifference("theta", static_cast<double>(t->getTheta()), fields, 0.0));
        found.push_back(numberFieldDifference("circleCenterX", t->getCircleCenterX(), fields, 0.0));
        found.push_back(numberFieldDifference("circleCenterY", t->getCircleCenterY(), fields, 0.0));
        found.push_back(numberFieldDifference("tick3X", t->getTick3X(), fields, 0.0));
        found.push_back(numberFieldDifference("tick4X", t->getTick4X(), fields, 0.0));
    }
    for (std::string& difference : found)
    {
        if (!difference.empty())
        {
            differences.push_back(std::move(difference));
        }
    }
}

/// The differences of a centering ring's fields: its mounts' names, its holes in the family's
/// order.
void addRingFieldDifferences(const MadePart& part, const nlohmann::json& fields,
                             Differences& differences)
{
    std::vector<std::string> mounts;
    mounts.reserve(part.mounts.size());
    for (const InnerTube* const mount : part.mounts)
    {
        mounts.push_back(mount->getName());
    }
    if (mounts != fields.value("mounts", std::vector<std::string>{}))
    {
        differences.push_back("other mounts than " +
                              fields.value("mounts", nlohmann::json{}).dump());
    }
    std::vector<PrintableCenteringRing::Hole> holes = part.ring->getInnerCenterPoints();
    std::ranges::stable_sort(holes, holeBefore);
    const nlohmann::json expected = fields.value("holes", nlohmann::json::array());
    if (holes.size() != expected.size())
    {
        differences.push_back(
            std::format("{} holes, the family's {}", holes.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < holes.size(); ++i)
    {
        const nlohmann::json hole = nlohmann::json::object(
            {{"x", expected[i].at(0)}, {"y", expected[i].at(1)}, {"r", expected[i].at(2)}});
        for (const auto& [name, value] : {std::pair{"x", static_cast<double>(holes[i].centerX)},
                                          std::pair{"y", static_cast<double>(holes[i].centerY)},
                                          std::pair{"r", static_cast<double>(holes[i].radius)}})
        {
            std::string difference =
                numberFieldDifference(name, value, hole, kPrintTemplatesTolerance);
            if (!difference.empty())
            {
                differences.push_back(std::format("hole {}: {}", i, difference));
            }
        }
    }
}

/// The differences of a fin template's fields.
void addFinSetFieldDifferences(const MadePart& part, const nlohmann::json& fields,
                               Differences& differences)
{
    const auto& fins = dynamic_cast<const PrintableFinSet&>(*part.printable);
    for (std::string difference : {numberFieldDifference("minX", fins.getMinX(), fields, 0.0),
                                   numberFieldDifference("minY", fins.getMinY(), fields, 0.0)})
    {
        if (!difference.empty())
        {
            differences.push_back(std::move(difference));
        }
    }
}

/// The differences of a template's drawings: at (0, 0) and printed at @p offset.
void addTemplateDrawingDifferences(const MadePart& part, const nlohmann::json& expected,
                                   PrintedOffset offset, Differences& differences)
{
    PrintableComponent&    printable = *part.printable;
    std::vector<PrintItem> items     = printable.paintComponent();
    printable.setPrintOffset(offset.x, offset.y);
    std::vector<PrintItem> printed = printable.print();
    if (part.ring != nullptr)
    {
        items   = inFamilyOrder(*part.ring, std::move(items));
        printed = inFamilyOrder(*part.ring, std::move(printed));
    }
    addFailure(differences, "items",
               itemsAreTheFamilys(items, expected.value("items", nlohmann::json{})));
    const nlohmann::json at = expected.value("printed", nlohmann::json::object());
    if (at.value("x", -1) != offset.x || at.value("y", -1) != offset.y)
    {
        differences.emplace_back("printed at another offset");
    }
    addFailure(differences, "printed",
               itemsAreTheFamilys(printed, at.value("items", nlohmann::json{})));
}

/// The differences of a template part from the family's @p expected.
[[nodiscard]] Differences templateDifferences(const MadePart& part, const nlohmann::json& expected,
                                              PrintedOffset offset)
{
    Differences               differences;
    const PrintableComponent& printable = *part.printable;
    if (part.component->getName() != expected.value("name", std::string{}) ||
        part.component->getStageNumber() != expected.value("stage", -1))
    {
        differences.push_back(std::format("the component \"{}\" of stage {}",
                                          part.component->getName(),
                                          part.component->getStageNumber()));
    }
    if (printable.getWidth() != expected.value("width", -1) ||
        printable.getHeight() != expected.value("height", -1))
    {
        differences.push_back(
            std::format("the size {} x {}", printable.getWidth(), printable.getHeight()));
    }
    const nlohmann::json fields = expected.value("fields", nlohmann::json::object());
    if (part.kind == "CENTERING_RING")
    {
        addRingFieldDifferences(part, fields, differences);
    }
    else if (part.kind == "FIN_SET")
    {
        addFinSetFieldDifferences(part, fields, differences);
    }
    else
    {
        addTransitionFieldDifferences(part, fields, differences);
    }
    addTemplateDrawingDifferences(part, expected, offset, differences);
    return differences;
}

/// The differences of the fin marking guide from the family's @p expected.
[[nodiscard]] Differences guideDifferences(const FinMarkingGuide& guide,
                                           const nlohmann::json&  expected)
{
    Differences differences;
    if (guide.getWidth() != expected.value("width", -1) ||
        guide.getHeight() != expected.value("height", -1))
    {
        differences.push_back(std::format("the size {} x {}", guide.getWidth(), guide.getHeight()));
    }
    addFailure(
        differences, "items",
        itemsAreTheFamilys(guide.paintComponent(), expected.value("items", nlohmann::json{})));
    const nlohmann::json at = expected.value("printed", nlohmann::json::object());
    addFailure(differences, "printed",
               itemsAreTheFamilys(guide.print(), at.value("items", nlohmann::json{})));
    return differences;
}

/// The differences of @p rocket's parts from the family's @p expected, each named by its part.
[[nodiscard]] Differences partsDifferences(const Rocket& rocket, const nlohmann::json& expected)
{
    Differences                 differences;
    const std::vector<MadePart> parts  = madeParts(rocket);
    const PrintedOffset         offset = printedOffset();
    if (parts.size() != expected.size())
    {
        differences.push_back(
            std::format("{} parts, the family's {}", parts.size(), expected.size()));
        return differences;
    }
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        const MadePart&       part = parts[i];
        const nlohmann::json& json = expected[i];
        if (part.kind != json.value("kind", std::string{}))
        {
            differences.push_back(std::format("part {} is a {}", i, part.kind));
            continue;
        }
        const Differences found = part.guide != nullptr ? guideDifferences(*part.guide, json)
                                                        : templateDifferences(part, json, offset);
        for (const std::string& difference : found)
        {
            differences.push_back(std::format("part {} ({} \"{}\"): {}", i, part.kind,
                                              json.value("name", std::string{}), difference));
        }
    }
    return differences;
}

// ------------------------------------------------------------------------------------------------
// The page layouts

[[nodiscard]] std::string_view partKindName(TemplatePrintPlan::PartKind kind) noexcept
{
    switch (kind)
    {
        case TemplatePrintPlan::PartKind::NOSE_CONE:
            return "NOSE_CONE";
        case TemplatePrintPlan::PartKind::TRANSITION:
            return "TRANSITION";
        case TemplatePrintPlan::PartKind::CENTERING_RING:
            return "CENTERING_RING";
        case TemplatePrintPlan::PartKind::FIN_SET:
            return "FIN_SET";
        case TemplatePrintPlan::PartKind::FIN_MARKING_GUIDE:
            return "FIN_MARKING_GUIDE";
        case TemplatePrintPlan::PartKind::RULE:
            return "RULE";
    }
    return "?";
}

[[nodiscard]] std::string_view pageKindName(TemplatePrintPlan::PageKind kind) noexcept
{
    switch (kind)
    {
        case TemplatePrintPlan::PageKind::TILE:
            return "TILE";
        case TemplatePrintPlan::PageKind::ONE_PAGE:
            return "ONE_PAGE";
        case TemplatePrintPlan::PageKind::PAGE_FIT:
            return "PAGE_FIT";
        case TemplatePrintPlan::PageKind::REPORT:
            return "REPORT";
    }
    return "?";
}

/// The items the family's layouts print (the print dialog's tree with every template ticked and
/// "Show by stage" on): the nose cone, transition and centering ring templates, the fin templates
/// of every stage of getStageList(), the fin marking guide.
[[nodiscard]] PrintSelection templateSelection(const Rocket& rocket)
{
    PrintSelection selection;
    selection.add(std::nullopt, PrintableKind::NOSE_CONE_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::TRANSITION_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::CENTERING_RING_TEMPLATE);
    for (const QtRocket::AxialStage* const stage : rocket.getStageList())
    {
        selection.add(stage->getStageNumber(), PrintableKind::FIN_TEMPLATE);
    }
    selection.add(std::nullopt, PrintableKind::FIN_MARKING_GUIDE);
    return selection;
}

/// A placement as the family writes it.
[[nodiscard]] nlohmann::json placementJson(const TemplatePrintPlan::Placement& placement)
{
    nlohmann::json json = {{"part", placement.part}, {"x", placement.x}, {"y", placement.y}};
    if (placement.crop.has_value())
    {
        const IntRectangle& crop = *placement.crop;
        json["crop"]             = {crop.x, crop.y, crop.width, crop.height};
    }
    return json;
}

/// A section's item as the family writes it: its kind's name, or null for the page-fit pages.
[[nodiscard]] nlohmann::json itemJson(const std::optional<PrintableKind>& item)
{
    if (!item.has_value())
    {
        return nullptr;
    }
    return QtRocket::printableKindName(*item);
}

/// The sections of @p plan as the family writes them.
[[nodiscard]] nlohmann::json sectionsJson(const TemplatePrintPlan& plan)
{
    nlohmann::json sections = nlohmann::json::array();
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        nlohmann::json pages = nlohmann::json::array();
        for (const TemplatePrintPlan::Page& page : section.pages)
        {
            nlohmann::json placements = nlohmann::json::array();
            for (const TemplatePrintPlan::Placement& placement : page.placements)
            {
                placements.push_back(placementJson(placement));
            }
            pages.push_back({{"kind", pageKindName(page.kind)}, {"placements", placements}});
        }
        sections.push_back({{"item", itemJson(section.item)}, {"pages", pages}});
    }
    return sections;
}

/// The parts of @p plan as the family writes them.
[[nodiscard]] nlohmann::json partsJson(const TemplatePrintPlan& plan)
{
    nlohmann::json parts = nlohmann::json::array();
    for (const TemplatePrintPlan::Part& part : plan.getParts())
    {
        parts.push_back({{"kind", partKindName(part.kind)},
                         {"name", part.componentName},
                         {"width", part.width},
                         {"height", part.height}});
    }
    return parts;
}

/// The differences of @p rocket's plan on the family's @p layout's paper from it.
[[nodiscard]] Differences layoutDifferences(const Rocket& rocket, const nlohmann::json& layout)
{
    const std::string              name = std::format("{} {}", layout.value("paper", std::string{}),
                                                      layout.value("orientation", std::string{}));
    const std::optional<PaperSize> paper =
        QtRocket::paperSizeFromName(layout.value("paper", std::string{}));
    const std::optional<PaperOrientation> orientation =
        QtRocket::paperOrientationFromName(layout.value("orientation", std::string{}));
    if (!paper || !orientation)
    {
        return {name + ": not a paper"};
    }
    PrintSettings settings(*paper);
    settings.setPaperOrientation(*orientation);
    const Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(rocket, templateSelection(rocket), settings);
    if (!plan)
    {
        return {name + ": " + plan.error().message};
    }
    Differences     differences;
    const PageSize& page = plan->getPageSize();
    if (static_cast<double>(page.width) != layout.value("pageWidth", 0.0) ||
        static_cast<double>(page.height) != layout.value("pageHeight", 0.0))
    {
        differences.push_back(std::format("{}: the page {} x {}", name, page.width, page.height));
    }
    if (const nlohmann::json parts = partsJson(*plan);
        parts != layout.value("parts", nlohmann::json{}))
    {
        differences.push_back(std::format("{}: the parts {}", name, parts.dump()));
    }
    if (const nlohmann::json sections = sectionsJson(*plan);
        sections != layout.value("sections", nlohmann::json{}))
    {
        differences.push_back(std::format("{}: the sections {}", name, sections.dump()));
    }
    if (plan->getPageCount() != layout.value("pageCount", std::size_t{0}))
    {
        differences.push_back(std::format("{}: {} pages", name, plan->getPageCount()));
    }
    return differences;
}

/// The differences of @p rocket's plans from the family's @p layouts.
[[nodiscard]] Differences layoutsDifferences(const Rocket& rocket, const nlohmann::json& layouts)
{
    Differences differences;
    for (const nlohmann::json& layout : layouts)
    {
        for (std::string& difference : layoutDifferences(rocket, layout))
        {
            differences.push_back(std::move(difference));
        }
    }
    return differences;
}

// ------------------------------------------------------------------------------------------------
// The tests

/// The differences of @p design from the family's: of its parts (@p layouts false) or its page
/// layouts; the error when its file or its design does not load.
[[nodiscard]] Differences designDifferences(const PrintTemplatesDesign& design, bool layouts)
{
    const Result<nlohmann::json> golden = loadPrintTemplatesFile(design.file);
    if (!golden)
    {
        return {golden.error().message};
    }
    const Result<LoadedDocument> loaded = loadPrintTemplatesDesign(design);
    if (!loaded)
    {
        return {loaded.error().message};
    }
    const Rocket& rocket = loaded->document->getRocket();
    return layouts ? layoutsDifferences(rocket, golden->value("layouts", nlohmann::json::array()))
                   : partsDifferences(rocket, golden->value("parts", nlohmann::json::array()));
}

class PrintTemplatesGolden : public ::testing::TestWithParam<PrintTemplatesDesign>
{ };

TEST_P(PrintTemplatesGolden, TheTemplatesAreOpenRockets)
{
    EXPECT_EQ(designDifferences(GetParam(), false), Differences{});
}

INSTANTIATE_TEST_SUITE_P(Designs, PrintTemplatesGolden,
                         ::testing::ValuesIn(printTemplatesDesigns()),
                         printTemplatesDesignTestName);

class PrintTemplatesGoldenLayouts : public ::testing::TestWithParam<PrintTemplatesDesign>
{ };

TEST_P(PrintTemplatesGoldenLayouts, ThePagesAreOpenRockets)
{
    EXPECT_EQ(designDifferences(GetParam(), true), Differences{});
}

INSTANTIATE_TEST_SUITE_P(Designs, PrintTemplatesGoldenLayouts,
                         ::testing::ValuesIn(printTemplatesDesigns()),
                         printTemplatesDesignTestName);

TEST(PrintTemplatesGoldenRule, IsOpenRockets)
{
    const Result<nlohmann::json> golden = loadPrintTemplatesFile("rule.json");
    ASSERT_TRUE(golden.has_value()) << golden.error().message;
    Rule rule(Rule::Orientation::BOTTOM);
    EXPECT_EQ(rule.getWidth(), golden->value("width", -1));
    EXPECT_EQ(rule.getHeight(), golden->value("height", -1));
    EXPECT_TRUE(
        itemsAreTheFamilys(rule.paintComponent(), golden->value("items", nlohmann::json{})));
    const PrintedOffset  offset  = printedOffset();
    const nlohmann::json printed = golden->value("printed", nlohmann::json::object());
    rule.setPrintOffset(offset.x, offset.y);
    EXPECT_TRUE(itemsAreTheFamilys(rule.print(), printed.value("items", nlohmann::json{})));
}

/// The names of the designs of @p kind, in the manifest's order.
[[nodiscard]] std::vector<std::string> designNames(std::string_view kind)
{
    std::vector<std::string> names;
    for (const PrintTemplatesDesign& design : printTemplatesDesigns())
    {
        if (design.kind == kind)
        {
            names.push_back(design.name);
        }
    }
    return names;
}

TEST(PrintTemplatesGoldenTables, HoldTheExamplesAndTheSyntheticDesigns)
{
    std::vector<std::string> examples;
    for (const QtRocket::Test::GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        examples.push_back(example.name);
    }
    EXPECT_EQ(designNames("example"), examples);
    EXPECT_EQ(
        designNames("synthetic"),
        (std::vector<std::string>{"edge-nosecones", "edge-transitions", "edge-fins", "edge-rings",
                                  "fmg-three-tubes", "fmg-attachments", "big-parts"}));
}

TEST(PrintTemplatesGoldenTables, AreOfTheGoldensCommit)
{
    const Result<nlohmann::json> manifest = loadPrintTemplatesFile("manifest.json");
    ASSERT_TRUE(manifest.has_value()) << manifest.error().message;
    const auto goldens = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value()) << goldens.error().message;
    const nlohmann::json openrocket = manifest->value("openrocket", nlohmann::json::object());
    EXPECT_EQ(openrocket.value("commit", std::string{}), goldens->openrocketCommit);
    EXPECT_FALSE(openrocket.value("dirty", true));
}

/// The bugs of the files' "toolFixes" with at least one value.
[[nodiscard]] std::set<std::string> bugsWithValues()
{
    std::set<std::string> bugs;
    for (const PrintTemplatesDesign& design : printTemplatesDesigns())
    {
        const Result<nlohmann::json> golden = loadPrintTemplatesFile(design.file);
        if (!golden)
        {
            continue;
        }
        for (const nlohmann::json& fix : golden->value("toolFixes", nlohmann::json::array()))
        {
            if (!fix.value("values", nlohmann::json::array()).empty())
            {
                bugs.insert(fix.value("bug", std::string{}));
            }
        }
    }
    return bugs;
}

TEST(PrintTemplatesGoldenTables, ApplyEveryFixOfTheTemplatesAndChangeSomethingWithEach)
{
    // QtRocket's fixes of OpenRocket bugs 192-198 (plan section 15.4), each made by the generator
    // and changing at least one record of the family.
    const std::set<std::string>  fixes{"192", "193", "194", "195", "196", "197", "198"};
    const Result<nlohmann::json> manifest = loadPrintTemplatesFile("manifest.json");
    ASSERT_TRUE(manifest.has_value()) << manifest.error().message;
    std::set<std::string> listed;
    for (const nlohmann::json& fix : manifest->value("toolFixes", nlohmann::json::array()))
    {
        listed.insert(fix.value("bug", std::string{}));
    }
    EXPECT_EQ(listed, fixes);
    EXPECT_EQ(bugsWithValues(), fixes);
}

}  // namespace
