// The "Add extension" menu of the simulation options tab (OpenRocket's SimulationOptionsPanel's
// extensionMenu: getExtensionMenu(), findMenu(), updateExtensionMenuCopyExtension()), over the
// simulations of the examples "A simple model rocket", "Simulation extensions" and "Simulation
// scripting": what the probe tools/openrocket-probes/extension-menu shows and does
// (SimulationExtensionMenuPins.h), in the same order, with QtRocket's deliberate difference: no
// "Scripts" submenu (the Java code and scripting extensions, which QtRocket never runs: the user's
// decision U-M7-1, O-M7-9). And an added Stop Simulation stops a fresh flight of "A simple model
// rocket" #1 without printing anything.

#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QLabel>
#include <QMenu>
#include <QObject>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionList.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/simulation/extension/impl/JavaCode.h"
#include "QtRocket/simulation/extension/impl/ScriptingExtension.h"
#include "QtRocket/util/BugError.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "dialogs/simulation/SimulationExtensionMenuPins.h"
#include "dialogs/simulation/SimulationExtensionMenuTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using SimulationExtensionMenuTest = Gui::Test::GuiTest;
namespace Pins                    = Gui::Test::SimulationExtensionMenuPins;
using Gui::Test::ExampleDesign;
using Gui::Test::ExtensionsTab;

constexpr const char* kSimulationExtensions = "Simulation extensions.ork";

/// The walk of the menu of the simulation @p index of the example @p example, over the tests'
/// registry (TestGuiServices': the program's eight providers, quiet).
[[nodiscard]] std::vector<std::string> menuWalkOf(const char* example, std::size_t index)
{
    const Gui::Test::TestGuiServices services;
    const ExampleDesign              design(example);
    const SimulationExtensionMenu menu(design.simulation(index), &services.extensions(), nullptr);
    return Gui::Test::menuWalk(menu);
}

/// The menu paths of the items of @p steps, each "  STEP <verb> [<path>] dialog=...".
[[nodiscard]] std::string stepPath(std::string_view step)
{
    const std::size_t open  = step.find('[');
    const std::size_t close = step.find("] dialog=");
    if (open == std::string_view::npos || close == std::string_view::npos)
    {
        ADD_FAILURE() << "not a step of the probe: " << step;
        return {};
    }
    return std::string(step.substr(open + 1, close - open - 1));
}

/// The probe's line of an extension @p verb ("add", "copy") made by the item @p path: the dialog
/// it showed (@p dialog), then the last extension of @p simulation's.
[[nodiscard]] std::string addedLine(std::string_view verb, const std::string& path,
                                    const std::string& dialog, const Simulation& simulation)
{
    const auto& extensions = simulation.getSimulationExtensions();
    if (extensions.empty())
    {
        return "  STEP " + std::string(verb) + " [" + path + "] dialog=" + dialog + " | none";
    }
    const SimulationExtension& added = *extensions.back();
    return "  STEP " + std::string(verb) + " [" + path + "] dialog=" + dialog + " | added name=[" +
           added.getName() + "] id=" + added.getId() +
           " config=" + Gui::Test::configText(added.getConfig()) +
           " extensions=" + std::to_string(extensions.size());
}

/// The probe's adds: every item of the tab's menu but Copy extension's, in the pins' order.
[[nodiscard]] std::vector<std::string> addEveryItem(const ExtensionsTab& tab)
{
    std::vector<std::string>         lines;
    Gui::Test::ConfiguratorDialogLog log;
    for (const std::string_view step : Pins::kAdds)
    {
        const std::string path = stepPath(step);
        QAction* const    item = Gui::Test::menuItem(tab.panel().extensionMenu(), path);
        if (item == nullptr)
        {
            continue;
        }
        item->trigger();
        lines.push_back(addedLine("add", path, log.takeShown(), *tab.simulation()));
    }
    return lines;
}

/// The names of @p simulation's extensions, each in brackets.
[[nodiscard]] std::string extensionNamesOf(const Simulation& simulation)
{
    std::string names;
    for (const std::shared_ptr<SimulationExtension>& extension :
         simulation.getSimulationExtensions())
    {
        names += "[" + extension->getName() + "]";
    }
    return names;
}

