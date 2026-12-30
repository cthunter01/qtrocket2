#include "QtRocket/print/PartsDetail.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PartsDetailIconSizes.h"
#include "QtRocket/print/PartsDetailTexts.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/DesignReportTestSupport.h"
#include "print/PrintReportGoldens.h"
#include "print/PrintedDesignState.h"
#include "print/ReportLayoutProbeTranscript.h"
#include "unit/DefaultUnitsGuard.h"

// PartsDetail: the parts detail's model, OpenRocket's PartsDetailVisitorStrategy without the
// defects QtRocket does not port. The golden family print-report compares its pages with
// OpenRocket's (parts_detail_golden_tests.cpp); these tests say what each rule is, on the
// family's designs and on designs made here.
//
// The defects, each where its rule is made:
// - OpenRocket bug 232: The parts detail ignores the stage selection.
// - OpenRocket bug 235: Printing switches the application to the light theme and can leave it
//   there; the parts detail's icons follow the theme.

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::ComponentKind;
using QtRocket::ErrorCode;
using QtRocket::InnerTube;
using QtRocket::kAllComponentKinds;
using QtRocket::LoadedDocument;
using QtRocket::MassComponent;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::PageSize;
using QtRocket::ParallelStage;
using QtRocket::PartsDetail;
using QtRocket::PartsDetailIconSize;
using QtRocket::partsDetailIconSize;
using QtRocket::PartsDetailTexts;
using QtRocket::PodSet;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::ReportFlow;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::TransitionShape;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::designReportLetter;
using QtRocket::Test::designReportTextOrigin;
using QtRocket::Test::designReportTextsOf;
using QtRocket::Test::editAPart;
using QtRocket::Test::kPrintReportPartsDetail;
using QtRocket::Test::leavesTheDesignAsItWas;
using QtRocket::Test::loadPrintReportDesign;
using QtRocket::Test::PrintReportCase;
using QtRocket::Test::printReportCases;
using QtRocket::Test::storesAnOldStatus;

using Texts = std::vector<std::string>;

/// The names of the family's cases the tests print: every kind of part on three stages with a
/// pod set and a booster set; an example of three stages in a row; one with a booster set below
/// its sustainer; and one loaded with the examples' presets.
constexpr std::string_view kEveryKind       = "parts-every-kind";
constexpr std::string_view kThreeStages     = "example-three-stage-low-power-rocket";
constexpr std::string_view kParallelBooster = "example-parallel-booster-staging";
constexpr std::string_view kPresets         = "parts-presets";
/// The design of kPresets, loaded without presets.
constexpr std::string_view kPresetsDesignWithoutPresets =
    "example-pods-powered-with-recovery-deployment";

/// Where the grid's second column starts on Letter: a seventh of the page between its margins
/// right of the left margin.
constexpr double kNameColumn = 36.0 + (540.0 / 7.0);
/// A cell's padding.
constexpr double kPadding = 2.0;
/// How near a position is to what the rules give: the positions are sums of floats.
constexpr double kNear = 1e-3;

/// The family's parts detail case @p name, or after a failure of the current test an empty one.
[[nodiscard]] PrintReportCase partsDetailCaseNamed(std::string_view name)
{
    for (const PrintReportCase& reportCase : printReportCases(kPrintReportPartsDetail))
    {
        if (reportCase.name == name)
        {
            return reportCase;
        }
    }
    ADD_FAILURE() << "no parts detail case " << name;
    return {};
}

/// The parts detail of @p rocket on Letter with the bundled font's widths.
[[nodiscard]] Result<PartsDetail> letterPartsDetailOf(const Rocket&           rocket,
                                                      const std::set<int>&    stages,
                                                      const PartsDetailTexts& texts = {})
{
    return PartsDetail::create(rocket, stages, designReportLetter(), bundledReportMeasurer(),
                               texts);
}

/// The parts detail of the design of the family's case @p name on Letter, with the stages
/// @p stages ticked; an Error when the design does not load.
[[nodiscard]] Result<PartsDetail> letterPartsDetailOfDesign(std::string_view        name,
                                                            const std::set<int>&    stages,
                                                            const PartsDetailTexts& texts = {})
{
    const Result<LoadedDocument> loaded = loadPrintReportDesign(partsDetailCaseNamed(name));
    if (!loaded.has_value())
    {
        return std::unexpected(loaded.error());
    }
    return letterPartsDetailOf(loaded->document->getRocket(), stages, texts);
}

/// The texts of the parts detail of the design of the case @p name with the stages @p stages;
/// one text naming the failure when there is no report.
[[nodiscard]] Texts printedTextsOf(std::string_view name, const std::set<int>& stages,
                                   const PartsDetailTexts& texts = {})
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(name, stages, texts);
    if (!report.has_value())
    {
        ADD_FAILURE() << report.error().toString();
        return {report.error().toString()};
    }
    return designReportTextsOf(report->pages());
}

/// The items of every page of @p report, in their order.
[[nodiscard]] std::vector<PrintItem> itemsOf(const PartsDetail& report)
{
    std::vector<PrintItem> items;
    for (const std::vector<PrintItem>& page : report.pages())
    {
        items.insert(items.end(), page.begin(), page.end());
    }
    return items;
}

/// The texts of @p texts that begin with @p prefix.
[[nodiscard]] Texts startingWith(const Texts& texts, std::string_view prefix)
{
    Texts found;
    for (const std::string& text : texts)
    {
        if (text.starts_with(prefix))
        {
            found.push_back(text);
        }
    }
    return found;
}

/// The lines of the assemblies among @p texts: a stage's, a pod set's, a booster set's.
[[nodiscard]] Texts assemblyLinesOf(const Texts& texts)
{
    Texts lines;
    for (const std::string& text : texts)
    {
        if (text.starts_with("Stage: ") || text.starts_with("Pod Set: ") ||
            text.starts_with("Booster Set: "))
        {
            lines.push_back(text);
        }
    }
    return lines;
}

/// How many of @p texts are @p text.
[[nodiscard]] std::size_t countOf(const Texts& texts, std::string_view text)
{
    return static_cast<std::size_t>(std::ranges::count(texts, text));
}

/// The texts of @p texts and @p more together, sorted.
[[nodiscard]] Texts sortedTogether(Texts texts, const Texts& more)
{
    texts.reserve(texts.size() + more.size());
    for (const std::string& text : more)
    {
        texts.push_back(text);
    }
    std::ranges::sort(texts);
    return texts;
}

