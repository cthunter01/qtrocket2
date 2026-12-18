// The gui-pins family simulation-extensions (SimulationExtensionsDialogPins.h; Milestone 7, run 4,
// part T3) against QtRocket's core: the examples "Simulation extensions" and "Simulation
// scripting" load in QtRocket with the extensions OpenRocket loaded (their ids, names and
// configurations, entry for entry and type for type) and the statuses it gave; the configurations
// the exit's edits leave give QtRocket's extensions the names OpenRocket's had (an Air-start's
// name holds its configuration); and QtRocket's statuses after the edits are the table's, the
// generator's fix of OpenRocket bug 136: a simulation whose extensions are given each step's
// configurations (and told, Simulation::notifyExtensionsChanged(), as the GUI tells it) is OUTDATED
// exactly where the table says. The GUI's exit SimulationExtensionsExitGolden compares QtRocket's
// simulation options tab and configurators with the same table.

#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "simulation/extension/SimulationExtensionsDialogPins.h"

namespace QtRocket::Test
{
namespace
{

/// The table, or an empty one after a test failure.
[[nodiscard]] const SimulationExtensionsDialogPins& pins()
{
    static const SimulationExtensionsDialogPins   kEmpty;
    const Result<SimulationExtensionsDialogPins>& loaded = simulationExtensionsDialogPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return kEmpty;
    }
    return *loaded;
}

/// The design @p pin as QtRocket loads it (the six presets of the examples, the bundled motors,
/// the program's extensions, quiet), or null after a test failure.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> loadExampleOfPin(const ExtensionTabDesignPin& pin)
{
    const DesignFileEnvironment environment;
    Result<LoadedDocument> loaded = GeneralRocketLoader(environment.context()).load(pin.path());
    if (!loaded.has_value())
    {
        ADD_FAILURE() << pin.name << ": " << loaded.error().toString();
        return nullptr;
    }
    if (!loaded->warnings.empty())
    {
        ADD_FAILURE() << pin.name << ": the load gave warnings";
    }
    return std::move(loaded->document);
}

/// Whether @p actual holds @p expected's entries in its key order, each of the same type and value
/// (Config::sameEntries()).
[[nodiscard]] testing::AssertionResult holdsThePinnedEntries(
    const Config& actual, const std::vector<ExtensionTabEntryPin>& expected)
{
    const Result<Config> config = extensionTabConfig(expected);
    if (!config.has_value())
    {
        return testing::AssertionFailure() << config.error().toString();
    }
    if (actual.keySet() != config->keySet() || !actual.sameEntries(*config))
    {
        return testing::AssertionFailure() << "another configuration";
    }
    return testing::AssertionSuccess();
}

/// Whether @p simulation holds the extensions of @p pin: their ids, names and configurations.
[[nodiscard]] testing::AssertionResult holdsThePinnedExtensions(
    const Simulation& simulation, const std::vector<ExtensionTabExtensionPin>& pin)
{
    const auto& extensions = simulation.getSimulationExtensions();
    if (extensions.size() != pin.size())
    {
        return testing::AssertionFailure()
               << simulation.getName() << ": " << extensions.size() << " extensions";
    }
    for (std::size_t i = 0; i < pin.size(); ++i)
    {
        const SimulationExtension& extension = *extensions.at(i);
        if (extension.getId() != pin.at(i).id || extension.getName() != pin.at(i).name)
        {
            return testing::AssertionFailure() << simulation.getName() << ": the extension "
                                               << extension.getId() << " " << extension.getName();
        }
        if (const testing::AssertionResult same =
                holdsThePinnedEntries(extension.getConfig(), pin.at(i).config);
            !same)
        {
            return testing::AssertionFailure()
                   << simulation.getName() << ", " << extension.getName() << ": " << same.message();
        }
    }
    return testing::AssertionSuccess();
}

/// Whether QtRocket's load of @p pin has OpenRocket's simulations, statuses and extensions.
[[nodiscard]] testing::AssertionResult loadsAsOpenRocketLoadedIt(const ExtensionTabDesignPin& pin)
{
    const std::unique_ptr<OpenRocketDocument> document = loadExampleOfPin(pin);
    if (document == nullptr)
    {
        return testing::AssertionFailure() << pin.name << " does not load";
    }
    if (document->getSimulationCount() != pin.simulations.size())
    {
        return testing::AssertionFailure()
               << pin.name << ": " << document->getSimulationCount() << " simulations";
    }
    testing::AssertionResult result = testing::AssertionSuccess();
    for (const ExtensionTabSimulationPin& simulationPin : pin.simulations)
    {
        Simulation& simulation = *document->getSimulation(simulationPin.index);
        if (simulation.getName() != simulationPin.name ||
            name(simulation.getStatus()) != simulationPin.status)
        {
            return testing::AssertionFailure()
                   << pin.name << ": the simulation " << simulation.getName() << " "
                   << name(simulation.getStatus());
        }
        result = holdsThePinnedExtensions(simulation, simulationPin.extensions);
        if (!result)
        {
            return result;
        }
    }
    return testing::AssertionSuccess();
}

/// The extension @p pin made by the program's providers (quiet) and given its configuration; null
/// after a test failure.
[[nodiscard]] std::unique_ptr<SimulationExtension> extensionOfPin(
    const ExtensionTabExtensionPin& pin)
{
    static const SimulationExtensionRegistry kRegistry =
        SimulationExtensionRegistry::bundled(SimulationExtensionOutput::quiet());
    std::unique_ptr<SimulationExtension> extension = kRegistry.create(pin.id);
    const Result<Config>                 config    = extensionTabConfig(pin.config);
    if (extension == nullptr || !config.has_value())
    {
        ADD_FAILURE() << "no extension " << pin.id << " of its pinned configuration";
        return nullptr;
    }
    extension->setConfig(*config);
    return extension;
}

/// Whether each extension of @p state, made by QtRocket with its configuration, has its name.
[[nodiscard]] testing::AssertionResult theNamesAreQtRocketsExtensions(
    const ExtensionTabSimulationPin& state)
{
    for (const ExtensionTabExtensionPin& pin : state.extensions)
    {
        const std::unique_ptr<SimulationExtension> extension = extensionOfPin(pin);
        if (extension == nullptr || extension->getName() != pin.name)
        {
            return testing::AssertionFailure()
                   << state.name << ": " << pin.id << " is named "
                   << (extension == nullptr ? std::string("nothing") : extension->getName());
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p document's simulations, given the extensions of @p step's state (made by QtRocket
/// with their configurations, each list told), have the step's statuses.
[[nodiscard]] testing::AssertionResult theStatusesAreTheSteps(const OpenRocketDocument&  document,
                                                              const ExtensionTabStepPin& step)
{
    for (const ExtensionTabSimulationPin& state : step.simulations)
    {
        Simulation& simulation = *document.getSimulation(state.index);
        auto&       extensions = simulation.getSimulationExtensions();
        extensions.clear();
        for (const ExtensionTabExtensionPin& pin : state.extensions)
        {
            std::unique_ptr<SimulationExtension> extension = extensionOfPin(pin);
            if (extension == nullptr)
            {
                return testing::AssertionFailure() << "no extension";
            }
            extensions.push_back(std::move(extension));
        }
        simulation.notifyExtensionsChanged();
        if (name(simulation.getStatus()) != state.status)
        {
            return testing::AssertionFailure()
                   << "the step " << step.step << ": " << simulation.getName() << " is "
                   << name(simulation.getStatus()) << ", not " << state.status;
        }
    }
    return testing::AssertionSuccess();
}

/// The JSON pointers of the table's values that hold OpenRocket's value beside QtRocket's, as
/// "toolFixes" names them: the statuses (javaStatus) and the slider positions (javaPosition), in
/// the table's order (the designs, then the edits' steps).
struct JavaValuePointers
{
    std::vector<std::string> statuses;
    std::vector<std::string> positions;
};

/// The pointers of the sliders of @p walk, under @p prefix, that hold OpenRocket's position.
void addJavaPositions(std::vector<std::string>& pointers, std::string_view prefix,
                      const std::vector<ExtensionTabWidgetPin>& walk)
{
    for (std::size_t w = 0; w < walk.size(); ++w)
    {
        if (walk[w].javaPosition.has_value())
        {
            pointers.push_back(std::format("{}/walk/{}/position", prefix, w));
        }
    }
}

/// The pointers of @p simulations' statuses, under @p prefix ("/designs/0"), that hold
/// OpenRocket's, and of their configurators' sliders that hold OpenRocket's position.
void addJavaValues(JavaValuePointers& pointers, std::string_view prefix,
                   const std::vector<ExtensionTabSimulationPin>& simulations)
{
    for (std::size_t j = 0; j < simulations.size(); ++j)
    {
        const std::string simulation = std::format("{}/simulations/{}", prefix, j);
        if (simulations[j].javaStatus.has_value())
        {
            pointers.statuses.push_back(simulation + "/status");
        }
        for (std::size_t c = 0; c < simulations[j].configurators.size(); ++c)
        {
            addJavaPositions(pointers.positions, std::format("{}/configurators/{}", simulation, c),
                             simulations[j].configurators[c].walk);
        }
    }
}

/// The pointers of @p table's values that hold OpenRocket's (JavaValuePointers).
[[nodiscard]] JavaValuePointers javaValuePointers(const SimulationExtensionsDialogPins& table)
{
    JavaValuePointers pointers;
    for (std::size_t i = 0; i < table.designs.size(); ++i)
    {
        addJavaValues(pointers, std::format("/designs/{}", i), table.designs[i].simulations);
    }
    for (std::size_t k = 0; k < table.steps.size(); ++k)
    {
        const std::string step = std::format("/edits/steps/{}", k);
        addJavaValues(pointers, step, table.steps[k].simulations);
        addJavaPositions(pointers.positions, step, table.steps[k].walk);
    }
    return pointers;
}

TEST(SimulationExtensionsDialogPinsGolden, TheTableHoldsTheTwoExamplesAndTheFourSteps)
{
    ASSERT_EQ(pins().designs.size(), 2U);
    EXPECT_EQ(pins().designs.at(0).name, "Simulation extensions");
    EXPECT_EQ(pins().designs.at(1).name, "Simulation scripting");
    EXPECT_EQ(pins().editedDesign, "Simulation extensions");
    ASSERT_EQ(pins().steps.size(), 4U);
    EXPECT_EQ(pins().steps.at(0).action, ExtensionTabAction::CONFIGURE);
    EXPECT_EQ(pins().steps.at(1).action, ExtensionTabAction::CONFIGURE);
    EXPECT_EQ(pins().steps.at(2).action, ExtensionTabAction::COPY);
    EXPECT_EQ(pins().steps.at(3).action, ExtensionTabAction::REMOVE);
}

TEST(SimulationExtensionsDialogPinsGolden, TheExamplesLoadWithOpenRocketsExtensions)
{
    for (const ExtensionTabDesignPin& design : pins().designs)
    {
        EXPECT_TRUE(loadsAsOpenRocketLoadedIt(design));
    }
}

TEST(SimulationExtensionsDialogPinsGolden, TheEditsConfigurationsGiveQtRocketsExtensionsTheirNames)
{
    // The Air-start's name holds its configuration: "Air-start (250 m, 50 m/s)".
    for (const ExtensionTabStepPin& step : pins().steps)
    {
        for (const ExtensionTabSimulationPin& state : step.simulations)
        {
            EXPECT_TRUE(theNamesAreQtRocketsExtensions(state)) << "the step " << step.step;
        }
    }
}

// OpenRocket bug 136: in OpenRocket the statuses stay LOADED (the table's javaStatus); QtRocket's
// record of a run keeps its extensions, so the simulations whose extensions changed are OUTDATED.
TEST(SimulationExtensionsDialogPinsGolden, TheStatusesAfterTheEditsAreQtRocketsFixOfBug136)
{
    const ExtensionTabDesignPin* const pin = pins().design(pins().editedDesign);
    ASSERT_NE(pin, nullptr);
    const std::unique_ptr<OpenRocketDocument> document = loadExampleOfPin(*pin);
    ASSERT_NE(document, nullptr);
    for (const ExtensionTabStepPin& step : pins().steps)
    {
        EXPECT_TRUE(theStatusesAreTheSteps(*document, step));
    }
}

// The generator's fixes are listed by their bugs: every value that holds OpenRocket's beside
// QtRocket's is in "toolFixes", and every listed value holds OpenRocket's (OpenRocket bug 136: the
// statuses after the edits; bug 139: the Roll Control sliders' positions, with bug 140's range).
TEST(SimulationExtensionsDialogPinsGolden, TheToolFixesNameEveryValueThatHoldsOpenRockets)
{
    const JavaValuePointers pointers = javaValuePointers(pins());
    EXPECT_FALSE(pointers.statuses.empty());
    EXPECT_FALSE(pointers.positions.empty());
    ASSERT_EQ(pins().toolFixes.size(), 2U);
    EXPECT_EQ(pins().toolFixes.at(0).bug, 136);
    EXPECT_EQ(pins().toolFixes.at(0).entries, pointers.statuses);
    EXPECT_EQ(pins().toolFixes.at(1).bug, 139);
    EXPECT_EQ(pins().toolFixes.at(1).entries, pointers.positions);
}

// The reader refuses a table of another family (or schema version).
TEST(SimulationExtensionsDialogPinsGolden, RefuseAnotherSchema)
{
    nlohmann::json document   = nlohmann::json::object();
    document["schema"]        = "custom-expressions";
    document["schemaVersion"] = 1;
    document["generator"]     = "";
    document["openrocket"]    = {{"commit", ""}};
    document["designs"]       = nlohmann::json::array();
    document["edits"]         = {{"design", ""}, {"steps", nlohmann::json::array()}};
    document["toolFixes"]     = nlohmann::json::array();
    const Result<SimulationExtensionsDialogPins> parsed =
        parseSimulationExtensionsDialogPins(document);
    ASSERT_FALSE(parsed.has_value());
    EXPECT_EQ(parsed.error().code, ErrorCode::PARSE);
    document["schema"]        = "simulation-extensions";
    document["schemaVersion"] = 2;
    const Result<SimulationExtensionsDialogPins> newer =
        parseSimulationExtensionsDialogPins(document);
    ASSERT_FALSE(newer.has_value());
    EXPECT_EQ(newer.error().code, ErrorCode::PARSE);
}

}  // namespace
}  // namespace QtRocket::Test
