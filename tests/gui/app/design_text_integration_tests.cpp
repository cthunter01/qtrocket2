// A design of a stranger in the running application: every text it can hold is one that Qt would
// load a picture for if it took it for rich text (DesignTextChecks.h's pictureName(): an <img>
// with an SVG in a data: URL; it could as well name a file of this computer or of a server). The
// design is opened through File > Open, its windows and dialogs are opened as a user opens them,
// and nothing in them loads anything. The places one by one are the tests of their classes.

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QObject>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "DesignTextChecks.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/simulation/SimulationTableView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/IconButton.h"
#include "QtRocket/logging/Message.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "RecordingGuardHook.h"
#include "TestTempDir.h"
#include "exit/InteropApplication.h"
#include "exit/ScenarioInput.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/SimulationTableTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

namespace Input = Gui::Test::ScenarioInput;

using DesignTextIntegrationTest = Gui::Test::GuiTest;

/// The body tube of @p rocket whose overrides its children's dialogs and tool tips name.
[[nodiscard]] BodyTube& bodyTubeOf(Rocket& rocket)
{
    BodyTube* tube = nullptr;
    rocket.forEach([&tube](RocketComponent& component) {
        if (tube == nullptr)
        {
            tube = dynamic_cast<BodyTube*>(&component);
        }
    });
    QTROCKET_ASSERT(tube != nullptr);
    return *tube;
}

/// Adds a simulation to @p document, the first, whose flight one of its body tubes aborted, with a
/// warning of the text pictureName(), as a run of the design adds it.
void addAnAbortedSimulation(OpenRocketDocument& document)
{
    const std::string                 name = Gui::Test::pictureName();
    const std::shared_ptr<FlightData> data =
        QtRocket::Test::flightAbortedBy(MessageSource::of(bodyTubeOf(document.getRocket())));
    data->getWarningSet().add(Warning::fromString(name));
    const auto aborted = std::make_shared<Simulation>(
        &document, document.getRocket(), Simulation::Status::UPTODATE, name, SimulationOptions(),
        std::vector<std::shared_ptr<SimulationExtension>>{}, data);
    aborted->setFlightConfigurationId(document.getSimulation(0)->getFlightConfigurationId());
    document.addSimulation(aborted, 0);
}

/// Gives every text of @p document that a file can hold pictureName(): the names and comments of
/// the components, the design's designer and revision, the names of the configurations, the
/// simulations and a material, a custom expression's name and unit and a flight's warning; a body
/// tube overrides the masses, CGs and CDs of its children.
void nameEverything(OpenRocketDocument& document)
{
    const std::string name   = Gui::Test::pictureName();
    Rocket&           rocket = document.getRocket();
    rocket.forEach([&name](RocketComponent& component) {
        component.setName(name);
        component.setComment(name);
    });
    rocket.setDesigner(name);
    rocket.setRevision(name);
    for (const FlightConfigurationId& id : rocket.getIds())
    {
        rocket.getFlightConfiguration(id).setName(name);
    }
    BodyTube& tube = bodyTubeOf(rocket);
    tube.setMaterial(Material::newMaterial(Material::Type::BULK, name, 680.0, true, true));
    tube.setMassOverridden(true);
    tube.setSubcomponentsOverriddenMass(true);
    tube.setCGOverridden(true);
    tube.setSubcomponentsOverriddenCG(true);
    tube.setCDOverridden(true);
    tube.setSubcomponentsOverriddenCD(true);
    document.addCustomExpression(CustomExpression(name, "DTIT", name, "2 * h"));
    for (std::size_t index = 0; index < document.getSimulationCount(); ++index)
    {
        document.getSimulation(index)->setName(name);
    }
    addAnAbortedSimulation(document);
}

/// "A simple model rocket" of the examples after nameEverything(), saved in @p directory; an empty
/// path, with a test failure, when it cannot be.
[[nodiscard]] std::filesystem::path savedDesign(const QtRocket::Test::TempDir& directory)
{
    const std::unique_ptr<OpenRocketDocument> document =
        Gui::Test::loadSimulationExample("A simple model rocket.ork");
    if (document == nullptr)
    {
        return {};
    }
    nameEverything(*document);
    std::filesystem::path file = directory.resolve("stranger.ork");
    StorageOptions        options;
    options.setSaveSimulationData(true);
    GeneralRocketSaver saver(Gui::Test::simulationExamplePreferences());
    if (const Result<void> saved = saver.save(file, *document, options); !saved.has_value())
    {
        ADD_FAILURE() << saved.error().toString();
        return {};
    }
    return file;
}

/// What the application's windows and dialogs would load, a line each.
[[nodiscard]] std::string whatTheWindowsLoad()
{
    std::string found;
    for (const QWidget* const window : QApplication::topLevelWidgets())
    {
        // A dialog over another window is a child of it.
        if (window->parentWidget() == nullptr)
        {
            for (const QString& text : Gui::Test::textsThatLoad(*window))
            {
                found += QtStrings::toUtf8(text) + '\n';
            }
        }
    }
    return found;
}

/// Notes what the windows would load while a modal dialog is open, and its class, then closes it.
struct LookAndClose
{
    std::string* found;
    std::string* dialogs;

    void operator()(QWidget& widget) const
    {
        *found += whatTheWindowsLoad();
        *dialogs += Input::shortClassName(widget) + '\n';
        auto* const dialog = qobject_cast<QDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->reject();
    }
};

