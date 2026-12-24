#include "QtRocket/print/TransitionStrategy.h"

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintableNoseCone.h"
#include "QtRocket/print/PrintableTransition.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"

// TransitionStrategy: which nose cones and transitions OpenRocket's TransitionStrategy prints, in
// its order, read from its source (no JUnit test covers it).

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::NoseCone;
using QtRocket::OpenRocketDocument;
using QtRocket::PodSet;
using QtRocket::Transition;

namespace TransitionStrategy = QtRocket::TransitionStrategy;

/// A design of two stages: the first holds the nose cone "cone", the transition "boattail" and a
/// body tube whose pod set holds the nose cone "pod cone" and the transition "pod transition";
/// the second the transition "interstage".
struct TransitionsDesign
{
    std::unique_ptr<OpenRocketDocument> document;
    NoseCone*                           cone{nullptr};
    Transition*                         boattail{nullptr};
};

[[nodiscard]] std::unique_ptr<Transition> namedTransition(const char* name)
{
    auto transition = std::make_unique<Transition>();
    transition->setName(name);
    return transition;
}

[[nodiscard]] std::unique_ptr<NoseCone> namedNoseCone(const char* name)
{
    auto cone = std::make_unique<NoseCone>(QtRocket::TransitionShape::OGIVE, 0.1, 0.02);
    cone->setName(name);
    return cone;
}

[[nodiscard]] TransitionsDesign makeTransitionsDesign()
{
    TransitionsDesign design;
    design.document   = QtRocket::OpenRocketDocumentFactory::createNewRocket();
    AxialStage& stage = *design.document->getRocket().getStage(0);
    design.cone       = &stage.addChild(namedNoseCone("cone"));
    design.boattail   = &stage.addChild(namedTransition("boattail"));
    BodyTube& tube    = stage.addChild(std::make_unique<BodyTube>(0.3, 0.02));
    PodSet&   pods    = tube.addChild(std::make_unique<PodSet>());
    pods.addChild(namedNoseCone("pod cone"));
    pods.addChild(namedTransition("pod transition"));

    AxialStage& second = design.document->getRocket().addChild(std::make_unique<AxialStage>());
    second.addChild(namedTransition("interstage"));
    return design;
}

/// The names of @p transitions, in order.
[[nodiscard]] std::vector<std::string> namesOf(const std::vector<const Transition*>& transitions)
{
    std::vector<std::string> names;
    names.reserve(transitions.size());
    for (const Transition* const transition : transitions)
    {
        names.push_back(transition->getName());
    }
    return names;
}

TEST(TransitionStrategy, PrintsEveryNoseConeInTreeOrder)
{
    const TransitionsDesign design = makeTransitionsDesign();
    EXPECT_EQ(namesOf(TransitionStrategy::goDeep(design.document->getRocket(), true)),
              (std::vector<std::string>{"cone", "pod cone"}));
}

TEST(TransitionStrategy, PrintsEveryOtherTransitionOfEveryStage)
{
    const TransitionsDesign design = makeTransitionsDesign();
    EXPECT_EQ(namesOf(TransitionStrategy::goDeep(design.document->getRocket(), false)),
              (std::vector<std::string>{"boattail", "pod transition", "interstage"}));
}

TEST(TransitionStrategy, ARocketWithoutThemPrintsNone)
{
    const std::unique_ptr<OpenRocketDocument> empty =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    EXPECT_TRUE(TransitionStrategy::goDeep(empty->getRocket(), true).empty());
    EXPECT_TRUE(TransitionStrategy::goDeep(empty->getRocket(), false).empty());
}

TEST(TransitionStrategy, ANoseConesTemplateIsANoseConeTemplate)
{
    const TransitionsDesign                            design = makeTransitionsDesign();
    const std::unique_ptr<QtRocket::AbstractPrintable> cone =
        TransitionStrategy::render(*design.cone);
    EXPECT_NE(dynamic_cast<const QtRocket::PrintableNoseCone*>(cone.get()), nullptr);
    const std::unique_ptr<QtRocket::AbstractPrintable> boattail =
        TransitionStrategy::render(*design.boattail);
    EXPECT_NE(dynamic_cast<const QtRocket::PrintableTransition*>(boattail.get()), nullptr);
}

}  // namespace
