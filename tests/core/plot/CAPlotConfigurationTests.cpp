#include "QtRocket/plot/CAPlotConfiguration.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/plot/PlotAxisBounds.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::BugError;
using QtRocket::CADataBranch;
using QtRocket::CADataType;
using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;
using QtRocket::CAPlotConfiguration;
using QtRocket::RocketComponent;
using QtRocket::Uuid;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

constexpr Uuid kFirst{0x1111111111111111ULL, 0x1111111111111111ULL};
constexpr Uuid kSecond{0x2222222222222222ULL, 0x2222222222222222ULL};
constexpr Uuid kGone{0x3333333333333333ULL, 0x3333333333333333ULL};

[[nodiscard]] const CADataType& type(CADataTypeId id)
{
    return CADataType::get(id);
}

[[nodiscard]] const CADomainDataType& mach()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

/// A sweep over the Mach numbers 0 .. points - 1 with the total roll coefficient of the components
/// @p first and @p second given point by point (an empty list: no column).
[[nodiscard]] CADataBranch sweep(const std::vector<double>& first,
                                 const std::vector<double>& second)
{
    CADataBranch branch("Parameter Sweep");
    branch.addType(mach());
    const std::size_t points = std::max(first.size(), second.size());
    for (std::size_t i = 0; i < points; ++i)
    {
        branch.addPoint();
        branch.setDomainValue(mach(), static_cast<double>(i));
        if (i < first.size())
        {
            branch.setValue(type(CADataTypeId::TOTAL_ROLL_COEFFICIENT), kFirst, first[i]);
        }
        if (i < second.size())
        {
            branch.setValue(type(CADataTypeId::TOTAL_ROLL_COEFFICIENT), kSecond, second[i]);
        }
    }
    return branch;
}

/// A sweep at the Mach numbers 0.25 and 0.5 with the CP of the component kFirst there, in m, and
/// that of kSecond twice as far.
[[nodiscard]] CADataBranch cpSweep()
{
    CADataBranch branch("Parameter Sweep");
    branch.addType(mach());
    for (const double cp : {0.25, 0.5})
    {
        branch.addPoint();
        branch.setDomainValue(mach(), cp);
        branch.setValue(type(CADataTypeId::CP_X), kFirst, cp);
        branch.setValue(type(CADataTypeId::CP_X), kSecond, 2 * cp);
    }
    return branch;
}

/// A configuration of one row of the total roll coefficient on the left axis, @p components
/// chosen, fitted to @p data; the left axis' range.
[[nodiscard]] QtRocket::PlotAxisBounds fittedLeftAxis(const CADataBranch&             data,
                                                      CAPlotConfiguration::Components components)
{
    CAPlotConfiguration configuration("test");
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_ROLL_COEFFICIENT), 0);
    configuration.setPlotDataComponents(0, std::move(components));
    const std::array<const CADataBranch*, 1> branches{&data};
    configuration.fitAxes(branches);
    return configuration.getAllAxes()[0];
}

/// The rocket of CAPlotTypeSelectorTest: a Rocket, a BodyTube and a TrapezoidFinSet, each on its
/// own (Java's tests make them without a tree).
struct SelectorComponents
{
    QtRocket::Rocket          rocket;
    QtRocket::BodyTube        bodyTube;
    QtRocket::TrapezoidFinSet finSet;
};

// Port of CAPlotTypeSelectorTest.retainsComponentsSupportedByTheNewType.
TEST(CAPlotConfiguration, RetainsComponentsSupportedByTheNewType)
{
    const SelectorComponents                    c;
    const std::array<Uuid, 2>                   selected{c.bodyTube.getId(), c.finSet.getId()};
    const std::array<const RocketComponent*, 3> forType{&c.rocket, &c.bodyTube, &c.finSet};

    const std::vector<Uuid> retained =
        CAPlotConfiguration::retainValidComponentsOrRocket(selected, forType);

    EXPECT_EQ((std::vector<Uuid>{c.bodyTube.getId(), c.finSet.getId()}), retained);
}

// Port of CAPlotTypeSelectorTest.dropsInvalidComponentsWhileRetainingValidSelections.
TEST(CAPlotConfiguration, DropsInvalidComponentsWhileRetainingValidSelections)
{
    const SelectorComponents                    c;
    const std::array<Uuid, 2>                   selected{c.bodyTube.getId(), c.finSet.getId()};
    const std::array<const RocketComponent*, 2> forType{&c.rocket, &c.finSet};

    const std::vector<Uuid> retained =
        CAPlotConfiguration::retainValidComponentsOrRocket(selected, forType);

    EXPECT_EQ(std::vector<Uuid>{c.finSet.getId()}, retained);
}

