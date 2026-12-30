#include "ScriptedUserPrompts.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

#include <QColor>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/rocket/preset/ComponentPreset.h"
#include "QtRocket/rocket/preset/ComponentPresetDatabase.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "document/TestAttachments.h"
#include "document/TestDocuments.h"
#include "rocket/preset/ExamplePresets.h"

// The test double itself: it answers in order, records every question, and fails a test that
// asks what the script does not answer or leaves an answer unused.

namespace QtRocket::Gui::Test
{

namespace
{

using ScriptedUserPromptsTest = GuiTest;
using Kind                    = ScriptedUserPrompts::Kind;

std::filesystem::path savedFile(const UserPrompts::SaveFileAnswer& answer)
{
    return answer.file;
}

std::vector<std::filesystem::path> openedFiles(const UserPrompts::OpenFileAnswer& answer)
{
    return answer.files;
}

TEST_F(ScriptedUserPromptsTest, AnswersFromTheScriptInOrder)
{
    ScriptedUserPrompts prompts;
    prompts.answerSaveChanges(UserPrompts::SaveChangesAnswer::DISCARD);
    prompts.answerOverwrite(true);
    prompts.answerInsertPosition(
        {.position = UserPrompts::InsertPosition::ADD_TO_END, .doNotAskAgain = true});
    prompts.answerStorageOptions(false);
    prompts.answerYesNo(true);

    EXPECT_EQ(prompts.askSaveChanges(nullptr, QStringLiteral("Rocket")),
              UserPrompts::SaveChangesAnswer::DISCARD);
    EXPECT_TRUE(prompts.askOverwrite(nullptr, QStringLiteral("rocket.ork")));
    const UserPrompts::InsertPositionAnswer position =
        prompts.askInsertPosition(nullptr, UserPrompts::InsertPositionQuestion::STAGE);
    EXPECT_EQ(position.position, UserPrompts::InsertPosition::ADD_TO_END);
    EXPECT_TRUE(position.doNotAskAgain);
    EXPECT_EQ(prompts.askStorageOptions(nullptr, true), std::optional<bool>(false));
    const UserPrompts::Question question{.severity = UserPrompts::Severity::WARNING,
                                         .title    = QStringLiteral("Reset"),
                                         .text     = QStringLiteral("Reset all preferences?")};
    EXPECT_TRUE(prompts.askYesNo(nullptr, question));
    EXPECT_EQ(prompts.unusedAnswers(), 0U);

    ASSERT_EQ(prompts.prompts().size(), 5U);
    EXPECT_EQ(prompts.prompts().at(0).kind, Kind::SAVE_CHANGES);
    EXPECT_EQ(prompts.prompts().at(0).texts, QStringList{QStringLiteral("Rocket")});
    EXPECT_EQ(prompts.prompts().at(2).texts, QStringList{QStringLiteral("STAGE")});
    EXPECT_EQ(prompts.prompts().at(4).title, QStringLiteral("Reset"));
}

TEST_F(ScriptedUserPromptsTest, AnswersTheFileQuestionsAndKeepsTheirRequests)
{
    ScriptedUserPrompts         prompts;
    const std::filesystem::path file = std::filesystem::path("designs") / "rocket.ork";
    prompts.answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = file, .directory = file.parent_path(), .saveSimulationData = true});
    prompts.answerOpenFiles(std::nullopt);
    prompts.answerDecalFile(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});

    UserPrompts::SaveFileRequest save;
    save.title              = QStringLiteral("Save design as");
    save.fileName           = QStringLiteral("Rocket.ork");
    save.saveSimulationData = true;
    EXPECT_EQ(prompts.askSaveFile(nullptr, save).transform(&savedFile),
              std::optional<std::filesystem::path>(file));
    EXPECT_EQ(prompts.askOpenFiles(nullptr, {}), std::nullopt);
    EXPECT_EQ(prompts.askDecalFile(nullptr, QStringLiteral("No decal source file"), "designs")
                  .transform(&openedFiles),
              std::optional<std::vector<std::filesystem::path>>({file}));

    ASSERT_EQ(prompts.saveFileRequests().size(), 1U);
    EXPECT_EQ(prompts.saveFileRequests().front().fileName, QStringLiteral("Rocket.ork"));
    EXPECT_EQ(prompts.openFileRequests().size(), 1U);
}

TEST_F(ScriptedUserPromptsTest, ASavesCsvOptionsItsQuestionCannotGiveFailTheTest)
{
    // Milestone 7: CSV options to a save that asks none, or ticks of another number than the
    // comment options its panel shows (the optimizer's Save path), fail the test and answer no
    // file.
    ScriptedUserPrompts          prompts;
    UserPrompts::SaveFileRequest save;
    save.title = QStringLiteral("Save path");
    UserPrompts::SaveFileAnswer answer{
        .file = "path.csv", .directory = {}, .saveSimulationData = std::nullopt};
    answer.csvOptions = CsvOptionValues{};
    prompts.answerSaveFile(answer);
    EXPECT_NONFATAL_FAILURE(EXPECT_EQ(prompts.askSaveFile(nullptr, save), std::nullopt),
                            "CSV options, which the save does not ask");

    save.csvOptions        = CsvOptionValues{};
    save.csvBaseClassName  = "GeneralOptimizationDialog";
    save.csvCommentOptions = {{.text = QStringLiteral("Include header line"), .toolTip = {}}};
    prompts.answerSaveFile(answer);
    EXPECT_NONFATAL_FAILURE(EXPECT_EQ(prompts.askSaveFile(nullptr, save), std::nullopt),
                            "0 comment options, where the CSV options show 1");

    // One tick for the one comment option is an answer.
    answer.csvOptions->commentOptions = {false};
    prompts.answerSaveFile(answer);
    EXPECT_EQ(prompts.askSaveFile(nullptr, save).transform(&savedFile),
              std::optional<std::filesystem::path>("path.csv"));
}

TEST_F(ScriptedUserPromptsTest, EditsTheDesignInformationAsScripted)
{
    ScriptedUserPrompts prompts;
    prompts.answerDesignInformation(
        [](OpenRocketDocument& document) { document.getRocket().setDesigner("Sampo"); });
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const TestGuiServices services;
    prompts.editDesignInformation(nullptr, services.services(), *document);
    EXPECT_EQ(document->getRocket().getDesigner(), "Sampo");
}

TEST_F(ScriptedUserPromptsTest, RecordsMessagesWithoutAScript)
{
    ScriptedUserPrompts prompts;
    prompts.showMessage(nullptr, {.severity = UserPrompts::Severity::ERROR,
                                  .title    = QStringLiteral("Saving failed"),
                                  .lines = {QStringLiteral("An I/O error occurred while saving:"),
                                            QStringLiteral("disk full")}});
    prompts.showWarnings(nullptr,
                         {.title    = QStringLiteral("Warnings while opening file"),
                          .lines    = {QStringLiteral("The following problems were encountered")},
                          .warnings = {QStringLiteral("Unknown element")}});
    ASSERT_EQ(prompts.prompts().size(), 2U);
    EXPECT_EQ(prompts.prompts().at(0).kind, Kind::MESSAGE);
    EXPECT_EQ(
        prompts.prompts().at(0).texts,
        (QStringList{QStringLiteral("ERROR"), QStringLiteral("An I/O error occurred while saving:"),
                     QStringLiteral("disk full")}));
    EXPECT_EQ(prompts.prompts().at(1).kind, Kind::WARNINGS);
    EXPECT_EQ(prompts.prompts().at(1).texts.size(), 2);
}

