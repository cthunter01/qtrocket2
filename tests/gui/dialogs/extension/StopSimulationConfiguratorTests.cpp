// The Stop Simulation extension's configurator (OpenRocket's StopSimulationConfigurator) against
// what the probe tools/openrocket-probes/extension-configurators printed of OpenRocket's ("== panel
// StopSimulation", "== edits StopSimulation", "== beyond StopSimulation"), with QtRocket's fix of
// OpenRocket bug 170 (a stored count beyond a slider's range opens the dialog).

#include "QtRocket/gui/dialogs/extension/StopSimulationConfigurator.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/widgets/IntSlider.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/Signal.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using StopSimulationConfiguratorTest = Gui::Test::GuiTest;
using CountWidgets                   = SimulationExtensionConfiguratorDialog::CountWidgets;

/// A Stop Simulation's dialog, not shown: of a new extension, or of one whose configuration holds
/// @p count under @p key.
class StopSimulationDialog
{
public:
    StopSimulationDialog() : StopSimulationDialog(std::nullopt) { }

    StopSimulationDialog(std::string_view key, int count)
      : StopSimulationDialog(Entry{.key = key, .count = count})
    {
    }

    [[nodiscard]] StopSimulation&                        extension() const { return *m_extension; }
    [[nodiscard]] SimulationExtensionConfiguratorDialog& dialog() const { return *m_dialog; }
    [[nodiscard]] CountWidgets                           row(const char* property) const
    {
        return Gui::Test::countRowOf(*m_dialog, QString::fromLatin1(property));
    }

private:
    struct Entry
    {
        std::string_view key;
        int              count;
    };

    explicit StopSimulationDialog(std::optional<Entry> entry)
      : m_extension(std::make_shared<StopSimulation>(SimulationExtensionOutput::quiet()))
    {
        if (entry.has_value())
        {
            Config config;
            config.put(entry->key, entry->count);
            m_extension->setConfig(config);
        }
        m_dialog = StopSimulationConfigurator().makeDialog(m_extension, m_simulation.simulation());
    }

    Gui::Test::ConfiguratorSimulation                      m_simulation;
    std::shared_ptr<StopSimulation>                        m_extension;
    std::unique_ptr<SimulationExtensionConfiguratorDialog> m_dialog;
};

/// Counts the emissions of a signal while it lives.
class ChangeCounter
{
public:
    explicit ChangeCounter(Signal<>& signal)
      : m_connection(signal.connect([count = m_count] { ++*count; }))
    {
    }

    [[nodiscard]] int count() const { return *m_count; }

private:
    std::shared_ptr<int>       m_count = std::make_shared<int>(0);
    Signal<>::ScopedConnection m_connection;
};

/// Whether a Stop Simulation whose configuration holds @p count under @p key, beyond the slider of
/// the row @p property, opens: the spin box shows @p text, the slider stands at @p position (the
/// bound passed) and nothing is written; then a move of the slider brings the count in.
testing::AssertionResult opensBeyondItsSlider(std::string_view key, int count, const char* property,
                                              const char* text, int position)
{
    const StopSimulationDialog dialog(key, count);
    const CountWidgets         row = dialog.row(property);
    if (row.spinBox == nullptr || row.slider == nullptr)
    {
        return testing::AssertionFailure() << "no row " << property;
    }
    if (row.spinBox->text() != QString::fromLatin1(text) || row.slider->value() != position ||
        dialog.extension().getConfig().getInt(key) != std::optional<int>(count))
    {
        return testing::AssertionFailure()
               << property << ": spin box [" << row.spinBox->text().toStdString() << "] slider at "
               << row.slider->value();
    }
    const int moved = position == 0 ? 1 : position - 1;
    row.slider->setValue(moved);
    if (dialog.extension().getConfig().getInt(key) != std::optional<int>(moved))
    {
        return testing::AssertionFailure() << property << ": the slider did not bring it in";
    }
    return testing::AssertionSuccess();
}

TEST_F(StopSimulationConfiguratorTest, SupportsStopSimulationOnly)
{
    const StopSimulationConfigurator configurator;
    EXPECT_TRUE(configurator.supports(StopSimulation(SimulationExtensionOutput::quiet())));
    EXPECT_FALSE(configurator.supports(AirStart()));
    EXPECT_FALSE(configurator.supports(RollControl()));
}

