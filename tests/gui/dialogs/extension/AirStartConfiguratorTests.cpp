// The Air-start extension's configurator (OpenRocket's AirStartConfigurator) against what the probe
// tools/openrocket-probes/extension-configurators printed of OpenRocket's ("== panel AirStart",
// "== edits AirStart"; the dialog around it: SimulationExtensionConfiguratorDialogTests.cpp).

#include "QtRocket/gui/dialogs/extension/AirStartConfigurator.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/util/Config.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using AirStartConfiguratorTest = Gui::Test::GuiTest;

/// A new Air-start's dialog, not shown.
class AirStartDialog
{
public:
    AirStartDialog()
      : m_dialog(AirStartConfigurator().makeDialog(m_extension, m_simulation.simulation()))
    {
    }

    [[nodiscard]] AirStart&                              extension() const { return *m_extension; }
    [[nodiscard]] SimulationExtensionConfiguratorDialog& dialog() const { return *m_dialog; }
    [[nodiscard]] ConfigFields::NumberWidgets            altitude() const
    {
        return Gui::Test::numberRowOf(*m_dialog, QStringLiteral("LaunchAltitude"));
    }
    [[nodiscard]] ConfigFields::NumberWidgets velocity() const
    {
        return Gui::Test::numberRowOf(*m_dialog, QStringLiteral("LaunchVelocity"));
    }

private:
    Gui::Test::ConfiguratorSimulation m_simulation;
    std::shared_ptr<AirStart>         m_extension = std::make_shared<AirStart>();
    std::unique_ptr<SimulationExtensionConfiguratorDialog> m_dialog;
};

TEST_F(AirStartConfiguratorTest, SupportsAirStartOnly)
{
    const AirStartConfigurator configurator;
    EXPECT_TRUE(configurator.supports(AirStart()));
    EXPECT_FALSE(configurator.supports(RollControl()));
    EXPECT_FALSE(configurator.supports(StopSimulation(SimulationExtensionOutput::quiet())));
}

TEST_F(AirStartConfiguratorTest, ThePanelIsOpenRocketsWithTheDefaults)
{
    // probe: == panel AirStart
    const AirStartDialog dialog;
    Gui::Test::expectSameLines(Gui::Test::configurationWalk(dialog.dialog()),
                               std::vector<std::string>{
                                   "LABEL Launch altitude:",
                                   "SPINNER 100",
                                   "LABEL m",
                                   "SLIDER 0..1000 at 100",
                                   "LABEL Launch velocity:",
                                   "SPINNER 50",
                                   "LABEL m/s",
                                   "SLIDER 0..1000 at 333",
                               });
    // probe: SPINNER text=[100] value=100 next=101.0 previous=99.0, and [50] next=51.0
    // previous=49.0
    const DoubleBinding& altitude = *dialog.altitude().spinBox->binding();
    EXPECT_EQ(altitude.nextValue(), std::optional<double>(101.0));
    EXPECT_EQ(altitude.previousValue(), std::optional<double>(99.0));
    const DoubleBinding& velocity = *dialog.velocity().spinBox->binding();
    EXPECT_EQ(velocity.nextValue(), std::optional<double>(51.0));
    EXPECT_EQ(velocity.previousValue(), std::optional<double>(49.0));
}

TEST_F(AirStartConfiguratorTest, TheBoundsAreJavasMinimaWithTheRangesMaxima)
{
    // Java: DoubleModel(extension, "LaunchAltitude", UNITS_DISTANCE, 0) and "LaunchVelocity" with
    // UNITS_VELOCITY, both without a maximum; the user's decision U-M4-7 takes the maxima of the
    // numbers' ranges. The sliders: getSliderModel(0, 1000) and getSliderModel(0, 150).
    const AirStartDialog              dialog;
    const ConfigFields::NumberWidgets altitude = dialog.altitude();
    EXPECT_EQ(altitude.spinBox->binding()->minimum(), 0.0);
    EXPECT_EQ(altitude.spinBox->binding()->maximum(), AirStart::kLaunchAltitudeRange.max);
    EXPECT_TRUE(altitude.slider->mapping().isLinear());
    EXPECT_EQ(altitude.slider->mapping().getMin(), 0.0);
    EXPECT_EQ(altitude.slider->mapping().getMax(), 1000.0);
    const ConfigFields::NumberWidgets velocity = dialog.velocity();
    EXPECT_EQ(velocity.spinBox->binding()->minimum(), 0.0);
    EXPECT_EQ(velocity.spinBox->binding()->maximum(), AirStart::kLaunchVelocityRange.max);
    EXPECT_TRUE(velocity.slider->mapping().isLinear());
    EXPECT_EQ(velocity.slider->mapping().getMin(), 0.0);
    EXPECT_EQ(velocity.slider->mapping().getMax(), 150.0);
}