TEST_F(ScriptedUserPromptsTest, RecordsErrorsAndWarnings)
{
    ScriptedUserPrompts prompts;
    prompts.showErrorsAndWarnings(nullptr,
                                  {.title    = QStringLiteral("Errors/Warnings while saving file"),
                                   .lines    = {QStringLiteral("line")},
                                   .errors   = {QStringLiteral("error")},
                                   .warnings = {QStringLiteral("warning")}});
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::ERRORS_AND_WARNINGS);
    EXPECT_EQ(prompts.prompts().front().title, QStringLiteral("Errors/Warnings while saving file"));
    EXPECT_EQ(
        prompts.prompts().front().texts,
        (QStringList{QStringLiteral("line"), QStringLiteral("error"), QStringLiteral("warning")}));
    EXPECT_EQ(ScriptedUserPrompts::kindName(Kind::ERRORS_AND_WARNINGS), "ERRORS_AND_WARNINGS");
}

TEST_F(ScriptedUserPromptsTest, AnswersTheInternalErrorAndRecordsTheFailure)
{
    ScriptedUserPrompts prompts;
    prompts.answerInternalError(UserPrompts::InternalErrorAnswer::QUIT);
    Guard::Failure failure;
    failure.kind    = Guard::Failure::Kind::BUG;
    failure.message = QStringLiteral("BUG: broken (Rocket.cpp:12)");
    failure.context = QStringLiteral("Delete");
    EXPECT_EQ(prompts.showInternalError(nullptr, failure), UserPrompts::InternalErrorAnswer::QUIT);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::INTERNAL_ERROR);
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("BUG"), QStringLiteral("BUG: broken (Rocket.cpp:12)"),
                           QStringLiteral("Delete")}));
}

TEST_F(ScriptedUserPromptsTest, AnUnscriptedInternalErrorFailsTheTestAndContinues)
{
    ScriptedUserPrompts              prompts;
    UserPrompts::InternalErrorAnswer answer = UserPrompts::InternalErrorAnswer::QUIT;
    EXPECT_NONFATAL_FAILURE(answer = prompts.showInternalError(nullptr, Guard::Failure{}),
                            "unexpected INTERNAL_ERROR question: the script has no answer left");
    EXPECT_EQ(answer, UserPrompts::InternalErrorAnswer::CONTINUE);
}

TEST_F(ScriptedUserPromptsTest, AnswersTheValueDialogsAndKeepsTheirRequests)
{
    ScriptedUserPrompts prompts;
    prompts.answerIgnition(
        UserPrompts::IgnitionChoice{.scope = UserPrompts::ConfigurationScope::THIS_CONFIGURATION,
                                    .event = IgnitionEvent::BURNOUT,
                                    .delay = 1.5});
    prompts.answerDeployment(std::nullopt);
    StageSeparationConfiguration separation;
    separation.setSeparationEvent(StageSeparationConfiguration::SeparationEvent::NEVER);
    prompts.answerSeparation(UserPrompts::SeparationChoice{
        .scope = UserPrompts::ConfigurationScope::ALL_CONFIGURATIONS, .separation = separation});

    const std::optional<UserPrompts::IgnitionChoice> ignition = prompts.askIgnition(
        nullptr, {.configurationName = QStringLiteral("[B4-4]"),
                  .initial = {.scope = UserPrompts::ConfigurationScope::ALL_CONFIGURATIONS,
                              .event = IgnitionEvent::AUTOMATIC,
                              .delay = 0.0}});
    EXPECT_TRUE(ignition.has_value());
    const UserPrompts::IgnitionChoice ignited = ignition.value_or(UserPrompts::IgnitionChoice{});
    EXPECT_EQ(ignited.scope, UserPrompts::ConfigurationScope::THIS_CONFIGURATION);
    EXPECT_EQ(ignited.event, IgnitionEvent::BURNOUT);
    EXPECT_EQ(ignited.delay, 1.5);
    DeploymentConfiguration deployment;
    deployment.setDeployEvent(DeploymentConfiguration::DeployEvent::ALTITUDE);
    EXPECT_FALSE(
        prompts
            .askDeployment(
                nullptr, {.configurationName = QStringLiteral("[C6-5]"),
                          .initial = {.scope = UserPrompts::ConfigurationScope::THIS_CONFIGURATION,
                                      .deployment = deployment},
                          .bottomStage = true})
            .has_value());
    const std::optional<UserPrompts::SeparationChoice> separated = prompts.askSeparation(
        nullptr, {.configurationName = QStringLiteral("[C6-0; B4-4]"), .initial = {}});
    EXPECT_TRUE(separated.has_value());
    EXPECT_EQ(separated.value_or(UserPrompts::SeparationChoice{}).separation.getSeparationEvent(),
              StageSeparationConfiguration::SeparationEvent::NEVER);
    EXPECT_EQ(prompts.unusedAnswers(), 0U);

    ASSERT_EQ(prompts.prompts().size(), 3U);
    EXPECT_EQ(prompts.prompts().at(0).kind, Kind::IGNITION);
    EXPECT_EQ(prompts.prompts().at(0).texts,
              (QStringList{QStringLiteral("[B4-4]"), QStringLiteral("ALL_CONFIGURATIONS"),
                           QStringLiteral("AUTOMATIC"), QStringLiteral("0")}));
    EXPECT_EQ(prompts.prompts().at(1).kind, Kind::DEPLOYMENT);
    EXPECT_EQ(prompts.prompts().at(1).texts,
              (QStringList{QStringLiteral("[C6-5]"), QStringLiteral("THIS_CONFIGURATION"),
                           QStringLiteral("ALTITUDE"), QStringLiteral("200"), QStringLiteral("0"),
                           QStringLiteral("true")}));
    EXPECT_EQ(prompts.prompts().at(2).kind, Kind::SEPARATION);
    EXPECT_EQ(
        prompts.prompts().at(2).texts,
        (QStringList{QStringLiteral("[C6-0; B4-4]"), QStringLiteral("ALL_CONFIGURATIONS"),
                     QStringLiteral("EJECTION"), QStringLiteral("200"), QStringLiteral("0")}));
    ASSERT_EQ(prompts.ignitionRequests().size(), 1U);
    EXPECT_EQ(prompts.ignitionRequests().front().configurationName, QStringLiteral("[B4-4]"));
    ASSERT_EQ(prompts.deploymentRequests().size(), 1U);
    EXPECT_TRUE(prompts.deploymentRequests().front().bottomStage);
    EXPECT_EQ(prompts.deploymentRequests().front().initial.deployment, deployment);
    EXPECT_EQ(prompts.separationRequests().size(), 1U);
    EXPECT_EQ(ScriptedUserPrompts::kindName(Kind::SEPARATION), "SEPARATION");
}

/// What a rename's "Save as default" was called with.
struct SaveAsDefaultCall
{
    QWidget* dialog;
    QString  name;
};

/// A rename's "Save as default" callback that records its calls.
struct RecordSaveAsDefault
{
    std::vector<SaveAsDefaultCall>* calls;

    void operator()(QWidget* dialog, const QString& name) const
    {
        calls->push_back({.dialog = dialog, .name = name});
    }
};

TEST_F(ScriptedUserPromptsTest, TheRenameClicksSaveAsDefaultBeforeItAnswers)
{
    ScriptedUserPrompts prompts;
    prompts.answerRenameConfiguration(
        {.action = UserPrompts::RenameAction::RENAME, .name = QStringLiteral("Flight {motors}")},
        {QStringLiteral("My {motors}"), QStringLiteral("[{motors}]")});
    prompts.answerRenameConfiguration(
        {.action = UserPrompts::RenameAction::RESET, .name = QString()});
    std::vector<SaveAsDefaultCall>                calls;
    QWidget                                       window;
    const UserPrompts::RenameConfigurationRequest request{
        .name          = QStringLiteral("[{motors}]"),
        .saveAsDefault = RecordSaveAsDefault{.calls = &calls}};

    const UserPrompts::RenameConfigurationAnswer renamed =
        prompts.askRenameConfiguration(&window, request);
    EXPECT_EQ(renamed.action, UserPrompts::RenameAction::RENAME);
    EXPECT_EQ(renamed.name, QStringLiteral("Flight {motors}"));
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(calls.at(0).dialog, &window);
    EXPECT_EQ(calls.at(0).name, QStringLiteral("My {motors}"));
    EXPECT_EQ(calls.at(1).name, QStringLiteral("[{motors}]"));
    EXPECT_EQ(prompts.askRenameConfiguration(nullptr, request).action,
              UserPrompts::RenameAction::RESET);
    EXPECT_EQ(calls.size(), 2U);
    ASSERT_EQ(prompts.prompts().size(), 2U);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::RENAME_CONFIGURATION);
    EXPECT_EQ(prompts.prompts().front().texts, QStringList{QStringLiteral("[{motors}]")});
}