/// The ICON items of @p items.
[[nodiscard]] std::vector<PrintItem> iconsOf(std::span<const PrintItem> items)
{
    std::vector<PrintItem> icons;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::ICON)
        {
            icons.push_back(item);
        }
    }
    return icons;
}

/// The first TEXT item of @p items whose text is @p text; after a failure of the current test
/// when there is none, a text without characters at (-1, -1).
[[nodiscard]] PrintItem textItem(std::span<const PrintItem> items, std::string_view text)
{
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.textString() == text)
        {
            return item;
        }
    }
    ADD_FAILURE() << "no text \"" << text << "\"";
    return PrintItem::reportText({}, {-1.0, -1.0}, 0.0F, false, Color::black(), 0.0F);
}

/// The texts of @p items on the baseline @p y that begin with @p prefix.
[[nodiscard]] Texts textsOnTheBaseline(std::span<const PrintItem> items, double y,
                                       std::string_view prefix)
{
    Texts found;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && std::abs(item.origin().y - y) < kNear &&
            item.textString().starts_with(prefix))
        {
            found.emplace_back(item.textString());
        }
    }
    return found;
}

/// How many of @p texts begin with @p prefix and end with @p suffix.
[[nodiscard]] std::size_t endingWith(const Texts& texts, std::string_view prefix,
                                     std::string_view suffix)
{
    return static_cast<std::size_t>(std::ranges::count_if(texts, [&](const std::string& text) {
        return text.starts_with(prefix) && text.ends_with(suffix);
    }));
}

/// The texts on the baseline @p y of the first page of the parts detail of the design of the
/// case @p name with every stage; none after a failure of the current test.
[[nodiscard]] Texts textsOnTheBaselineOf(std::string_view name, double y)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(name, {0, 1, 2});
    if (!report.has_value())
    {
        ADD_FAILURE() << report.error().toString();
        return {};
    }
    return textsOnTheBaseline(report->pages().front(), y, "");
}

/// The texts of the parts detail of kEveryKind with every stage, lengths in centimetres whatever
/// the default unit of the moment, which is afterwards as it was.
[[nodiscard]] Texts printedTextsOfEveryKindInCentimetres()
{
    const std::string unit = unitGroup(UnitGroupId::LENGTH).getDefaultUnit().getUnit();
    EXPECT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("cm"));
    Texts texts = printedTextsOf(kEveryKind, {0, 1, 2});
    EXPECT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit(unit));
    return texts;
}

/// The labels of @p texts, in the order of the struct.
[[nodiscard]] std::array<std::string, 13> labelsOf(const PartsDetailTexts& texts)
{
    return {texts.lines,      texts.mass,        texts.len,         texts.thick,
            texts.inner,      texts.diameter,    texts.outer,       texts.width,
            texts.length,     texts.shroudLines, texts.aftDiameter, texts.foreDiameter,
            texts.partsDetail};
}

/// Texts that are not OpenRocket's, none longer than OpenRocket's own (a longer label would
/// wrap in its cell, and a line's end loses its blank): each label with letters of its own,
/// each of the two names through a function that marks it.
[[nodiscard]] PartsDetailTexts otherTexts()
{
    PartsDetailTexts texts;
    texts.lines             = "Zahl: ";
    texts.mass              = "Gew.: ";
    texts.len               = "L\xC3\xA4nge: ";
    texts.thick             = "Dicke: ";
    texts.inner             = "i. ";
    texts.diameter          = "Dm.";
    texts.outer             = "a.";
    texts.width             = "Quer";
    texts.length            = "Band";
    texts.shroudLines       = "Fangleinen";
    texts.aftDiameter       = "Hinten: ";
    texts.foreDiameter      = "Vorn: ";
    texts.partsDetail       = "Die Teile";
    texts.componentTypeName = [](const RocketComponent& component) {
        return "Art " + component.getComponentName();
    };
    texts.shapeName = [](TransitionShape shape) {
        return "Form " + std::string(displayName(shape));
    };
    return texts;
}

/// The labels of @p wanted that no text of @p printed begins with.
[[nodiscard]] Texts labelsMissingFrom(const Texts& printed, std::span<const std::string> wanted)
{
    Texts missing;
    for (const std::string& label : wanted)
    {
        if (startingWith(printed, label).empty())
        {
            missing.push_back(label);
        }
    }
    return missing;
}

/// The labels of @p unwanted that a text of @p printed begins with.
[[nodiscard]] Texts labelsFoundIn(const Texts& printed, std::span<const std::string> unwanted)
{
    Texts found;
    for (const std::string& label : unwanted)
    {
        if (!startingWith(printed, label).empty())
        {
            found.push_back(label);
        }
    }
    return found;
}

/// Success when a parts detail of the design of the case @p name fires no change event and leaves
/// the design as it was (leavesTheDesignAsItWas()); with @p edited the design is edited after it
/// was loaded, so that its simulations' stored statuses are not what Simulation::getStatus()
/// finds.
[[nodiscard]] ::testing::AssertionResult aPartsDetailChangesNothingOf(std::string_view name,
                                                                      bool             edited)
{
    const PrintReportCase        reportCase = partsDetailCaseNamed(name);
    const Result<LoadedDocument> loaded     = loadPrintReportDesign(reportCase);
    if (!loaded.has_value())
    {
        return ::testing::AssertionFailure() << loaded.error().toString();
    }
    OpenRocketDocument& document = *loaded->document;
    if (edited)
    {
        editAPart(document);
    }
    const std::set<int>              stages(reportCase.stages.begin(), reportCase.stages.end());
    const ::testing::AssertionResult unchanged = leavesTheDesignAsItWas(
        document, [&] { return letterPartsDetailOf(document.getRocket(), stages); });
    if (unchanged && edited && !storesAnOldStatus(document))
    {
        return ::testing::AssertionFailure() << name << " stores no status a report could renew";
    }
    return unchanged;
}

/// The kinds, by their class names, whose icon in @p icons is not PartsDetail::kIconScale of the
/// pixel size the table has for it. (Names, here and below: GCC's -Wnull-dereference misreads a
/// comparison of two vectors of an enum at -O3.)
[[nodiscard]] Texts kindsWithAnotherBox(std::span<const PrintItem> icons)
{
    Texts wrong;
    for (const PrintItem& icon : icons)
    {
        const std::optional<PartsDetailIconSize> pixels = partsDetailIconSize(icon.iconKind());
        const bool                               same =
            pixels.has_value() &&
            icon.bounds().width ==
                static_cast<double>(static_cast<float>(pixels->width) * PartsDetail::kIconScale) &&
            icon.bounds().height ==
                static_cast<double>(static_cast<float>(pixels->height) * PartsDetail::kIconScale);
        if (!same)
        {
            wrong.emplace_back(className(icon.iconKind()));
        }
    }
    return wrong;
}

