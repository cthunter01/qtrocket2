#include "QtRocket/file/rocksim/RocketDesignHandler.h"

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"

// RocketDesignHandler: the rocket and the stages of a RockSim design. The overrides are those of
// rocksimTestRocket3.rkt's kind ("Override Total Mass/CG"), and the warnings and dropped stages
// OpenRocket's import of the scout's E09-stagecount-abc.rkt and E14-stage2parts-ignored.rkt.

namespace
{

using QtRocket::AxialStage;
using QtRocket::DocumentConfig;
using QtRocket::LoaderWarnings;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketDesignHandler;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;

using Texts = std::vector<std::string>;

/// OpenRocket's warning for a number of @p element that cannot be read, whose text is
/// @p content (spelled out here as Java spells it, with its two spaces).
[[nodiscard]] std::string stageNumberWarning(std::string_view element, std::string_view content)
{
    return std::format("Could not convert {} value of {}.  It is expected to be a number.", element,
                       content);
}

/// The stage @p index of @p rocket.
[[nodiscard]] const AxialStage* stageOf(const Rocket& rocket, std::size_t index)
{
    return index < rocket.getChildCount() ? dynamic_cast<const AxialStage*>(&rocket.getChild(index))
                                          : nullptr;
}

/// Runs the design @p body (the content of <RocketDesign>) into the rocket of @p fixture.
[[nodiscard]] HandlerRun runDesign(HandlerFixture& fixture, std::string_view body)
{
    RocketDesignHandler handler(fixture.context(), fixture.rocket());
    return runHandler(handler, std::format("<RocketDesign>{}</RocketDesign>", body));
}

TEST(RocketDesignHandler, NameIsTheRocketsName)
{
    HandlerFixture   fixture;
    const HandlerRun run = runDesign(fixture, "<Name>FooBar Test</Name><Stage3Parts/>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(fixture.rocket().getName(), "FooBar Test");
    ASSERT_EQ(fixture.rocket().getChildCount(), 1U);
    EXPECT_EQ(fixture.rocket().getChild(0).getName(), "Stage");
    EXPECT_TRUE(run.texts().empty());
}

TEST(RocketDesignHandler, TheStageCountSaysWhichStagesAreRead)
{
    constexpr std::string_view kParts = "<Stage3Parts/><Stage2Parts/><Stage1Parts/>";
    HandlerFixture             one;
    HandlerFixture             two;
    HandlerFixture             three;
    HandlerFixture             four;
    EXPECT_TRUE(runDesign(one, kParts).texts().empty());
    EXPECT_TRUE(
        runDesign(two, std::format("<StageCount>2</StageCount>{}", kParts)).texts().empty());
    EXPECT_TRUE(
        runDesign(three, std::format("<StageCount>3</StageCount>{}", kParts)).texts().empty());
    // A fourth stage RockSim does not have: the first stage is not read.
    EXPECT_TRUE(
        runDesign(four, std::format("<StageCount>4</StageCount>{}", kParts)).texts().empty());
    EXPECT_EQ(one.rocket().getChildCount(), 1U);
    EXPECT_EQ(two.rocket().getChildCount(), 2U);
    EXPECT_EQ(three.rocket().getChildCount(), 3U);
    EXPECT_EQ(four.rocket().getChildCount(), 2U);
}

// OpenRocket's import of E14-stage2parts-ignored.rkt: the parts vanish without a warning, and so
// does a stage count read after the stages.
TEST(RocketDesignHandler, TheStageCountHoldsForTheStagesAfterIt)
{
    HandlerFixture   fixture;
    const HandlerRun run =
        runDesign(fixture, "<Stage3Parts/><Stage2Parts/><StageCount>2</StageCount><Stage2Parts/>");
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(fixture.rocket().getChildCount(), 2U);
}

TEST(RocketDesignHandler, EveryStage3PartsIsAStageOfItsOwn)
{
    HandlerFixture   fixture;
    const HandlerRun run = runDesign(fixture, "<Stage3Parts/><Stage3Parts/>");
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(fixture.rocket().getChildCount(), 2U);
}

TEST(RocketDesignHandler, AStagesMassAndCentreOfGravityOverrideItAndItsSubcomponents)
{
    HandlerFixture   fixture;
    const HandlerRun run = runDesign(
        fixture,
        "<StageCount>3</StageCount><Stage3Mass>4000</Stage3Mass><Stage2Mass>0.</Stage2Mass>"
        "<Stage1Mass>250.5</Stage1Mass><Stage3CG>1058.29</Stage3CG><Stage2CGAlone>300"
        "</Stage2CGAlone><Stage1CGAlone>0.</Stage1CGAlone><Stage3Parts/><Stage2Parts/>"
        "<Stage1Parts/>");
    EXPECT_TRUE(run.texts().empty());
    const AxialStage* const stage3 = stageOf(fixture.rocket(), 0);
    const AxialStage* const stage2 = stageOf(fixture.rocket(), 1);
    const AxialStage* const stage1 = stageOf(fixture.rocket(), 2);
    ASSERT_NE(stage3, nullptr);
    ASSERT_NE(stage2, nullptr);
    ASSERT_NE(stage1, nullptr);
    EXPECT_TRUE(stage3->isMassOverridden());
    EXPECT_TRUE(stage3->isSubcomponentsOverriddenMass());
    EXPECT_EQ(stage3->getOverrideMass(), 4000.0 / 1000);
    EXPECT_TRUE(stage3->isCGOverridden());
    EXPECT_TRUE(stage3->isSubcomponentsOverriddenCG());
    EXPECT_EQ(stage3->getOverrideCGX(), 1058.29 / 1000);
    // A mass or a CG of 0 overrides nothing.
    EXPECT_FALSE(stage2->isMassOverridden());
    EXPECT_TRUE(stage2->isCGOverridden());
    EXPECT_EQ(stage2->getOverrideCGX(), 0.3);
    EXPECT_TRUE(stage1->isMassOverridden());
    EXPECT_EQ(stage1->getOverrideMass(), 250.5 / 1000);
    EXPECT_FALSE(stage1->isCGOverridden());
}

TEST(RocketDesignHandler, TheOverridesAreReadBeforeTheStage)
{
    HandlerFixture   fixture;
    const HandlerRun run = runDesign(fixture, "<Stage3Parts/><Stage3Mass>4000</Stage3Mass>");
    EXPECT_TRUE(run.texts().empty());
    const AxialStage* const stage = stageOf(fixture.rocket(), 0);
    ASSERT_NE(stage, nullptr);
    EXPECT_FALSE(stage->isMassOverridden());
}

// OpenRocket's warning for E09-stagecount-abc.rkt; the stage count stays 1.
TEST(RocketDesignHandler, ANumberThatCannotBeReadGivesJavasWarning)
{
    HandlerFixture   fixture;
    const HandlerRun run =
        runDesign(fixture,
                  "<StageCount>abc</StageCount><Stage3Mass>x</Stage3Mass><Stage1CGAlone>"
                  "</Stage1CGAlone><Stage3Parts/><Stage2Parts/>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(),
              (Texts{stageNumberWarning("StageCount", "abc"), stageNumberWarning("Stage3Mass", "x"),
                     stageNumberWarning("Stage1CGAlone", "")}));
    EXPECT_EQ(fixture.rocket().getChildCount(), 1U);
}

// Not OpenRocket's (decision L3 of the .ork loader): Java overrides a stage with an infinite
// mass, and passes a NaN over without a word.
TEST(RocketDesignHandler, AStageNumberThatIsNotFiniteCannotBeRead)
{
    HandlerFixture   fixture;
    const HandlerRun run = runDesign(
        fixture, "<Stage3Mass>Infinity</Stage3Mass><Stage3CG>NaN</Stage3CG><Stage3Parts/>");
    EXPECT_EQ(run.texts(), (Texts{stageNumberWarning("Stage3Mass", "Infinity"),
                                  stageNumberWarning("Stage3CG", "NaN")}));
    const AxialStage* const stage = stageOf(fixture.rocket(), 0);
    ASSERT_NE(stage, nullptr);
    EXPECT_FALSE(stage->isMassOverridden());
    EXPECT_FALSE(stage->isCGOverridden());
}

TEST(RocketDesignHandler, TheNumbersArePlainTextAndAnythingElseIsPassedOver)
{
    HandlerFixture      fixture;
    RocketDesignHandler handler(fixture.context(), fixture.rocket());
    WarningSet          warnings;
    for (const std::string_view element :
         {"Name", "StageCount", "Stage3Mass", "Stage2Mass", "Stage1Mass", "Stage3CG",
          "Stage2CGAlone", "Stage1CGAlone"})
    {
        EXPECT_EQ(handler.openElement(element, {}, warnings).value_or(nullptr),
                  &PlainTextHandler::instance())
            << element;
    }
    // Stage321CG and Stage32CG are written by RockSim and not read; Stage2Parts with one stage.
    for (const std::string_view element : {"Stage321CG", "Stage32CG", "Stage2Parts", "FixedCd"})
    {
        EXPECT_EQ(handler.openElement(element, {}, warnings).value_or(&handler), nullptr)
            << element;
    }
    EXPECT_EQ(warnings.size(), 0U);
}

// Not OpenRocket's: the .ork loader's bound on the stages and pods of a rocket.
TEST(RocketDesignHandler, AStageBeyondTheBoundIsNotAdded)
{
    HandlerFixture fixture;
    std::string    body;
    for (std::size_t i = 0; i <= DocumentConfig::kMaxAssemblies; ++i)
    {
        body +=
            "<Stage3Parts><SubAssembly><AttachedParts><RingTail/></AttachedParts></SubAssembly>"
            "</Stage3Parts>";
    }
    const HandlerRun run = runDesign(fixture, body);
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(fixture.rocket().getChildCount(), DocumentConfig::kMaxAssemblies);
    // The ring tails of the stages that are read give one warning (a WarningSet holds one of
    // each text), and the stage that is not added is not read at all.
    const Texts texts = run.texts();
    ASSERT_FALSE(texts.empty());
    EXPECT_EQ(texts.back(), LoaderWarnings::tooManyAssemblies("Stage"));
    EXPECT_EQ(texts.size(), 2U);
}

}  // namespace