TEST_F(ScriptedUserPromptsTest, ASaveAsDefaultClickWithoutTheCallbackFailsTheTest)
{
    ScriptedUserPrompts prompts;
    prompts.answerRenameConfiguration({.action = UserPrompts::RenameAction::CANCEL, .name = {}},
                                      {QStringLiteral("default")});
    UserPrompts::RenameConfigurationAnswer answer{.action = UserPrompts::RenameAction::RENAME,
                                                  .name   = QString()};
    EXPECT_NONFATAL_FAILURE(
        answer = prompts.askRenameConfiguration(
            nullptr, {.name = QStringLiteral("[{motors}]"), .saveAsDefault = {}}),
        "the script clicks Save as default, but the rename has no callback");
    EXPECT_EQ(answer.action, UserPrompts::RenameAction::CANCEL);
}

TEST_F(ScriptedUserPromptsTest, AnswersTheMotorChooserAndKeepsTheMountByNameAndId)
{
    const TestGuiServices                         services;
    ScriptedUserPrompts                           prompts;
    const std::shared_ptr<const ThrustCurveMotor> motor = QtRocket::Test::getTestMotor();
    prompts.answerMotor(
        UserPrompts::MotorChoice{.motor = motor, .delay = 5.0, .nozzleExitDiameter = 0.004});
    prompts.answerMotor(std::nullopt);
    InnerTube mount;
    mount.setName("Motor tube");
    const FlightConfigurationId configuration = FlightConfigurationId::fromString("1-2-3-4-5");

    const std::optional<UserPrompts::MotorChoice> chosen =
        prompts.chooseMotor(nullptr, services.services(), mount, configuration);
    EXPECT_TRUE(chosen.has_value());
    const UserPrompts::MotorChoice choice = chosen.value_or(UserPrompts::MotorChoice{});
    EXPECT_EQ(choice.motor, motor);
    EXPECT_EQ(choice.delay, 5.0);
    EXPECT_EQ(choice.nozzleExitDiameter, 0.004);
    EXPECT_FALSE(
        prompts.chooseMotor(nullptr, services.services(), mount, configuration).has_value());

    ASSERT_EQ(prompts.motorQuestions().size(), 2U);
    EXPECT_EQ(prompts.motorQuestions().front().mountName, QStringLiteral("Motor tube"));
    EXPECT_EQ(prompts.motorQuestions().front().mountId, mount.getId());
    EXPECT_EQ(prompts.motorQuestions().front().configurationId, configuration);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::MOTOR);
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("Motor tube"),
                           QStringLiteral("00000001-0002-0003-0004-000000000005")}));
}

TEST_F(ScriptedUserPromptsTest, AnswersThePartsLibraryAndKeepsItsRequests)
{
    const TestGuiServices         services;
    ScriptedUserPrompts           prompts;
    const ComponentPresetDatabase presets = QtRocket::Test::makeExamplePresetDatabase();
    const std::shared_ptr<const ComponentPreset>& preset = presets.listAll().front();
    prompts.answerPreset({.outcome = UserPrompts::PresetOutcome::CHOSEN, .preset = preset});
    prompts.answerPreset({.outcome = UserPrompts::PresetOutcome::NONE, .preset = nullptr});

    const UserPrompts::PresetRequest request{.componentKind   = ComponentKind::INNER_TUBE,
                                             .foreDiameter    = 0.0248,
                                             .aftDiameter     = std::nullopt,
                                             .flippedNoseCone = false};
    const UserPrompts::PresetAnswer  chosen =
        prompts.choosePreset(nullptr, services.services(), request);
    EXPECT_EQ(chosen.outcome, UserPrompts::PresetOutcome::CHOSEN);
    EXPECT_EQ(chosen.preset, preset);
    EXPECT_EQ(prompts.choosePreset(nullptr, services.services(), request).outcome,
              UserPrompts::PresetOutcome::NONE);
    // Without an answer left: a test failure and "closed without a choice".
    UserPrompts::PresetAnswer unanswered{.outcome = UserPrompts::PresetOutcome::CHOSEN,
                                         .preset  = preset};
    EXPECT_NONFATAL_FAILURE(
        unanswered = prompts.choosePreset(nullptr, services.services(), request),
        "unexpected PRESET question: the script has no answer left");
    EXPECT_EQ(unanswered.outcome, UserPrompts::PresetOutcome::CLOSED);
    EXPECT_EQ(unanswered.preset, nullptr);

    ASSERT_EQ(prompts.presetRequests().size(), 3U);
    EXPECT_EQ(prompts.presetRequests().front().componentKind, ComponentKind::INNER_TUBE);
    EXPECT_EQ(prompts.presetRequests().front().foreDiameter, std::optional<double>(0.0248));
    // The English component name and its preset type (BODY_TUBE for an inner tube).
    EXPECT_EQ(
        prompts.prompts().front().texts,
        (QStringList{QStringLiteral("Inner Tube"), QStringLiteral("BODY_TUBE"),
                     QStringLiteral("0.0248"), QStringLiteral("none"), QStringLiteral("false")}));
}

TEST_F(ScriptedUserPromptsTest, AnAnswerThatContradictsItselfFailsTheTest)
{
    ScriptedUserPrompts prompts;
    EXPECT_NONFATAL_FAILURE(
        prompts.answerPreset({.outcome = UserPrompts::PresetOutcome::CHOSEN, .preset = nullptr}),
        "a scripted CHOSEN parts library answer without a preset");
    EXPECT_NONFATAL_FAILURE(prompts.answerMotor(UserPrompts::MotorChoice{
                                .motor = nullptr, .delay = 0.0, .nozzleExitDiameter = 0.0}),
                            "a scripted motor choice without a motor");
    // Both were scripted all the same: used up here.
    const TestGuiServices services;
    const InnerTube       mount;
    static_cast<void>(prompts.choosePreset(nullptr, services.services(),
                                           {.componentKind   = ComponentKind::BODY_TUBE,
                                            .foreDiameter    = std::nullopt,
                                            .aftDiameter     = std::nullopt,
                                            .flippedNoseCone = false}));
    static_cast<void>(prompts.chooseMotor(nullptr, services.services(), mount,
                                          FlightConfigurationId::defaultValueId()));
    EXPECT_EQ(prompts.unusedAnswers(), 0U);
}

TEST_F(ScriptedUserPromptsTest, RecordsTheDatabaseProblems)
{
    ScriptedUserPrompts                             prompts;
    const std::vector<UserPrompts::DatabaseProblem> problems{
        {.database = UserPrompts::DatabaseKind::THRUST_CURVES,
         .file     = "motors/broken.eng",
         .message  = QStringLiteral("Illegal number")},
        {.database = UserPrompts::DatabaseKind::COMPONENT_PRESETS,
         .file     = "broken.orc",
         .message  = QStringLiteral("Unexpected end of file")}};
    prompts.showDatabaseProblems(nullptr, problems);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::DATABASE_PROBLEMS);
    EXPECT_EQ(
        prompts.prompts().front().texts,
        (QStringList{QStringLiteral("THRUST_CURVES"),
                     QtStrings::fromPath(std::filesystem::path("motors/broken.eng")),
                     QStringLiteral("Illegal number"), QStringLiteral("COMPONENT_PRESETS"),
                     QStringLiteral("broken.orc"), QStringLiteral("Unexpected end of file")}));
    ASSERT_EQ(prompts.databaseProblems().size(), 2U);
    EXPECT_EQ(prompts.databaseProblems().back().file, std::filesystem::path("broken.orc"));
}