/// The kinds of @p icons by their class names, each once, in the order of ComponentKind.
[[nodiscard]] Texts kindsOf(std::span<const PrintItem> icons)
{
    Texts kinds;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (std::ranges::any_of(icons,
                                [kind](const PrintItem& icon) { return icon.iconKind() == kind; }))
        {
            kinds.emplace_back(className(kind));
        }
    }
    return kinds;
}

/// The kinds the table has no size for, by their class names.
[[nodiscard]] Texts kindsWithoutASize()
{
    Texts kinds;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (!partsDetailIconSize(kind).has_value())
        {
            kinds.emplace_back(className(kind));
        }
    }
    return kinds;
}

/// The kinds whose size in the table is @p size, by their class names.
[[nodiscard]] Texts kindsOfSize(PartsDetailIconSize size)
{
    Texts kinds;
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (partsDetailIconSize(kind) == size)
        {
            kinds.emplace_back(className(kind));
        }
    }
    return kinds;
}

/// True when an icon of @p icons stands beside the baseline @p y: its box holds it.
[[nodiscard]] bool anIconIsBeside(std::span<const PrintItem> icons, double y)
{
    return std::ranges::any_of(icons, [y](const PrintItem& icon) {
        return icon.bounds().y <= y && y <= icon.bounds().y + icon.bounds().height;
    });
}

/// The "Thick: " texts of @p items that have a "Len: " text on their baseline.
[[nodiscard]] Texts thicknessesWithALength(std::span<const PrintItem> items)
{
    Texts found;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.textString().starts_with("Thick: ") &&
            !textsOnTheBaseline(items, item.origin().y, "Len: ").empty())
        {
            found.emplace_back(item.textString());
        }
    }
    return found;
}

/// True when @p page has no parts detail, by an Error of the code INVALID_ARGUMENT.
[[nodiscard]] bool isRefused(const PageSize& page)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const Result<PartsDetail> report =
        PartsDetail::create(document->getRocket(), {0}, page, bundledReportMeasurer());
    return !report.has_value() && report.error().code == ErrorCode::INVALID_ARGUMENT;
}

/// A new design whose one stage is named "First" and has no part, with a second stage "Second"
/// that has none either and a third, "Third", with a body tube "Tube".
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designOfStagesWithoutParts()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    Rocket&                             rocket   = document->getRocket();
    rocket.getStage(0)->setName("First");
    rocket.addChild(std::make_unique<AxialStage>()).setName("Second");
    AxialStage& third = rocket.addChild(std::make_unique<AxialStage>());
    third.setName("Third");
    third.addChild(std::make_unique<BodyTube>(0.3, 0.02)).setName("Tube");
    return document;
}

/// A new design whose stage has a body tube "Tube" with, in this order, a mass "Before", a pod
/// set "Pods" holding a body tube "Pod tube", and an inner tube "After".
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designWithAPartAfterAPodSet()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    AxialStage&                         stage    = *document->getRocket().getStage(0);
    stage.setName("Stage");
    BodyTube& tube = stage.addChild(std::make_unique<BodyTube>(0.3, 0.02));
    tube.setName("Tube");
    tube.addChild(std::make_unique<MassComponent>(0.02, 0.01, 0.005)).setName("Before");
    PodSet& pods = tube.addChild(std::make_unique<PodSet>());
    pods.setName("Pods");
    pods.addChild(std::make_unique<BodyTube>(0.1, 0.01)).setName("Pod tube");
    tube.addChild(std::make_unique<InnerTube>()).setName("After");
    return document;
}

/// Adds to @p tube a booster set @p name with a body tube called @p name and " tube", and returns
/// that tube.
BodyTube& addBoosterSetTo(BodyTube& tube, const std::string& name)
{
    ParallelStage& boosters = tube.addChild(std::make_unique<ParallelStage>());
    boosters.setName(name);
    BodyTube& boosterTube = boosters.addChild(std::make_unique<BodyTube>(0.1, 0.01));
    boosterTube.setName(name + " tube");
    return boosterTube;
}

/// A new design whose stage "Core" (0) has a body tube that carries a booster set "Outer" (1),
/// whose own tube carries a booster set "Inner" (2), and a pod set "Pods", whose tube carries a
/// booster set "On a pod" (3).
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designOfNestedBoosterSets()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    AxialStage&                         core     = *document->getRocket().getStage(0);
    core.setName("Core");
    BodyTube& tube = core.addChild(std::make_unique<BodyTube>(0.3, 0.02));
    tube.setName("Core tube");
    addBoosterSetTo(addBoosterSetTo(tube, "Outer"), "Inner");
    PodSet& pods = tube.addChild(std::make_unique<PodSet>());
    pods.setName("Pods");
    BodyTube& podTube = pods.addChild(std::make_unique<BodyTube>(0.1, 0.01));
    podTube.setName("Pod tube");
    addBoosterSetTo(podTube, "On a pod");
    return document;
}

/// designOfNestedBoosterSets() with more below it: behind "Inner", the tube of "Outer" carries a
/// pod set "B pods", whose tube "B tube" carries a booster set "Deep", and an inner tube "Behind";
/// the core's tube ends with an inner tube "Last", behind its pod set.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designOfFiveBranchingStages()
{
    std::unique_ptr<OpenRocketDocument> document = designOfNestedBoosterSets();
    AxialStage&                         core     = *document->getRocket().getStage(0);
    AxialStage&                         outer    = *document->getRocket().getStage(1);
    RocketComponent&                    tube     = outer.getChild(0);
    PodSet&                             pods     = tube.addChild(std::make_unique<PodSet>());
    pods.setName("B pods");
    BodyTube& podTube = pods.addChild(std::make_unique<BodyTube>(0.1, 0.01));
    podTube.setName("B tube");
    addBoosterSetTo(podTube, "Deep");
    tube.addChild(std::make_unique<InnerTube>()).setName("Behind");
    core.getChild(0).addChild(std::make_unique<InnerTube>()).setName("Last");
    return document;
}