// Port of CAPlotTypeSelectorTest.fallsBackToRocketWhenNoSelectedComponentIsSupported.
TEST(CAPlotConfiguration, FallsBackToRocketWhenNoSelectedComponentIsSupported)
{
    const SelectorComponents                    c;
    const std::array<Uuid, 1>                   selected{c.bodyTube.getId()};
    const std::array<const RocketComponent*, 2> forType{&c.rocket, &c.finSet};

    const std::vector<Uuid> retained =
        CAPlotConfiguration::retainValidComponentsOrRocket(selected, forType);

    EXPECT_EQ(std::vector<Uuid>{c.rocket.getId()}, retained);
}

// Port of CAPlotTypeSelectorTest.removingAPlotTypeKeepsItsComponentSelectionAligned (the
// components by id).
TEST(CAPlotConfiguration, RemovingAPlotTypeKeepsItsComponentSelectionAligned)
{
    const SelectorComponents c;
    CAPlotConfiguration      configuration("test");
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_CD));
    configuration.setPlotDataComponents(0, std::vector<Uuid>{c.rocket.getId()});
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_ROLL_COEFFICIENT));
    configuration.setPlotDataComponents(1, std::vector<Uuid>{c.finSet.getId()});

    configuration.removePlotDataType(0);

    EXPECT_EQ(std::optional(std::vector<Uuid>{c.finSet.getId()}), configuration.getComponents(0));
}

// None chosen (Java's null) keeps the rocket; without a rocket the first component is kept (Java's
// defensive fallback); a type without components is a programming error (Java:
// IndexOutOfBoundsException).
TEST(CAPlotConfiguration, NoneChosenKeepsTheRocketOrElseTheFirstComponent)
{
    const SelectorComponents                    c;
    const std::array<const RocketComponent*, 3> withRocket{&c.bodyTube, &c.rocket, &c.finSet};
    const std::array<const RocketComponent*, 2> withoutRocket{&c.finSet, &c.bodyTube};

    EXPECT_EQ(std::vector<Uuid>{c.rocket.getId()},
              CAPlotConfiguration::retainValidComponentsOrRocket({}, withRocket));
    EXPECT_EQ(std::vector<Uuid>{c.finSet.getId()},
              CAPlotConfiguration::retainValidComponentsOrRocket({}, withoutRocket));
    EXPECT_THROW(static_cast<void>(CAPlotConfiguration::retainValidComponentsOrRocket({}, {})),
                 BugError);
}

// Each new row has no components chosen, whichever add made it, also through the base class
// (the plot panel's edits); the rows' components move with their rows.
TEST(CAPlotConfiguration, EveryRowHasItsComponentsWhicheverWayItIsEdited)
{
    CAPlotConfiguration        configuration("test");
    CAPlotConfiguration::Base& base = configuration;
    base.addPlotDataType(type(CADataTypeId::CP_X));
    base.addPlotDataType(type(CADataTypeId::CNA), 1);
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_CD));
    ASSERT_EQ(configuration.getDataCount(), 3U);
    EXPECT_FALSE(configuration.getComponents(0).has_value());
    EXPECT_FALSE(configuration.getComponents(1).has_value());
    EXPECT_FALSE(configuration.getComponents(2).has_value());

    configuration.setPlotDataComponents(1, std::vector<Uuid>{kFirst});
    configuration.setPlotDataComponents(2, std::vector<Uuid>{kSecond, kFirst});
    base.removePlotDataType(0);

    EXPECT_EQ(configuration.getDataCount(), 2U);
    EXPECT_EQ(std::optional(std::vector<Uuid>{kFirst}), configuration.getComponents(0));
    EXPECT_EQ(std::optional(std::vector<Uuid>{kSecond, kFirst}), configuration.getComponents(1));
    EXPECT_THROW(static_cast<void>(configuration.getComponents(2)), BugError);
    EXPECT_THROW(configuration.setPlotDataComponents(2, std::nullopt), BugError);
    EXPECT_THROW(configuration.removePlotDataType(2), BugError);
}

