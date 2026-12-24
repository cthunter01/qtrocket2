#include "QtRocket/file/rocksim/TubeFinSetHandler.h"

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// TubeFinSetHandler: a RockSim tube fin set. The port of OpenRocket's TubeFinSetHandlerTest
// (Java's null context is the fixture's here), then QtRocket's tests of what it does not reach.

namespace
{

using QtRocket::BodyTube;
using QtRocket::Finish;
using QtRocket::RockSimCommonConstants;
using QtRocket::TubeFinSet;
using QtRocket::TubeFinSetHandler;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::warningTexts;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;
constexpr double kRadius = RockSimCommonConstants::kRockSimToOpenRocketRadius;

// Port of TubeFinSetHandlerTest.testAsOpenRocket.
TEST(TubeFinSetHandler, AsOpenRocket)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    TubeFinSetHandler handler(fixture.context(), tube, warnings);

    EXPECT_TRUE(closeElementOf(handler, "Name", "The name", warnings));
    EXPECT_TRUE(closeElementOf(handler, "TubeCount", "4", warnings));
    EXPECT_TRUE(closeElementOf(handler, "RadialAngle", ".123", warnings));

    const TubeFinSet& fins = handler.getComponent();
    EXPECT_EQ(0U, warnings.size());

    EXPECT_EQ(fins.getName(), "The name");
    EXPECT_EQ(4, fins.getFinCount());

    EXPECT_NEAR(0.123, fins.getBaseRotation(), 0.0);

    EXPECT_TRUE(closeElementOf(handler, "OD", "-1", warnings));
    EXPECT_NEAR(0.0, fins.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "0", warnings));
    EXPECT_NEAR(0.0, fins.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "75", warnings));
    EXPECT_NEAR(75.0 / kRadius, fins.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ID", "-1", warnings));
    EXPECT_NEAR(0.0, fins.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ID", "0", warnings));
    EXPECT_NEAR(0.0, fins.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ID", "75", warnings));
    EXPECT_NEAR(75.0 / kRadius, fins.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ID", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Len", "-1", warnings));
    EXPECT_NEAR(0.0, fins.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, fins.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, fins.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "-1", warnings));
    EXPECT_EQ(Finish::NORMAL, fins.getFinish());
    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "100", warnings));
    EXPECT_EQ(Finish::NORMAL, fins.getFinish());
    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();
}

// ------------------------------------------------------------------------- QtRocket's tests

// The tube fin set keeps 8 of a larger count and at least 1, as OpenRocket's does: no other
// bound applies (the .ork loader's fincount has none either), and a count that is no number gets
// the warning.
TEST(TubeFinSetHandler, TheTubeCountIsKeptWithinOneToEight)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    TubeFinSetHandler handler(fixture.context(), tube, warnings);
    EXPECT_TRUE(closeElementOf(handler, "TubeCount", "2147483647", warnings));
    EXPECT_EQ(handler.getComponent().getFinCount(), 8);
    EXPECT_TRUE(closeElementOf(handler, "TubeCount", "0", warnings));
    EXPECT_EQ(handler.getComponent().getFinCount(), 1);
    EXPECT_TRUE(closeElementOf(handler, "TubeCount", "3.0", warnings));
    EXPECT_EQ(handler.getComponent().getFinCount(), 1);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"Could not convert TubeCount value of 3.0.  It is expected to be a number."}));
}

// Not OpenRocket's: a count that would take the rocket beyond the .ork loader's bound on its
// instances is not set (as the .ork loader's fincount, asked for the 8 tubes the set keeps).
TEST(TubeFinSetHandler, ACountBeyondTheLoadersInstancesIsNotSet)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    TubeFinSetHandler handler(fixture.context(), tube, warnings);
    // A lug of 100000 instances beside the tubes: no more instances fit.
    tube.addChild(std::make_unique<QtRocket::LaunchLug>())
        .setInstanceCount(static_cast<int>(QtRocket::DocumentConfig::kMaxInstances));
    const int count = handler.getComponent().getFinCount();
    EXPECT_LT(count, 8);
    EXPECT_TRUE(closeElementOf(handler, "TubeCount", "8", warnings));
    EXPECT_EQ(handler.getComponent().getFinCount(), count);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{std::string(QtRocket::LoaderWarnings::kCountBeyondInstances)}));
}

}  // namespace
