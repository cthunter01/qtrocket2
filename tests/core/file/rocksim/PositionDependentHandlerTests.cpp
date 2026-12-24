#include "QtRocket/file/rocksim/PositionDependentHandler.h"

#include <cmath>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// PositionDependentHandler: where a RockSim part stands along its owner. The cases of
// OpenRocket's StreamerHandlerTest.testEndHandler() for the position (StreamerHandler is a
// PositionDependentHandler; its own port is in StreamerHandlerTests.cpp), and the failures of
// OpenRocket's import of E03-innertube-xb-abc.rkt.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::ErrorCode;
using QtRocket::MassComponent;
using QtRocket::PositionDependentHandler;
using QtRocket::Result;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using QtRocket::Test::TestPartHandler;

/// A part of the tests that RockSim places along its owner.
template <class C>
using PositionedPart = TestPartHandler<C, PositionDependentHandler>;

/// The message of the failure of @p result, or "" when there is none.
[[nodiscard]] std::string failureText(const Result<void>& result)
{
    return result.has_value() ? std::string() : result.error().message;
}

// The positions of StreamerHandlerTest.testEndHandler(), on a streamer of a body tube.
TEST(PositionDependentHandler, XbAndLocationModePlaceThePart)
{
    HandlerFixture                     fixture;
    BodyTube                           tube;
    WarningSet                         warnings;
    PositionedPart<QtRocket::Streamer> handler(fixture.context(), tube, warnings);
    const QtRocket::Streamer&          component = handler.getComponent();

    EXPECT_TRUE(handler.closeElement("Xb", {}, "-10", warnings).has_value());
    EXPECT_TRUE(handler.closeElement("LocationMode", {}, "1", warnings).has_value());
    EXPECT_TRUE(handler.endHandler("Streamer", {}, "", warnings).has_value());
    EXPECT_EQ(component.getAxialMethod(), AxialMethod::ABSOLUTE);
    EXPECT_NEAR(component.getAxialOffset(), -10.0 / 1000, 0.001);

    EXPECT_TRUE(handler.closeElement("Xb", {}, "-10", warnings).has_value());
    EXPECT_TRUE(handler.closeElement("LocationMode", {}, "2", warnings).has_value());
    EXPECT_TRUE(handler.endHandler("Streamer", {}, "", warnings).has_value());
    EXPECT_EQ(component.getAxialMethod(), AxialMethod::BOTTOM);
    EXPECT_NEAR(component.getAxialOffset(), 10.0 / 1000, 0.001);
    EXPECT_EQ(warnings.size(), 0U);
}