/// Opens the configuration dialog of every component of @p window's design as a user does
/// (selected in the tree, Edit); what the windows would load while each is open.
[[nodiscard]] std::string whatTheConfigurationDialogsLoad(const MainWindow& window)
{
    std::string                         found;
    std::vector<const RocketComponent*> components;
    window.document().getRocket().forEach(
        [&components](RocketComponent& component) { components.push_back(&component); });
    const DesignPanel* const panel = window.componentDesignPanel();
    QTROCKET_ASSERT(panel != nullptr);
    for (const RocketComponent* const component : components)
    {
        panel->selection().setSelectedComponent(*component);
        window.menus().editAction()->trigger();
        Input::settleAndDelete();
        EXPECT_NE(ComponentConfigDialog::dialog(), nullptr);
        found += whatTheWindowsLoad();
    }
    ComponentConfigDialog::disposeDialog();
    Input::settleAndDelete();
    return found;
}

/// Reports an internal error whose message is @p message and shows the program's dialog for it,
/// which @p look looks at (the application of these tests answers from a script).
void showAnErrorOf(const std::string& message, const LookAndClose& look)
{
    const Gui::Test::RecordingGuardHook hook;
    Guard::reportErrorCondition(QtStrings::fromUtf8(message));
    ASSERT_EQ(hook.failures().size(), 1U);
    const Gui::Test::NextModalDialog dialog(look);
    WidgetUserPrompts                prompts;
    EXPECT_EQ(prompts.showInternalError(nullptr, hook.failures().front()),
              UserPrompts::InternalErrorAnswer::CONTINUE);
}

TEST_F(DesignTextIntegrationTest, NoWindowOfADesignLoadsAPictureItsTextsName)
{
    ComponentConfigDialog::forgetPreviousDialogs();
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = savedDesign(directory);
    ASSERT_FALSE(file.empty());
    Gui::Test::InteropApplication application(directory.path());
    std::string                   problem;
    const MainWindow* const       window = application.openThroughTheMenu(file, problem);
    ASSERT_NE(window, nullptr) << problem;
    // The texts came through the file as they are.
    const std::string   name     = Gui::Test::pictureName();
    OpenRocketDocument& document = window->document();
    EXPECT_EQ(document.getRocket().getChild(0).getName(), name);
    ASSERT_EQ(document.getCustomExpressions().size(), 1U);
    EXPECT_EQ(document.getCustomExpressions().front().getName(), name);
    ASSERT_NE(document.getSimulation(0)->getSimulatedWarnings(), nullptr);
    EXPECT_EQ(document.getSimulation(0)->getSimulatedWarnings()->begin()->toString(), name);
    // A file does not hold what aborted a flight; a run since does.
    addAnAbortedSimulation(document);
    ASSERT_EQ(document.getSimulation(0)->getStatus(), Simulation::Status::ABORTED);
    EXPECT_NE(document.getSimulation(0)->getStatusDescription().find(name), std::string::npos);

    Input::settleAndDelete();
    EXPECT_EQ(whatTheWindowsLoad(), "");
    EXPECT_EQ(whatTheConfigurationDialogsLoad(*window), "");

    // The settings of the aborted simulation and of all together, the Monte Carlo setup, the print
    // dialog, and the preferences (their Materials page lists the design's materials).
    std::string                  found;
    std::string                  dialogs;
    const SimulationPanel* const simulations = window->componentSimulationPanel();
    ASSERT_NE(simulations, nullptr);
    for (const bool all : {false, true})
    {
        if (all)
        {
            simulations->table().selectAll();
        }
        else
        {
            simulations->table().selectRow(0);
        }
        const Gui::Test::NextModalDialog look(LookAndClose{.found = &found, .dialogs = &dialogs});
        simulations->editButton()->click();
        Input::settleAndDelete();
    }
    {
        simulations->table().selectRow(1);
        const Gui::Test::NextModalDialog look(LookAndClose{.found = &found, .dialogs = &dialogs});
        simulations->landingDispersionButton()->click();
        Input::settleAndDelete();
    }
    const MainMenus& menus = window->menus();
    for (QAction* const action : {menus.printAction(), menus.preferencesAction()})
    {
        const Gui::Test::NextModalDialog look(LookAndClose{.found = &found, .dialogs = &dialogs});
        EXPECT_EQ(Input::triggerAction(action, "Print design info or Preferences"), "");
        Input::settleAndDelete();
    }
    EXPECT_EQ(dialogs,
              "SimulationConfigDialog\nSimulationConfigDialog\nLandingDispersionDialog\n"
              "PrintDialog\nPreferencesDialog\n");
    EXPECT_EQ(found, "");

    // An error message may hold a design's text: the internal error dialog and the bug report.
    dialogs.clear();
    showAnErrorOf(name, LookAndClose{.found = &found, .dialogs = &dialogs});
    {
        const Gui::Test::NextModalDialog look(LookAndClose{.found = &found, .dialogs = &dialogs});
        EXPECT_EQ(Input::triggerAction(menus.bugReportAction(), "Bug report"), "");
        Input::settleAndDelete();
    }
    EXPECT_EQ(dialogs, "InternalErrorDialog\nBugReportDialog\n");
    EXPECT_EQ(found, "");

    // The dialogs that stay open beside the window.
    EXPECT_EQ(Input::triggerAction(menus.componentAnalysisAction(), "Component analysis"), "");
    EXPECT_EQ(Input::triggerAction(menus.customExpressionsAction(), "Custom expressions"), "");
    EXPECT_EQ(Input::triggerAction(menus.optimizationAction(), "Rocket optimization"), "");
    Input::settleAndDelete();
    EXPECT_NE(window->findChild<ComponentAnalysisDialog*>(), nullptr);
    EXPECT_NE(window->findChild<CustomExpressionDialog*>(), nullptr);
    EXPECT_NE(window->findChild<GeneralOptimizationDialog*>(), nullptr);
    EXPECT_EQ(whatTheWindowsLoad(), "");
}

}  // namespace

}  // namespace QtRocket::Gui