/// Wind CSV import settings of a file with a header row and the columns @p altitude ... (SI units).
[[nodiscard]] UserPrompts::WindCsvImportSettings windSettings(const QString& altitude,
                                                              const QString& separator)
{
    const Unit* const metres  = &unitGroup(UnitGroupId::DISTANCE).getSIUnit();
    const Unit* const speed   = &unitGroup(UnitGroupId::WINDSPEED).getSIUnit();
    const Unit* const degrees = &unitGroup(UnitGroupId::ANGLE).getDefaultUnit();
    return {.hasHeader         = true,
            .altitude          = {.name = altitude, .index = 0, .unit = metres},
            .speed             = {.name = QStringLiteral("speed"), .index = 1, .unit = speed},
            .direction         = {.name = QStringLiteral("direction"), .index = 2, .unit = degrees},
            .standardDeviation = {.name = QString(), .index = 3, .unit = speed},
            .separator         = separator};
}

TEST_F(ScriptedUserPromptsTest, AnswersTheMilestoneFourQuestionsAndKeepsTheirRequests)
{
    ScriptedUserPrompts prompts;
    prompts.answerDeleteSimulations({.confirmed = true, .doNotAskAgain = true});
    prompts.answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    const UserPrompts::WindCsvImportSettings chosen =
        windSettings(QStringLiteral("height"), QStringLiteral("\t"));
    prompts.answerWindCsvImportSettings(chosen);
    prompts.answerColor(QColor(255, 0, 0));

    EXPECT_EQ(prompts.askDeleteSimulations(nullptr, 3),
              (UserPrompts::DeleteSimulationsAnswer{.confirmed = true, .doNotAskAgain = true}));
    EXPECT_TRUE(
        prompts.askDiscardChanges(nullptr, UserPrompts::DiscardQuestion::SIMULATION_ADDITION)
            .discard);
    const UserPrompts::WindCsvImportSettings initial =
        windSettings(QStringLiteral("altitude"), QStringLiteral(","));
    EXPECT_EQ(prompts.askWindCsvImportSettings(nullptr, initial),
              std::optional<UserPrompts::WindCsvImportSettings>(chosen));
    EXPECT_EQ(prompts.askColor(nullptr, QColor(0, 0, 255), QStringLiteral("Select color")),
              std::optional<QColor>(QColor(255, 0, 0)));
    EXPECT_EQ(prompts.unusedAnswers(), 0U);

    ASSERT_EQ(prompts.prompts().size(), 4U);
    EXPECT_EQ(prompts.prompts().at(0).kind, Kind::DELETE_SIMULATIONS);
    EXPECT_EQ(prompts.prompts().at(0).texts, QStringList{QStringLiteral("3")});
    EXPECT_EQ(prompts.prompts().at(1).texts, QStringList{QStringLiteral("SIMULATION_ADDITION")});
    EXPECT_EQ(prompts.prompts().at(2).kind, Kind::WIND_CSV_IMPORT_SETTINGS);
    EXPECT_EQ(prompts.prompts().at(2).texts,
              (QStringList{QStringLiteral("true"), QStringLiteral(","), QStringLiteral("altitude"),
                           QStringLiteral("speed"), QStringLiteral("direction"), QString()}));
    EXPECT_EQ(prompts.prompts().at(3).kind, Kind::COLOR);
    EXPECT_EQ(prompts.prompts().at(3).title, QStringLiteral("Select color"));
    EXPECT_EQ(prompts.prompts().at(3).texts, QStringList{QStringLiteral("#ff0000ff")});
    EXPECT_EQ(prompts.windCsvImportRequests(),
              std::vector<UserPrompts::WindCsvImportSettings>{initial});
    ASSERT_EQ(prompts.colorQuestions().size(), 1U);
    EXPECT_EQ(prompts.colorQuestions().front().initial, QColor(0, 0, 255));
}

TEST_F(ScriptedUserPromptsTest, TheMilestoneFourQuestionsCancelWithoutAScript)
{
    ScriptedUserPrompts                  prompts;
    UserPrompts::DeleteSimulationsAnswer deletion{.confirmed = true, .doNotAskAgain = true};
    std::optional<QColor>                color = QColor(1, 2, 3);
    UserPrompts::RunSimulationsAnswer    run{.cancelled = false, .allSuccessful = true};
    EXPECT_NONFATAL_FAILURE(deletion = prompts.askDeleteSimulations(nullptr, 1),
                            "unexpected DELETE_SIMULATIONS question");
    EXPECT_NONFATAL_FAILURE(color = prompts.askColor(nullptr, QColor(), QString()),
                            "unexpected COLOR question");
    // The run dialog needs no script, but a request it can run (TheRunDialogRunsTheSimulations*).
    EXPECT_NONFATAL_FAILURE(run = prompts.runSimulations(nullptr, {}),
                            "a RUN_SIMULATIONS question without a document, an executor or a "
                            "simulation to run");
    EXPECT_EQ(deletion, UserPrompts::DeleteSimulationsAnswer{});
    EXPECT_FALSE(color.has_value());
    EXPECT_EQ(run, (UserPrompts::RunSimulationsAnswer{.cancelled = true, .allSuccessful = false}));
    EXPECT_EQ(prompts.prompts().back().kind, Kind::RUN_SIMULATIONS);
}

/// A job's finished() that notes the name of the simulation it was submitted for.
struct NoteTheRun
{
    std::vector<std::string>* ran;
    std::string               name;

    void operator()(const std::exception_ptr& /*exception*/) const { ran->push_back(name); }
};

/// The test's run of the simulations of a request: one job per simulation through the request's
/// executor (as the run dialog's batch submits the run of a duplicate of each), whose end notes
/// the simulation's name, and the wait for their ends in the event loop (as the dialog's); all of
/// them successful.
struct RunThroughTheExecutor
{
    std::vector<std::string>* ran;

    [[nodiscard]] UserPrompts::RunSimulationsAnswer operator()(
        QWidget* /*parent*/, const UserPrompts::RunSimulationsRequest& request) const
    {
        std::vector<SimulationExecutor::JobId> jobs;
        jobs.reserve(request.simulations.size());
        for (const std::shared_ptr<Simulation>& simulation : request.simulations)
        {
            jobs.push_back(request.executor->submit(
                request.window, std::make_shared<SimulationRun>(*simulation), nullptr, {},
                std::stop_source{},
                {.progressed = {},
                 .finished   = NoteTheRun{.ran = ran, .name = simulation->getName()}}));
        }
        const bool done = QTest::qWaitFor([&jobs, &request] {
            return std::ranges::none_of(jobs, [&request](SimulationExecutor::JobId job) {
                return request.executor->isPending(job);
            });
        });
        return {.cancelled = !done, .allSuccessful = done};
    }
};

