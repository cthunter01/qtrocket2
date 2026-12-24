#include "QtRocket/file/rocksim/AttachedPartsHandler.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/file/rocksim/FinSetHandler.h"
#include "QtRocket/file/rocksim/InnerBodyTubeHandler.h"
#include "QtRocket/file/rocksim/LaunchLugHandler.h"
#include "QtRocket/file/rocksim/MassObjectHandler.h"
#include "QtRocket/file/rocksim/NoseConeHandler.h"
#include "QtRocket/file/rocksim/ParachuteHandler.h"
#include "QtRocket/file/rocksim/PodHandler.h"
#include "QtRocket/file/rocksim/RingHandler.h"
#include "QtRocket/file/rocksim/StreamerHandler.h"
#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
#include "QtRocket/file/rocksim/TubeFinSetHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"

// AttachedPartsHandler: the parts of a RockSim component. The handlers of the parts themselves
// are the subjects of their own tests (the component handlers'); here is what the handler does
// with the elements it is given, and its bound on how deeply a file nests its parts.

namespace
{

using QtRocket::AttachedPartsHandler;
using QtRocket::BodyTube;
using QtRocket::ComponentHandler;
using QtRocket::ElementHandler;
using QtRocket::LoaderWarnings;
using QtRocket::Result;
using QtRocket::SubAssemblyHandler;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::warningTexts;

using Texts = std::vector<std::string>;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* handlerOf(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

TEST(AttachedPartsHandler, KnowsItsContextComponentAndDepth)
{
    HandlerFixture             fixture;
    BodyTube                   tube;
    const AttachedPartsHandler handler(fixture.context(), tube, 3);
    EXPECT_EQ(&handler.getContext(), &fixture.context());
    EXPECT_EQ(&handler.getComponent(), &tube);
    EXPECT_EQ(handler.getDepth(), 3);
}

TEST(AttachedPartsHandler, ARingTailIsPassedOverWithJavasWarning)
{
    HandlerFixture                fixture;
    BodyTube                      tube;
    AttachedPartsHandler          handler(fixture.context(), tube, 2);
    WarningSet                    warnings;
    const Result<ElementHandler*> opened = handler.openElement("RingTail", {}, warnings);
    ASSERT_TRUE(opened.has_value());
    EXPECT_EQ(handlerOf(opened), nullptr);
    EXPECT_EQ(warningTexts(warnings), (Texts{"Ring tails are not currently supported. Ignoring."}));
}

TEST(AttachedPartsHandler, AnythingElseIsPassedOverWithoutAWord)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    AttachedPartsHandler handler(fixture.context(), tube, 2);
    WarningSet           warnings;
    EXPECT_EQ(handlerOf(handler.openElement("AttachedParts", {}, warnings)), nullptr);
    EXPECT_EQ(handlerOf(handler.openElement("Bulkhead", {}, warnings)), nullptr);
    EXPECT_EQ(handlerOf(handler.openElement("bodytube", {}, warnings)), nullptr);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(AttachedPartsHandler, ASubAssemblyIsReadOnTheSameComponentOneLevelDeeper)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    AttachedPartsHandler handler(fixture.context(), tube, 4);
    WarningSet           warnings;
    const auto* const    sub = dynamic_cast<const SubAssemblyHandler*>(
        handlerOf(handler.openElement("SubAssembly", {}, warnings)));
    ASSERT_NE(sub, nullptr);
    EXPECT_EQ(&sub->getComponent(), &tube);
    EXPECT_EQ(sub->getDepth(), 5);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(AttachedPartsHandler, ThePartsAreJavasThirteenElements)
{
    constexpr std::array<std::string_view, 13> kParts{
        "FinSet",   "CustomFinSet", "LaunchLug", "Parachute",   "Streamer",   "MassObject", "Ring",
        "BodyTube", "Transition",   "NoseCone",  "SubAssembly", "TubeFinSet", "ExternalPod"};
    for (const std::string_view part : kParts)
    {
        EXPECT_TRUE(AttachedPartsHandler::isPartElement(part)) << part;
    }
    EXPECT_FALSE(AttachedPartsHandler::isPartElement("RingTail"));
    EXPECT_FALSE(AttachedPartsHandler::isPartElement("AttachedParts"));
    EXPECT_FALSE(AttachedPartsHandler::isPartElement("finset"));
}

// Not OpenRocket's: a part may stand as deep as the .ork loader takes a component.
TEST(AttachedPartsHandler, APartBeyondTheDeepestLevelIsNotRead)
{
    WarningSet warnings;
    EXPECT_FALSE(
        AttachedPartsHandler::isNestedTooDeeply(ComponentHandler::kMaxDepth, "BodyTube", warnings));
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_TRUE(AttachedPartsHandler::isNestedTooDeeply(ComponentHandler::kMaxDepth + 1, "BodyTube",
                                                        warnings));
    EXPECT_EQ(warningTexts(warnings),
              (Texts{LoaderWarnings::rockSimElementNestedTooDeeply("BodyTube")}));

    HandlerFixture       fixture;
    BodyTube             tube;
    AttachedPartsHandler deepest(fixture.context(), tube, ComponentHandler::kMaxDepth);
    WarningSet           deeper;
    EXPECT_EQ(handlerOf(deepest.openElement("SubAssembly", {}, deeper)), nullptr);
    // A ring tail is no part.
    EXPECT_EQ(handlerOf(deepest.openElement("RingTail", {}, deeper)), nullptr);
    EXPECT_EQ(warningTexts(deeper),
              (Texts{LoaderWarnings::rockSimElementNestedTooDeeply("SubAssembly"),
                     "Ring tails are not currently supported. Ignoring."}));
}

/// Whether the handler @p result holds is a @p H.
template <class H>
[[nodiscard]] bool isHandlerOf(const Result<ElementHandler*>& result)
{
    return dynamic_cast<const H*>(handlerOf(result)) != nullptr;
}

// The parts, each its handler on the component, one level deeper (AttachedPartsHandler.java:49-96).
TEST(AttachedPartsHandler, ThePartsAreReadByTheirHandlers)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    AttachedPartsHandler handler(fixture.context(), tube, 2);
    WarningSet           warnings;
    EXPECT_TRUE(
        isHandlerOf<QtRocket::LaunchLugHandler>(handler.openElement("LaunchLug", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::MassObjectHandler>(handler.openElement("MassObject", {}, warnings)));
    EXPECT_TRUE(isHandlerOf<QtRocket::RingHandler>(handler.openElement("Ring", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::TransitionHandler>(handler.openElement("Transition", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::NoseConeHandler>(handler.openElement("NoseCone", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::TubeFinSetHandler>(handler.openElement("TubeFinSet", {}, warnings)));
    EXPECT_TRUE(isHandlerOf<QtRocket::FinSetHandler>(handler.openElement("FinSet", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::FinSetHandler>(handler.openElement("CustomFinSet", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::ParachuteHandler>(handler.openElement("Parachute", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::StreamerHandler>(handler.openElement("Streamer", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::PodHandler>(handler.openElement("ExternalPod", {}, warnings)));
    const auto* const pod = dynamic_cast<const QtRocket::PodHandler*>(
        handlerOf(handler.openElement("ExternalPod", {}, warnings)));
    ASSERT_NE(pod, nullptr);
    EXPECT_EQ(pod->getDepth(), 3);
    const auto* const lug = dynamic_cast<const QtRocket::LaunchLugHandler*>(
        handlerOf(handler.openElement("LaunchLug", {}, warnings)));
    ASSERT_NE(lug, nullptr);
    EXPECT_EQ(lug->getDepth(), 3);
}

// RockSim makes no difference between a body tube and an inner tube: a <BodyTube> is a body
// tube below a pod set, which takes body tubes, and an inner tube below anything else.
TEST(AttachedPartsHandler, ABodyTubeIsAnInnerTubeButInAPodSet)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    QtRocket::PodSet     pods;
    AttachedPartsHandler inTube(fixture.context(), tube, 2);
    AttachedPartsHandler inPods(fixture.context(), pods, 3);
    WarningSet           warnings;
    EXPECT_TRUE(
        isHandlerOf<QtRocket::InnerBodyTubeHandler>(inTube.openElement("BodyTube", {}, warnings)));
    EXPECT_TRUE(
        isHandlerOf<QtRocket::BodyTubeHandler>(inPods.openElement("BodyTube", {}, warnings)));
    EXPECT_EQ(warnings.size(), 0U);
    ASSERT_EQ(tube.getChildCount(), 1U);
    EXPECT_EQ(tube.getChild(0).getComponentName(), "Inner Tube");
    ASSERT_EQ(pods.getChildCount(), 1U);
    EXPECT_EQ(pods.getChild(0).getComponentName(), "Body Tube");
}

}  // namespace