/// True for a component whose text in the report is a line of its own: a stage, a booster set or a
/// pod set.
[[nodiscard]] bool isAssembly(const RocketComponent& component)
{
    return dynamic_cast<const AxialStage*>(&component) != nullptr ||
           dynamic_cast<const PodSet*>(&component) != nullptr;
}

/// The text that names @p component in the report: an assembly's line, a part's name.
[[nodiscard]] std::string printedNameOf(const RocketComponent& component)
{
    return isAssembly(component)
               ? std::format("{}: {}", component.getComponentName(), component.getName())
               : component.getName();
}

/// The texts of @p report that name a component of @p rocket (printedNameOf(), each name once in
/// the rocket), in the order they are printed, each with the x it begins at.
[[nodiscard]] Texts namesPrintedIn(const PartsDetail& report, const Rocket& rocket)
{
    std::set<std::string> names;
    for (const RocketComponent* component : rocket.getAllChildren())
    {
        names.insert(printedNameOf(*component));
    }
    Texts printed;
    for (const PrintItem& item : itemsOf(report))
    {
        if (item.kind() == PrintItem::Kind::TEXT && names.contains(std::string(item.textString())))
        {
            printed.push_back(std::format("{} at {}", item.textString(), item.origin().x));
        }
    }
    return printed;
}

/// What the rule of the ticked stages asks of namesPrintedIn() for the stages @p stages: of
/// @p all, the names of the report of every stage of @p rocket, those of the components whose
/// stage is ticked, unmoved.
[[nodiscard]] Texts namesOfTheStages(const Texts& all, const Rocket& rocket,
                                     const std::set<int>& stages)
{
    const std::vector<const RocketComponent*> components = rocket.getAllChildren();
    Texts                                     names;
    for (std::size_t index = 0; index < std::min(all.size(), components.size()); ++index)
    {
        if (stages.contains(components[index]->getStageNumber()))
        {
            names.push_back(all[index]);
        }
    }
    return names;
}

/// How many parts of @p rocket, which have a row and an icon each, belong to the stages @p stages.
[[nodiscard]] std::size_t partCountOf(const Rocket& rocket, const std::set<int>& stages)
{
    const std::vector<const RocketComponent*> components = rocket.getAllChildren();
    return static_cast<std::size_t>(
        std::ranges::count_if(components, [&stages](const RocketComponent* component) {
            return !isAssembly(*component) && stages.contains(component->getStageNumber());
        }));
}

/// Success when the report of the stages @p stages of @p rocket names their components and no
/// others, each at the place the report of every stage has it (@p all), with an icon for each part.
[[nodiscard]] ::testing::AssertionResult printsTheStages(const Rocket&        rocket,
                                                         const std::set<int>& stages,
                                                         const Texts&         all)
{
    const Result<PartsDetail> report = letterPartsDetailOf(rocket, stages);
    if (!report.has_value())
    {
        return ::testing::AssertionFailure() << report.error().toString();
    }
    const Texts printed  = namesPrintedIn(*report, rocket);
    const Texts expected = namesOfTheStages(all, rocket, stages);
    if (printed != expected)
    {
        return ::testing::AssertionFailure() << "printed " << ::testing::PrintToString(printed)
                                             << " and not " << ::testing::PrintToString(expected);
    }
    const std::size_t icons = iconsOf(itemsOf(*report)).size();
    if (icons != partCountOf(rocket, stages))
    {
        return ::testing::AssertionFailure() << icons << " rows";
    }
    return ::testing::AssertionSuccess();
}

/// The selection @p number of the stages below @p stageCount: those whose bits are set in it.
[[nodiscard]] std::set<int> selectionOf(unsigned number, int stageCount)
{
    std::set<int> stages;
    for (int stage = 0; stage < stageCount; ++stage)
    {
        if (((number >> static_cast<unsigned>(stage)) & 1U) != 0U)
        {
            stages.insert(stage);
        }
    }
    return stages;
}

/// The names of the stages of @p rocket, in the order of their stage numbers.
[[nodiscard]] Texts stageNamesOf(const Rocket& rocket)
{
    Texts names;
    for (const AxialStage* stage : rocket.getStageList())
    {
        names.push_back(stage->getName());
    }
    return names;
}

/// The texts of @p report that begin at another x than the first text of the same words of
/// @p full.
[[nodiscard]] Texts textsAtAnotherIndent(const PartsDetail& report, const PartsDetail& full)
{
    const std::vector<PrintItem> all = itemsOf(full);
    Texts                        moved;
    for (const PrintItem& item : itemsOf(report))
    {
        if (item.kind() == PrintItem::Kind::TEXT &&
            item.origin().x != designReportTextOrigin(all, item.textString()).x)
        {
            moved.emplace_back(item.textString());
        }
    }
    return moved;
}

}  // namespace

// The title, then each stage's line and the rows of its parts.
TEST(PartsDetail, PrintsTheTitleThenAStagesLineAndItsParts)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kEveryKind, {0, 1, 2});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->pages().size(), 2U);
    EXPECT_EQ(report->pageSize(), designReportLetter());
    const std::span<const PrintItem> first = report->pages().front();

    // The title, big and bold, a leading of 16 below the top margin.
    ASSERT_FALSE(first.empty());
    const PrintItem& title = first.front();
    EXPECT_EQ(title.textString(), "Parts Detail");
    EXPECT_EQ(title.origin(), (Point2D{36.0, 52.0}));
    EXPECT_EQ(title.pointSize(), 12.0F);
    EXPECT_TRUE(title.bold());

    // The stage's line a leading below it, in the normal style: the type name, ": ", the name.
    const PrintItem stage = textItem(first, "Stage: Sustainer");
    EXPECT_EQ(stage.origin(), (Point2D{36.0, 68.0}));
    EXPECT_EQ(stage.pointSize(), 9.0F);
    EXPECT_FALSE(stage.bold());

    // The first part's row, a nose cone's: its name, on two lines, and on one baseline its
    // material, shape, length and mass, with the material's density below.
    EXPECT_EQ(designReportTextOrigin(first, "Nose cone with a name long").y, 98.0);
    EXPECT_EQ(designReportTextOrigin(first, "enough to be wrapped in its cell").y, 110.0);
    EXPECT_EQ(textsOnTheBaseline(first, 99.5, ""),
              (Texts{"Cardboard", "Ogive", "Len: 10 cm", "Mass: 19.9 g"}));
    const PrintItem density = textItem(first, " (0.68 g/cm\xC2\xB3)");
    EXPECT_EQ(density.origin().y, 108.5);
    EXPECT_EQ(density.pointSize(), 6.0F);
}

