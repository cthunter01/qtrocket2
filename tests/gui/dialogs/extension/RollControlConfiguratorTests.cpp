// The Roll Control extension's configurator (OpenRocket's RollControlConfigurator) against what the
// probe tools/openrocket-probes/extension-configurators printed of OpenRocket's ("== panel
// RollControl", "== edits RollControl", "== slider ends RollControl"), with QtRocket's fixes of
// OpenRocket bugs 139 (each slider spans its own row's range) and 140 (the Max Fin Angle row ends
// at 15 degrees, its default).

#include "QtRocket/gui/dialogs/extension/RollControlConfigurator.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMargins>
#include <QString>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/widgets/TextCommitter.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using RollControlConfiguratorTest = Gui::Test::GuiTest;

/// A new Roll Control's dialog, not shown.
class RollControlDialog
{
public:
    RollControlDialog()
      : m_dialog(RollControlConfigurator().makeDialog(m_extension, m_simulation.simulation()))
    {
    }

    [[nodiscard]] RollControl&                           extension() const { return *m_extension; }
    [[nodiscard]] SimulationExtensionConfiguratorDialog& dialog() const { return *m_dialog; }
    [[nodiscard]] ConfigFields::NumberWidgets            row(const char* property) const
    {
        return Gui::Test::numberRowOf(*m_dialog, QString::fromLatin1(property));
    }
    [[nodiscard]] QLineEdit& finSetName() const
    {
        auto* const field =
            m_dialog->configurationPanel().findChild<QLineEdit*>(QStringLiteral("finSetName"));
        QTROCKET_ASSERT(field != nullptr);
        return *field;
    }

private:
    Gui::Test::ConfiguratorSimulation m_simulation;
    std::shared_ptr<RollControl>      m_extension = std::make_shared<RollControl>();
    std::unique_ptr<SimulationExtensionConfiguratorDialog> m_dialog;
};

/// A getter of the extension's number property.
using Getter = std::function<double(const RollControl&)>;

/// @p bound as a slider's end sets it: rounded in @p unit (Java's ValueSliderModel.setValue(),
/// DoubleBinding::setSliderPosition()) and held to [@p min, @p max] by the binding.
[[nodiscard]] double roundedBound(double bound, const Unit& unit, double min, double max)
{
    return std::clamp(unit.fromUnit(unit.round(unit.toUnit(bound))), min, max);
}

/// Whether the slider of the row @p property spans [@p min, @p max] (its mapping) and moves the
/// property (@p get) to @p max at its end and to @p min at its start, each rounded in the row's
/// unit (roundedBound()).
testing::AssertionResult sliderSpans(const char* property, const Getter& get, double min,
                                     double max)
{
    const RollControlDialog dialog;
    ValueSlider* const      slider = dialog.row(property).slider;
    if (slider == nullptr)
    {
        return testing::AssertionFailure() << "no slider " << property;
    }
    if (!slider->mapping().isLinear() || slider->mapping().getMin() != min ||
        slider->mapping().getMax() != max)
    {
        return testing::AssertionFailure() << property << " spans " << slider->mapping().getMin()
                                           << ".." << slider->mapping().getMax();
    }
    const Unit& unit = slider->binding()->getCurrentUnit();
    slider->setValue(1000);
    const double atEnd = get(dialog.extension());
    slider->setValue(0);
    const double atStart = get(dialog.extension());
    if (atEnd != roundedBound(max, unit, min, max) || atStart != roundedBound(min, unit, min, max))
    {
        return testing::AssertionFailure()
               << property << " at 1000: " << atEnd << " at 0: " << atStart;
    }
    return testing::AssertionSuccess();
}

/// Whether "PID parameters:" of @p dialog has a gap above it and the three hints are indented
/// plain text (Java: "newline 0.25in" and "gapbefore indent").
testing::AssertionResult hintsAreIndentedBelowAGap(
    const SimulationExtensionConfiguratorDialog& dialog)
{
    int hints = 0;
    for (const QLabel* const label : dialog.configurationPanel().findChildren<QLabel*>())
    {
        if (label->text() == QStringLiteral("PID parameters:") &&
            label->contentsMargins().top() <= 0)
        {
            return testing::AssertionFailure() << "no gap above PID parameters:";
        }
        if (label->text().startsWith(QStringLiteral("At M=")))
        {
            ++hints;
            if (label->contentsMargins().left() != RollControlConfigurator::kIndentGap ||
                label->textFormat() != Qt::PlainText)
            {
                return testing::AssertionFailure()
                       << "a hint is not indented plain text: " << label->text().toStdString();
            }
        }
    }
    if (hints != 3)
    {
        return testing::AssertionFailure() << hints << " hints";
    }
    return testing::AssertionSuccess();
}