TEST_F(ScriptedUserPromptsTest, TheRunDialogIsAnsweredOrRunByTheTestsAction)
{
    const TestGuiServices                     services;
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    InMemoryPreferences preferences;
    const auto          first = std::make_shared<Simulation>(document->getRocket(), preferences);
    first->setName("Simulation 1");
    const auto second = std::make_shared<Simulation>(document->getRocket(), preferences);
    second->setName("Simulation 2");
    const QWidget                            window;
    const UserPrompts::RunSimulationsRequest request{
        .window               = &window,
        .document             = document.get(),
        .simulations          = {first, second},
        .executor             = services.services().simulationExecutor(),
        .cancelBackgroundRuns = {}};

    ScriptedUserPrompts      prompts;
    std::vector<std::string> ran;
    prompts.answerRunSimulations({.cancelled = true, .allSuccessful = false});
    prompts.answerRunSimulationsWith(RunThroughTheExecutor{.ran = &ran});
    // Answered, without a run.
    EXPECT_EQ(prompts.runSimulations(nullptr, request),
              (UserPrompts::RunSimulationsAnswer{.cancelled = true, .allSuccessful = false}));
    EXPECT_TRUE(ran.empty());
    // Run by the test's action, through the request's executor (the test services' runs in the
    // next turn of the event loop).
    EXPECT_EQ(prompts.runSimulations(nullptr, request),
              (UserPrompts::RunSimulationsAnswer{.cancelled = false, .allSuccessful = true}));
    EXPECT_EQ(ran, (std::vector<std::string>{"Simulation 1", "Simulation 2"}));
    EXPECT_EQ(services.executor().submittedJobs().size(), 2U);

    ASSERT_EQ(prompts.runSimulationsQuestions().size(), 2U);
    const ScriptedUserPrompts::RunSimulationsQuestion& asked =
        prompts.runSimulationsQuestions().front();
    EXPECT_EQ(asked.simulationNames,
              (QStringList{QStringLiteral("Simulation 1"), QStringLiteral("Simulation 2")}));
    EXPECT_EQ(asked.window, &window);
    EXPECT_EQ(asked.document, document.get());
    EXPECT_EQ(asked.executor, &services.executor());
    EXPECT_EQ(prompts.prompts().front().kind, Kind::RUN_SIMULATIONS);
    EXPECT_EQ(prompts.prompts().front().texts, asked.simulationNames);
}

TEST_F(ScriptedUserPromptsTest, TheRunDialogRunsTheSimulationsWithoutAScript)
{
    // O-M4-8: unscripted, the run dialog's batch runs them through the request's executor (the
    // test services': in the next turn of the event loop, which the double waits for), and each
    // simulation adopts its run.
    TestGuiServices                   services;
    const ExampleDesign               design(ExampleDesign::kSimpleModelRocket);
    const std::shared_ptr<Simulation> simulation = design.simulation(0);
    ASSERT_NE(simulation, nullptr);
    const std::shared_ptr<FlightData> stored = simulation->getSimulatedData();
    ScriptedUserPrompts               prompts;
    EXPECT_EQ(prompts.runSimulations(
                  nullptr, runRequestOf(design.document(), {simulation}, services.executor())),
              (UserPrompts::RunSimulationsAnswer{.cancelled = false, .allSuccessful = true}));
    EXPECT_EQ(services.executor().submittedJobs().size(), 1U);
    EXPECT_NE(simulation->getSimulatedData(), stored);
    EXPECT_NE(simulation->getSimulatedData(), nullptr);
    EXPECT_EQ(simulation->getStatus(), Simulation::Status::UPTODATE);
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::RUN_SIMULATIONS);
    EXPECT_EQ(prompts.prompts().front().texts,
              QStringList{QtStrings::fromUtf8(simulation->getName())});
}

TEST_F(ScriptedUserPromptsTest, TheRunDialogRunsSteppedJobsAtOnceAndCancelsJobsThatNeverRun)
{
    TestGuiServices                   services;
    const ExampleDesign               design(ExampleDesign::kSimpleModelRocket);
    const std::shared_ptr<Simulation> simulation = design.simulation(0);
    ASSERT_NE(simulation, nullptr);
    ScriptedUserPrompts prompts;
    services.executor().setMode(ManualSimulationExecutor::Mode::STEPPED);
    EXPECT_EQ(prompts.runSimulations(
                  nullptr, runRequestOf(design.document(), {simulation}, services.executor())),
              (UserPrompts::RunSimulationsAnswer{.cancelled = false, .allSuccessful = true}));
    const std::shared_ptr<FlightData> ran = simulation->getSimulatedData();

    // An executor that runs nothing fails the test; the batch is cancelled, and the simulation
    // keeps its results (bug 40).
    services.executor().setMode(ManualSimulationExecutor::Mode::NEVER);
    UserPrompts::RunSimulationsAnswer answer{.cancelled = false, .allSuccessful = true};
    EXPECT_NONFATAL_FAILURE(
        answer = prompts.runSimulations(
            nullptr, runRequestOf(design.document(), {simulation}, services.executor())),
        "a RUN_SIMULATIONS question whose executor runs nothing");
    EXPECT_EQ(answer,
              (UserPrompts::RunSimulationsAnswer{.cancelled = true, .allSuccessful = false}));
    EXPECT_EQ(simulation->getSimulatedData(), ran);
    EXPECT_EQ(services.executor().cancelledJobs().size(), 1U);
}

TEST_F(ScriptedUserPromptsTest, AMilestoneFourAnswerThatCannotBeUsedFailsTheTest)
{
    ScriptedUserPrompts prompts;
    EXPECT_NONFATAL_FAILURE(prompts.answerRunSimulationsWith({}),
                            "a scripted run dialog without an action");
    UserPrompts::WindCsvImportSettings settings =
        windSettings(QStringLiteral("altitude"), QStringLiteral(","));
    settings.direction.unit = nullptr;
    EXPECT_NONFATAL_FAILURE(prompts.answerWindCsvImportSettings(settings),
                            "scripted wind CSV import settings with a column without a unit");
    // The script's answers are still asked for.
    static_cast<void>(prompts.runSimulations(nullptr, {}));
    static_cast<void>(prompts.askWindCsvImportSettings(nullptr, settings));
}

// ------------------------------------------------------------------ Milestone 5

/// The scale dialog's request of a selection without children: the whole rocket or the selection.
[[nodiscard]] UserPrompts::ScaleRequest scaleRequest()
{
    return {.scopes       = {UserPrompts::ScaleScope::ROCKET, UserPrompts::ScaleScope::SELECTION},
            .initialScope = UserPrompts::ScaleScope::SELECTION,
            .initialSize  = 0.025,
            .scaleMassEnabled = true};
}

/// The custom material dialog of the material combo box's "Add custom material".
[[nodiscard]] UserPrompts::CustomMaterialRequest customMaterialRequest()
{
    return {.title         = QStringLiteral("Define custom material"),
            .note          = QString(),
            .material      = Material::newMaterial(Material::Type::BULK, "Balsa", 170.0, false),
            .copyTypeOnly  = true,
            .addToDatabase = false};
}

/// A decal image named @p name with bytes in memory.
[[nodiscard]] std::shared_ptr<DecalImage> decalNamed(const std::string& name)
{
    return std::make_shared<DecalImage>(
        name, std::make_shared<QtRocket::Test::MemoryAttachment>(name, "png"));
}

