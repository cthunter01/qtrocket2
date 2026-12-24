#include "QtRocket/file/rocksim/StageHandler.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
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

}  // namespace