TEST(PositionDependentHandler, APartIsAtTheTopOfItsOwnerUnlessItSaysOtherwise)
{
    HandlerFixture                fixture;
    BodyTube                      tube;
    WarningSet                    warnings;
    PositionedPart<MassComponent> handler(fixture.context(), tube, warnings);
    const HandlerRun run = runHandler(handler, "<MassObject><Xb>260.35</Xb></MassObject>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getComponent().getAxialMethod(), AxialMethod::TOP);
    EXPECT_EQ(handler.getComponent().getAxialOffset(), 260.35 / 1000);
    // An unknown code is TOP too.
    const HandlerRun unknown =
        runHandler(handler, "<MassObject><LocationMode>7</LocationMode></MassObject>");
    EXPECT_EQ(handler.getComponent().getAxialMethod(), AxialMethod::TOP);
    EXPECT_TRUE(unknown.texts().empty());
}

// Java's -1.0 * 0.0: the .ork file of "Sleeve " of rocksimTestRocket2 and 3 says "-0.0".
TEST(PositionDependentHandler, ThePositionFromTheBackIsNegatedAndZeroIsMinusZero)
{
    HandlerFixture                fixture;
    BodyTube                      tube;
    WarningSet                    warnings;
    PositionedPart<MassComponent> handler(fixture.context(), tube, warnings);
    const HandlerRun              run =
        runHandler(handler, "<MassObject><Xb>0.</Xb><LocationMode>2</LocationMode></MassObject>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getComponent().getAxialMethod(), AxialMethod::BOTTOM);
    EXPECT_EQ(handler.getComponent().getAxialOffset(), 0.0);
    EXPECT_TRUE(std::signbit(handler.getComponent().getAxialOffset()));
}

// Rings, mass objects and fin sets are placed before they are attached.
TEST(PositionDependentHandler, APartInNoTreeTakesTheOffsetAsItsPosition)
{
    HandlerFixture                fixture;
    PositionedPart<MassComponent> handler(fixture.context());
    const HandlerRun              run =
        runHandler(handler, "<MassObject><Xb>25</Xb><LocationMode>2</LocationMode></MassObject>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getComponent().getAxialMethod(), AxialMethod::BOTTOM);
    EXPECT_EQ(handler.getComponent().getAxialOffset(), -0.025);
    EXPECT_EQ(handler.getComponent().getPosition().x, -0.025);
}

TEST(PositionDependentHandler, AnAssemblyInNoTreeIsNotPlaced)
{
    HandlerFixture                          fixture;
    PositionedPart<QtRocket::PodSet>        pods(fixture.context());
    PositionedPart<QtRocket::ParallelStage> stage(fixture.context());
    const AxialMethod                       podsMethod  = pods.getComponent().getAxialMethod();
    const AxialMethod                       stageMethod = stage.getComponent().getAxialMethod();
    constexpr std::string_view              kPlaced =
        "<ExternalPod><Xb>25</Xb><LocationMode>1</LocationMode></ExternalPod>";
    EXPECT_TRUE(runHandler(pods, kPlaced).result.has_value());
    EXPECT_TRUE(runHandler(stage, kPlaced).result.has_value());
    EXPECT_EQ(pods.getComponent().getAxialMethod(), podsMethod);
    EXPECT_EQ(stage.getComponent().getAxialMethod(), stageMethod);

    // In a tree it is.
    BodyTube                         tube;
    WarningSet                       warnings;
    PositionedPart<QtRocket::PodSet> attached(fixture.context(), tube, warnings);
    EXPECT_TRUE(runHandler(attached, kPlaced).result.has_value());
    EXPECT_EQ(attached.getComponent().getAxialMethod(), AxialMethod::ABSOLUTE);
}

// Java reads both outside the try of the other numbers: OpenRocket's import of
// E03-innertube-xb-abc.rkt fails with "Exception loading stream: For input string: "abc"".
TEST(PositionDependentHandler, APositionThatCannotBeReadFailsTheLoad)
{
    HandlerFixture                fixture;
    BodyTube                      tube;
    WarningSet                    warnings;
    PositionedPart<MassComponent> handler(fixture.context(), tube, warnings);
    const Result<void>            xb = handler.closeElement("Xb", {}, "abc", warnings);
    EXPECT_EQ(failureText(xb), "For input string: \"abc\"");
    EXPECT_EQ(xb.error().code, ErrorCode::INVALID_ARGUMENT);
    EXPECT_EQ(failureText(handler.closeElement("Xb", {}, "", warnings)), "empty String");
    EXPECT_EQ(failureText(handler.closeElement("LocationMode", {}, "1.0", warnings)),
              "For input string: \"1.0\"");
    EXPECT_EQ(failureText(handler.closeElement("LocationMode", {}, " 1", warnings)),
              "For input string: \" 1\"");
    EXPECT_EQ(warnings.size(), 0U);
    // Through the reader: the element that fails ends the reading.
    const HandlerRun run =
        runHandler(handler, "<MassObject><Xb>abc</Xb><Name>Not read</Name></MassObject>");
    EXPECT_EQ(failureText(run.result), "For input string: \"abc\"");
    EXPECT_NE(handler.getComponent().getName(), "Not read");
}

// OpenRocket bug 204, found while porting: OpenRocket takes an <Xb> of NaN, and setAxialOffset()
// then dies of the BugException "setAxialOffset is broken -- attempted to update as NaN"
// (RocketComponent.java:1528-1529), which keeps the design from opening. Here a NaN or an
// infinity is a number that cannot be read (decision L3 of the .ork loader).
TEST(PositionDependentHandler, APositionThatIsNotFiniteFailsTheLoad)
{
    HandlerFixture                fixture;
    BodyTube                      tube;
    WarningSet                    warnings;
    PositionedPart<MassComponent> handler(fixture.context(), tube, warnings);
    EXPECT_EQ(failureText(handler.closeElement("Xb", {}, "NaN", warnings)),
              "For input string: \"NaN\"");
    EXPECT_EQ(failureText(handler.closeElement("Xb", {}, "-Infinity", warnings)),
              "For input string: \"-Infinity\"");
    // The position kept is the last that could be read, and placing the part is harmless.
    EXPECT_TRUE(handler.endHandler("MassObject", {}, "", warnings).has_value());
    EXPECT_EQ(handler.getComponent().getAxialOffset(), 0.0);
}

// The common elements are read first, and their failures are warnings.
TEST(PositionDependentHandler, ReadsTheElementsOfEveryPartToo)
{
    HandlerFixture                fixture;
    BodyTube                      tube;
    WarningSet                    warnings;
    PositionedPart<MassComponent> handler(fixture.context(), tube, warnings);
    const HandlerRun              run =
        runHandler(handler, "<MassObject><Name>Weight</Name><KnownMass>x</KnownMass></MassObject>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getComponent().getName(), "Weight");
    EXPECT_EQ(run.texts(),
              (std::vector<std::string>{
                  "Could not convert KnownMass value of x.  It is expected to be a number."}));
}

// A body component is placed by its order: a BaseHandler does not read Xb.
TEST(PositionDependentHandler, ABaseHandlerDoesNotReadThePosition)
{
    HandlerFixture            fixture;
    QtRocket::AxialStage      stage;
    WarningSet                warnings;
    TestPartHandler<BodyTube> handler(fixture.context(), stage, warnings);
    const HandlerRun          run =
        runHandler(handler, "<BodyTube><Xb>abc</Xb><LocationMode>2</LocationMode></BodyTube>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(handler.getComponent().getAxialMethod(), AxialMethod::AFTER);
}

}  // namespace