// A clone is a CAPlotConfiguration with the rows' components (Java's cloneConfiguration()), and
// so are fillAutoAxes()'s candidates and result.
TEST(CAPlotConfiguration, AClonesKeepsTheClassAndTheComponents)
{
    CAPlotConfiguration configuration("test");
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_ROLL_COEFFICIENT));
    configuration.setPlotDataComponents(0, std::vector<Uuid>{kFirst});

    const std::unique_ptr<CAPlotConfiguration::Base> clone = configuration.cloneConfiguration();
    const auto* typed = dynamic_cast<const CAPlotConfiguration*>(clone.get());
    ASSERT_NE(typed, nullptr);
    EXPECT_EQ(std::optional(std::vector<Uuid>{kFirst}), typed->getComponents(0));

    const CADataBranch                               data   = sweep({-1.0, -2.0}, {});
    const std::unique_ptr<CAPlotConfiguration::Base> filled = configuration.fillAutoAxes(data);
    const auto* filledTyped = dynamic_cast<const CAPlotConfiguration*>(filled.get());
    ASSERT_NE(filledTyped, nullptr);
    EXPECT_EQ(std::optional(std::vector<Uuid>{kFirst}), filledTyped->getComponents(0));
    EXPECT_EQ(filledTyped->getAxis(0), 0);
}

// CAPlotConfiguration.DEFAULT_CONFIGURATIONS: "Total CD vs. Mach number", the total CD on the left
// axis in its default unit, no components chosen; and CAPlotPanel's "Custom" over the Mach
// number.
TEST(CAPlotConfiguration, ThePresetIsTheTotalCDOverTheMachNumber)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const std::vector<CAPlotConfiguration>  presets = CAPlotConfiguration::defaultConfigurations();
    ASSERT_EQ(presets.size(), 1U);
    const CAPlotConfiguration& preset = presets.front();
    EXPECT_EQ(preset.getName(), "<html>Total C<sub>D</sub> vs. Mach number</html>");
    EXPECT_EQ(preset.getNameKey(), "CAPlotConfiguration.TotalCD");
    EXPECT_EQ(&preset.getDomainAxisType(), &mach());
    EXPECT_EQ(&preset.getDomainAxisUnit(), &mach().getUnitGroup().getDefaultUnit());
    ASSERT_EQ(preset.getDataCount(), 1U);
    EXPECT_EQ(&preset.getType(0), &type(CADataTypeId::TOTAL_CD));
    EXPECT_EQ(&preset.getUnit(0), &type(CADataTypeId::TOTAL_CD).getUnitGroup().getDefaultUnit());
    EXPECT_EQ(preset.getAxis(0), 0);
    EXPECT_FALSE(preset.getComponents(0).has_value());

    const CAPlotConfiguration custom = CAPlotConfiguration::customConfiguration();
    EXPECT_EQ(custom.getName(), "Custom");
    EXPECT_EQ(custom.getNameKey(), "simplotpanel.CUSTOM");
    EXPECT_EQ(&custom.getDomainAxisType(), &mach());
    EXPECT_EQ(custom.getDataCount(), 0U);
    EXPECT_EQ(&CAPlotConfiguration("other").getDomainAxisType(), &mach());
}

// OpenRocket bug 131: Java starts a row's maximum at Double.MIN_VALUE, so values from -5 to -4
// get the axis [-5.15, 0.15]; QtRocket's is [-5.03, -3.97] (3 % added on both sides, zero far).
TEST(CAPlotConfiguration, AnAllNegativeRowsAxisSpansItsValues)
{
    const QtRocket::PlotAxisBounds axis =
        fittedLeftAxis(sweep({-5.0, -4.5, -4.0}, {}), std::vector<Uuid>{kFirst});
    EXPECT_DOUBLE_EQ(axis.getMinValue(), -5.03);
    EXPECT_DOUBLE_EQ(axis.getMaxValue(), -3.97);
}