// OpenRocket bug 232, "The parts detail ignores the stage selection": a stage that is not ticked is
// not printed, neither its line nor its parts.
TEST(PartsDetail, PrintsTheTickedStagesAlone)
{
    // Three stages in a row: "Sustainer", "Booster stage" and "Booster stage".
    const Texts all = printedTextsOf(kThreeStages, {0, 1, 2});
    EXPECT_EQ(countOf(all, "Stage: Sustainer"), 1U);
    EXPECT_EQ(countOf(all, "Stage: Booster stage"), 2U);
    EXPECT_EQ(countOf(all, "Shroud Lines"), 1U);

    // The second alone: its line and its parts; the sustainer's parachute is not printed.
    const Texts second = printedTextsOf(kThreeStages, {1});
    EXPECT_EQ(countOf(second, "Stage: Sustainer"), 0U);
    EXPECT_EQ(countOf(second, "Stage: Booster stage"), 1U);
    EXPECT_EQ(countOf(second, "Shroud Lines"), 0U);
    EXPECT_LT(second.size(), all.size());

    // The first and the third.
    const Texts outer = printedTextsOf(kThreeStages, {0, 2});
    EXPECT_EQ(countOf(outer, "Stage: Sustainer"), 1U);
    EXPECT_EQ(countOf(outer, "Stage: Booster stage"), 1U);
    EXPECT_EQ(outer.size() + second.size(), all.size() + 1U);
}

// ... and with no stage ticked the report is its title.
TEST(PartsDetail, AnEmptySetPrintsTheTitleAlone)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kThreeStages, {});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->pages().size(), 1U);
    ASSERT_EQ(report->pages().front().size(), 1U);
    EXPECT_EQ(report->pages().front().front().textString(), "Parts Detail");
}

// A stage number that no stage has ticks nothing.
TEST(PartsDetail, AStageNumberWithoutAStagePrintsTheTitleAlone)
{
    EXPECT_EQ(printedTextsOf(kThreeStages, {3, 7, -1}), Texts{"Parts Detail"});
}

// A booster set is a stage of its own number, below a part of the stage it is strapped to: it
// goes by its own tick, whatever that of the stage above it.
TEST(PartsDetail, ABoosterSetGoesByItsOwnStageNumber)
{
    const Texts both = printedTextsOf(kParallelBooster, {0, 1});
    EXPECT_EQ(countOf(both, "Stage: Sustainer"), 1U);
    EXPECT_EQ(countOf(both, "Booster Set: Booster Set"), 1U);
    EXPECT_EQ(countOf(both, "Booster Body Tube"), 1U);

    // The sustainer alone: neither the booster set's line nor a part of it.
    const Texts sustainer = printedTextsOf(kParallelBooster, {0});
    EXPECT_EQ(countOf(sustainer, "Stage: Sustainer"), 1U);
    EXPECT_EQ(countOf(sustainer, "Booster Set: Booster Set"), 0U);
    EXPECT_EQ(countOf(sustainer, "Booster Body Tube"), 0U);
    EXPECT_EQ(countOf(sustainer, "Booster Motor Tube"), 0U);

    // The booster set alone: its line and its parts, and nothing of the sustainer that carries it.
    const Texts boosters = printedTextsOf(kParallelBooster, {1});
    EXPECT_EQ(countOf(boosters, "Stage: Sustainer"), 0U);
    EXPECT_EQ(countOf(boosters, "Booster Set: Booster Set"), 1U);
    EXPECT_EQ(countOf(boosters, "Booster Body Tube"), 1U);
    EXPECT_EQ(countOf(boosters, "Booster Motor Tube"), 1U);

    // The two reports have between them what the report of both stages has, and the title once
    // more. Sorted: the booster set stands among the parts of the sustainer's body tube, so the
    // full report is not the one behind the other.
    EXPECT_EQ(sortedTogether(boosters, sustainer), sortedTogether(both, {"Parts Detail"}));
}

// Of a stage that is not ticked nothing is printed but the ticked stages below it: no pod set of
// its own either. The stages stand in the tree's order.
TEST(PartsDetail, ABoosterSetOfAnUntickedStageIsPrintedWithoutTheStagesPodSet)
{
    // The stages: "Sustainer" (0) with the pod set "Pods" and the booster set "Boosters" (1), and
    // "Lower stage" (2).
    EXPECT_EQ(assemblyLinesOf(printedTextsOf(kEveryKind, {0, 1, 2})),
              (Texts{"Stage: Sustainer", "Pod Set: Pods", "Booster Set: Boosters",
                     "Stage: Lower stage"}));

    const Texts boosters = printedTextsOf(kEveryKind, {1});
    EXPECT_EQ(assemblyLinesOf(boosters), Texts{"Booster Set: Boosters"});
    EXPECT_EQ(countOf(boosters, "Booster nose"), 1U);
    EXPECT_EQ(countOf(boosters, "Booster tube"), 1U);
    EXPECT_EQ(countOf(boosters, "Pod body"), 0U);
    EXPECT_EQ(countOf(boosters, "Body tube"), 0U);
    EXPECT_EQ(countOf(boosters, "Centering ring"), 0U);

    EXPECT_EQ(assemblyLinesOf(printedTextsOf(kEveryKind, {1, 2})),
              (Texts{"Booster Set: Boosters", "Stage: Lower stage"}));

    // The upper stage alone has its pod set and not its booster set.
    const Texts sustainer = printedTextsOf(kEveryKind, {0});
    EXPECT_EQ(assemblyLinesOf(sustainer), (Texts{"Stage: Sustainer", "Pod Set: Pods"}));
    EXPECT_EQ(countOf(sustainer, "Pod body"), 1U);
    EXPECT_EQ(countOf(sustainer, "Booster nose"), 0U);
    EXPECT_EQ(countOf(sustainer, "Booster tube"), 0U);
}