TEST_F(ScriptedUserPromptsTest, AnswersTheMilestoneFiveQuestionsAndKeepsTheirRequests)
{
    ScriptedUserPrompts            prompts;
    const UserPrompts::ScaleChoice scale{.scope        = UserPrompts::ScaleScope::ROCKET,
                                         .multiplier   = 1.5,
                                         .scaleMass    = false,
                                         .scaleOffsets = true};
    prompts.answerScale(scale);
    const UserPrompts::CustomMaterialAnswer material{.type    = Material::Type::BULK,
                                                     .name    = QStringLiteral("Spruce"),
                                                     .density = 450.0,
                                                     .inPlaneShearModulus = 0.0,
                                                     .group               = MaterialGroup::WOODS,
                                                     .addToDatabase       = true};
    prompts.answerCustomMaterial(material);
    const UserPrompts::EditDecalAnswer editor{.editOne         = false,
                                              .useSystemEditor = false,
                                              .commandLine     = QStringLiteral("gimp %%"),
                                              .rememberEditor  = true};
    prompts.answerEditDecal(editor);
    const UserPrompts::TextureCreationSettings texture{.dpi             = 300.0,
                                                       .fileName        = QStringLiteral("fins"),
                                                       .resetTransforms = true,
                                                       .drawOutline     = true,
                                                       .outlineWidth    = 3,
                                                       .outlineColor    = QColor(0, 0, 0)};
    prompts.answerTextureCreation(texture);
    prompts.answerOverwriteAll(UserPrompts::OverwriteChoice::OVERWRITE_ALL);
    prompts.answerCaptureDestination(UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD);
    prompts.answerOkCancel(true);

    EXPECT_EQ(prompts.askScale(nullptr, scaleRequest()), std::optional(scale));
    EXPECT_EQ(prompts.askCustomMaterial(nullptr, customMaterialRequest()), std::optional(material));
    const UserPrompts::EditDecalRequest edit{
        .askForEditor = true, .usageCount = 2, .editorDirectory = "/usr/bin"};
    EXPECT_EQ(prompts.askEditDecal(nullptr, edit), std::optional(editor));
    const UserPrompts::TextureCreationRequest textureRequest{
        .initial = {.dpi             = 150.0,
                    .fileName        = QStringLiteral("trapezoidal-fin-set"),
                    .resetTransforms = false,
                    .drawOutline     = false,
                    .outlineWidth    = 1,
                    .outlineColor    = QColor(255, 0, 0)},
        .finSet  = true};
    EXPECT_EQ(prompts.askTextureCreation(nullptr, textureRequest), std::optional(texture));
    EXPECT_EQ(prompts.askOverwriteAll(nullptr, QStringLiteral("decal.png")),
              UserPrompts::OverwriteChoice::OVERWRITE_ALL);
    EXPECT_EQ(prompts.askCaptureDestination(nullptr),
              std::optional(UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD));
    EXPECT_TRUE(prompts.askOkCancel(
        nullptr, {.severity = UserPrompts::Severity::WARNING,
                  .title    = QStringLiteral("Delete texture"),
                  .text = QStringLiteral("Delete texture 'decal.png'?\nThis removes it from all "
                                         "components.")}));
    EXPECT_EQ(prompts.unusedAnswers(), 0U);

    ASSERT_EQ(prompts.prompts().size(), 7U);
    EXPECT_EQ(prompts.prompts().at(0).kind, Kind::SCALE);
    EXPECT_EQ(
        prompts.prompts().at(0).texts,
        (QStringList{QStringLiteral("SELECTION"), QStringLiteral("0.025"), QStringLiteral("true"),
                     QStringLiteral("ROCKET"), QStringLiteral("SELECTION")}));
    EXPECT_EQ(prompts.prompts().at(1).kind, Kind::CUSTOM_MATERIAL);
    EXPECT_EQ(prompts.prompts().at(1).title, QStringLiteral("Define custom material"));
    EXPECT_EQ(prompts.prompts().at(1).texts,
              (QStringList{QString(), QStringLiteral("Balsa"), QStringLiteral("BULK"),
                           QStringLiteral("true"), QStringLiteral("false")}));
    EXPECT_EQ(prompts.prompts().at(2).texts,
              (QStringList{QStringLiteral("true"), QStringLiteral("2")}));
    EXPECT_EQ(prompts.prompts().at(3).texts,
              (QStringList{QStringLiteral("trapezoidal-fin-set"), QStringLiteral("150"),
                           QStringLiteral("true")}));
    EXPECT_EQ(prompts.prompts().at(4).kind, Kind::OVERWRITE_ALL);
    EXPECT_EQ(prompts.prompts().at(4).texts, QStringList{QStringLiteral("decal.png")});
    EXPECT_EQ(prompts.prompts().at(5).kind, Kind::CAPTURE_DESTINATION);
    EXPECT_EQ(prompts.prompts().at(6).kind, Kind::OK_CANCEL);
    EXPECT_EQ(prompts.prompts().at(6).title, QStringLiteral("Delete texture"));
    EXPECT_EQ(prompts.prompts().at(6).texts.front(), QStringLiteral("WARNING"));

    EXPECT_EQ(prompts.scaleRequests(), std::vector<UserPrompts::ScaleRequest>{scaleRequest()});
    EXPECT_EQ(prompts.customMaterialRequests(),
              std::vector<UserPrompts::CustomMaterialRequest>{customMaterialRequest()});
    EXPECT_EQ(prompts.editDecalRequests(), std::vector<UserPrompts::EditDecalRequest>{edit});
    EXPECT_EQ(prompts.textureCreationRequests(),
              std::vector<UserPrompts::TextureCreationRequest>{textureRequest});
}

TEST_F(ScriptedUserPromptsTest, ExportsTheDecalsTheScriptNamesInItsOrder)
{
    const std::shared_ptr<DecalImage>      first  = decalNamed("decals/flame.png");
    const std::shared_ptr<DecalImage>      second = decalNamed("decals/stripes.jpg");
    const UserPrompts::ExportDecalsRequest request{.decals = {first, second}};
    ScriptedUserPrompts                    prompts;
    prompts.answerExportDecals(
        QStringList{QStringLiteral("decals/stripes.jpg"), QStringLiteral("decals/flame.png")});
    prompts.answerExportDecals(std::nullopt);
    EXPECT_EQ(prompts.askExportDecals(nullptr, request),
              std::optional(std::vector<std::shared_ptr<DecalImage>>{second, first}));
    EXPECT_EQ(prompts.askExportDecals(nullptr, request), std::nullopt);
    ASSERT_EQ(prompts.exportDecalsQuestions().size(), 2U);
    EXPECT_EQ(
        prompts.exportDecalsQuestions().front().decalNames,
        (QStringList{QStringLiteral("decals/flame.png"), QStringLiteral("decals/stripes.jpg")}));
    EXPECT_EQ(prompts.prompts().front().kind, Kind::EXPORT_DECALS);
    EXPECT_EQ(prompts.prompts().front().texts, prompts.exportDecalsQuestions().front().decalNames);
}

TEST_F(ScriptedUserPromptsTest, TheMilestoneFiveQuestionsCancelWithoutAScript)
{
    ScriptedUserPrompts                     prompts;
    std::optional<UserPrompts::ScaleChoice> scale     = UserPrompts::ScaleChoice{};
    UserPrompts::OverwriteChoice            overwrite = UserPrompts::OverwriteChoice::OVERWRITE;
    bool                                    ok        = true;
    EXPECT_NONFATAL_FAILURE(scale = prompts.askScale(nullptr, scaleRequest()),
                            "unexpected SCALE question");
    EXPECT_NONFATAL_FAILURE(overwrite = prompts.askOverwriteAll(nullptr, QStringLiteral("a.png")),
                            "unexpected OVERWRITE_ALL question");
    EXPECT_NONFATAL_FAILURE(ok = prompts.askOkCancel(nullptr, {}), "unexpected OK_CANCEL question");
    EXPECT_FALSE(scale.has_value());
    EXPECT_EQ(overwrite, UserPrompts::OverwriteChoice::CANCEL);
    EXPECT_FALSE(ok);
    // An OK/Cancel question is not a yes/no one.
    prompts.answerYesNo(true);
    EXPECT_NONFATAL_FAILURE(
        ok = prompts.askOkCancel(nullptr, {}),
        "a OK_CANCEL question, but the script's next answer is to a YES_NO question");
    EXPECT_FALSE(ok);
    EXPECT_TRUE(prompts.askYesNo(nullptr, {}));
}

