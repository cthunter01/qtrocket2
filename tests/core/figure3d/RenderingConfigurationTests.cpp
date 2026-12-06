#include "QtRocket/figure3d/RenderingConfiguration.h"

#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{
namespace
{

TEST(RenderingConfiguration, StartsWithEveryDefault)
{
    const RenderingConfiguration config;
    EXPECT_EQ(RenderQuality::HIGH, config.getQuality().getQuality());
    EXPECT_TRUE(config.getVisualEffects().areCaretsVisible());
    EXPECT_EQ(RenderMode::FINISHED, config.getDisplay().getMode());
}

TEST(RenderingConfiguration, ChangesNotifyNobodyUntilNotifyListeners)
{
    RenderingConfiguration                     config;
    std::vector<const RenderingConfiguration*> notified;
    auto                                       connection = config.changed().connect(
        [&notified](const RenderingConfiguration& changed) { notified.push_back(&changed); });

    config.getQuality().setShadowsEnabled(true);
    config.getVisualEffects().setOriginAxesVisible(true);
    config.getDisplay().setMode(RenderMode::XRAY);
    EXPECT_TRUE(notified.empty());

    config.notifyListeners();
    ASSERT_EQ(1U, notified.size());
    EXPECT_EQ(&config, notified.front());
    EXPECT_TRUE(notified.front()->getQuality().isShadowsEnabled());

    connection.disconnect();  // Java's removeListener()
    config.notifyListeners();
    EXPECT_EQ(1U, notified.size());
}

TEST(RenderingConfiguration, ListenersRunInTheOrderTheyConnected)
{
    RenderingConfiguration config;
    std::vector<int>       order;
    config.changed().connect([&order](const RenderingConfiguration&) { order.push_back(1); });
    config.changed().connect([&order](const RenderingConfiguration&) { order.push_back(2); });
    config.notifyListeners();
    EXPECT_EQ((std::vector<int>{1, 2}), order);
}

}  // namespace
}  // namespace QtRocket
