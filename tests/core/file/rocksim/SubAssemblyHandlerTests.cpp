#include "QtRocket/file/rocksim/SubAssemblyHandler.h"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/NoseConeHandler.h"
#include "QtRocket/file/rocksim/RingHandler.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"

// SubAssemblyHandler: a RockSim <SubAssembly>, whose parts go to the component it stands in.

namespace
{

using QtRocket::AxialStage;
using QtRocket::ComponentHandler;
using QtRocket::ElementHandler;
using QtRocket::LoaderWarnings;
using QtRocket::Result;
using QtRocket::SubAssemblyHandler;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using QtRocket::Test::warningTexts;

using Texts = std::vector<std::string>;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedHandler(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

TEST(SubAssemblyHandler, ItsAttachedPartsAreReadByItself)
{
    HandlerFixture     fixture;
    AxialStage         stage;
    SubAssemblyHandler handler(fixture.context(), stage, 2);
    WarningSet         warnings;
    EXPECT_EQ(openedHandler(handler.openElement("AttachedParts", {}, warnings)), &handler);
    EXPECT_EQ(&handler.getComponent(), &stage);
    EXPECT_EQ(warnings.size(), 0U);
}

// What it says of itself is not read: its parts are placed against its parent.
TEST(SubAssemblyHandler, ItsOwnElementsArePassedOverWithoutAWord)
{
    HandlerFixture     fixture;
    AxialStage         stage;
    SubAssemblyHandler handler(fixture.context(), stage, 2);
    const HandlerRun   run =
        runHandler(handler,
                   "<SubAssembly><Name>Payload</Name><Xb>12</Xb><LocationMode>2</LocationMode>"
                   "<AttachedParts><RingTail/></AttachedParts></SubAssembly>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), (Texts{"Ring tails are not currently supported. Ignoring."}));
    EXPECT_EQ(stage.getName(), "Stage");
    EXPECT_EQ(stage.getChildCount(), 0U);
}

TEST(SubAssemblyHandler, ASubAssemblyInASubAssemblyIsOneLevelDeeper)
{
    HandlerFixture     fixture;
    AxialStage         stage;
    SubAssemblyHandler handler(fixture.context(), stage, 2);
    WarningSet         warnings;
    const auto* const  inner = dynamic_cast<const SubAssemblyHandler*>(
        openedHandler(handler.openElement("SubAssembly", {}, warnings)));
    ASSERT_NE(inner, nullptr);
    EXPECT_EQ(inner->getDepth(), 3);
    EXPECT_EQ(&inner->getComponent(), &stage);
}

// Not OpenRocket's: a file of subassemblies within subassemblies is read to the deepest level
// the .ork loader takes, and no further.
TEST(SubAssemblyHandler, SubAssembliesBeyondTheDeepestLevelAreNotRead)
{
    HandlerFixture     fixture;
    AxialStage         stage;
    SubAssemblyHandler deepest(fixture.context(), stage, ComponentHandler::kMaxDepth);
    WarningSet         warnings;
    EXPECT_EQ(openedHandler(deepest.openElement("SubAssembly", {}, warnings)), nullptr);
    EXPECT_EQ(openedHandler(deepest.openElement("BodyTube", {}, warnings)), nullptr);
    EXPECT_EQ(openedHandler(deepest.openElement("NoseCone", {}, warnings)), nullptr);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{LoaderWarnings::rockSimElementNestedTooDeeply("SubAssembly"),
                     LoaderWarnings::rockSimElementNestedTooDeeply("BodyTube"),
                     LoaderWarnings::rockSimElementNestedTooDeeply("NoseCone")}));
}

// The key override of the class: a <BodyTube>, <Transition> or <NoseCone> is the external
// component on the component the <SubAssembly> stands in, one level deeper, where
// AttachedPartsHandler would make an inner tube of a <BodyTube>.
TEST(SubAssemblyHandler, ItsBodyTubesTransitionsAndNoseConesAreExternalParts)
{
    HandlerFixture     fixture;
    AxialStage         stage;
    SubAssemblyHandler handler(fixture.context(), stage, 2);
    WarningSet         warnings;
    const auto* const  tube = dynamic_cast<const QtRocket::BodyTubeHandler*>(
        openedHandler(handler.openElement("BodyTube", {}, warnings)));
    ASSERT_NE(tube, nullptr);
    EXPECT_EQ(tube->getDepth(), 3);
    EXPECT_NE(dynamic_cast<const QtRocket::TransitionHandler*>(
                  openedHandler(handler.openElement("Transition", {}, warnings))),
              nullptr);
    EXPECT_NE(dynamic_cast<const QtRocket::NoseConeHandler*>(
                  openedHandler(handler.openElement("NoseCone", {}, warnings))),
              nullptr);
    // The parts that are not body components are AttachedPartsHandler's.
    EXPECT_NE(dynamic_cast<const QtRocket::RingHandler*>(
                  openedHandler(handler.openElement("Ring", {}, warnings))),
              nullptr);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(stage.getChildCount(), 3U);
}

}  // namespace