// ... however deep it is: under a booster set that is not ticked either, and on a pod's tube, each
// at the indent it has in the report of every stage.
TEST(PartsDetail, ATickedStageBelowUntickedOnesKeepsItsIndent)
{
    const std::unique_ptr<OpenRocketDocument> document = designOfNestedBoosterSets();
    const Rocket&                             rocket   = document->getRocket();
    ASSERT_EQ(stageNamesOf(rocket), (Texts{"Core", "Outer", "Inner", "On a pod"}));
    const Result<PartsDetail> full   = letterPartsDetailOf(rocket, {0, 1, 2, 3});
    const Result<PartsDetail> report = letterPartsDetailOf(rocket, {2, 3});
    ASSERT_TRUE(full.has_value()) << full.error().toString();
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->pages().size(), 1U);
    const std::span<const PrintItem> page = report->pages().front();

    EXPECT_EQ(assemblyLinesOf(designReportTextsOf(page)),
              (Texts{"Booster Set: Inner", "Booster Set: On a pod"}));
    EXPECT_EQ(iconsOf(page).size(), 2U);
    EXPECT_EQ(textsAtAnotherIndent(*report, *full), Texts{});
    // Both four levels below a stage, their tubes four below a stage's own parts.
    EXPECT_EQ(designReportTextOrigin(page, "Booster Set: Inner").x, 76.0);
    EXPECT_EQ(designReportTextOrigin(page, "Booster Set: On a pod").x, 76.0);
    EXPECT_NEAR(designReportTextOrigin(page, "Inner tube").x, kNameColumn + kPadding + 40.0, kNear);
    EXPECT_NEAR(designReportTextOrigin(page, "On a pod tube").x, kNameColumn + kPadding + 40.0,
                kNear);
}

// The rule for every selection at once: of five stages (booster sets on the core, on a booster set,
// on a pod and on a booster set's pod) each of the 32 selections prints the components of the
// ticked stages alone, in the tree's order, each where the report of every stage has it. Among them
// are stages that alternate down one branch, and parts that follow a booster set in their tube,
// which keep their indent whether that booster set is ticked, holds a ticked one or neither.
TEST(PartsDetail, EverySelectionPrintsItsStagesWhereTheFullReportHasThem)
{
    const std::unique_ptr<OpenRocketDocument> document = designOfFiveBranchingStages();
    const Rocket&                             rocket   = document->getRocket();
    ASSERT_EQ(stageNamesOf(rocket), (Texts{"Core", "Outer", "Inner", "Deep", "On a pod"}));
    const Result<PartsDetail> full = letterPartsDetailOf(rocket, selectionOf(0x1FU, 5));
    ASSERT_TRUE(full.has_value()) << full.error().toString();
    // Every component is named once, in the tree's order.
    const Texts all = namesPrintedIn(*full, rocket);
    ASSERT_EQ(all.size(), 16U) << ::testing::PrintToString(all);
    ASSERT_EQ(rocket.getAllChildren().size(), 16U);

    for (unsigned number = 0; number < 32U; ++number)
    {
        EXPECT_TRUE(printsTheStages(rocket, selectionOf(number, 5), all)) << "selection " << number;
    }
}

// A component made from a preset has the preset's manufacturer and part number below its name,
// small; one that is not has its name alone.
TEST(PartsDetail, PrintsAPresetsManufacturerAndPartNumberBelowTheName)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kPresets, {0});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    const std::span<const PrintItem> page = report->pages().front();

    const PrintItem name   = textItem(page, "Nose Cone");
    const PrintItem preset = textItem(page, "Estes PNC-50YR, 72604");
    EXPECT_EQ(preset.pointSize(), 6.0F);
    EXPECT_FALSE(preset.bold());
    // Below the name by the name cell's leading, at the name's indent.
    EXPECT_EQ(preset.origin().x, name.origin().x);
    EXPECT_NEAR(preset.origin().y - name.origin().y, 12.0, kNear);

    const Texts texts = designReportTextsOf(report->pages());
    EXPECT_EQ(countOf(texts, "Estes BT-50, 30352"), 1U);
    EXPECT_EQ(countOf(texts, "Estes PNC-20, 072606"), 1U);

    // The same design loaded without presets: the same texts but these three lines.
    const Texts without = printedTextsOf(kPresetsDesignWithoutPresets, {0});
    EXPECT_EQ(countOf(without, "Nose Cone"), countOf(texts, "Nose Cone"));
    EXPECT_EQ(countOf(without, "Estes PNC-50YR, 72604"), 0U);
    EXPECT_EQ(countOf(without, "Estes BT-50, 30352"), 0U);
    EXPECT_EQ(countOf(without, "Estes PNC-20, 072606"), 0U);
    EXPECT_EQ(texts.size(), without.size() + 3U);
}

// The report reads the rocket and changes nothing: no change event of the rocket or of the
// document, the rocket's modification ids, the active stages, the simulations' stored statuses
// and the document's saved state as they were.
TEST(PartsDetail, ChangesNothingOfTheDesign)
{
    EXPECT_TRUE(aPartsDetailChangesNothingOf(kEveryKind, false));
    EXPECT_TRUE(aPartsDetailChangesNothingOf(kThreeStages, false));
    EXPECT_TRUE(aPartsDetailChangesNothingOf(kPresets, false));
    // A design edited after it was loaded, whose simulations have not stored that they are out
    // of date.
    EXPECT_TRUE(aPartsDetailChangesNothingOf(kThreeStages, true));
}

// OpenRocket's labels are English constants without message keys; here the report prints the
// texts it is given, the labels and the two names OpenRocket translates.
TEST(PartsDetail, PrintsTheTextsItIsGiven)
{
    const PartsDetailTexts other   = otherTexts();
    const Texts            printed = printedTextsOf(kEveryKind, {0, 1, 2}, other);

    EXPECT_EQ(labelsMissingFrom(printed, labelsOf(other)), Texts{});
    EXPECT_EQ(labelsFoundIn(printed, labelsOf(PartsDetailTexts{})), Texts{});
    // The type names of the three kinds of assembly, and the nose cones' shape names.
    EXPECT_EQ(countOf(printed, "Art Stage: Sustainer"), 1U);
    EXPECT_EQ(countOf(printed, "Art Pod Set: Pods"), 1U);
    EXPECT_EQ(countOf(printed, "Art Booster Set: Boosters"), 1U);
    EXPECT_EQ(startingWith(printed, "Form "), (Texts{"Form Ogive", "Form Conical"}));
    EXPECT_EQ(countOf(printed, "Ogive"), 0U);
    EXPECT_EQ(countOf(printed, "Conical"), 0U);
    // A label and its value are one text; a diameter's label and what follows it are three.
    EXPECT_EQ(countOf(printed, "Zahl: 6"), 1U);
    EXPECT_EQ(countOf(printed, "Band 50 cm"), 1U);
    EXPECT_EQ(countOf(printed, "Quer  5 cm"), 1U);
    EXPECT_EQ(countOf(printed, "Vorn: 5 cm"), 1U);
    EXPECT_EQ(countOf(printed, "Hinten: 4 cm"), 1U);
    EXPECT_EQ(countOf(printed, "i. "), countOf(printedTextsOf(kEveryKind, {0, 1, 2}), "in "));
}

