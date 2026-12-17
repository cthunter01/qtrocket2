// QtRocket's configurators of simulation extensions (OpenRocket: the injector's configurators and
// SimulationOptionsPanel.findConfigurator()) against what the probe
// tools/openrocket-probes/extension-configurators printed of OpenRocket's ("== configurators").

#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfigurators.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/extension/AirStartConfigurator.h"
#include "QtRocket/gui/dialogs/extension/RollControlConfigurator.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfigurator.h"
#include "QtRocket/gui/dialogs/extension/StopSimulationConfigurator.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/SimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/simulation/extension/UnknownSimulationExtension.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using SimulationExtensionConfiguratorsTest = Gui::Test::GuiTest;

/// The probe's name of @p configurator's class ("none" for null).
[[nodiscard]] std::string_view configuratorName(const SimulationExtensionConfigurator* configurator)
{
    if (dynamic_cast<const AirStartConfigurator*>(configurator) != nullptr)
    {
        return "AirStartConfigurator";
    }
    if (dynamic_cast<const RollControlConfigurator*>(configurator) != nullptr)
    {
        return "RollControlConfigurator";
    }
    if (dynamic_cast<const StopSimulationConfigurator*>(configurator) != nullptr)
    {
        return "StopSimulationConfigurator";
    }
    return configurator == nullptr ? "none" : "another";
}

/// The probe's CONFIGURATOR lines of all().
[[nodiscard]] std::vector<std::string> configuratorLines()
{
    std::vector<std::string> lines;
    for (const std::unique_ptr<SimulationExtensionConfigurator>& configurator :
         SimulationExtensionConfigurators::all())
    {
        lines.push_back("CONFIGURATOR " + std::string(configuratorName(configurator.get())));
    }
    return lines;
}

/// The probe's EXTENSION line of the extension @p id and the name of its configurator.
[[nodiscard]] std::string extensionLine(std::string_view id, std::string_view configurator)
{
    return "EXTENSION " + std::string(id) + " configurator=" + std::string(configurator);
}

/// The probe's EXTENSION lines: find() of each extension of each provider of the bundled registry.
[[nodiscard]] std::vector<std::string> extensionLines()
{
    std::vector<std::string>          lines;
    const SimulationExtensionRegistry registry =
        SimulationExtensionRegistry::bundled(SimulationExtensionOutput::quiet());
    for (const SimulationExtensionProvider* const provider : registry.getProviders())
    {
        for (const std::string& id : provider->getIds())
        {
            const std::unique_ptr<SimulationExtension> extension = provider->getInstance(id);
            lines.push_back(extensionLine(
                id, configuratorName(SimulationExtensionConfigurators::find(*extension).get())));
        }
    }
    return lines;
}

TEST_F(SimulationExtensionConfiguratorsTest, AreOpenRocketsInItsOrderButTheScriptsOnes)
{
    // probe: == configurators, CONFIGURATOR lines. JavaCodeConfigurator and ScriptingConfigurator
    // are left out: QtRocket keeps those extensions without running them (U-M7-1, O-M7-9).
    Gui::Test::expectSameLines(configuratorLines(), std::vector<std::string>{
                                                        "CONFIGURATOR AirStartConfigurator",
                                                        "CONFIGURATOR RollControlConfigurator",
                                                        "CONFIGURATOR StopSimulationConfigurator",
                                                    });
}

TEST_F(SimulationExtensionConfiguratorsTest, FindGivesEachBundledExtensionOpenRocketsConfigurator)
{
    // probe: == configurators, EXTENSION lines, but JavaCode's and ScriptingExtension's: none here
    // (Java: JavaCodeConfigurator, ScriptingConfigurator).
    const std::string example = "info.openrocket.core.simulation.extension.example.";
    const std::string impl    = "info.openrocket.core.simulation.extension.impl.";
    Gui::Test::expectSameLines(
        extensionLines(),
        std::vector<std::string>{
            extensionLine(example + "AirStart", "AirStartConfigurator"),
            extensionLine(example + "CSVSave", "none"),
            extensionLine(example + "DampingMoment", "none"),
            extensionLine(example + "PrintSimulation", "none"),
            extensionLine(example + "RollControl", "RollControlConfigurator"),
            extensionLine(example + "StopSimulation", "StopSimulationConfigurator"),
            extensionLine(impl + "JavaCode", "none"),
            extensionLine(impl + "ScriptingExtension", "none"),
        });
}

TEST_F(SimulationExtensionConfiguratorsTest, FindGivesNoneForAnUnknownExtension)
{
    EXPECT_EQ(SimulationExtensionConfigurators::find(UnknownSimulationExtension("probe.Unknown")),
              nullptr);
}

}  // namespace

}  // namespace QtRocket::Gui