TEST_F(ScriptedUserPromptsTest, AMilestoneFiveAnswerThatCannotBeGivenFailsTheTest)
{
    ScriptedUserPrompts prompts;
    EXPECT_NONFATAL_FAILURE(
        prompts.answerScale(UserPrompts::ScaleChoice{
            .scope = {}, .multiplier = 101.0, .scaleMass = true, .scaleOffsets = true}),
        "a scripted scale with a multiplier outside the dialog's range");
    EXPECT_NONFATAL_FAILURE(prompts.answerCustomMaterial(
                                UserPrompts::CustomMaterialAnswer{.type    = Material::Type::BULK,
                                                                  .name    = QStringLiteral("  "),
                                                                  .density = 1.0,
                                                                  .inPlaneShearModulus = 0.0,
                                                                  .group = MaterialGroup::CUSTOM,
                                                                  .addToDatabase = false}),
                            "a scripted custom material whose name is empty or not trimmed");
    EXPECT_NONFATAL_FAILURE(
        prompts.answerTextureCreation(UserPrompts::TextureCreationSettings{.dpi             = 5.0,
                                                                           .fileName        = {},
                                                                           .resetTransforms = false,
                                                                           .drawOutline     = false,
                                                                           .outlineWidth    = 0,
                                                                           .outlineColor    = {}}),
        "scripted texture settings outside the dialog's ranges");
    EXPECT_NONFATAL_FAILURE(prompts.answerExportDecals(QStringList{}),
                            "scripted decals to export without a decal");
    // The script's answers are still asked for.
    static_cast<void>(prompts.askScale(nullptr, scaleRequest()));
    static_cast<void>(prompts.askCustomMaterial(nullptr, {}));
    static_cast<void>(prompts.askTextureCreation(nullptr, {}));
    static_cast<void>(prompts.askExportDecals(nullptr, {}));
}

TEST_F(ScriptedUserPromptsTest, AnAnswerTheRequestsDialogCannotGiveFailsTheTestAndCancels)
{
    ScriptedUserPrompts                     prompts;
    std::optional<UserPrompts::ScaleChoice> scale;
    // "Entire rocket" for Scale Fin, which offers only the selection.
    prompts.answerScale(UserPrompts::ScaleChoice{.scope        = UserPrompts::ScaleScope::ROCKET,
                                                 .multiplier   = 2.0,
                                                 .scaleMass    = true,
                                                 .scaleOffsets = false});
    EXPECT_NONFATAL_FAILURE(
        scale = prompts.askScale(nullptr, {.scopes           = {UserPrompts::ScaleScope::SELECTION},
                                           .initialScope     = UserPrompts::ScaleScope::SELECTION,
                                           .initialSize      = 0.05,
                                           .scaleMassEnabled = false}),
        "a scope the dialog does not offer: ROCKET");
    EXPECT_FALSE(scale.has_value());

    // A surface material for the dialog of a bulk one, whose type it shows.
    prompts.answerCustomMaterial(UserPrompts::CustomMaterialAnswer{.type = Material::Type::SURFACE,
                                                                   .name = QStringLiteral("Mylar"),
                                                                   .density             = 0.02,
                                                                   .inPlaneShearModulus = 0.0,
                                                                   .group = MaterialGroup::CUSTOM,
                                                                   .addToDatabase = false});
    std::optional<UserPrompts::CustomMaterialAnswer> material;
    EXPECT_NONFATAL_FAILURE(material = prompts.askCustomMaterial(nullptr, customMaterialRequest()),
                            "a material of another type than the dialog's material");
    EXPECT_FALSE(material.has_value());

    // "all" for a decal used once, and an editor where the preference is set.
    std::optional<UserPrompts::EditDecalAnswer> edit;
    prompts.answerEditDecal(UserPrompts::EditDecalAnswer{
        .editOne = false, .useSystemEditor = true, .commandLine = {}, .rememberEditor = false});
    EXPECT_NONFATAL_FAILURE(
        edit = prompts.askEditDecal(nullptr,
                                    {.askForEditor = true, .usageCount = 1, .editorDirectory = {}}),
        "\"all\" for a decal used once");
    prompts.answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                         .useSystemEditor = false,
                                                         .commandLine     = QStringLiteral("gimp"),
                                                         .rememberEditor  = false});
    EXPECT_NONFATAL_FAILURE(
        edit = prompts.askEditDecal(
            nullptr, {.askForEditor = false, .usageCount = 3, .editorDirectory = {}}),
        "an editor chosen in a dialog that does not ask for one");
    EXPECT_FALSE(edit.has_value());

    // An outline of a body tube's texture, and a decal the dialog does not list.
    prompts.answerTextureCreation(UserPrompts::TextureCreationSettings{.dpi             = 150.0,
                                                                       .fileName        = {},
                                                                       .resetTransforms = false,
                                                                       .drawOutline     = true,
                                                                       .outlineWidth    = 2,
                                                                       .outlineColor    = {}});
    std::optional<UserPrompts::TextureCreationSettings> texture;
    EXPECT_NONFATAL_FAILURE(
        texture = prompts.askTextureCreation(nullptr, {.initial = {}, .finSet = false}),
        "an outline for a component that is no fin set");
    EXPECT_FALSE(texture.has_value());
    prompts.answerExportDecals(QStringList{QStringLiteral("missing.png")});
    std::optional<std::vector<std::shared_ptr<DecalImage>>> decals;
    EXPECT_NONFATAL_FAILURE(
        decals = prompts.askExportDecals(nullptr, {.decals = {decalNamed("a.png")}}),
        "name a decal the dialog does not list: missing.png");
    EXPECT_FALSE(decals.has_value());
}

/// A design (a new rocket whose stage holds a body tube) and a question about its SVG export
/// that offers the rocket and the body tube, with the body tube selected.
struct SvgExportQuestion
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    InMemoryPreferences                 preferences;
    Uuid                                rocket = document->getRocket().getId();
    Uuid                                stage  = document->getRocket().getChild(0).getId();
    Uuid tube = document->getRocket().getChild(0).addChild(std::make_unique<BodyTube>()).getId();
    SvgExportOptions options{Color{0, 0, 0}, 0.1, false, Color{128, 128, 128}, 2.0, true,
                             Color{0, 0, 0}, 0.01};

    [[nodiscard]] UserPrompts::SvgExportOptionsRequest request() const
    {
        return {.document         = document.get(),
                .preferences      = &preferences,
                .offered          = {rocket, tube},
                .initialSelection = {tube},
                .options          = options};
    }
};

TEST_F(ScriptedUserPromptsTest, AnswersTheSvgExportOptionsAndKeepsTheRequestByValue)
{
    const SvgExportQuestion                    question;
    const UserPrompts::SvgExportOptionsRequest request = question.request();
    // The components in the scripted order, which is the order of the dialog's selection.
    const UserPrompts::SvgExportChoice choice{
        .options      = question.options.withStrokeWidth(0.25).withDrawCrosshair(true),
        .componentIds = {question.tube, question.rocket}};
    ScriptedUserPrompts prompts;
    prompts.answerSvgExportOptions(choice);
    prompts.answerSvgExportOptions(std::nullopt);
    EXPECT_EQ(prompts.askSvgExportOptions(nullptr, request), std::optional(choice));
    EXPECT_EQ(prompts.askSvgExportOptions(nullptr, request), std::nullopt);

    ASSERT_EQ(prompts.svgExportOptionsQuestions().size(), 2U);
    const ScriptedUserPrompts::SvgExportOptionsQuestion& asked =
        prompts.svgExportOptionsQuestions().front();
    EXPECT_EQ(asked.offered, (std::vector<Uuid>{question.rocket, question.tube}));
    EXPECT_EQ(asked.initialSelection, std::vector<Uuid>{question.tube});
    EXPECT_TRUE(asked.options == question.options);
    EXPECT_EQ(asked.document, question.document.get());
    EXPECT_EQ(asked.preferences, &question.preferences);
    ASSERT_EQ(prompts.prompts().size(), 2U);
    EXPECT_EQ(prompts.prompts().front().kind, Kind::SVG_EXPORT_OPTIONS);
    EXPECT_EQ(ScriptedUserPrompts::kindName(Kind::SVG_EXPORT_OPTIONS), "SVG_EXPORT_OPTIONS");
    // The numbers of the components offered and of those selected at first.
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("2"), QStringLiteral("1")}));
}

