#include "TestGuiServices.h"

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/preferences/PreferenceKeys.h"

// The services of the GUI's tests: what they turn off and what they give the simulations.

namespace QtRocket::Gui::Test
{

namespace
{

using TestGuiServicesTest = GuiTest;

TEST_F(TestGuiServicesTest, TurnOffTheAutoOpenedPartsLibraryAndTheBackgroundEstimate)
{
    const TestGuiServices services;
    // No window of a test asks for a preset or runs a simulation on its own (GuiTestSupport.h).
    EXPECT_EQ(services.services().preferences().get(GuiPreferenceKeys::kAutoOpenPartsLibrary),
              "false");
    EXPECT_EQ(services.services().preferences().get(GuiPreferenceKeys::kBackgroundFlight), "false");
}

TEST_F(TestGuiServicesTest, GiveTheSimulationsTheirOwnServices)
{
    TestGuiServices services;
    EXPECT_EQ(services.services().simulationExecutor(), &services.executor());
    EXPECT_EQ(services.executor().mode(), ManualSimulationExecutor::Mode::IMMEDIATE);
    EXPECT_EQ(services.services().plotDefaults(), &services.plotDefaults());
    EXPECT_EQ(services.plotDefaults().lastPlotted(), nullptr);
    EXPECT_EQ(services.services().simulationDialogs(), &services.simulationDialogs());
    EXPECT_TRUE(services.simulationDialogs().requests().empty());
}

TEST_F(TestGuiServicesTest, GiveMilestoneFivesServicesAsDoublesThatChangeNothing)
{
    // No test starts a program or a browser, and only ApplicationThemeTests apply a theme.
    TestGuiServices services;
    EXPECT_EQ(services.services().externalLauncher(), &services.externalLauncher());
    EXPECT_TRUE(services.externalLauncher().launches().empty());
    EXPECT_EQ(services.services().decalFileWatcher(), &services.decalFileWatcher());
    EXPECT_TRUE(services.decalFileWatcher().currentWatches().empty());
    EXPECT_EQ(services.services().themeController(), &services.themeController());
    EXPECT_EQ(services.themeController().currentTheme(), ThemeController::Theme::AUTO);
    EXPECT_EQ(services.services().preferencesOpener(), &services.preferencesOpener());
    EXPECT_TRUE(services.preferencesOpener().requests().empty());
}

TEST_F(TestGuiServicesTest, GiveA3DBackendThatNeedsNoGlAndWasNotAskedYet)
{
    // No GUI test makes an OpenGL context (the gl suites alone, in gui.opengl): the services' 3D
    // backend answers without one, the views offered (O-M6-22: "Enable 3D Graphics" stays on) and
    // available until the test says otherwise.
    TestGuiServices services;
    EXPECT_EQ(services.services().view3DBackend(), &services.view3DBackend());
    EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 0);
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 0);
    EXPECT_TRUE(View3DBackend::viewsOfferedBy(services.services().view3DBackend()));
    EXPECT_TRUE(View3DBackend::availabilityOf(services.services().view3DBackend()).available);
    EXPECT_EQ(services.view3DBackend().viewsOfferedCalls(), 1);
    EXPECT_EQ(services.view3DBackend().availabilityCalls(), 1);
}

TEST_F(TestGuiServicesTest, TheirPreferenceDecidesWhetherTheViewsAreOffered)
{
    TestGuiServices services;
    services.preferences().putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_FALSE(View3DBackend::viewsOfferedBy(services.services().view3DBackend()));
}

}  // namespace

}  // namespace QtRocket::Gui::Test