TEST_F(RollControlConfiguratorTest, SupportsRollControlOnly)
{
    const RollControlConfigurator configurator;
    EXPECT_TRUE(configurator.supports(RollControl()));
    EXPECT_FALSE(configurator.supports(AirStart()));
    EXPECT_FALSE(configurator.supports(StopSimulation(SimulationExtensionOutput::quiet())));
}

TEST_F(RollControlConfiguratorTest, ThePanelIsOpenRocketsWithEachSliderOverItsRow)
{
    // probe: == panel RollControl. Java's sliders all stand "at 0": OpenRocket bug 139, each spans
    // 0..1000 SI units; here each spans its row (a roll rate of 0 in the middle of -10..10 rad/s,
    // 10 degrees per second 17.45 thousandths of 0..10 rad/s, the fin angle of 15 degrees at the
    // end of its row, bug 140, KP 0.007 at 35 % of 0..0.02, KI 0.2 at 20 % of 0..1).
    const RollControlDialog dialog;
    Gui::Test::expectSameLines(
        Gui::Test::configurationWalk(dialog.dialog()),
        std::vector<std::string>{
            "LABEL Control FinSet Name:",
            "FIELD CONTROL",
            "LABEL Start Time:",
            "SPINNER 0.5",
            "LABEL s",
            "SLIDER 0..1000 at 0",
            "LABEL Desired Roll Rate:",
            "SPINNER 0",
            "LABEL \xC2\xB0/s",
            "SLIDER 0..1000 at 500",
            "LABEL Max Fin Turn Rate:",
            "SPINNER 10",
            "LABEL \xC2\xB0/s",
            "SLIDER 0..1000 at 17",
            "LABEL Max Fin Angle:",
            "SPINNER 15",
            "LABEL \xC2\xB0",
            "SLIDER 0..1000 at 1000",
            "LABEL PID parameters:",
            "LABEL At M=0.3 KP oscillation threshold between 0.35 and 0.4.    Good KI=3",
            "LABEL At M=0.6 KP oscillation threshold between 0.07 and 0.08    Good KI=2",
            "LABEL At M=0.9 KP oscillation threshold between 0.013 and 0.014  Good KI=0.5",
            "LABEL KP (Proportional):",
            "SPINNER 0.007",
            "LABEL \xE2\x80\x8B",
            "SLIDER 0..1000 at 350",
            "LABEL KI (Integrated):",
            "SPINNER 0.200",
            "LABEL \xE2\x80\x8B",
            "SLIDER 0..1000 at 200",
        });
}

TEST_F(RollControlConfiguratorTest, TheSpinBoxesStepAsOpenRockets)
{
    // probe: SPINNER ... next= previous= of each row, in the shown unit.
    const RollControlDialog dialog;
    const DoubleBinding&    startTime = *dialog.row("StartTime").spinBox->binding();
    EXPECT_EQ(startTime.nextValue(), std::optional<double>(1.5));
    EXPECT_EQ(startTime.previousValue(), std::optional<double>(0.0));
    const DoubleBinding& setPoint = *dialog.row("SetPoint").spinBox->binding();
    EXPECT_EQ(setPoint.nextValue(), std::optional<double>(1.0));
    EXPECT_EQ(setPoint.previousValue(), std::optional<double>(-1.0));
    const DoubleBinding& finRate = *dialog.row("FinRate").spinBox->binding();
    EXPECT_EQ(finRate.nextValue(), std::optional<double>(11.0));
    EXPECT_EQ(finRate.previousValue(), std::optional<double>(9.0));
    const DoubleBinding& kp = *dialog.row("KP").spinBox->binding();
    EXPECT_EQ(kp.nextValue(), std::optional<double>(0.008));
    EXPECT_EQ(kp.previousValue(), std::optional<double>(0.006));
    const DoubleBinding& ki = *dialog.row("KI").spinBox->binding();
    EXPECT_EQ(ki.nextValue(), std::optional<double>(0.201));
    EXPECT_EQ(ki.previousValue(), std::optional<double>(0.199));
}

TEST_F(RollControlConfiguratorTest, EachSliderSpansItsOwnRow)
{
    // OpenRocket bug 139. probe: == slider ends RollControl: Java's sliders set "StartTime at 1000:
    // 1000.0 at 0: 0.0", "SetPoint at 1000: 10.0 at 0: 0.0", "MaxFinAngle at 1000: 0.25 at 0:
    // 0.25", "KP at 1000: 0.02 at 0: 0.02" (each slider set to its end stands near its start then,
    // so its start sets nothing); "FinRate ... 10.0 ... 0.0" and "KI ... 1.0 ... 0.0" happen to be
    // right. Here each end is the row's bound as its unit rounds it (a roll rate's end of 10 rad/s
    // is 570 degrees per second, 9.948 rad/s).
    EXPECT_TRUE(sliderSpans("StartTime", &RollControl::getStartTime, 0, 1200));
    EXPECT_TRUE(sliderSpans("SetPoint", &RollControl::getSetPoint, -10, 10));
    EXPECT_TRUE(sliderSpans("FinRate", &RollControl::getFinRate, 0, 10));
    EXPECT_TRUE(
        sliderSpans("MaxFinAngle", &RollControl::getMaxFinAngle, 0, FinSet::kMaxCantRadians));
    EXPECT_TRUE(sliderSpans("KP", &RollControl::getKP, 0, 0.02));
    EXPECT_TRUE(sliderSpans("KI", &RollControl::getKI, 0, 1));
}

