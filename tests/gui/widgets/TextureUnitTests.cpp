// The unit of the Appearance tab's texture scale and offset fields (Java: AppearancePanel's private
// TEXTURE_UNIT, swing gui/configdialog/AppearancePanel.java:126-145). OpenRocket has no test of it:
// what it prints, rounds and steps to is pinned from tools/openrocket-probes/decal-model ("==
// texture unit").

#include "QtRocket/gui/widgets/TextureUnit.h"

#include <memory>
#include <optional>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket::Gui
{

namespace
{

using TextureUnitTest = Test::GuiTest;

TEST_F(TextureUnitTest, GroupHasTheOneUnitWithoutASymbol)
{
    // Probe: units=1 default='' si=''.
    const UnitGroup& group = TextureUnit::group();
    EXPECT_EQ(group.getUnitCount(), 1);
    EXPECT_EQ(group.getDefaultUnit().getUnit(), "");
    EXPECT_EQ(group.getSIUnit().getUnit(), "");
    EXPECT_EQ(&group.getSIUnit(), &group.getDefaultUnit());
    EXPECT_NE(dynamic_cast<const TextureUnit*>(&group.getDefaultUnit()), nullptr);
    EXPECT_EQ(&TextureUnit::group(), &group);
}

TEST_F(TextureUnitTest, PrintsAsAGeneralUnitOfTwoSignificantDigits)
{
    // Probe: toString and toStringUnit (the space before the empty symbol, as Java's Unit).
    const Unit& unit = TextureUnit::group().getDefaultUnit();
    EXPECT_EQ(unit.toString(0), "0");
    EXPECT_EQ(unit.toString(0.05), "0.05");
    EXPECT_EQ(unit.toString(0.25), "0.25");
    EXPECT_EQ(unit.toString(0.333333), "0.333");
    EXPECT_EQ(unit.toString(1), "1");
    EXPECT_EQ(unit.toString(1.05), "1.05");
    EXPECT_EQ(unit.toString(9.96), "9.96");
    EXPECT_EQ(unit.toString(12.34), "12.3");
    EXPECT_EQ(unit.toString(123.456), "123");
    EXPECT_EQ(unit.toString(-0.4), "-0.4");
    EXPECT_EQ(unit.toString(1000), "1000");
    EXPECT_EQ(unit.toStringUnit(0), "0 ");
    EXPECT_EQ(unit.toStringUnit(2.5), "2.5 ");
}

TEST_F(TextureUnitTest, RoundsToTenthsBelowTenAndToTwoDigitsAbove)
{
    // Probe: round().
    const Unit& unit = TextureUnit::group().getDefaultUnit();
    EXPECT_EQ(unit.round(0.05), 0.0);
    EXPECT_EQ(unit.round(0.25), 0.2);
    EXPECT_EQ(unit.round(0.333333), 0.3);
    EXPECT_EQ(unit.round(1.05), 1.0);
    EXPECT_EQ(unit.round(2.5), 2.5);
    EXPECT_EQ(unit.round(9.96), 10.0);
    EXPECT_EQ(unit.round(12.34), 12.0);
    EXPECT_EQ(unit.round(123.456), 120.0);
    EXPECT_EQ(unit.round(-2.5), -2.5);
}

TEST_F(TextureUnitTest, StepsByATenthUnrounded)
{
    // Probe: next and previous, Java's value + 0.1 and value - 0.1.
    const Unit& unit = TextureUnit::group().getDefaultUnit();
    EXPECT_EQ(unit.getNextValue(0), 0.1);
    EXPECT_EQ(unit.getPreviousValue(0), -0.1);
    EXPECT_EQ(unit.getNextValue(0.05), 0.05 + 0.1);
    EXPECT_EQ(unit.getNextValue(0.05), 0.15000000000000002);
    EXPECT_EQ(unit.getNextValue(1), 1.1);
    EXPECT_EQ(unit.getPreviousValue(1), 0.9);
    EXPECT_EQ(unit.getPreviousValue(1.05), 0.9500000000000001);
    EXPECT_EQ(unit.getPreviousValue(9.96), 9.860000000000001);
    EXPECT_EQ(unit.getNextValue(-0.4), -0.30000000000000004);
    EXPECT_EQ(unit.getPreviousValue(123.456), 123.35600000000001);
}

TEST_F(TextureUnitTest, DoubleBindingStepsTheFieldByATenth)
{
    // Java: new DoubleModel(builder, "ScaleX", TEXTURE_UNIT), unbounded, its spinner stepping by
    // the unit's getNextValue() and getPreviousValue().
    const auto binding = std::make_shared<DoubleBinding>(1.0, TextureUnit::group());
    EXPECT_EQ(&binding->getUnitGroup(), &TextureUnit::group());
    EXPECT_EQ(binding->text(), "1");
    EXPECT_EQ(binding->nextValue(), std::optional<double>(1.1));
    EXPECT_EQ(binding->previousValue(), std::optional<double>(0.9));
}

}  // namespace

}  // namespace QtRocket::Gui