/// The texts of a provider's menu path @p names.
[[nodiscard]] std::vector<QString> pathTexts(const std::vector<std::string>& names)
{
    std::vector<QString> texts;
    texts.reserve(names.size());
    for (const std::string& name : names)
    {
        texts.push_back(QtStrings::fromUtf8(name));
    }
    return texts;
}

/// Whether menuPathText() of every id of @p registry's providers is the provider's own path
/// (OpenRocket's English, which tr() shows untranslated) where the menu offers the id, and
/// nullopt where it does not.
[[nodiscard]] testing::AssertionResult menuTextsAreTheProviders(
    const SimulationExtensionRegistry& registry)
{
    for (const SimulationExtensionProvider* const provider : registry.getProviders())
    {
        for (const std::string& id : provider->getIds())
        {
            const std::optional<std::vector<QString>> text =
                SimulationExtensionMenu::menuPathText(id);
            const std::optional<std::vector<std::string>> names = provider->getName(id);
            if (SimulationExtensionMenu::isOffered(id)
                    ? !names.has_value() || text != pathTexts(*names)
                    : text.has_value())
            {
                return testing::AssertionFailure() << "the menu text of " << id;
            }
        }
    }
    return testing::AssertionSuccess();
}

/// A provider of the tests: the id "test.Shown" under {"Tests", "Shown & told"} (a path the
/// menu's table does not know), and the id "test.Hidden" without a menu path (Java: null).
class TestProvider final : public SimulationExtensionProvider
{
public:
    [[nodiscard]] std::vector<std::string> getIds() const override
    {
        return {"test.Shown", "test.Hidden"};
    }

    [[nodiscard]] std::optional<std::vector<std::string>> getName(
        std::string_view id) const override
    {
        if (id == "test.Shown")
        {
            return std::vector<std::string>{"Tests", "Shown & told"};
        }
        return std::nullopt;
    }

    [[nodiscard]] std::unique_ptr<SimulationExtension> getInstance(
        std::string_view /*id*/) const override
    {
        return std::make_unique<AirStart>();
    }
};

/// A run of @p simulation on @p executor, run to its end (ManualSimulationExecutor: on this
/// thread); its run.
[[nodiscard]] std::shared_ptr<SimulationRun> runToItsEnd(
    const Simulation& simulation, Gui::Test::ManualSimulationExecutor& executor)
{
    auto run = std::make_shared<SimulationRun>(simulation);
    static_cast<void>(executor.submit(nullptr, run, nullptr, {}, std::stop_source{}, {}));
    EXPECT_EQ(executor.runAll(), 1U);
    return run;
}

/// A Stop Simulation's configurator answered: its Stop Time set to @p seconds, then Close.
struct StopTimeAnswer
{
    int seconds = 0;

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        ASSERT_NE(dialog, nullptr);
        const SimulationExtensionConfiguratorDialog::CountWidgets stopTime =
            Gui::Test::countRowOf(*dialog, QStringLiteral("StopTime"));
        ASSERT_NE(stopTime.spinBox, nullptr);
        IntBinding& binding = *stopTime.spinBox->binding();
        EXPECT_TRUE(binding.setSpinnerValue(seconds));
        dialog->closeButton().click();
    }
};

/// Whether @p run succeeded and its flight ended at the first step at or after 1 s (a step of
/// the default 0.05 s at most later), before the apogee and without a ground hit.
[[nodiscard]] testing::AssertionResult stoppedAtOneSecond(const SimulationRun& run)
{
    if (run.getOutcome() != SimulationRun::Outcome::SUCCEEDED)
    {
        return testing::AssertionFailure() << "the run ended " << name(run.getOutcome());
    }
    const std::shared_ptr<FlightData>& data = run.getDuplicate().getSimulatedData();
    if (data == nullptr || data->getBranchCount() == 0)
    {
        return testing::AssertionFailure() << "no flight data";
    }
    const FlightDataBranch&  branch = data->getBranch(0);
    const FlightEvent* const end    = branch.getLastEvent(FlightEvent::Type::SIMULATION_END);
    if (end == nullptr || end->getTime() < 1.0 || end->getTime() >= 1.5)
    {
        return testing::AssertionFailure() << "no end between 1 and 1.5 s";
    }
    if (branch.getLastEvent(FlightEvent::Type::APOGEE) != nullptr ||
        branch.getLastEvent(FlightEvent::Type::GROUND_HIT) != nullptr)
    {
        return testing::AssertionFailure() << "an apogee or a ground hit";
    }
    return testing::AssertionSuccess();
}