// Bug 131's NaN case (as the base class' bug 46): a chosen component without a column (gone or
// inactive), or with only NaN values, is ignored, where Java's axis becomes NaN.
TEST(CAPlotConfiguration, AComponentWithoutValuesIsIgnored)
{
    const QtRocket::PlotAxisBounds gone =
        fittedLeftAxis(sweep({1.0, 2.0}, {}), std::vector<Uuid>{kGone, kFirst});
    EXPECT_DOUBLE_EQ(gone.getMinValue(), 0.97);
    EXPECT_DOUBLE_EQ(gone.getMaxValue(), 2.03);

    const QtRocket::PlotAxisBounds nan =
        fittedLeftAxis(sweep({1.0, 2.0}, {kNaN, kNaN}), std::vector<Uuid>{kSecond, kFirst});
    EXPECT_DOUBLE_EQ(nan.getMinValue(), 0.97);
    EXPECT_DOUBLE_EQ(nan.getMaxValue(), 2.03);

    const QtRocket::PlotAxisBounds none =
        fittedLeftAxis(sweep({1.0, 2.0}, {}), std::vector<Uuid>{kGone});
    EXPECT_TRUE(std::isnan(none.getMinValue()));
    EXPECT_TRUE(std::isnan(none.getMaxValue()));
}

// An infinite running extreme (the roll damping at Mach 0 of a design with tube fins) gives Java's
// axis an infinite bound, which JFreeChart refuses to draw; here it is the column's largest
// (smallest) finite value, or nothing when the column has none.
TEST(CAPlotConfiguration, AnInfiniteExtremeIsTheColumnsFiniteExtreme)
{
    const QtRocket::PlotAxisBounds axis =
        fittedLeftAxis(sweep({kInfinity, 10.0, 9.0}, {}), std::vector<Uuid>{kFirst});
    EXPECT_DOUBLE_EQ(axis.getMinValue(), 8.97);
    EXPECT_DOUBLE_EQ(axis.getMaxValue(), 10.03);

    const QtRocket::PlotAxisBounds negative =
        fittedLeftAxis(sweep({-kInfinity, -10.0, -9.0}, {}), std::vector<Uuid>{kFirst});
    EXPECT_DOUBLE_EQ(negative.getMinValue(), -10.03);
    EXPECT_DOUBLE_EQ(negative.getMaxValue(), -8.97);

    const QtRocket::PlotAxisBounds onlyInfinite = fittedLeftAxis(
        sweep({1.0, 2.0}, {kInfinity, -kInfinity}), std::vector<Uuid>{kSecond, kFirst});
    EXPECT_DOUBLE_EQ(onlyInfinite.getMinValue(), 0.97);
    EXPECT_DOUBLE_EQ(onlyInfinite.getMaxValue(), 2.03);
}

// A row without components chosen adds no range (Java: NullPointerException); the components'
// extremes are in the row's unit.
TEST(CAPlotConfiguration, TheRangeIsInTheRowsUnitOverItsChosenComponents)
{
    const QtRocket::PlotAxisBounds none = fittedLeftAxis(sweep({1.0, 2.0}, {}), std::nullopt);
    EXPECT_TRUE(std::isnan(none.getMinValue()));

    const CADataBranch  branch = cpSweep();
    CAPlotConfiguration configuration("test");
    configuration.addPlotDataType(type(CADataTypeId::CP_X), 1);
    const QtRocket::Unit* millimetres =
        type(CADataTypeId::CP_X).getUnitGroup().getUnit(std::string_view("mm"));
    ASSERT_NE(millimetres, nullptr);
    configuration.setPlotDataUnit(0, *millimetres);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{kFirst});
    const std::array<const CADataBranch*, 1> branches{&branch};
    configuration.fitAxes(branches);
    EXPECT_DOUBLE_EQ(configuration.getAllAxes()[1].getMinValue(), 242.5);
    EXPECT_DOUBLE_EQ(configuration.getAllAxes()[1].getMaxValue(), 507.5);
    EXPECT_TRUE(std::isnan(configuration.getAllAxes()[0].getMinValue()));
}

// The components' names come from the design by id; a component the design does not hold has an
// empty name (Java's null component).
TEST(CAPlotConfiguration, TheComponentsAreNamedByTheDesign)
{
    QtRocket::Rocket      rocket;
    QtRocket::AxialStage& stage = rocket.addChild(std::make_unique<QtRocket::AxialStage>());
    QtRocket::BodyTube&   tube  = stage.addChild(std::make_unique<QtRocket::BodyTube>());
    tube.setName("Airframe");
    CAPlotConfiguration configuration("test");
    configuration.addPlotDataType(type(CADataTypeId::CP_X));
    EXPECT_TRUE(configuration.getComponentNames(0, rocket).empty());
    configuration.setPlotDataComponents(0, std::vector<Uuid>{tube.getId(), kGone, rocket.getId()});
    EXPECT_EQ(configuration.getComponentNames(0, rocket),
              (std::vector<std::string>{"Airframe", "", rocket.getName()}));
}

}  // namespace
