#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>

#include <QAbstractItemModelTester>
#include <QFont>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloLabels.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "unit/DefaultUnitsGuard.h"

// The input spreads' table of OpenRocket's Monte Carlo setup dialog (its ParameterTableModel over
// createParameterRows()): the rows, Java's default spreads in the default units, the texts of the
// columns, the edits and what they refuse, under QAbstractItemModelTester.

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionParameterModelTest = Gui::Test::GuiTest;
using Model                               = LandingDispersionParameterModel;

/// The shown texts of @p model's row @p row.
[[nodiscard]] QStringList parameterRowTexts(const Model& model, int row)
{
    QStringList texts;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        texts.push_back(model.index(row, column).data().toString());
    }
    return texts;
}

/// The shown texts of every row of @p model, one line each, the cells joined by " | ".
[[nodiscard]] QStringList parameterTableLines(const Model& model)
{
    QStringList lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        lines.push_back(parameterRowTexts(model, row).join(QStringLiteral(" | ")));
    }
    return lines;
}

/// Whether the rows of @p model are the parameters in their order, each named by
/// MonteCarloLabels::parameter().
[[nodiscard]] testing::AssertionResult rowsAreTheParameters(const Model& model)
{
    if (model.rows().size() != kAllMonteCarloParameters.size())
    {
        return testing::AssertionFailure() << model.rows().size() << " rows";
    }
    for (std::size_t index = 0; index < kAllMonteCarloParameters.size(); ++index)
    {
        const Model::Row& row = model.rows().at(index);
        if (row.parameter != kAllMonteCarloParameters.at(index) ||
            row.name != MonteCarloLabels::parameter(row.parameter))
        {
            return testing::AssertionFailure() << "row " << index << ": " << row.name.toStdString();
        }
    }
    return testing::AssertionSuccess();
}

/// The multiplier of the unit @p name of @p group; a failure and 0 without one.
[[nodiscard]] double multiplierOf(UnitGroupId group, std::string_view name)
{
    const Unit* const unit = unitGroup(group).getUnit(name);
    if (unit == nullptr)
    {
        ADD_FAILURE() << "no unit " << name;
        return 0;
    }
    return unit->getMultiplier();
}