// ------------------------------------------------------------------------------------ the menu

TEST_F(SimulationExtensionMenuTest, TheMenusAreOpenRocketsWithoutTheScriptsSubmenu)
{
    EXPECT_EQ(menuWalkOf(ExampleDesign::kSimpleModelRocket, 0),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuSimpleModelRocket));
    EXPECT_EQ(menuWalkOf(kSimulationExtensions, 0),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuNoControlling));
    EXPECT_EQ(menuWalkOf(kSimulationExtensions, 1),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuActiveRollControl));
    EXPECT_EQ(menuWalkOf(kSimulationExtensions, 2),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuRollControlAndAirStart));
    // "Copy extension" lists the scripting extensions all the same.
    EXPECT_EQ(menuWalkOf(ExampleDesign::kSimulationScripting, 0),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuScripting));
}

TEST_F(SimulationExtensionMenuTest, TheMenuTextsAreTheProvidersAndTheScriptsAreLeftOut)
{
    const Gui::Test::TestGuiServices services;
    EXPECT_TRUE(menuTextsAreTheProviders(services.extensions()));
    EXPECT_FALSE(SimulationExtensionMenu::isOffered(JavaCode::kId));
    EXPECT_FALSE(SimulationExtensionMenu::isOffered(ScriptingExtension::kId));
    EXPECT_TRUE(SimulationExtensionMenu::isOffered(StopSimulation::kId));
    EXPECT_TRUE(SimulationExtensionMenu::isOffered("test.Shown"));
    EXPECT_EQ(SimulationExtensionMenu::menuPathText("test.Shown"), std::nullopt);
}

TEST_F(SimulationExtensionMenuTest, AnUnknownPathIsTheProvidersAndAnIdWithoutOneIsLeftOut)
{
    SimulationExtensionRegistry registry;
    registry.add(std::make_unique<TestProvider>());
    const ExampleDesign           design(ExampleDesign::kSimpleModelRocket);
    const SimulationExtensionMenu menu(design.simulation(0), &registry, nullptr);
    // The '&' shown as it is (escaped), as Swing shows it.
    EXPECT_EQ(
        Gui::Test::menuWalk(menu),
        (std::vector<std::string>{"  MENU [Tests] enabled=true",
                                  "    ITEM [Shown & told] enabled=true icon=false tip=null"}));
    EXPECT_EQ(menu.copyExtensionMenu(), nullptr);
    // Without a registry: no item, and "Copy extension" alone where a simulation has extensions.
    const ExampleDesign           extensions(kSimulationExtensions);
    const SimulationExtensionMenu copyOnly(extensions.simulation(0), nullptr, nullptr);
    ASSERT_EQ(copyOnly.actions().size(), 1);
    EXPECT_EQ(copyOnly.actions().front()->menu(), copyOnly.copyExtensionMenu());
    EXPECT_EQ(copyOnly.copyExtensionMenu()->objectName(), QStringLiteral("copyExtensionMenu"));
}