TEST_F(ScriptedUserPromptsTest, TheSvgExportOptionsCancelWithoutAScript)
{
    const SvgExportQuestion                     question;
    ScriptedUserPrompts                         prompts;
    std::optional<UserPrompts::SvgExportChoice> choice =
        UserPrompts::SvgExportChoice{.options = question.options, .componentIds = {question.tube}};
    EXPECT_NONFATAL_FAILURE(choice = prompts.askSvgExportOptions(nullptr, question.request()),
                            "unexpected SVG_EXPORT_OPTIONS question");
    EXPECT_FALSE(choice.has_value());
    // The question is recorded all the same.
    EXPECT_EQ(prompts.svgExportOptionsQuestions().size(), 1U);
}

TEST_F(ScriptedUserPromptsTest, AnSvgExportWithoutAComponentFailsTheTest)
{
    // The dialog's OK refuses an empty selection (SvgOptionsDialog.java:118-131): it cannot
    // answer without a component.
    const SvgExportQuestion question;
    ScriptedUserPrompts     prompts;
    EXPECT_NONFATAL_FAILURE(prompts.answerSvgExportOptions(UserPrompts::SvgExportChoice{
                                .options = question.options, .componentIds = {}}),
                            "a scripted SVG export without a component");
    // The script's answer is still asked for, and cancels.
    EXPECT_FALSE(prompts.askSvgExportOptions(nullptr, question.request()).has_value());
}

TEST_F(ScriptedUserPromptsTest, AnSvgExportOfAComponentTheRequestDoesNotOfferFailsTheTest)
{
    // The dialog's tree selects only the rows the request offers: here the rocket and the body
    // tube, not the stage.
    const SvgExportQuestion question;
    ScriptedUserPrompts     prompts;
    prompts.answerSvgExportOptions(UserPrompts::SvgExportChoice{
        .options = question.options, .componentIds = {question.tube, question.stage}});
    std::optional<UserPrompts::SvgExportChoice> choice =
        UserPrompts::SvgExportChoice{.options = question.options, .componentIds = {question.tube}};
    EXPECT_NONFATAL_FAILURE(
        choice = prompts.askSvgExportOptions(nullptr, question.request()),
        "names a component the dialog does not offer: " + question.stage.toString());
    EXPECT_FALSE(choice.has_value());
}

TEST_F(ScriptedUserPromptsTest, AnswersTheRockSimExportsWarningAndCancelsWithoutAScript)
{
    ScriptedUserPrompts prompts;
    prompts.answerRockSimExport(true);
    prompts.answerRockSimExport(false, true);
    EXPECT_EQ(prompts.askRockSimExport(nullptr),
              (UserPrompts::RockSimExportAnswer{.exportDesign = true, .doNotAskAgain = false}));
    EXPECT_EQ(prompts.askRockSimExport(nullptr),
              (UserPrompts::RockSimExportAnswer{.exportDesign = false, .doNotAskAgain = true}));
    UserPrompts::RockSimExportAnswer unscripted{.exportDesign = true, .doNotAskAgain = true};
    EXPECT_NONFATAL_FAILURE(unscripted = prompts.askRockSimExport(nullptr),
                            "unexpected ROCKSIM_EXPORT question: the script has no answer left");
    EXPECT_EQ(unscripted, UserPrompts::RockSimExportAnswer{});
    // The warning's texts belong to the dialog: the record holds none.
    ASSERT_EQ(prompts.prompts().size(), 3U);
    EXPECT_EQ(prompts.prompts().front().kind, ScriptedUserPrompts::Kind::ROCKSIM_EXPORT);
    EXPECT_TRUE(prompts.prompts().front().texts.isEmpty());
}

TEST_F(ScriptedUserPromptsTest, AnswersTheMonteCarloRunsQuestionAndCancelsWithoutAScript)
{
    ScriptedUserPrompts prompts;
    prompts.answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::RUN);
    prompts.answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    const UserPrompts::MonteCarloRunsRequest two{
        .simulations = {QStringLiteral("One"), QStringLiteral("Two")}, .dispersedRuns = 1234};
    const UserPrompts::MonteCarloRunsRequest one{.simulations   = {QStringLiteral("Two")},
                                                 .dispersedRuns = 500};
    EXPECT_EQ(prompts.askMonteCarloRuns(nullptr, two), UserPrompts::MonteCarloRunsChoice::RUN);
    EXPECT_EQ(prompts.askMonteCarloRuns(nullptr, one), UserPrompts::MonteCarloRunsChoice::SKIP);
    UserPrompts::MonteCarloRunsChoice unscripted = UserPrompts::MonteCarloRunsChoice::RUN;
    EXPECT_NONFATAL_FAILURE(unscripted = prompts.askMonteCarloRuns(nullptr, one),
                            "unexpected MONTE_CARLO_RUNS question: the script has no answer left");
    EXPECT_EQ(unscripted, UserPrompts::MonteCarloRunsChoice::CANCEL);
    EXPECT_EQ(prompts.monteCarloRunsRequests(), (std::vector{two, one, one}));
    ASSERT_EQ(prompts.prompts().size(), 3U);
    EXPECT_EQ(prompts.prompts().front().kind, ScriptedUserPrompts::Kind::MONTE_CARLO_RUNS);
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("One"), QStringLiteral("Two"), QStringLiteral("1234")}));
}

TEST_F(ScriptedUserPromptsTest, AnUnscriptedQuestionFailsTheTestAndCancels)
{
    ScriptedUserPrompts            prompts;
    UserPrompts::SaveChangesAnswer answer = UserPrompts::SaveChangesAnswer::SAVE;
    EXPECT_NONFATAL_FAILURE(answer = prompts.askSaveChanges(nullptr, QStringLiteral("Rocket")),
                            "unexpected SAVE_CHANGES question: the script has no answer left");
    EXPECT_EQ(answer, UserPrompts::SaveChangesAnswer::CANCEL);
}

TEST_F(ScriptedUserPromptsTest, AnAnswerOfAnotherKindFailsTheTestAndCancels)
{
    ScriptedUserPrompts prompts;
    prompts.answerYesNo(true);
    bool overwrite = true;
    EXPECT_NONFATAL_FAILURE(
        overwrite = prompts.askOverwrite(nullptr, QStringLiteral("rocket.ork")),
        "a OVERWRITE question, but the script's next answer is to a YES_NO question");
    EXPECT_FALSE(overwrite);
    EXPECT_TRUE(prompts.askYesNo(nullptr, {}));

    // The value dialogs cancel too.
    prompts.answerYesNo(false);
    std::optional<UserPrompts::IgnitionChoice> ignition = UserPrompts::IgnitionChoice{};
    EXPECT_NONFATAL_FAILURE(
        ignition = prompts.askIgnition(nullptr, {.configurationName = QString(), .initial = {}}),
        "a IGNITION question, but the script's next answer is to a YES_NO question");
    EXPECT_FALSE(ignition.has_value());
    EXPECT_FALSE(prompts.askYesNo(nullptr, {}));
}

TEST_F(ScriptedUserPromptsTest, AnUnusedAnswerFailsTheTest)
{
    EXPECT_NONFATAL_FAILURE(
        {
            ScriptedUserPrompts prompts;
            prompts.answerDiscardChanges({.discard = true, .doNotAskAgain = false});
        },
        "the script's answer to a DISCARD_CHANGES question was never asked for");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