TEST_F(StopSimulationConfiguratorTest, ThePanelIsOpenRockets)
{
    // probe: == panel StopSimulation (the spinners group their digits: "5,000").
    const StopSimulationDialog dialog;
    Gui::Test::expectSameLines(Gui::Test::configurationWalk(dialog.dialog()),
                               std::vector<std::string>{
                                   "LABEL Report Rate:",
                                   "SPINNER 500",
                                   "SLIDER 0..1000 at 500",
                                   "LABEL Stop Step:",
                                   "SPINNER 5,000",
                                   "SLIDER 0..50000 at 5000",
                                   "LABEL Stop Time:",
                                   "SPINNER 10",
                                   "SLIDER 0..1000 at 10",
                               });
}

TEST_F(StopSimulationConfiguratorTest, TheSpinBoxesStepAsOpenRockets)
{
    // probe: next=501 previous=499, next=5001 previous=4999, next=11 previous=9; the bounds of
    // addRow("Report Rate", "ReportRate", 0, 1000) and the others.
    const StopSimulationDialog dialog;
    const IntBinding&          reportRate = *dialog.row("ReportRate").spinBox->binding();
    EXPECT_EQ(reportRate.nextValue(), std::optional<int>(501));
    EXPECT_EQ(reportRate.previousValue(), std::optional<int>(499));
    EXPECT_EQ(reportRate.minimum(), 0);
    EXPECT_EQ(reportRate.maximum(), 1000);
    const IntBinding& stopStep = *dialog.row("StopStep").spinBox->binding();
    EXPECT_EQ(stopStep.nextValue(), std::optional<int>(5001));
    EXPECT_EQ(stopStep.previousValue(), std::optional<int>(4999));
    EXPECT_EQ(stopStep.minimum(), 0);
    EXPECT_EQ(stopStep.maximum(), 50000);
    const IntBinding& stopTime = *dialog.row("StopTime").spinBox->binding();
    EXPECT_EQ(stopTime.nextValue(), std::optional<int>(11));
    EXPECT_EQ(stopTime.previousValue(), std::optional<int>(9));
    EXPECT_EQ(stopTime.minimum(), 0);
    EXPECT_EQ(stopTime.maximum(), 1000);
}

TEST_F(StopSimulationConfiguratorTest, TheEditsAreLive)
{
    // probe: == edits StopSimulation, through the spinners' models and a slider.
    const StopSimulationDialog dialog;
    StopSimulation&            stop = dialog.extension();
    const ChangeCounter        changes(stop.changed());

    // STEP report rate 0, stop time 3 | config={ reportRate=0 (Integer) stopTime=3 (Integer) }
    // extension change events=0: Java's setters fire nothing; QtRocket's emit changed() for each.
    EXPECT_TRUE(dialog.row("ReportRate").spinBox->binding()->setSpinnerValue(0));
    EXPECT_TRUE(dialog.row("StopTime").spinBox->binding()->setSpinnerValue(3));
    Config expected;
    expected.put("reportRate", 0);
    expected.put("stopTime", 3);
    EXPECT_TRUE(Gui::Test::sameConfiguration(stop.getConfig(), expected));
    EXPECT_EQ(changes.count(), 2);
    EXPECT_EQ(dialog.row("ReportRate").spinBox->text(), QStringLiteral("0"));
    EXPECT_EQ(dialog.row("StopTime").slider->value(), 3);

    // STEP stop step slider 25000 | stopStep=25000 spinner=[25,000]
    const CountWidgets stopStep = dialog.row("StopStep");
    stopStep.slider->setValue(25000);
    EXPECT_EQ(stop.getStopStep(), 25000);
    EXPECT_EQ(stopStep.spinBox->text(), QStringLiteral("25,000"));

    // STEP stop step spinner 60000 | stopStep=50000 slider=50000
    EXPECT_TRUE(stopStep.spinBox->binding()->setSpinnerValue(60000));
    EXPECT_EQ(stop.getStopStep(), 50000);
    EXPECT_EQ(stopStep.slider->value(), 50000);
}

TEST_F(StopSimulationConfiguratorTest, AStoredCountBeyondItsSlidersRangeOpensTheDialog)
{
    // OpenRocket bug 170. probe: == beyond StopSimulation: "reportRate=1001", "stopStep=60000" and
    // "stopTime=-1" each give "IllegalArgumentException: invalid range properties" (Java's
    // BasicSlider over IntegerModel.getSliderModel()), and the configurator cannot be opened. Here
    // the spin box shows the count, the slider stands at the bound it passed, and a move brings
    // the count in.
    EXPECT_TRUE(opensBeyondItsSlider("reportRate", 1001, "ReportRate", "1,001", 1000));
    EXPECT_TRUE(opensBeyondItsSlider("stopStep", 60000, "StopStep", "60,000", 50000));
    EXPECT_TRUE(opensBeyondItsSlider("stopTime", -1, "StopTime", "-1", 0));
}

}  // namespace

}  // namespace QtRocket::Gui
