#include "QtRocket/file/rocksim/AttachedPartsHandler.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/SubAssemblyHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/BodyTube.h"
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

}  // namespace
