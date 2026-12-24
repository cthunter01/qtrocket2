#include "QtRocket/file/rocksim/StageHandler.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/NoseConeHandler.h"
#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"

// StageHandler: the parts of a stage of a RockSim design.

namespace
{

using QtRocket::AxialStage;
using QtRocket::ElementHandler;
using QtRocket::Result;
using QtRocket::StageHandler;
using QtRocket::SubAssemblyHandler;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* stagePartHandler(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

TEST(StageHandler, ASubAssemblyIsReadOnTheStage)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    StageHandler      handler(fixture.context(), stage);
    WarningSet        warnings;
    const auto* const sub = dynamic_cast<const SubAssemblyHandler*>(
        stagePartHandler(handler.openElement("SubAssembly", {}, warnings)));
    ASSERT_NE(sub, nullptr);
    EXPECT_EQ(&sub->getComponent(), &stage);
    EXPECT_EQ(sub->getDepth(), StageHandler::kPartDepth);
    EXPECT_EQ(StageHandler::kPartDepth, 2);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(StageHandler, AnythingElseIsPassedOverWithoutAWord)
{
    HandlerFixture fixture;
    AxialStage     stage;
    StageHandler   handler(fixture.context(), stage);
    WarningSet     warnings;
    EXPECT_EQ(stagePartHandler(handler.openElement("LaunchLug", {}, warnings)), nullptr);
    EXPECT_EQ(stagePartHandler(handler.openElement("AttachedParts", {}, warnings)), nullptr);
    EXPECT_EQ(stagePartHandler(handler.openElement("ExternalPod", {}, warnings)), nullptr);
    EXPECT_EQ(warnings.size(), 0U);
}

// AbstractElementHandler's closeElement(): a part's own text is unknown.
TEST(StageHandler, APartsOwnTextGetsTheWarningOfUnknownText)
{
    HandlerFixture fixture;
    AxialStage     stage;
    StageHandler   handler(fixture.context(), stage);
    WarningSet     warnings;
    EXPECT_TRUE(handler.closeElement("NoseCone", {}, " \n ", warnings).has_value());
    EXPECT_TRUE(handler.closeElement("NoseCone", {}, "x", warnings).has_value());
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (std::vector<std::string>{"Unknown text in element 'NoseCone', ignoring."}));
}

// The body components of a stage: each its handler on the stage, at the depth of a part of a
// stage (RockSimHandler.java:354-366).
TEST(StageHandler, TheBodyComponentsAreReadOnTheStage)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    StageHandler      handler(fixture.context(), stage);
    WarningSet        warnings;
    const auto* const nose = dynamic_cast<const QtRocket::NoseConeHandler*>(
        stagePartHandler(handler.openElement("NoseCone", {}, warnings)));
    ASSERT_NE(nose, nullptr);
    EXPECT_EQ(nose->getDepth(), StageHandler::kPartDepth);
    EXPECT_NE(dynamic_cast<const QtRocket::BodyTubeHandler*>(
                  stagePartHandler(handler.openElement("BodyTube", {}, warnings))),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::TransitionHandler*>(
                  stagePartHandler(handler.openElement("Transition", {}, warnings))),
              nullptr);
    EXPECT_EQ(warnings.size(), 0U);
    // Each attached its component to the stage when it was made.
    ASSERT_EQ(stage.getChildCount(), 3U);
    EXPECT_EQ(stage.getChild(0).getComponentName(), "Nose Cone");
    EXPECT_EQ(stage.getChild(1).getComponentName(), "Body Tube");
    EXPECT_EQ(stage.getChild(2).getComponentName(), "Transition");
}

}  // namespace
