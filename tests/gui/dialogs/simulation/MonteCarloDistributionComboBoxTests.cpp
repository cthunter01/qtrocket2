#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"

#include <optional>

#include <QComboBox>
#include <QObject>
#include <QSignalSpy>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

// The distribution editor of OpenRocket's Monte Carlo setup dialog (DistributionComboBox with its
// DistributionListRenderer): every distribution listed, those the row cannot take shown disabled
// with why, and refused.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloDistributionComboBoxTest = Gui::Test::GuiTest;
using Combo                              = MonteCarloDistributionComboBox;

/// The item of @p combo for @p distribution; a failure and null without one.
[[nodiscard]] const QStandardItem* itemOf(const Combo& combo, MonteCarloDistribution distribution)
{
    const auto* const items = qobject_cast<const QStandardItemModel*>(combo.model());
    if (items == nullptr)
    {
        ADD_FAILURE() << "no item model";
        return nullptr;
    }
    return items->item(Combo::indexOf(distribution));
}

/// Whether @p combo shows @p distribution's item enabled (and without a tool tip) or disabled
/// with Java's relativeOnly tool tip, as @p enabled says.
[[nodiscard]] testing::AssertionResult isShownEnabled(const Combo&           combo,
                                                      MonteCarloDistribution distribution,
                                                      bool                   enabled)
{
    const QStandardItem* const item = itemOf(combo, distribution);
    if (item == nullptr)
    {
        return testing::AssertionFailure() << "no item";
    }
    const QString expectedTip =
        enabled ? QString()
                : QStringLiteral(
                      "Log-normal applies only to parameters sampled as a relative "
                      "multiplier, so it is unavailable for this one.");
    if (item->isEnabled() != enabled || item->toolTip() != expectedTip)
    {
        return testing::AssertionFailure()
               << "enabled " << item->isEnabled() << ", tool tip " << item->toolTip().toStdString();
    }
    return testing::AssertionSuccess();
}

// Port of LandingDispersionDialogTest.testComboListsEveryDistributionButBlocksUnavailableOnes.
TEST_F(MonteCarloDistributionComboBoxTest, ComboListsEveryDistributionButBlocksUnavailableOnes)
{
    Combo combo;
    EXPECT_EQ(combo.count(), static_cast<int>(kAllMonteCarloDistributions.size()));

    combo.setParameter(MonteCarloParameter::WIND_DIRECTION);
    EXPECT_FALSE(combo.setSelectedDistribution(MonteCarloDistribution::LOG_NORMAL));
    EXPECT_NE(combo.selectedDistribution(), MonteCarloDistribution::LOG_NORMAL);
    EXPECT_TRUE(combo.setSelectedDistribution(MonteCarloDistribution::UNIFORM));
    EXPECT_EQ(combo.selectedDistribution(), MonteCarloDistribution::UNIFORM);

    combo.setParameter(MonteCarloParameter::RECOVERY_DRAG);
    EXPECT_TRUE(combo.setSelectedDistribution(MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(combo.selectedDistribution(), MonteCarloDistribution::LOG_NORMAL);
}

TEST_F(MonteCarloDistributionComboBoxTest, TheItemsAreTheDistributionsInJavasOrder)
{
    const Combo combo;
    EXPECT_EQ(combo.itemText(0), QStringLiteral("Normal (1\u03c3)"));
    EXPECT_EQ(combo.itemText(1), QStringLiteral("Uniform (\u00b1)"));
    EXPECT_EQ(combo.itemText(2), QStringLiteral("Log-normal (1\u03c3 of log)"));
    EXPECT_EQ(combo.itemData(2).toInt(), static_cast<int>(MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(combo.selectedDistribution(), MonteCarloDistribution::NORMAL);
    EXPECT_FALSE(combo.parameter().has_value());
}

TEST_F(MonteCarloDistributionComboBoxTest, AnUnavailableItemIsShownDisabledWithWhy)
{
    Combo combo;
    // Without a parameter every distribution is available.
    EXPECT_TRUE(isShownEnabled(combo, MonteCarloDistribution::LOG_NORMAL, true));
    combo.setParameter(MonteCarloParameter::DEPLOYMENT_DELAY);
    EXPECT_TRUE(isShownEnabled(combo, MonteCarloDistribution::NORMAL, true));
    EXPECT_TRUE(isShownEnabled(combo, MonteCarloDistribution::UNIFORM, true));
    EXPECT_TRUE(isShownEnabled(combo, MonteCarloDistribution::LOG_NORMAL, false));
    combo.setParameter(MonteCarloParameter::THRUST);
    EXPECT_TRUE(isShownEnabled(combo, MonteCarloDistribution::LOG_NORMAL, true));
    combo.setParameter(std::nullopt);
    EXPECT_TRUE(isShownEnabled(combo, MonteCarloDistribution::LOG_NORMAL, true));
}

TEST_F(MonteCarloDistributionComboBoxTest, ASelectionOfAnUnavailableItemIsPutBack)
{
    Combo combo;
    combo.setParameter(MonteCarloParameter::WIND_SPEED);
    ASSERT_TRUE(combo.setSelectedDistribution(MonteCarloDistribution::UNIFORM));
    const QSignalSpy selections(&combo, &QComboBox::currentIndexChanged);
    // However it is selected (the list view, a key, the model), the selection goes back.
    combo.setCurrentIndex(Combo::indexOf(MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(combo.selectedDistribution(), MonteCarloDistribution::UNIFORM);
    EXPECT_EQ(combo.currentIndex(), Combo::indexOf(MonteCarloDistribution::UNIFORM));
    // An available one is taken.
    combo.setCurrentIndex(Combo::indexOf(MonteCarloDistribution::NORMAL));
    EXPECT_EQ(combo.selectedDistribution(), MonteCarloDistribution::NORMAL);
    EXPECT_EQ(selections.count(), 3);
}

}  // namespace

}  // namespace QtRocket::Gui