TEST_F(SimulationExtensionMenuTest, AnItemHandsOutANewExtensionOfItsProvider)
{
    const Gui::Test::TestGuiServices services;
    const ExampleDesign              design(ExampleDesign::kSimpleModelRocket);
    const SimulationExtensionMenu    menu(design.simulation(0), &services.extensions(), nullptr);
    EXPECT_EQ(menu.objectName(), QStringLiteral("extensionMenu"));
    std::vector<std::shared_ptr<SimulationExtension>> chosen;
    QObject::connect(&menu, &SimulationExtensionMenu::extensionChosen, &menu,
                     [&chosen](const std::shared_ptr<SimulationExtension>& extension) {
                         chosen.push_back(extension);
                     });
    QAction* const item = Gui::Test::menuItem(menu, "Simulation Conditions > Stop Simulation");
    ASSERT_NE(item, nullptr);
    item->trigger();
    item->trigger();
    ASSERT_EQ(chosen.size(), 2U);
    EXPECT_EQ(chosen.front()->getId(), StopSimulation::kId);
    // A new instance each time, added nowhere.
    EXPECT_NE(chosen.front(), chosen.back());
    EXPECT_TRUE(design.simulation(0)->getSimulationExtensions().empty());
}

TEST_F(SimulationExtensionMenuTest, CopyExtensionHandsOutACloneOrNothingOnceTheExtensionIsGone)
{
    const ExampleDesign                               design(kSimulationExtensions);
    const SimulationExtensionMenu                     menu(design.simulation(0), nullptr, nullptr);
    std::vector<std::shared_ptr<SimulationExtension>> chosen;
    QObject::connect(&menu, &SimulationExtensionMenu::extensionChosen, &menu,
                     [&chosen](const std::shared_ptr<SimulationExtension>& extension) {
                         chosen.push_back(extension);
                     });
    const std::shared_ptr<Simulation> source = design.simulation(2);
    QAction* const                    item   = Gui::Test::menuItem(
        menu, "Copy extension > Roll control + air-start > Air-start (100 m, 50 m/s)");
    ASSERT_NE(item, nullptr);
    item->trigger();
    ASSERT_EQ(chosen.size(), 1U);
    EXPECT_NE(chosen.front(), source->getSimulationExtensions().at(1));
    EXPECT_EQ(chosen.front()->getId(), AirStart::kId);
    EXPECT_TRUE(chosen.front()->getConfig().sameEntries(
        source->getSimulationExtensions().at(1)->getConfig()));
    // The extension removed from its simulation (and the menu not made again): nothing.
    source->getSimulationExtensions().pop_back();
    item->trigger();
    EXPECT_EQ(chosen.size(), 1U);
}

TEST_F(SimulationExtensionMenuTest, TheMenuNeedsASimulation)
{
    EXPECT_THROW(SimulationExtensionMenu(nullptr, nullptr, nullptr), BugError);
}

// ------------------------------------------------------------------------- the tab's actions

TEST_F(SimulationExtensionMenuTest, EveryItemAddsItsExtensionAndItsConfiguratorAsOpenRockets)
{
    // Each added, then its configurator's dialog where it has one (Java: getExtensionMenu()'s
    // ActionListener); "Copy extension" lists the simulation's own extensions afterwards.
    const ExtensionsTab tab(ExampleDesign::kSimpleModelRocket, 0);
    EXPECT_EQ(addEveryItem(tab), Gui::Test::linesWithPrefix(Pins::kAdds, ""));
    EXPECT_EQ(tab.panel().extensionList().extensionCount(), Pins::kAdds.size());
    EXPECT_EQ(Gui::Test::menuWalk(tab.panel().extensionMenu()),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuAfterTheAdds));
}

TEST_F(SimulationExtensionMenuTest, CopyExtensionAddsACloneAndItsConfiguratorAsOpenRockets)
{
    const ExtensionsTab                        tab(kSimulationExtensions, 0);
    const std::shared_ptr<SimulationExtension> source =
        tab.design().simulation(2)->getSimulationExtensions().at(1);
    const std::string path = stepPath(Pins::kCopy.front());
    QAction* const    item = Gui::Test::menuItem(tab.panel().extensionMenu(), path);
    ASSERT_NE(item, nullptr);
    Gui::Test::ConfiguratorDialogLog log;
    item->trigger();
    std::string line = addedLine("copy", path, log.takeShown(), *tab.simulation());
    // The probe's "same object=false" after the dialog.
    const std::string_view dialogEnd = " | ";
    line.insert(
        line.find(dialogEnd) + dialogEnd.size(),
        std::string("same object=") +
            (tab.simulation()->getSimulationExtensions().front() == source ? "true" : "false") +
            " ");
    line.replace(line.find("added name="), std::string_view("added name=").size(), "name=");
    EXPECT_EQ(line, Pins::kCopy.front());
    EXPECT_EQ(Gui::Test::menuWalk(tab.panel().extensionMenu()),
              Gui::Test::withoutScriptsSubmenu(Pins::kMenuAfterTheCopy));
}