// The default texts are OpenRocket's constants and the core's English names.
TEST(PartsDetail, ItsDefaultTextsAreOpenRocketsConstants)
{
    const PartsDetailTexts texts;
    EXPECT_EQ(labelsOf(texts),
              (std::array<std::string, 13>{"Lines: ", "Mass: ", "Len: ", "Thick: ", "in ", "Dia",
                                           "out", "Width", "Length", "Shroud Lines",
                                           "Aft Dia: ", "Fore Dia: ", "Parts Detail"}));
    EXPECT_EQ(texts.componentTypeName(AxialStage{}), "Stage");
    EXPECT_EQ(texts.componentTypeName(PodSet{}), "Pod Set");
    EXPECT_EQ(texts.shapeName(TransitionShape::OGIVE), "Ogive");
    EXPECT_EQ(texts.shapeName(TransitionShape::HAACK), "Haack series");

    const Texts printed = printedTextsOf(kEveryKind, {0, 1, 2});
    EXPECT_EQ(labelsMissingFrom(printed, labelsOf(texts)), Texts{});
}

// Every kind of component but the rocket has a large icon, and the table has its pixel size:
// 50 by 30 for the three flat ones, 50 by 40 for the others.
TEST(PartsDetailIconSizes, HasASizeForEveryKindWithALargeIcon)
{
    EXPECT_EQ(kindsWithoutASize(), Texts{"Rocket"});
    EXPECT_EQ(kindsOfSize({.width = 50, .height = 30}),
              (Texts{"EngineBlock", "CenteringRing", "MassComponent"}));
    EXPECT_EQ(kindsOfSize({.width = 50, .height = 40}).size(), kAllComponentKinds.size() - 4U);
}

// An icon's box is 0.6 of its pixel size, in points; every kind of part has a row with its own.
TEST(PartsDetail, AnIconIsSixTenthsOfItsPixelSize)
{
    EXPECT_EQ(PartsDetail::kIconScale, 0.6F);
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kEveryKind, {0, 1, 2});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    const std::vector<PrintItem> items = itemsOf(*report);
    const std::vector<PrintItem> icons = iconsOf(items);

    EXPECT_EQ(icons.size(), 27U);
    EXPECT_EQ(kindsWithAnotherBox(icons), Texts{});
    // Every kind but the rocket and the three assemblies, which have a line and no row.
    EXPECT_EQ(kindsOf(icons),
              (Texts{"BodyTube", "Transition", "NoseCone", "TrapezoidFinSet", "EllipticalFinSet",
                     "FreeformFinSet", "TubeFinSet", "LaunchLug", "RailButton", "InnerTube",
                     "TubeCoupler", "EngineBlock", "CenteringRing", "Bulkhead", "MassComponent",
                     "ShockCord", "Parachute", "Streamer"}));
    // A nose cone's is 30 by 24 points, a mass component's 30 by 18.
    EXPECT_FLOAT_EQ(static_cast<float>(icons[0].bounds().width), 30.0F);
    EXPECT_FLOAT_EQ(static_cast<float>(icons[0].bounds().height), 24.0F);
    EXPECT_EQ(icons[1].iconKind(), ComponentKind::MASS_COMPONENT);
    EXPECT_FLOAT_EQ(static_cast<float>(icons[1].bounds().height), 18.0F);
}

// A parachute's second row, its shroud lines, has no icon; the canopy's row has the parachute's.
TEST(PartsDetail, TheShroudLinesRowHasNoIcon)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kEveryKind, {0, 1, 2});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    const std::span<const PrintItem> page  = report->pages().front();
    const std::vector<PrintItem>     icons = iconsOf(page);

    EXPECT_TRUE(anIconIsBeside(icons, designReportTextOrigin(page, "Main parachute").y));
    const double shroudLines = designReportTextOrigin(page, "Shroud Lines").y;
    EXPECT_FALSE(anIconIsBeside(icons, shroudLines));
    // The row has the line count and the lines' length.
    EXPECT_EQ(textsOnTheBaseline(page, shroudLines + 1.5, "Lines: "), Texts{"Lines: 6"});
    EXPECT_EQ(textsOnTheBaseline(page, shroudLines + 1.5, "Len: ").size(), 1U);
    EXPECT_EQ(textsOnTheBaseline(page, shroudLines + 1.5, "Mass: "), Texts{});
}

// A fin set's row has the fin count behind the name and the thickness, and no length.
TEST(PartsDetail, AFinSetsRowHasItsThicknessAndNoLength)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kEveryKind, {0, 1, 2});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    const std::vector<PrintItem> items = itemsOf(*report);
    const Texts                  texts = designReportTextsOf(report->pages());

    EXPECT_EQ(countOf(texts, "Pod fins (2)"), 1U);
    EXPECT_EQ(startingWith(texts, "Thick: ").size(), 5U);
    EXPECT_EQ(thicknessesWithALength(items), Texts{});
}

// A name is indented by 10 points for each level below a stage's own parts, and an assembly's
// line by 10 points for each level below the stages.
TEST(PartsDetail, IndentsANameAndAnAssemblysLineByTheirLevel)
{
    const Result<PartsDetail> report = letterPartsDetailOfDesign(kEveryKind, {0, 1, 2});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    const std::vector<PrintItem> items = itemsOf(*report);

    // A stage's part, a part inside it, and the parts of a pod set on a body tube.
    EXPECT_NEAR(designReportTextOrigin(items, "Payload bay").x, kNameColumn + kPadding, kNear);
    EXPECT_NEAR(designReportTextOrigin(items, "Nose weight").x, kNameColumn + kPadding + 10.0,
                kNear);
    EXPECT_NEAR(designReportTextOrigin(items, "Pod body").x, kNameColumn + kPadding + 20.0, kNear);
    EXPECT_NEAR(designReportTextOrigin(items, "Pod fins (2)").x, kNameColumn + kPadding + 30.0,
                kNear);

    // A stage at the left margin; a pod set and a booster set on a stage's body tube 20 points
    // right of it.
    EXPECT_EQ(designReportTextOrigin(items, "Stage: Lower stage").x, 36.0);
    EXPECT_EQ(designReportTextOrigin(items, "Pod Set: Pods").x, 56.0);
    EXPECT_EQ(designReportTextOrigin(items, "Booster Set: Boosters").x, 56.0);
}