TEST_F(RollControlConfiguratorTest, TheDefaultMaxFinAngleLiesWithinItsMaximum)
{
    // OpenRocket bug 140. probe: SPINNER text=[15] value=15 next=14.32394487827058
    // previous=13.999999999999998: Java's row ends at 0.25 rad, below the default of 15 degrees,
    // and its up arrow lowers the angle. Here the row ends at the largest cant of a fin set, the
    // default, and the up arrow does nothing.
    const RollControlDialog           dialog;
    const ConfigFields::NumberWidgets angle   = dialog.row("MaxFinAngle");
    const DoubleBinding&              binding = *angle.spinBox->binding();
    EXPECT_EQ(binding.maximum(), FinSet::kMaxCantRadians);
    EXPECT_EQ(binding.value(), FinSet::kMaxCantRadians);
    EXPECT_EQ(binding.nextValue(), std::nullopt);
    EXPECT_DOUBLE_EQ(binding.previousValue().value_or(0), 14.0);
    angle.spinBox->stepBy(1);
    EXPECT_EQ(angle.spinBox->text(), QStringLiteral("15"));
    EXPECT_FALSE(dialog.extension().getConfig().containsKey("maxFinAngle"));
}

TEST_F(RollControlConfiguratorTest, TheEditsAreLive)
{
    // probe: == edits RollControl, through the sliders, the spinners (in the shown unit) and the
    // fin set name's field. Java's first step moves the Max Fin Angle slider from 0 to 1 and sets
    // 0.25 (bug 139); here the slider at 0 sets 0 (EachSliderSpansItsOwnRow).
    const RollControlDialog dialog;
    const RollControl&      roll = dialog.extension();
    dialog.row("MaxFinAngle").slider->setValue(0);
    EXPECT_EQ(roll.getMaxFinAngle(), 0.0);

    // STEP set point spinner -20 (display unit) | setPoint=-0.3490658503988659
    EXPECT_TRUE(Gui::Test::enterText(*dialog.row("SetPoint").spinBox, "-20"));
    EXPECT_EQ(roll.getSetPoint(), -0.3490658503988659);

    // STEP KP spinner 0.5 | KP=0.02
    EXPECT_TRUE(Gui::Test::enterText(*dialog.row("KP").spinBox, "0.5"));
    EXPECT_EQ(roll.getKP(), 0.02);

    // STEP typed CANARDS (no focus change) | controlFinName=CONTROL
    QLineEdit& name = dialog.finSetName();
    name.setText(QStringLiteral("CANARDS"));
    EXPECT_EQ(roll.getControlFinName(), "CONTROL");

    // STEP focus lost | controlFinName=CANARDS config={ maxFinAngle=0.25 (Double) setPoint=... }
    EXPECT_TRUE(dialog.dialog().textCommitter().commit());
    EXPECT_EQ(roll.getControlFinName(), "CANARDS");
    Config expected;
    expected.put("maxFinAngle", 0.0);
    expected.put("setPoint", -0.3490658503988659);
    expected.put("KP", 0.02);
    expected.put("controlFinName", "CANARDS");
    EXPECT_TRUE(Gui::Test::sameConfiguration(roll.getConfig(), expected));
}

TEST_F(RollControlConfiguratorTest, EnterAndTheClosingCommitTheFinSetName)
{
    // Java commits the name when its field loses the focus, and loses it on Enter, Escape and the
    // window's close button (docs/gui-differences.md); QtRocket's TextCommitter commits it on Enter
    // too, and the dialog commits it when it closes, whichever way.
    {
        const RollControlDialog dialog;
        dialog.finSetName().setText(QStringLiteral("CANARDS"));
        QTest::keyClick(&dialog.finSetName(), Qt::Key_Return);
        EXPECT_EQ(dialog.extension().getControlFinName(), "CANARDS");
    }
    const RollControlDialog dialog;
    dialog.finSetName().setText(QStringLiteral("FINS"));
    dialog.dialog().reject();
    EXPECT_EQ(dialog.extension().getControlFinName(), "FINS");
}

TEST_F(RollControlConfiguratorTest, TheHintsAreIndentedBelowAGap)
{
    // Java: "PID parameters:" with "newline 0.25in", the hints with "gapbefore indent".
    const RollControlDialog dialog;
    EXPECT_TRUE(hintsAreIndentedBelowAGap(dialog.dialog()));
}

}  // namespace

}  // namespace QtRocket::Gui