TEST_F(SimulationExtensionMenuTest, ConfigureOpensTheExtensionsConfiguratorAsOpenRockets)
{
    const ExtensionsTab            tab(kSimulationExtensions, 2);
    const SimulationExtensionList& list = tab.panel().extensionList();
    ASSERT_EQ(list.extensionCount(), Pins::kConfigure.size());
    for (std::size_t index = 0; index < list.extensionCount(); ++index)
    {
        Gui::Test::ConfiguratorDialogLog log;
        QPushButton* const               configure = list.configureButton(index);
        ASSERT_NE(configure, nullptr);
        configure->click();
        // Configure, Help and Delete.
        EXPECT_EQ("  STEP configure [" + QtStrings::toUtf8(list.nameLabel(index).text()) +
                      "] buttons=3 dialog=" + log.takeShown(),
                  Pins::kConfigure.at(index));
    }
}

TEST_F(SimulationExtensionMenuTest, AScriptingExtensionIsCopiedWithoutAConfigurator)
{
    const ExtensionsTab tab(ExampleDesign::kSimulationScripting, 0);
    QAction* const      item = Gui::Test::menuItem(
        tab.panel().extensionMenu(), "Copy extension > Active roll control > JavaScript script");
    ASSERT_NE(item, nullptr);
    Gui::Test::ConfiguratorDialogLog log;
    item->trigger();
    EXPECT_EQ(log.takeShown(), "none");
    EXPECT_EQ(extensionNamesOf(*tab.simulation()), "[JavaScript script]");
    EXPECT_EQ(tab.simulation()->getSimulationExtensions().front()->getId(),
              ScriptingExtension::kId);
    const SimulationExtensionList& list = tab.panel().extensionList();
    ASSERT_EQ(list.extensionCount(), 1U);
    EXPECT_EQ(list.configureButton(0), nullptr);
    EXPECT_NE(list.helpButton(0), nullptr);
}

// The user's flight: Stop Simulation added through the menu, its Stop Time set to 1 s in its
// configurator, then "A simple model rocket" #1 run: the run ends at the first step at or after
// 1 s, before the apogee, without a ground hit (structure only: a fresh flight at 0.05 s pins no
// value), and the extension's reports go nowhere (TestGuiServices' quiet registry: nothing on the
// standard output, nothing in the current directory).
TEST_F(SimulationExtensionMenuTest, AnAddedStopSimulationStopsTheFlightQuietly)
{
    ExtensionsTab  tab(ExampleDesign::kSimpleModelRocket, 0);
    QAction* const item =
        Gui::Test::menuItem(tab.panel().extensionMenu(), "Simulation Conditions > Stop Simulation");
    ASSERT_NE(item, nullptr);
    {
        const Gui::Test::NextModalDialog answer(StopTimeAnswer{.seconds = 1});
        item->trigger();
        EXPECT_TRUE(answer.acted());
    }
    ASSERT_EQ(tab.simulation()->getSimulationExtensions().size(), 1U);
    EXPECT_EQ(tab.simulation()->getSimulationExtensions().front()->getConfig().getInt("stopTime"),
              1);

    const std::filesystem::path csvFile   = std::filesystem::current_path() / "simulation-001.csv";
    const bool                  csvBefore = std::filesystem::exists(csvFile);
    testing::internal::CaptureStdout();
    const std::shared_ptr<SimulationRun> run =
        runToItsEnd(*tab.simulation(), tab.services().executor());
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
    EXPECT_EQ(std::filesystem::exists(csvFile), csvBefore);
    EXPECT_TRUE(stoppedAtOneSecond(*run));
}

}  // namespace

}  // namespace QtRocket::Gui