/// Whether every row of @p model has its default spread and NORMAL.
[[nodiscard]] testing::AssertionResult hasTheDefaults(const Model& model)
{
    for (const Model::Row& row : model.rows())
    {
        if (row.spread != row.defaultSpread || row.distribution != MonteCarloDistribution::NORMAL)
        {
            return testing::AssertionFailure() << row.name.toStdString() << ": " << row.spread
                                               << " instead of " << row.defaultSpread;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every row of @p model has the spread 0.
[[nodiscard]] testing::AssertionResult hasEverySpreadZero(const Model& model)
{
    for (const Model::Row& row : model.rows())
    {
        if (row.spread != 0)
        {
            return testing::AssertionFailure() << row.name.toStdString() << ": " << row.spread;
        }
    }
    return testing::AssertionSuccess();
}

TEST_F(LandingDispersionParameterModelTest, ItPassesQAbstractItemModelTester)
{
    Model                          model;
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(model.rowCount(), 13);
    EXPECT_EQ(model.columnCount(), 5);
    model.setAllFixed();
    model.setDefaultValues();
    EXPECT_TRUE(model.setData(model.index(0, Model::kSpreadColumn), QStringLiteral("2.5")));
    EXPECT_TRUE(model.setData(model.index(0, Model::kDistributionColumn),
                              static_cast<int>(MonteCarloDistribution::UNIFORM)));
}

TEST_F(LandingDispersionParameterModelTest, TheHeadersAreJavas)
{
    const Model model;
    EXPECT_EQ(model.headerData(Model::kGroupColumn, Qt::Horizontal).toString(),
              QStringLiteral("Group"));
    EXPECT_EQ(model.headerData(Model::kParameterColumn, Qt::Horizontal).toString(),
              QStringLiteral("Parameter"));
    EXPECT_EQ(model.headerData(Model::kDistributionColumn, Qt::Horizontal).toString(),
              QStringLiteral("Distribution"));
    EXPECT_EQ(model.headerData(Model::kSpreadColumn, Qt::Horizontal).toString(),
              QStringLiteral("Spread"));
    EXPECT_EQ(model.headerData(Model::kUnitColumn, Qt::Horizontal).toString(),
              QStringLiteral("Unit"));
}

TEST_F(LandingDispersionParameterModelTest, TheRowsAreJavasDefaultsInTheDefaultUnits)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Model                             model;
    EXPECT_EQ(parameterTableLines(model),
              (QStringList{
                  QStringLiteral("Weather | Wind speed | Normal (1\u03c3) | 1 | m/s"),
                  QStringLiteral("Weather | Wind direction | Normal (1\u03c3) | 10 | \u00b0"),
                  QStringLiteral("Weather | Air density | Normal (1\u03c3) | 2 | %"),
                  QStringLiteral("Launcher | Guide tilt | Normal (1\u03c3) | 1 | \u00b0"),
                  QStringLiteral("Launcher | Guide azimuth | Normal (1\u03c3) | 5 | \u00b0"),
                  QStringLiteral("Vehicle | Total mass | Normal (1\u03c3) | 2 | %"),
                  QStringLiteral("Vehicle | Axial CG | Normal (1\u03c3) | 5 | mm"),
                  QStringLiteral("Vehicle | Axial drag | Normal (1\u03c3) | 10 | %"),
                  QStringLiteral("Vehicle | Normal force and moments | Normal (1\u03c3) | 10 | %"),
                  QStringLiteral("Propulsion | Motor thrust | Normal (1\u03c3) | 5 | %"),
                  QStringLiteral("Propulsion | Ignition timing | Normal (1\u03c3) | 0.1 | s"),
                  QStringLiteral("Recovery | Recovery drag area | Normal (1\u03c3) | 15 | %"),
                  QStringLiteral("Recovery | Deployment timing | Normal (1\u03c3) | 0.5 | s")}));
    // The rows are the parameters in their order, each its name.
    EXPECT_TRUE(rowsAreTheParameters(model));
}

TEST_F(LandingDispersionParameterModelTest, TheDefaultSpreadsAreJavasInSIUnits)
{
    using P = MonteCarloParameter;
    EXPECT_EQ(Model::defaultSpread(P::WIND_SPEED), 1.0);
    EXPECT_EQ(Model::defaultSpread(P::WIND_DIRECTION), MathUtil::javaToRadians(10));
    EXPECT_EQ(Model::defaultSpread(P::AIR_DENSITY), 0.02);
    EXPECT_EQ(Model::defaultSpread(P::LAUNCH_GUIDE_ANGLE), MathUtil::javaToRadians(1));
    EXPECT_EQ(Model::defaultSpread(P::LAUNCH_GUIDE_DIRECTION), MathUtil::javaToRadians(5));
    EXPECT_EQ(Model::defaultSpread(P::TOTAL_MASS), 0.02);
    EXPECT_EQ(Model::defaultSpread(P::CG_AXIAL), 0.005);
    EXPECT_EQ(Model::defaultSpread(P::AXIAL_DRAG), 0.10);
    EXPECT_EQ(Model::defaultSpread(P::NORMAL_FORCE), 0.10);
    EXPECT_EQ(Model::defaultSpread(P::THRUST), 0.05);
    EXPECT_EQ(Model::defaultSpread(P::IGNITION_DELAY), 0.1);
    EXPECT_EQ(Model::defaultSpread(P::RECOVERY_DRAG), 0.15);
    EXPECT_EQ(Model::defaultSpread(P::DEPLOYMENT_DELAY), 0.5);
}

TEST_F(LandingDispersionParameterModelTest, TheUnitsAreTheDefaultOnesWhenTheModelIsMade)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    UnitGroup::setDefaultImperialUnits();
    const Model model;
    UnitGroup::setDefaultMetricUnits();
    // Wind speed 1 m/s in mph, the axial CG 5 mm in inches; the multiplier of each row's unit.
    EXPECT_EQ(parameterRowTexts(model, 0).mid(3),
              (QStringList{QStringLiteral("2.2369"), QStringLiteral("mph")}));
    EXPECT_EQ(parameterRowTexts(model, 6).mid(3),
              (QStringList{QStringLiteral("0.1969"), QStringLiteral("in")}));
    EXPECT_EQ(model.row(0).internalUnitsPerDisplayUnit,
              multiplierOf(UnitGroupId::WINDSPEED, "mph"));
    EXPECT_EQ(model.row(6).internalUnitsPerDisplayUnit,
              multiplierOf(UnitGroupId::MOTOR_DIMENSIONS, "in"));
}

TEST_F(LandingDispersionParameterModelTest, TheCellsRolesAreJavasRenderers)
{
    const Model model;
    // GroupTableRenderer: bold; the other columns the table's font.
    const QVariant groupFont = model.index(0, Model::kGroupColumn).data(Qt::FontRole);
    ASSERT_TRUE(groupFont.isValid());
    EXPECT_TRUE(groupFont.value<QFont>().bold());
    EXPECT_FALSE(model.index(0, Model::kParameterColumn).data(Qt::FontRole).isValid());
    // The distribution is edited as an int, the spread as Java's Double.toString().
    EXPECT_EQ(model.index(1, Model::kDistributionColumn).data(Qt::EditRole).toInt(),
              static_cast<int>(MonteCarloDistribution::NORMAL));
    EXPECT_EQ(model.index(0, Model::kSpreadColumn).data(Qt::EditRole).toString(),
              QStringLiteral("1.0"));
    EXPECT_EQ(model.index(10, Model::kSpreadColumn).data(Qt::EditRole).toString(),
              QStringLiteral("0.1"));
    EXPECT_EQ(model.index(4, Model::kUnitColumn).data(Model::kParameterRole).toInt(),
              static_cast<int>(MonteCarloParameter::LAUNCH_GUIDE_DIRECTION));
    // Only the distribution and the spread are editable.
    EXPECT_FALSE(model.flags(model.index(0, Model::kGroupColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.flags(model.index(0, Model::kParameterColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(
        model.flags(model.index(0, Model::kDistributionColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(model.flags(model.index(0, Model::kSpreadColumn)).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.flags(model.index(0, Model::kUnitColumn)).testFlag(Qt::ItemIsEditable));
}

TEST_F(LandingDispersionParameterModelTest, TheSpreadsShowFourDecimals)
{
    EXPECT_EQ(Model::spreadText(0.123456), QStringLiteral("0.1235"));
    EXPECT_EQ(Model::spreadText(2.0), QStringLiteral("2"));
    EXPECT_EQ(Model::spreadText(-1.5), QStringLiteral("-1.5"));
    EXPECT_EQ(Model::spreadText(0.00004), QStringLiteral("0"));
}

TEST_F(LandingDispersionParameterModelTest, TheSpreadTakesWhatJavasDoubleReads)
{
    Model             model;
    const QModelIndex spread = model.index(3, Model::kSpreadColumn);
    const QSignalSpy  changes(&model, &Model::dataChanged);
    EXPECT_TRUE(model.setData(spread, QStringLiteral(" 2.5 ")));
    EXPECT_EQ(model.row(3).spread, 2.5);
    EXPECT_TRUE(model.setData(spread, QStringLiteral("-1")));
    EXPECT_EQ(model.row(3).spread, -1.0);
    EXPECT_TRUE(model.setData(spread, QStringLiteral("0x1p1")));
    EXPECT_EQ(model.row(3).spread, 2.0);
    EXPECT_TRUE(model.setData(spread, QStringLiteral("NaN")));
    EXPECT_TRUE(std::isnan(model.row(3).spread));
    EXPECT_TRUE(model.setData(spread, 0.75));
    EXPECT_EQ(model.row(3).spread, 0.75);
    EXPECT_EQ(changes.count(), 5);
    // No number: refused, nothing changes.
    EXPECT_FALSE(model.setData(spread, QStringLiteral("abc")));
    EXPECT_FALSE(model.setData(spread, QString()));
    EXPECT_EQ(model.row(3).spread, 0.75);
    EXPECT_EQ(changes.count(), 5);
    // Not the edit role, not an editable column.
    EXPECT_FALSE(model.setData(spread, QStringLiteral("1"), Qt::DisplayRole));
    EXPECT_FALSE(model.setData(model.index(3, Model::kUnitColumn), QStringLiteral("1")));
}

TEST_F(LandingDispersionParameterModelTest, ARowTakesOnlyTheDistributionsAvailableToIt)
{
    Model model;
    // Wind direction is no relative parameter: no log-normal spread.
    const QModelIndex direction = model.index(1, Model::kDistributionColumn);
    EXPECT_FALSE(model.setData(direction, static_cast<int>(MonteCarloDistribution::LOG_NORMAL)));
    EXPECT_FALSE(model.setDistribution(1, MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(model.row(1).distribution, MonteCarloDistribution::NORMAL);
    EXPECT_TRUE(model.setData(direction, static_cast<int>(MonteCarloDistribution::UNIFORM)));
    EXPECT_EQ(model.row(1).distribution, MonteCarloDistribution::UNIFORM);
    EXPECT_EQ(direction.data().toString(), QStringLiteral("Uniform (\u00b1)"));
    // Recovery drag is.
    EXPECT_TRUE(model.setDistribution(11, MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(model.index(11, Model::kDistributionColumn).data().toString(),
              QStringLiteral("Log-normal (1\u03c3 of log)"));
    // No distribution at all.
    EXPECT_FALSE(model.setData(direction, 7));
    EXPECT_FALSE(model.setData(direction, QStringLiteral("x")));
}

TEST_F(LandingDispersionParameterModelTest, AllFixedAndResetToDefault)
{
    Model model;
    EXPECT_TRUE(model.setDistribution(11, MonteCarloDistribution::LOG_NORMAL));
    model.setSpread(0, 3.0);
    model.setAllFixed();
    EXPECT_TRUE(hasEverySpreadZero(model));
    // All fixed keeps the distributions.
    EXPECT_EQ(model.row(11).distribution, MonteCarloDistribution::LOG_NORMAL);
    model.setDefaultValues();
    EXPECT_TRUE(hasTheDefaults(model));
}

TEST_F(LandingDispersionParameterModelTest, LoadSettingsShowsTheirUncertainties)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    Model                                   model;
    auto                                    settings =
        MonteCarloSettings::builder(5)
            .runCount(20)
            .uncertainty(MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
                         MathUtil::javaToRadians(4))
            .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::LOG_NORMAL, 0.2)
            .build();
    ASSERT_TRUE(settings.has_value());
    model.loadSettings(*settings);
    EXPECT_EQ(parameterRowTexts(model, 1).mid(2),
              (QStringList{QStringLiteral("Uniform (\u00b1)"), QStringLiteral("4"),
                           QStringLiteral("\u00b0")}));
    EXPECT_EQ(parameterRowTexts(model, 7).mid(2),
              (QStringList{QStringLiteral("Log-normal (1\u03c3 of log)"), QStringLiteral("20"),
                           QStringLiteral("%")}));
    // A fixed parameter: NORMAL, 0.
    EXPECT_EQ(parameterRowTexts(model, 0).mid(2),
              (QStringList{QStringLiteral("Normal (1\u03c3)"), QStringLiteral("0"),
                           QStringLiteral("m/s")}));
}

TEST_F(LandingDispersionParameterModelTest, ARowOutOfTheTableIsABug)
{
    Model model;
    EXPECT_THROW(static_cast<void>(model.row(13)), BugError);
    EXPECT_THROW(model.setSpread(-1, 1.0), BugError);
    EXPECT_THROW(static_cast<void>(model.setDistribution(13, MonteCarloDistribution::NORMAL)),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
