#include "QtRocket/print/FinSetPrintStrategy.h"

#include <format>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableFinSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Color.h"

// FinSetPrintStrategy: which fin sets OpenRocket's FinSetPrintStrategy prints, in its order, of
// which stages and in which colours, read from its source (no JUnit test covers it).

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::FinSet;
using QtRocket::OpenRocketDocument;
using QtRocket::PrintableFinSet;
using QtRocket::PrintItem;
using QtRocket::PrintSettings;

namespace FinSetPrintStrategy = QtRocket::FinSetPrintStrategy;

/// A body tube named @p name.
[[nodiscard]] std::unique_ptr<BodyTube> namedTube(const char* name)
{
    auto tube = std::make_unique<BodyTube>(0.3, 0.02);
    tube->setName(name);
    return tube;
}

/// @p finSet named @p name.
template <class Fins>
[[nodiscard]] std::unique_ptr<Fins> named(std::unique_ptr<Fins> finSet, const char* name)
{
    finSet->setName(name);
    return finSet;
}

/// A design of two stages: in the first, a body tube with the trapezoidal fin set "sustainer
/// fins", a tube fin set and a pod set whose body tube holds the elliptical fin set "pod fins";
/// in the second, a body tube with the freeform fin set "booster fins".
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makeFinsDesign()
{
    std::unique_ptr<OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    BodyTube& sustainer = document->getRocket().getStage(0)->addChild(namedTube("sustainer"));
    sustainer.addChild(named(std::make_unique<QtRocket::TrapezoidFinSet>(), "sustainer fins"));
    sustainer.addChild(std::make_unique<QtRocket::TubeFinSet>());
    auto&     pods = sustainer.addChild(std::make_unique<QtRocket::PodSet>());
    BodyTube& pod  = pods.addChild(namedTube("pod"));
    pod.addChild(named(std::make_unique<QtRocket::EllipticalFinSet>(), "pod fins"));

    AxialStage& booster = document->getRocket().addChild(std::make_unique<AxialStage>());
    BodyTube&   tube    = booster.addChild(namedTube("booster"));
    tube.addChild(named(std::make_unique<QtRocket::FreeformFinSet>(), "booster fins"));
    return document;
}

/// The names and stage numbers of @p finSets, in order.
[[nodiscard]] std::vector<std::string> finSetLines(const std::vector<const FinSet*>& finSets)
{
    std::vector<std::string> lines;
    lines.reserve(finSets.size());
    for (const FinSet* const finSet : finSets)
    {
        lines.push_back(finSet->getName() + " stage " + std::to_string(finSet->getStageNumber()));
    }
    return lines;
}

/// The names of the fin sets of @p design that get a template for @p stages.
[[nodiscard]] std::vector<std::string> printedFinSets(const OpenRocketDocument& design,
                                                      const std::set<int>&      stages)
{
    const PrintSettings      settings(QtRocket::PaperSize::LETTER);
    std::vector<std::string> names;
    for (const FinSet* const finSet : FinSetPrintStrategy::goDeep(design.getRocket()))
    {
        if (FinSetPrintStrategy::render(*finSet, stages, settings) != nullptr)
        {
            names.push_back(finSet->getName());
        }
    }
    return names;
}

/// The kind and colour of each item of the template of @p design's first fin set printed with
/// @p settings, "FILL r,g,b" or "STROKE r,g,b".
[[nodiscard]] std::vector<std::string> firstTemplateColours(const OpenRocketDocument& design,
                                                            const PrintSettings&      settings)
{
    std::vector<std::string>         lines;
    const std::vector<const FinSet*> finSets = FinSetPrintStrategy::goDeep(design.getRocket());
    if (finSets.empty())
    {
        ADD_FAILURE() << "no fin set";
        return lines;
    }
    const std::unique_ptr<PrintableFinSet> printable =
        FinSetPrintStrategy::render(*finSets.front(), {0}, settings);
    if (printable == nullptr)
    {
        ADD_FAILURE() << "no template";
        return lines;
    }
    for (const PrintItem& item : printable->paintComponent())
    {
        const Color& colour = item.color();
        lines.push_back(std::format("{} {},{},{}",
                                    item.kind() == PrintItem::Kind::FILL ? "FILL" : "STROKE",
                                    colour.red(), colour.green(), colour.blue()));
    }
    return lines;
}

TEST(FinSetPrintStrategy, VisitsEveryFinSetInTreeOrder)
{
    // A tube fin set is no FinSet; a pod set's fins are its stage's.
    const std::unique_ptr<OpenRocketDocument> design = makeFinsDesign();
    EXPECT_EQ(finSetLines(FinSetPrintStrategy::goDeep(design->getRocket())),
              (std::vector<std::string>{"sustainer fins stage 0", "pod fins stage 0",
                                        "booster fins stage 1"}));
}

TEST(FinSetPrintStrategy, PrintsTheFinSetsOfTheChosenStages)
{
    const std::unique_ptr<OpenRocketDocument> design = makeFinsDesign();
    EXPECT_EQ(printedFinSets(*design, {0, 1}),
              (std::vector<std::string>{"sustainer fins", "pod fins", "booster fins"}));
    EXPECT_EQ(printedFinSets(*design, {1}), (std::vector<std::string>{"booster fins"}));
    EXPECT_EQ(printedFinSets(*design, {0}),
              (std::vector<std::string>{"sustainer fins", "pod fins"}));
}

TEST(FinSetPrintStrategy, PrintsNoFinSetForAnEmptyStageSet)
{
    const std::unique_ptr<OpenRocketDocument> design = makeFinsDesign();
    EXPECT_TRUE(printedFinSets(*design, {}).empty());
}

TEST(FinSetPrintStrategy, TheTemplateTakesTheSettingsColours)
{
    const std::unique_ptr<OpenRocketDocument> design = makeFinsDesign();
    PrintSettings                             settings(QtRocket::PaperSize::A4);
    settings.setTemplateFillColor(Color(10, 20, 30));
    settings.setTemplateBorderColor(Color(200, 100, 50));
    EXPECT_EQ(firstTemplateColours(*design, settings),
              (std::vector<std::string>{"FILL 10,20,30", "FILL 10,20,30", "STROKE 200,100,50",
                                        "STROKE 200,100,50"}));
}

}  // namespace