TEST_F(AirStartConfiguratorTest, TheRowsAreJavasWidths)
{
    // Java: the spinner "w 65lp!", the unit selector "w 25", the slider "w 75lp".
    const AirStartDialog              dialog;
    const ConfigFields::NumberWidgets altitude = dialog.altitude();
    EXPECT_EQ(altitude.spinBox->minimumWidth(), 65);
    EXPECT_EQ(altitude.spinBox->maximumWidth(), 65);
    EXPECT_GE(altitude.unitSelector->minimumWidth(), 25);
    EXPECT_EQ(altitude.slider->minimumWidth(), 75);
    EXPECT_EQ(altitude.slider->maximumWidth(), 75);
}

TEST_F(AirStartConfiguratorTest, TheEditsAreLive)
{
    // probe: == edits AirStart, through the spinners (in the displayed unit) and the sliders.
    const AirStartDialog              dialog;
    const AirStart&                   airStart = dialog.extension();
    const ConfigFields::NumberWidgets altitude = dialog.altitude();
    const ConfigFields::NumberWidgets velocity = dialog.velocity();

    // STEP altitude 250, velocity 0.005 | name=[Air-start (250 m)]
    EXPECT_TRUE(Gui::Test::enterText(*altitude.spinBox, "250"));
    EXPECT_TRUE(Gui::Test::enterText(*velocity.spinBox, "0.005"));
    EXPECT_EQ(airStart.getName(), "Air-start (250 m)");
    Config expected;
    expected.put("launchAltitude", 250.0);
    expected.put("launchVelocity", 0.005);
    EXPECT_TRUE(Gui::Test::sameConfiguration(airStart.getConfig(), expected));

    // STEP velocity -5 | config={ launchAltitude=250.0 launchVelocity=0.0 }
    EXPECT_TRUE(Gui::Test::enterText(*velocity.spinBox, "-5"));
    expected.put("launchVelocity", 0.0);
    EXPECT_TRUE(Gui::Test::sameConfiguration(airStart.getConfig(), expected));

    // STEP sliders 500, 1000 | name=[Air-start (500 m, 150 m/s)]
    altitude.slider->setValue(500);
    velocity.slider->setValue(1000);
    EXPECT_EQ(airStart.getName(), "Air-start (500 m, 150 m/s)");
    expected.put("launchAltitude", 500.0);
    expected.put("launchVelocity", 150.0);
    EXPECT_TRUE(Gui::Test::sameConfiguration(airStart.getConfig(), expected));

    // STEP altitude 5000 | slider=1000 name=[Air-start (5000 m, 150 m/s)]
    EXPECT_TRUE(Gui::Test::enterText(*altitude.spinBox, "5000"));
    EXPECT_EQ(altitude.slider->value(), 1000);
    EXPECT_EQ(airStart.getName(), "Air-start (5000 m, 150 m/s)");

    // STEP altitude 2000000 | launchAltitude=2000000.0: Java takes it; U-M4-7 holds it to the
    // range's maximum.
    EXPECT_TRUE(Gui::Test::enterText(*altitude.spinBox, "2000000"));
    EXPECT_EQ(airStart.getLaunchAltitude(), AirStart::kLaunchAltitudeRange.max);
    EXPECT_EQ(altitude.slider->value(), 1000);
}

TEST_F(AirStartConfiguratorTest, TheFieldsFollowAChangeMadeElsewhere)
{
    const AirStartDialog              dialog;
    const ConfigFields::NumberWidgets altitude = dialog.altitude();
    dialog.extension().setLaunchAltitude(300);
    EXPECT_EQ(altitude.spinBox->text(), QStringLiteral("300"));
    EXPECT_EQ(altitude.slider->value(), 300);
}

}  // namespace

}  // namespace QtRocket::Gui
