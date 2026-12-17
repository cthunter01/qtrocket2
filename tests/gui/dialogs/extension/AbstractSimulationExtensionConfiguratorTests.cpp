// The base of the extensions' configurators (OpenRocket's
// AbstractSwingSimulationExtensionConfigurator): configure() and makeDialog(), what configure()
// says of the configuration (QtRocket's: its caller tells the simulation, OpenRocket bug 136), and
// the extensions it refuses. Its dialog: SimulationExtensionConfiguratorDialogTests.cpp.

#include "QtRocket/gui/dialogs/extension/AbstractSimulationExtensionConfigurator.h"

#include <memory>

#include <QPushButton>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/extension/AirStartConfigurator.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using AbstractSimulationExtensionConfiguratorTest = Gui::Test::GuiTest;

/// The shown dialog's altitude spin box takes each of @p first and @p second in turn (committed,
/// as typed and entered), then Close closes the dialog.
struct EnterTwiceAndClose
{
    const char* first  = nullptr;
    const char* second = nullptr;

    void operator()(QWidget& shown) const
    {
        auto* const dialog = dynamic_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        ASSERT_NE(dialog, nullptr);
        const auto* const spinBox =
            Gui::Test::numberRowOf(*dialog, QStringLiteral("LaunchAltitude")).spinBox;
        ASSERT_NE(spinBox, nullptr);
        EXPECT_TRUE(Gui::Test::enterText(*spinBox, first));
        EXPECT_TRUE(Gui::Test::enterText(*spinBox, second));
        dialog->closeButton().click();
    }
};

/// The shown dialog's altitude spin box takes @p text, then its parent goes (a window closed
/// while the dialog is open), which takes the dialog along.
struct EnterAndDropTheParent
{
    const char*               text   = nullptr;
    std::unique_ptr<QWidget>* parent = nullptr;

    void operator()(QWidget& shown) const
    {
        auto* const dialog = dynamic_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        ASSERT_NE(dialog, nullptr);
        const auto* const spinBox =
            Gui::Test::numberRowOf(*dialog, QStringLiteral("LaunchAltitude")).spinBox;
        ASSERT_NE(spinBox, nullptr);
        EXPECT_TRUE(Gui::Test::enterText(*spinBox, text));
        parent->reset();
    }
};

TEST_F(AbstractSimulationExtensionConfiguratorTest, ConfigureSaysWhenTheConfigurationChanged)
{
    // OpenRocket bug 136: Java's configure() tells nobody; QtRocket's says it, for its caller to
    // call Simulation::notifyExtensionsChanged().
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    QWidget                                 parent;
    const Gui::Test::NextModalDialog answer(EnterTwiceAndClose{.first = "250", .second = "260"});
    EXPECT_TRUE(AirStartConfigurator().configure(extension, simulation.simulation(), &parent));
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(extension->getLaunchAltitude(), 260.0);
}

TEST_F(AbstractSimulationExtensionConfiguratorTest, AConfigurationChangedBackIsNoChange)
{
    // The configuration is compared with the one the dialog opened with (Config::sameEntries(), as
    // the simulation's status compares it): changed and changed back, it is the same.
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    extension->setLaunchAltitude(100.0);
    const Config                     before = extension->getConfig();
    QWidget                          parent;
    const Gui::Test::NextModalDialog answer(EnterTwiceAndClose{.first = "250", .second = "100"});
    EXPECT_FALSE(AirStartConfigurator().configure(extension, simulation.simulation(), &parent));
    EXPECT_TRUE(answer.acted());
    EXPECT_TRUE(Gui::Test::sameConfiguration(extension->getConfig(), before));
}

TEST_F(AbstractSimulationExtensionConfiguratorTest, AValueTypedOverADefaultIsAChange)
{
    // A new extension's configuration is empty (every getter gives its default); a value written,
    // also the default's, is an entry of it, as the simulation's status counts it.
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    QWidget                                 parent;
    const Gui::Test::NextModalDialog answer(EnterTwiceAndClose{.first = "250", .second = "100"});
    EXPECT_TRUE(AirStartConfigurator().configure(extension, simulation.simulation(), &parent));
    EXPECT_TRUE(answer.acted());
    EXPECT_TRUE(extension->getConfig().containsKey("launchAltitude"));
}

TEST_F(AbstractSimulationExtensionConfiguratorTest, ConfigureEndsWhenTheParentGoes)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    auto                                    parent    = std::make_unique<QWidget>();
    QWidget* const                          shown     = parent.get();
    const Gui::Test::NextModalDialog        answer(
        EnterAndDropTheParent{.text = "250", .parent = &parent});
    EXPECT_TRUE(AirStartConfigurator().configure(extension, simulation.simulation(), shown));
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(parent, nullptr);
    EXPECT_EQ(extension->getLaunchAltitude(), 250.0);
}

TEST_F(AbstractSimulationExtensionConfiguratorTest, MakeDialogGivesTheDialogUnshownWithoutAParent)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    const auto dialog = AirStartConfigurator().makeDialog(extension, simulation.simulation());
    EXPECT_FALSE(dialog->isVisible());
    EXPECT_EQ(dialog->parent(), nullptr);
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Air-start (100 m, 50 m/s)"));
    EXPECT_EQ(dialog->extension(), extension);
    EXPECT_EQ(Gui::Test::configurationWalk(*dialog).size(), 8U);
}

TEST_F(AbstractSimulationExtensionConfiguratorTest, AnotherKindOrNoExtensionIsABug)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    const AirStartConfigurator              configurator;
    const auto stop = std::make_shared<StopSimulation>(SimulationExtensionOutput::quiet());
    EXPECT_THROW(static_cast<void>(configurator.configure(stop, simulation.simulation(), nullptr)),
                 BugError);
    EXPECT_THROW(
        static_cast<void>(configurator.configure(nullptr, simulation.simulation(), nullptr)),
        BugError);
    EXPECT_THROW(static_cast<void>(configurator.makeDialog(stop, simulation.simulation())),
                 BugError);
    EXPECT_THROW(static_cast<void>(configurator.makeDialog(nullptr, simulation.simulation())),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