// Kept as OpenRocket (iText) has it: an assembly's line stays open, so an assembly without a
// part shares its line with the assembly that follows.
TEST(PartsDetail, AssembliesWithoutAPartShareALine)
{
    const std::unique_ptr<OpenRocketDocument> document = designOfStagesWithoutParts();
    const Result<PartsDetail> report = letterPartsDetailOf(document->getRocket(), {0, 1, 2});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->pages().size(), 1U);
    const std::span<const PrintItem> page = report->pages().front();

    const PrintItem first  = textItem(page, "Stage: First");
    const PrintItem second = textItem(page, "Stage: Second");
    const PrintItem third  = textItem(page, "Stage: Third");
    EXPECT_EQ(first.origin(), (Point2D{36.0, 68.0}));
    // One behind the other on the line.
    EXPECT_EQ(second.origin().y, 68.0);
    EXPECT_NEAR(second.origin().x, 36.0 + static_cast<double>(first.width()), kNear);
    EXPECT_EQ(third.origin().y, 68.0);
    EXPECT_NEAR(third.origin().x, second.origin().x + static_cast<double>(second.width()), kNear);
    // The third stage's grid a leading below the line.
    EXPECT_GT(designReportTextOrigin(page, "Tube").y, 68.0 + 16.0);
}

// ... and a design whose stages have no part at all has its lines, the last one too.
TEST(PartsDetail, AStageWithoutAPartHasItsLine)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const Result<PartsDetail> report = letterPartsDetailOf(document->getRocket(), {0});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->pages().size(), 1U);
    EXPECT_EQ(designReportTextsOf(report->pages()), (Texts{"Parts Detail", "Stage: Sustainer"}));
    EXPECT_EQ(report->pages().front().back().origin(), (Point2D{36.0, 68.0}));
}

// Kept as OpenRocket has it: an assembly's grid stays the current one after the assembly's own
// parts, so a part that follows a pod set among its siblings is a row below the pod set's line,
// at its own level's indent.
TEST(PartsDetail, APartAfterAnAssemblyIsARowOfTheAssemblysGrid)
{
    const std::unique_ptr<OpenRocketDocument> document = designWithAPartAfterAPodSet();
    const Result<PartsDetail> report = letterPartsDetailOf(document->getRocket(), {0});
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    ASSERT_EQ(report->pages().size(), 1U);
    const std::span<const PrintItem> page = report->pages().front();

    EXPECT_EQ(startingWith(designReportTextsOf(page), "Stage: "), Texts{"Stage: Stage"});
    const double before  = designReportTextOrigin(page, "Before").y;
    const double pods    = designReportTextOrigin(page, "Pod Set: Pods").y;
    const double podTube = designReportTextOrigin(page, "Pod tube").y;
    const double after   = designReportTextOrigin(page, "After").y;
    EXPECT_LT(before, pods);
    EXPECT_LT(pods, podTube);
    EXPECT_LT(podTube, after);
    // "Before" and "After" are parts of the stage's body tube, "Pod tube" one of the pod set.
    EXPECT_NEAR(designReportTextOrigin(page, "Before").x, kNameColumn + kPadding + 10.0, kNear);
    EXPECT_NEAR(designReportTextOrigin(page, "After").x, kNameColumn + kPadding + 10.0, kNear);
    EXPECT_NEAR(designReportTextOrigin(page, "Pod tube").x, kNameColumn + kPadding + 20.0, kNear);
    EXPECT_EQ(designReportTextOrigin(page, "Pod Set: Pods").x, 56.0);
}

// The numbers are in the default units of the moment.
TEST(PartsDetail, PrintsInTheDefaultUnits)
{
    const DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("mm"));
    ASSERT_TRUE(unitGroup(UnitGroupId::MASS).setDefaultUnit("kg"));
    ASSERT_TRUE(unitGroup(UnitGroupId::DENSITY_BULK).setDefaultUnit("kg/m\xC2\xB3"));

    const Texts texts = printedTextsOf(kEveryKind, {0, 1, 2});
    // The nose cone's row, and every part of cardboard.
    EXPECT_EQ(textsOnTheBaselineOf(kEveryKind, 99.5),
              (Texts{"Cardboard", "Ogive", "Len: 100 mm", "Mass: 0.02 kg"}));
    EXPECT_EQ(countOf(texts, " (680 kg/m\xC2\xB3)"), countOf(texts, "Cardboard"));
    EXPECT_EQ(countOf(texts, " (0.68 g/cm\xC2\xB3)"), 0U);
    // A diameter, a thickness and a strip are lengths too.
    EXPECT_EQ(countOf(texts, " 50 mm"), countOf(printedTextsOfEveryKindInCentimetres(), " 5 cm"));
    EXPECT_EQ(countOf(texts, " 5 cm"), 0U);
    EXPECT_EQ(countOf(texts, "Length 500 mm"), 1U);
    EXPECT_EQ(startingWith(texts, "Thick: ").size(), 5U);
    EXPECT_EQ(startingWith(texts, "Len: ").size(), endingWith(texts, "Len: ", " mm"));
    EXPECT_EQ(startingWith(texts, "Mass: ").size(), endingWith(texts, "Mass: ", " kg"));
    EXPECT_EQ(startingWith(texts, "Thick: ").size(), endingWith(texts, "Thick: ", " mm"));
}

// A page that leaves no room between the margins has no report.
TEST(PartsDetail, RefusesAPageWithoutRoom)
{
    const float nan      = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    EXPECT_TRUE(isRefused({.width = 2.0F * ReportFlow::kMargin, .height = 792.0F}));
    EXPECT_TRUE(isRefused({.width = 612.0F, .height = 2.0F * ReportFlow::kMargin}));
    EXPECT_TRUE(isRefused({.width = 0.0F, .height = 0.0F}));
    EXPECT_TRUE(isRefused({.width = -612.0F, .height = 792.0F}));
    EXPECT_TRUE(isRefused({.width = nan, .height = 792.0F}));
    EXPECT_TRUE(isRefused({.width = 612.0F, .height = infinity}));
    EXPECT_FALSE(isRefused(designReportLetter()));
}
