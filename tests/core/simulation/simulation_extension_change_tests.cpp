// A change of a simulation's extensions in a document: OpenRocket bugs 136 and 137, fixed, on
// the example "Simulation extensions" as the M7 scouting's probes ran them with OpenRocket (the
// extensions scout's java-gui-transcript.txt, its section "== status", and java-undo-probe.txt,
// from java/probe/ExtensionsProbe.java and java/probe2/UndoProbe.java). No JUnit test exists
// for either. Each test names what Java printed where QtRocket differs on purpose.

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"
#include "goldens/GoldenExamples.h"
#include "simulation/SimulationOptionsSupport.h"

namespace
{

using QtRocket::AirStart;
using QtRocket::DocumentChangeEvent;
using QtRocket::LoadedDocument;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::Signal;
using QtRocket::Simulation;
using QtRocket::SimulationExtension;
using QtRocket::Test::ChangeCounter;
using Status = Simulation::Status;

/// "Simulation extensions" as loaded (no document, with a test failure, when it does not load).
[[nodiscard]] std::unique_ptr<OpenRocketDocument> simulationExtensionsExample()
{
    const QtRocket::Test::GoldenExample* example =
        QtRocket::Test::findGoldenExample("Simulation extensions.ork");
    if (example == nullptr)
    {
        ADD_FAILURE() << "the example \"Simulation extensions\" is not there";
        return nullptr;
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadGoldenExample(*example);
    if (!loaded.has_value() || loaded->document->getSimulationCount() != 3)
    {
        ADD_FAILURE() << "the example \"Simulation extensions\" did not load";
        return nullptr;
    }
    return std::move(loaded->document);
}

/// The Air-start extension at @p index of @p simulation's list; null, with a test failure, when
/// it is not one.
[[nodiscard]] AirStart* airStartAt(const Simulation& simulation, std::size_t index)
{
    const std::vector<std::shared_ptr<SimulationExtension>>& extensions =
        simulation.getSimulationExtensions();
    auto* const airStart =
        index < extensions.size() ? dynamic_cast<AirStart*>(extensions[index].get()) : nullptr;
    if (airStart == nullptr)
    {
        ADD_FAILURE() << "no Air-start extension at " << index;
    }
    return airStart;
}

/// Counts the change events of a document.
class DocumentEventCounter
{
public:
    explicit DocumentEventCounter(OpenRocketDocument& document)
      : m_connection(document.documentChanged().connect(
            [this](const DocumentChangeEvent& /*event*/) { ++m_count; }))
    {
    }

    [[nodiscard]] int count() const noexcept { return m_count; }

private:
    int                                                  m_count{0};
    Signal<const DocumentChangeEvent&>::ScopedConnection m_connection;
};

TEST(SimulationExtensionChanges, AreChangesOfTheSimulationAndOfTheDocument)
{
    // OpenRocket bug 136. Java, on "Simulation extensions" #1 ("No controlling"): "START
    // status=Loaded From File", "ADD status=Loaded From File ... simEvents=0 docEvents=0",
    // "CONFIGURE status=Loaded From File ... simEvents=0 docEvents=0", "DELETE status=Loaded From
    // File ... simEvents=0 docEvents=0". Here the settings dialog tells the simulation of each
    // change (notifyExtensionsChanged()).
    const std::unique_ptr<OpenRocketDocument> document = simulationExtensionsExample();
    ASSERT_NE(document, nullptr);
    const std::shared_ptr<Simulation> simulation = document->getSimulation(0);
    ASSERT_TRUE(simulation->getSimulationExtensions().empty());
    EXPECT_EQ(simulation->getStatus(), Status::LOADED);
    document->setSaved(true);
    const ChangeCounter        simulationEvents(simulation->changed());
    const DocumentEventCounter documentEvents(*document);

    // The menu item's action: an extension added, then configured, then deleted.
    document->addUndoPosition("Edit " + simulation->getName());
    const std::shared_ptr<AirStart> airStart = std::make_shared<AirStart>();
    simulation->getSimulationExtensions().push_back(airStart);
    simulation->notifyExtensionsChanged();
    EXPECT_EQ(simulation->getStatus(), Status::OUTDATED);
    EXPECT_EQ(simulationEvents.count(), 1);
    EXPECT_GE(documentEvents.count(), 1);
    EXPECT_FALSE(document->isSaved());
    EXPECT_TRUE(document->isUndoAvailable());

    airStart->setLaunchAltitude(300);
    simulation->notifyExtensionsChanged();
    EXPECT_EQ(simulationEvents.count(), 2);
    EXPECT_EQ(simulation->getStatus(), Status::OUTDATED);

    // The undo history took the changes: an undo brings the simulation back as it was loaded,
    // a redo the extension as it was configured.
    document->undo();
    EXPECT_TRUE(simulation->getSimulationExtensions().empty());
    EXPECT_EQ(simulation->getStatus(), Status::LOADED);
    document->redo();
    const AirStart* const redone = airStartAt(*simulation, 0);
    ASSERT_NE(redone, nullptr);
    EXPECT_EQ(redone->getLaunchAltitude(), 300.0);
    EXPECT_EQ(simulation->getStatus(), Status::OUTDATED);

    const int eventsBefore = simulationEvents.count();
    simulation->getSimulationExtensions().clear();
    simulation->notifyExtensionsChanged();
    EXPECT_EQ(simulationEvents.count(), eventsBefore + 1);
    // Back to the extensions the data were loaded with, the status stays as it was found, as
    // after an option changed and changed back.
    EXPECT_EQ(simulation->getStatus(), Status::OUTDATED);
}

TEST(SimulationExtensionChanges, ConfiguringAfterAnUndoLeavesTheUndoHistoryAlone)
{
    // OpenRocket bug 137. Java's UndoProbe on "Simulation extensions" #3 ("Roll control +
    // air-start", its Air-start at 100 m): "START saved=true undo=false alt=100.0", "RENAMED
    // saved=false undo=true", "UNDONE name=Roll control + air-start same object as before=false
    // shared with the history state=true position=0", "CONFIGURED alt=777.0 history's alt=777.0
    // saved=false", "REDO+UNDO alt=777.0". The configuration is made without an event, as the
    // probe made it.
    const std::unique_ptr<OpenRocketDocument> document = simulationExtensionsExample();
    ASSERT_NE(document, nullptr);
    document->setSaved(true);
    const std::shared_ptr<Simulation> simulation = document->getSimulation(2);
    const AirStart* const             before     = airStartAt(*simulation, 1);
    ASSERT_NE(before, nullptr);
    EXPECT_EQ(before->getLaunchAltitude(), 100.0);
    const std::string name = simulation->getName();

    document->addUndoPosition("Rename");
    simulation->setName("renamed");
    EXPECT_FALSE(document->isSaved());
    EXPECT_TRUE(document->isUndoAvailable());
    document->undo();
    EXPECT_EQ(simulation->getName(), name);
    AirStart* const after = airStartAt(*simulation, 1);
    ASSERT_NE(after, nullptr);
    EXPECT_NE(after, before);

    after->setLaunchAltitude(777);
    // Java's history state holds the same object, so the document is in that state again and
    // has nothing to undo; here the history keeps 100 m.
    EXPECT_TRUE(document->isUndoAvailable());
    document->redo();
    document->undo();
    const AirStart* const again = airStartAt(*simulation, 1);
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(again->getLaunchAltitude(), 100.0) << "Java: 777";
}

}  // namespace
