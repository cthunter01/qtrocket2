#include "TestGuiServices.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/simulation/extension/UnknownSimulationExtension.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/util/Error.h"
#include "TestPaths.h"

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

/// The extensions of every simulation of @p document that are unknown to the loading context.
[[nodiscard]] std::size_t unknownExtensionsOf(const OpenRocketDocument& document)
{
    std::size_t unknown = 0;
    for (std::size_t index = 0; index < document.getSimulationCount(); ++index)
    {
        for (const std::shared_ptr<SimulationExtension>& extension :
             document.getSimulation(index)->getSimulationExtensions())
        {
            if (dynamic_cast<const UnknownSimulationExtension*>(extension.get()) != nullptr)
            {
                ++unknown;
            }
        }
    }
    return unknown;
}

TEST_F(TestGuiServicesTest, TheirLoadingContextKnowsTheProgramsExtensions)
{
    // As app/ApplicationContext's: the bundled registry, so that AirStart and RollControl load as
    // the extensions they are.
    const TestGuiServices services;
    EXPECT_EQ(services.services().loadingContext().getSimulationExtensionRegistry(),
              &services.extensions());
    EXPECT_EQ(services.extensions().size(),
              SimulationExtensionRegistry::bundled(SimulationExtensionOutput::quiet()).size());
    // With the quiet output, so that no test writes to the standard output or the current
    // directory: no CSV directory (the program's output has the current directory).
    const std::unique_ptr<SimulationExtension> stop =
        services.extensions().create(StopSimulation::kId);
    const auto* const stopSimulation = dynamic_cast<const StopSimulation*>(stop.get());
    ASSERT_NE(stopSimulation, nullptr);
    EXPECT_EQ(stopSimulation->getOutput().csvDirectory(), std::nullopt);
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(services.services().loadingContext())
            .load(QtRocket::Test::dataDir() / "examples" / "Simulation extensions.ork");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const OpenRocketDocument& document = *loaded->document;
    // The third simulation has RollControl and AirStart.
    ASSERT_EQ(document.getSimulationCount(), 3U);
    EXPECT_EQ(document.getSimulation(2)->getSimulationExtensions().size(), 2U);
    EXPECT_EQ(unknownExtensionsOf(document), 0U);
}

TEST_F(TestGuiServicesTest, TheirPreferenceDecidesWhetherTheViewsAreOffered)
{
    TestGuiServices services;
    services.preferences().putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_FALSE(View3DBackend::viewsOfferedBy(services.services().view3DBackend()));
}

}  // namespace

}  // namespace QtRocket::Gui::Test
