#include "ScriptedUserPrompts.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "ManualSimulationExecutor.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationBatch.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/rocket/preset/ComponentPresetType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// How long the scripted run dialog waits for the runs of its batch: a safety net that only a
/// defect reaches (a run of the short flights the tests run takes milliseconds).
constexpr int kBatchSafetyNetMilliseconds = 120000;

/// Whether @p request can be run: a document, an executor and simulations, none of them null.
[[nodiscard]] bool isRunnable(const UserPrompts::RunSimulationsRequest& request)
{
    return request.document != nullptr && request.executor != nullptr &&
           !request.simulations.empty() &&
           std::ranges::none_of(
               request.simulations,
               [](const std::shared_ptr<Simulation>& simulation) { return simulation == nullptr; });
}

/// Waits in the event loop until @p batch is finished, at most the safety net; whether it is.
[[nodiscard]] bool waitUntilFinished(const SimulationBatch& batch)
{
    return batch.isFinished() ||
           QTest::qWaitFor([&batch] { return batch.isFinished(); }, kBatchSafetyNetMilliseconds);
}

/// The scripted run dialog's run of @p request when the script does not answer it: the batch of
/// the run dialog (SimulationBatch), whose failures go to @p prompts, run to its end through the
/// request's executor. The tests' executor (ManualSimulationExecutor) runs the jobs in the next
/// turn of the event loop in its IMMEDIATE mode, at once (runAll()) in its STEPPED mode, and
/// never in its NEVER mode, which fails the test and cancels the batch. A request that cannot be
/// run fails the test, and the answer is a cancelled batch.
[[nodiscard]] UserPrompts::RunSimulationsAnswer runScriptedBatch(
    UserPrompts& prompts, QWidget* parent, const UserPrompts::RunSimulationsRequest& request)
{
    if (!isRunnable(request))
    {
        ADD_FAILURE() << "a RUN_SIMULATIONS question without a document, an executor or a "
                         "simulation to run";
        return {.cancelled = true, .allSuccessful = false};
    }
    SimulationBatch batch(prompts, request);
    batch.setMessageParent(parent);
    batch.start();
    if (auto* const manual = dynamic_cast<ManualSimulationExecutor*>(request.executor);
        manual != nullptr)
    {
        switch (manual->mode())
        {
            case ManualSimulationExecutor::Mode::IMMEDIATE:
                break;
            case ManualSimulationExecutor::Mode::STEPPED:
                static_cast<void>(manual->runAll());
                break;
            case ManualSimulationExecutor::Mode::NEVER:
                ADD_FAILURE() << "a RUN_SIMULATIONS question whose executor runs nothing (its "
                                 "NEVER mode): the runs are cancelled";
                batch.cancel();
                break;
        }
    }
    if (!waitUntilFinished(batch))
    {
        ADD_FAILURE() << "the runs of the scripted run dialog did not end: they are cancelled";
        batch.cancel();
        if (!waitUntilFinished(batch))
        {
            ADD_FAILURE() << "the cancelled runs of the scripted run dialog did not end";
        }
    }
    return batch.answer();
}

[[nodiscard]] QString insertPositionQuestionName(UserPrompts::InsertPositionQuestion question)
{
    switch (question)
    {
        case UserPrompts::InsertPositionQuestion::BODY_COMPONENT:
            return QStringLiteral("BODY_COMPONENT");
        case UserPrompts::InsertPositionQuestion::STAGE:
            return QStringLiteral("STAGE");
    }
    QTROCKET_UNREACHABLE();
}

[[nodiscard]] QString discardQuestionName(UserPrompts::DiscardQuestion question)
{
    switch (question)
    {
        case UserPrompts::DiscardQuestion::COMPONENT_CHANGES:
            return QStringLiteral("COMPONENT_CHANGES");
        case UserPrompts::DiscardQuestion::COMPONENT_ADDITION:
            return QStringLiteral("COMPONENT_ADDITION");
        case UserPrompts::DiscardQuestion::PREFERENCE_CHANGES:
            return QStringLiteral("PREFERENCE_CHANGES");
        case UserPrompts::DiscardQuestion::SIMULATION_CHANGES:
            return QStringLiteral("SIMULATION_CHANGES");
        case UserPrompts::DiscardQuestion::SIMULATION_ADDITION:
            return QStringLiteral("SIMULATION_ADDITION");
    }
    QTROCKET_UNREACHABLE();
}

[[nodiscard]] QString severityName(UserPrompts::Severity severity)
{
    switch (severity)
    {
        case UserPrompts::Severity::INFORMATION:
            return QStringLiteral("INFORMATION");
        case UserPrompts::Severity::WARNING:
            return QStringLiteral("WARNING");
        case UserPrompts::Severity::ERROR:
            return QStringLiteral("ERROR");
        case UserPrompts::Severity::QUESTION:
            return QStringLiteral("QUESTION");
    }
    QTROCKET_UNREACHABLE();
}

[[nodiscard]] QString databaseKindName(UserPrompts::DatabaseKind database)
{
    switch (database)
    {
        case UserPrompts::DatabaseKind::THRUST_CURVES:
            return QStringLiteral("THRUST_CURVES");
        case UserPrompts::DatabaseKind::COMPONENT_PRESETS:
            return QStringLiteral("COMPONENT_PRESETS");
    }
    QTROCKET_UNREACHABLE();
}

[[nodiscard]] QString presetOutcomeName(UserPrompts::PresetOutcome outcome)
{
    switch (outcome)
    {
        case UserPrompts::PresetOutcome::CHOSEN:
            return QStringLiteral("CHOSEN");
        case UserPrompts::PresetOutcome::NONE:
            return QStringLiteral("NONE");
        case UserPrompts::PresetOutcome::CLOSED:
            return QStringLiteral("CLOSED");
    }
    QTROCKET_UNREACHABLE();
}

/// @p value as the texts of a prompt have a number (QString::number()).
[[nodiscard]] QString numberText(double value)
{
    return QString::number(value);
}

/// "true" or "false".
[[nodiscard]] QString booleanText(bool value)
{
    return value ? QStringLiteral("true") : QStringLiteral("false");
}

/// @p diameter, or "none" without one.
[[nodiscard]] QString diameterText(const std::optional<double>& diameter)
{
    return diameter.has_value() ? numberText(*diameter) : QStringLiteral("none");
}

[[nodiscard]] QString failureKindName(Guard::Failure::Kind kind)
{
    switch (kind)
    {
        case Guard::Failure::Kind::BUG:
            return QStringLiteral("BUG");
        case Guard::Failure::Kind::EXCEPTION:
            return QStringLiteral("EXCEPTION");
        case Guard::Failure::Kind::UNKNOWN:
            return QStringLiteral("UNKNOWN");
        case Guard::Failure::Kind::ERROR_CONDITION:
            return QStringLiteral("ERROR_CONDITION");
    }
    QTROCKET_UNREACHABLE();
}

/// The range of TextureCreationDialog's spin boxes: the resolution and the outline width.
constexpr double kMinimumTextureDpi   = 10.0;
constexpr double kMaximumTextureDpi   = 2000.0;
constexpr int    kMaximumOutlineWidth = 50;

/// Whether @p value is within @p minimum to @p maximum (a NaN is not).
[[nodiscard]] bool isWithin(double value, double minimum, double maximum) noexcept
{
    return value >= minimum && value <= maximum;
}

/// The name of @p type ("BULK"), or "none" without one.
[[nodiscard]] QString materialTypeText(const std::optional<Material::Type>& type)
{
    return type.has_value() ? QtStrings::fromUtf8(toString(*type)) : QStringLiteral("none");
}

/// @p value as "true" or "false", or "none" without one.
[[nodiscard]] QString optionalBooleanText(const std::optional<bool>& value)
{
    return value.has_value() ? booleanText(*value) : QStringLiteral("none");
}

/// Why the file question of @p request cannot answer @p answer, or an empty text when it can: CSV
/// options to a save that asks none, or another number of ticks than the comment options the
/// CSV options' panel shows (CsvOptionsDialog).
[[nodiscard]] QString impossibleSaveFile(const UserPrompts::SaveFileRequest& request,
                                         const UserPrompts::SaveFileAnswer&  answer)
{
    if (!answer.csvOptions.has_value())
    {
        return {};
    }
    if (!request.csvOptions.has_value())
    {
        return QStringLiteral("CSV options, which the save does not ask");
    }
    const std::size_t shown = request.csvCommentOptions.size();
    if (shown > 0 && answer.csvOptions->commentOptions.size() != shown)
    {
        return QString::number(answer.csvOptions->commentOptions.size()) +
               QStringLiteral(" comment options, where the CSV options show ") +
               QString::number(shown);
    }
    return {};
}

/// Why the scale dialog of @p request cannot answer @p choice, or an empty text when it can.
[[nodiscard]] QString impossibleScale(const UserPrompts::ScaleRequest& request,
                                      const UserPrompts::ScaleChoice&  choice)
{
    if (std::ranges::find(request.scopes, choice.scope) == request.scopes.end())
    {
        return QStringLiteral("a scope the dialog does not offer: ") +
               ScriptedUserPrompts::scaleScopeName(choice.scope);
    }
    return {};
}

/// Why the custom material dialog of @p request cannot answer @p answer, or an empty text when it
/// can.
[[nodiscard]] QString impossibleCustomMaterial(const UserPrompts::CustomMaterialRequest& request,
                                               const UserPrompts::CustomMaterialAnswer&  answer)
{
    if (request.material.has_value() && answer.type != request.material->getType())
    {
        return QStringLiteral("a material of another type than the dialog's material");
    }
    if (!request.material.has_value() && answer.type == Material::Type::CUSTOM)
    {
        return QStringLiteral("the type CUSTOM, which the dialog does not offer");
    }
    if (!request.addToDatabase.has_value() && answer.addToDatabase)
    {
        return QStringLiteral("\"Add to database\" ticked in a dialog without the box");
    }
    return {};
}

/// Why the decal editor's dialog of @p request cannot answer @p answer, or an empty text when it
/// can.
[[nodiscard]] QString impossibleEditDecal(const UserPrompts::EditDecalRequest& request,
                                          const UserPrompts::EditDecalAnswer&  answer)
{
    if (!answer.editOne && request.usageCount <= 1)
    {
        return QStringLiteral("\"all\" for a decal used once (the dialog offers no choice)");
    }
    if (!request.askForEditor &&
        (!answer.useSystemEditor || !answer.commandLine.isEmpty() || answer.rememberEditor))
    {
        return QStringLiteral("an editor chosen in a dialog that does not ask for one");
    }
    return {};
}

/// Why the texture creation dialog of @p request cannot answer @p answer, or an empty text when
/// it can.
[[nodiscard]] QString impossibleTextureCreation(const UserPrompts::TextureCreationRequest&  request,
                                                const UserPrompts::TextureCreationSettings& answer)
{
    if (!request.finSet && (answer.drawOutline || answer.outlineWidth != 0))
    {
        return QStringLiteral("an outline for a component that is no fin set");
    }
    return {};
}

/// The decals of @p request named @p names, in that order, or nullopt (a test failure) for a name
/// the request does not have or one named twice.
[[nodiscard]] std::optional<std::vector<std::shared_ptr<DecalImage>>> decalsNamed(
    const UserPrompts::ExportDecalsRequest& request, const QStringList& names)
{
    std::vector<std::shared_ptr<DecalImage>> decals;
    for (const QString& name : names)
    {
        const auto found =
            std::ranges::find_if(request.decals, [&name](const std::shared_ptr<DecalImage>& decal) {
                return decal != nullptr && QtStrings::fromUtf8(decal->getName()) == name;
            });
        if (found == request.decals.end())
        {
            ADD_FAILURE() << "the scripted decals to export name a decal the dialog does not list: "
                          << QtStrings::toUtf8(name);
            return std::nullopt;
        }
        if (std::ranges::find(decals, *found) != decals.end())
        {
            ADD_FAILURE() << "the scripted decals to export name a decal twice: "
                          << QtStrings::toUtf8(name);
            return std::nullopt;
        }
        decals.push_back(*found);
    }
    return decals;
}

}  // namespace

ScriptedUserPrompts::Prompt ScriptedUserPrompts::makePrompt(Kind kind, QString title,
                                                            QStringList texts)
{
    return {.kind = kind, .title = std::move(title), .texts = std::move(texts)};
}

ScriptedUserPrompts::~ScriptedUserPrompts()
{
    for (const Scripted& unused : m_script)
    {
        ADD_FAILURE() << "the script's answer to a " << kindName(unused.kind)
                      << " question was never asked for";
    }
}

std::string_view ScriptedUserPrompts::kindName(Kind kind)
{
    switch (kind)
    {
        case Kind::INSERT_POSITION:
            return "INSERT_POSITION";
        case Kind::DISCARD_CHANGES:
            return "DISCARD_CHANGES";
        case Kind::SAVE_CHANGES:
            return "SAVE_CHANGES";
        case Kind::OVERWRITE:
            return "OVERWRITE";
        case Kind::STORAGE_OPTIONS:
            return "STORAGE_OPTIONS";
        case Kind::YES_NO:
            return "YES_NO";
        case Kind::DECAL_FILE:
            return "DECAL_FILE";
        case Kind::OPEN_FILES:
            return "OPEN_FILES";
        case Kind::SAVE_FILE:
            return "SAVE_FILE";
        case Kind::DESIGN_INFORMATION:
            return "DESIGN_INFORMATION";
        case Kind::MESSAGE:
            return "MESSAGE";
        case Kind::WARNINGS:
            return "WARNINGS";
        case Kind::ERRORS_AND_WARNINGS:
            return "ERRORS_AND_WARNINGS";
        case Kind::INTERNAL_ERROR:
            return "INTERNAL_ERROR";
        case Kind::IGNITION:
            return "IGNITION";
        case Kind::DEPLOYMENT:
            return "DEPLOYMENT";
        case Kind::SEPARATION:
            return "SEPARATION";
        case Kind::RENAME_CONFIGURATION:
            return "RENAME_CONFIGURATION";
        case Kind::MOTOR:
            return "MOTOR";
        case Kind::PRESET:
            return "PRESET";
        case Kind::DATABASE_PROBLEMS:
            return "DATABASE_PROBLEMS";
        case Kind::DELETE_SIMULATIONS:
            return "DELETE_SIMULATIONS";
        case Kind::RUN_SIMULATIONS:
            return "RUN_SIMULATIONS";
        case Kind::WIND_CSV_IMPORT_SETTINGS:
            return "WIND_CSV_IMPORT_SETTINGS";
        case Kind::COLOR:
            return "COLOR";
        case Kind::SCALE:
            return "SCALE";
        case Kind::CUSTOM_MATERIAL:
            return "CUSTOM_MATERIAL";
        case Kind::EDIT_DECAL:
            return "EDIT_DECAL";
        case Kind::TEXTURE_CREATION:
            return "TEXTURE_CREATION";
        case Kind::EXPORT_DECALS:
            return "EXPORT_DECALS";
        case Kind::OVERWRITE_ALL:
            return "OVERWRITE_ALL";
        case Kind::CAPTURE_DESTINATION:
            return "CAPTURE_DESTINATION";
        case Kind::OK_CANCEL:
            return "OK_CANCEL";
        case Kind::SVG_EXPORT_OPTIONS:
            return "SVG_EXPORT_OPTIONS";
        case Kind::ROCKSIM_EXPORT:
            return "ROCKSIM_EXPORT";
        case Kind::MONTE_CARLO_RUNS:
            return "MONTE_CARLO_RUNS";
    }
    QTROCKET_UNREACHABLE();
}

QString ScriptedUserPrompts::scopeName(ConfigurationScope scope)
{
    switch (scope)
    {
        case ConfigurationScope::ALL_CONFIGURATIONS:
            return QStringLiteral("ALL_CONFIGURATIONS");
        case ConfigurationScope::THIS_CONFIGURATION:
            return QStringLiteral("THIS_CONFIGURATION");
    }
    QTROCKET_UNREACHABLE();
}

QString ScriptedUserPrompts::scaleScopeName(ScaleScope scope)
{
    switch (scope)
    {
        case ScaleScope::ROCKET:
            return QStringLiteral("ROCKET");
        case ScaleScope::SUBSELECTION:
            return QStringLiteral("SUBSELECTION");
        case ScaleScope::SELECTION:
            return QStringLiteral("SELECTION");
    }
    QTROCKET_UNREACHABLE();
}

void ScriptedUserPrompts::answerInsertPosition(InsertPositionAnswer answer)
{
    script(Kind::INSERT_POSITION, Answer(std::in_place_type<InsertPositionAnswer>, answer));
}

void ScriptedUserPrompts::answerDiscardChanges(DiscardAnswer answer)
{
    script(Kind::DISCARD_CHANGES, Answer(std::in_place_type<DiscardAnswer>, answer));
}

void ScriptedUserPrompts::answerSaveChanges(SaveChangesAnswer answer)
{
    script(Kind::SAVE_CHANGES, Answer(std::in_place_type<SaveChangesAnswer>, answer));
}

void ScriptedUserPrompts::answerOverwrite(bool overwrite)
{
    script(Kind::OVERWRITE, Answer(std::in_place_type<bool>, overwrite));
}

void ScriptedUserPrompts::answerStorageOptions(std::optional<bool> saveSimulationData)
{
    script(Kind::STORAGE_OPTIONS,
           Answer(std::in_place_type<std::optional<bool>>, saveSimulationData));
}

void ScriptedUserPrompts::answerYesNo(bool yes)
{
    script(Kind::YES_NO, Answer(std::in_place_type<bool>, yes));
}

void ScriptedUserPrompts::answerDecalFile(std::optional<OpenFileAnswer> answer)
{
    script(Kind::DECAL_FILE,
           Answer(std::in_place_type<std::optional<OpenFileAnswer>>, std::move(answer)));
}

void ScriptedUserPrompts::answerOpenFiles(std::optional<OpenFileAnswer> answer)
{
    script(Kind::OPEN_FILES,
           Answer(std::in_place_type<std::optional<OpenFileAnswer>>, std::move(answer)));
}

void ScriptedUserPrompts::answerSaveFile(std::optional<SaveFileAnswer> answer)
{
    script(Kind::SAVE_FILE,
           Answer(std::in_place_type<std::optional<SaveFileAnswer>>, std::move(answer)));
}

void ScriptedUserPrompts::answerDesignInformation(DesignInformationEdit edit)
{
    script(Kind::DESIGN_INFORMATION,
           Answer(std::in_place_type<DesignInformationEdit>, std::move(edit)));
}

void ScriptedUserPrompts::answerInternalError(InternalErrorAnswer answer)
{
    script(Kind::INTERNAL_ERROR, Answer(std::in_place_type<InternalErrorAnswer>, answer));
}

void ScriptedUserPrompts::answerIgnition(std::optional<IgnitionChoice> answer)
{
    script(Kind::IGNITION, Answer(std::in_place_type<std::optional<IgnitionChoice>>, answer));
}

void ScriptedUserPrompts::answerDeployment(std::optional<DeploymentChoice> answer)
{
    script(Kind::DEPLOYMENT, Answer(std::in_place_type<std::optional<DeploymentChoice>>, answer));
}

void ScriptedUserPrompts::answerSeparation(std::optional<SeparationChoice> answer)
{
    script(Kind::SEPARATION, Answer(std::in_place_type<std::optional<SeparationChoice>>, answer));
}

void ScriptedUserPrompts::answerRenameConfiguration(RenameConfigurationAnswer answer,
                                                    QStringList               saveAsDefault)
{
    script(Kind::RENAME_CONFIGURATION,
           Answer(std::in_place_type<RenameScript>,
                  RenameScript{.answer        = std::move(answer),
                               .saveAsDefault = std::move(saveAsDefault)}));
}

void ScriptedUserPrompts::answerMotor(std::optional<MotorChoice> answer)
{
    if (answer.has_value() && answer->motor == nullptr)
    {
        ADD_FAILURE() << "a scripted motor choice without a motor";
    }
    script(Kind::MOTOR, Answer(std::in_place_type<std::optional<MotorChoice>>, std::move(answer)));
}

void ScriptedUserPrompts::answerPreset(PresetAnswer answer)
{
    if ((answer.outcome == PresetOutcome::CHOSEN) != (answer.preset != nullptr))
    {
        ADD_FAILURE() << "a scripted " << QtStrings::toUtf8(presetOutcomeName(answer.outcome))
                      << " parts library answer " << (answer.preset != nullptr ? "with" : "without")
                      << " a preset";
    }
    script(Kind::PRESET, Answer(std::in_place_type<PresetAnswer>, std::move(answer)));
}

void ScriptedUserPrompts::answerDeleteSimulations(DeleteSimulationsAnswer answer)
{
    script(Kind::DELETE_SIMULATIONS, Answer(std::in_place_type<DeleteSimulationsAnswer>, answer));
}

void ScriptedUserPrompts::answerRunSimulations(RunSimulationsAnswer answer)
{
    script(Kind::RUN_SIMULATIONS,
           Answer(std::in_place_type<RunScript>, RunScript{.answer = answer, .action = {}}));
}

void ScriptedUserPrompts::answerRunSimulationsWith(RunSimulationsAction action)
{
    if (!action)
    {
        ADD_FAILURE() << "a scripted run dialog without an action";
    }
    script(Kind::RUN_SIMULATIONS, Answer(std::in_place_type<RunScript>,
                                         RunScript{.answer = {}, .action = std::move(action)}));
}

void ScriptedUserPrompts::answerWindCsvImportSettings(std::optional<WindCsvImportSettings> answer)
{
    if (answer.has_value() &&
        (answer->altitude.unit == nullptr || answer->speed.unit == nullptr ||
         answer->direction.unit == nullptr || answer->standardDeviation.unit == nullptr))
    {
        ADD_FAILURE() << "scripted wind CSV import settings with a column without a unit";
    }
    script(Kind::WIND_CSV_IMPORT_SETTINGS,
           Answer(std::in_place_type<std::optional<WindCsvImportSettings>>, std::move(answer)));
}

void ScriptedUserPrompts::answerColor(std::optional<QColor> answer)
{
    script(Kind::COLOR, Answer(std::in_place_type<std::optional<QColor>>, answer));
}

void ScriptedUserPrompts::answerScale(std::optional<ScaleChoice> answer)
{
    if (answer.has_value() && !isWithin(answer->multiplier, ScaleChoice::kMinimumMultiplier,
                                        ScaleChoice::kMaximumMultiplier))
    {
        ADD_FAILURE() << "a scripted scale with a multiplier outside the dialog's range: "
                      << answer->multiplier;
    }
    script(Kind::SCALE, Answer(std::in_place_type<std::optional<ScaleChoice>>, answer));
}

void ScriptedUserPrompts::answerCustomMaterial(std::optional<CustomMaterialAnswer> answer)
{
    if (answer.has_value())
    {
        if (answer->name.trimmed().isEmpty() || answer->name != answer->name.trimmed())
        {
            ADD_FAILURE() << "a scripted custom material whose name is empty or not trimmed ('"
                          << QtStrings::toUtf8(answer->name) << "')";
        }
        if (!(answer->density >= 0.0) || !(answer->inPlaneShearModulus >= 0.0))
        {
            ADD_FAILURE() << "a scripted custom material with a negative density or shear modulus";
        }
    }
    script(Kind::CUSTOM_MATERIAL,
           Answer(std::in_place_type<std::optional<CustomMaterialAnswer>>, std::move(answer)));
}

void ScriptedUserPrompts::answerEditDecal(std::optional<EditDecalAnswer> answer)
{
    script(Kind::EDIT_DECAL,
           Answer(std::in_place_type<std::optional<EditDecalAnswer>>, std::move(answer)));
}

void ScriptedUserPrompts::answerTextureCreation(std::optional<TextureCreationSettings> answer)
{
    if (answer.has_value() &&
        (!isWithin(answer->dpi, kMinimumTextureDpi, kMaximumTextureDpi) ||
         answer->outlineWidth < 0 || answer->outlineWidth > kMaximumOutlineWidth))
    {
        ADD_FAILURE() << "scripted texture settings outside the dialog's ranges (resolution "
                      << answer->dpi << ", outline width " << answer->outlineWidth << ")";
    }
    script(Kind::TEXTURE_CREATION,
           Answer(std::in_place_type<std::optional<TextureCreationSettings>>, std::move(answer)));
}

void ScriptedUserPrompts::answerExportDecals(std::optional<QStringList> decalNames)
{
    if (decalNames.has_value() && decalNames->isEmpty())
    {
        ADD_FAILURE() << "scripted decals to export without a decal (the dialog's OK refuses none)";
    }
    script(Kind::EXPORT_DECALS,
           Answer(std::in_place_type<std::optional<QStringList>>, std::move(decalNames)));
}

void ScriptedUserPrompts::answerOverwriteAll(OverwriteChoice answer)
{
    script(Kind::OVERWRITE_ALL, Answer(std::in_place_type<OverwriteChoice>, answer));
}

void ScriptedUserPrompts::answerCaptureDestination(std::optional<CaptureDestination> answer)
{
    script(Kind::CAPTURE_DESTINATION,
           Answer(std::in_place_type<std::optional<CaptureDestination>>, answer));
}

void ScriptedUserPrompts::answerOkCancel(bool ok)
{
    script(Kind::OK_CANCEL, Answer(std::in_place_type<bool>, ok));
}

void ScriptedUserPrompts::answerSvgExportOptions(std::optional<SvgExportChoice> answer)
{
    if (answer.has_value() && answer->componentIds.empty())
    {
        ADD_FAILURE() << "a scripted SVG export without a component (the dialog's OK refuses none)";
    }
    script(Kind::SVG_EXPORT_OPTIONS,
           Answer(std::in_place_type<std::optional<SvgExportChoice>>, std::move(answer)));
}

void ScriptedUserPrompts::answerRockSimExport(bool exportDesign, bool doNotAskAgain)
{
    script(Kind::ROCKSIM_EXPORT, Answer(std::in_place_type<RockSimExportAnswer>,
                                        RockSimExportAnswer{.exportDesign  = exportDesign,
                                                            .doNotAskAgain = doNotAskAgain}));
}

void ScriptedUserPrompts::answerMonteCarloRuns(MonteCarloRunsChoice answer)
{
    script(Kind::MONTE_CARLO_RUNS, Answer(answer));
}

UserPrompts::InsertPositionAnswer ScriptedUserPrompts::askInsertPosition(
    QWidget* /*parent*/, InsertPositionQuestion question)
{
    return next(makePrompt(Kind::INSERT_POSITION, {}, {insertPositionQuestionName(question)}),
                InsertPositionAnswer{});
}

UserPrompts::DiscardAnswer ScriptedUserPrompts::askDiscardChanges(QWidget* /*parent*/,
                                                                  DiscardQuestion question)
{
    return next(makePrompt(Kind::DISCARD_CHANGES, {}, {discardQuestionName(question)}),
                DiscardAnswer{});
}

UserPrompts::SaveChangesAnswer ScriptedUserPrompts::askSaveChanges(QWidget* /*parent*/,
                                                                   const QString& designName)
{
    return next(makePrompt(Kind::SAVE_CHANGES, {}, {designName}), SaveChangesAnswer::CANCEL);
}

bool ScriptedUserPrompts::askOverwrite(QWidget* /*parent*/, const QString& fileName)
{
    return next(makePrompt(Kind::OVERWRITE, {}, {fileName}), false);
}

std::optional<bool> ScriptedUserPrompts::askStorageOptions(QWidget* /*parent*/,
                                                           bool saveSimulationData)
{
    return next(makePrompt(Kind::STORAGE_OPTIONS, {},
                           {saveSimulationData ? QStringLiteral("all simulated data")
                                               : QStringLiteral("only summary data")}),
                std::optional<bool>());
}

bool ScriptedUserPrompts::askYesNo(QWidget* /*parent*/, const Question& question)
{
    return next(
        makePrompt(Kind::YES_NO, question.title, {severityName(question.severity), question.text}),
        false);
}

std::optional<UserPrompts::OpenFileAnswer> ScriptedUserPrompts::askDecalFile(
    QWidget* /*parent*/, const QString& message, const std::filesystem::path& directory)
{
    return next(makePrompt(Kind::DECAL_FILE, {}, {message, QtStrings::fromPath(directory)}),
                std::optional<OpenFileAnswer>());
}

std::optional<UserPrompts::OpenFileAnswer> ScriptedUserPrompts::askOpenFiles(
    QWidget* /*parent*/, const OpenFileRequest& request)
{
    m_openFileRequests.push_back(request);
    return next(makePrompt(Kind::OPEN_FILES, request.title, request.nameFilters),
                std::optional<OpenFileAnswer>());
}

std::optional<UserPrompts::SaveFileAnswer> ScriptedUserPrompts::askSaveFile(
    QWidget* /*parent*/, const SaveFileRequest& request)
{
    m_saveFileRequests.push_back(request);
    std::optional<SaveFileAnswer> answer =
        next(makePrompt(Kind::SAVE_FILE, request.title, {request.fileName}),
             std::optional<SaveFileAnswer>());
    if (answer.has_value())
    {
        if (const QString impossible = impossibleSaveFile(request, *answer); !impossible.isEmpty())
        {
            ADD_FAILURE() << "a scripted save the file question cannot give: "
                          << QtStrings::toUtf8(impossible);
            return std::nullopt;
        }
    }
    return answer;
}

void ScriptedUserPrompts::editDesignInformation(QWidget* /*parent*/,
                                                const GuiServices& /*services*/,
                                                OpenRocketDocument& document)
{
    const DesignInformationEdit edit =
        next(makePrompt(Kind::DESIGN_INFORMATION, {}, {}), DesignInformationEdit());
    if (edit)
    {
        edit(document);
    }
}

std::optional<UserPrompts::IgnitionChoice> ScriptedUserPrompts::askIgnition(
    QWidget* /*parent*/, const IgnitionRequest& request)
{
    m_ignitionRequests.push_back(request);
    return next(makePrompt(Kind::IGNITION, {},
                           {request.configurationName, scopeName(request.initial.scope),
                            QtStrings::fromUtf8(QtRocket::name(request.initial.event)),
                            numberText(request.initial.delay)}),
                std::optional<IgnitionChoice>());
}

std::optional<UserPrompts::DeploymentChoice> ScriptedUserPrompts::askDeployment(
    QWidget* /*parent*/, const DeploymentRequest& request)
{
    m_deploymentRequests.push_back(request);
    const DeploymentConfiguration& deployment = request.initial.deployment;
    return next(
        makePrompt(Kind::DEPLOYMENT, {},
                   {request.configurationName, scopeName(request.initial.scope),
                    QtStrings::fromUtf8(deployEventName(deployment.getDeployEvent())),
                    numberText(deployment.getDeployAltitude()),
                    numberText(deployment.getDeployDelay()), booleanText(request.bottomStage)}),
        std::optional<DeploymentChoice>());
}

std::optional<UserPrompts::SeparationChoice> ScriptedUserPrompts::askSeparation(
    QWidget* /*parent*/, const SeparationRequest& request)
{
    m_separationRequests.push_back(request);
    const StageSeparationConfiguration& separation = request.initial.separation;
    return next(
        makePrompt(Kind::SEPARATION, {},
                   {request.configurationName, scopeName(request.initial.scope),
                    QtStrings::fromUtf8(separationEventName(separation.getSeparationEvent())),
                    numberText(separation.getSeparationAltitude()),
                    numberText(separation.getSeparationDelay())}),
        std::optional<SeparationChoice>());
}

UserPrompts::RenameConfigurationAnswer ScriptedUserPrompts::askRenameConfiguration(
    QWidget* parent, const RenameConfigurationRequest& request)
{
    const RenameScript script = next(makePrompt(Kind::RENAME_CONFIGURATION, {}, {request.name}),
                                     RenameScript{.answer = {}, .saveAsDefault = {}});
    for (const QString& name : script.saveAsDefault)
    {
        if (!request.saveAsDefault)
        {
            ADD_FAILURE() << "the script clicks Save as default, but the rename has no callback";
            break;
        }
        request.saveAsDefault(parent, name);
    }
    return script.answer;
}

std::optional<UserPrompts::MotorChoice> ScriptedUserPrompts::chooseMotor(
    QWidget* /*parent*/, const GuiServices& /*services*/, const MotorMount& mount,
    const FlightConfigurationId& configurationId)
{
    const RocketComponent& component = asComponent(mount);
    const MotorQuestion    question{.mountName       = QtStrings::fromUtf8(component.getName()),
                                    .mountId         = component.getId(),
                                    .configurationId = configurationId};
    m_motorQuestions.push_back(question);
    return next(makePrompt(Kind::MOTOR, {},
                           {question.mountName, QtStrings::fromUtf8(configurationId.toString())}),
                std::optional<MotorChoice>());
}

UserPrompts::PresetAnswer ScriptedUserPrompts::choosePreset(QWidget* /*parent*/,
                                                            const GuiServices& /*services*/,
                                                            const PresetRequest& request)
{
    m_presetRequests.push_back(request);
    const std::optional<ComponentPresetType> type = presetTypeOf(request.componentKind);
    return next(makePrompt(Kind::PRESET, {},
                           {QtStrings::fromUtf8(displayName(request.componentKind)),
                            type.has_value() ? QtStrings::fromUtf8(componentPresetTypeName(*type))
                                             : QStringLiteral("none"),
                            diameterText(request.foreDiameter), diameterText(request.aftDiameter),
                            booleanText(request.flippedNoseCone)}),
                PresetAnswer{});
}

UserPrompts::DeleteSimulationsAnswer ScriptedUserPrompts::askDeleteSimulations(QWidget* /*parent*/,
                                                                               std::size_t count)
{
    return next(makePrompt(Kind::DELETE_SIMULATIONS, {}, {QString::number(count)}),
                DeleteSimulationsAnswer{});
}

UserPrompts::RunSimulationsAnswer ScriptedUserPrompts::runSimulations(
    QWidget* parent, const RunSimulationsRequest& request)
{
    RunSimulationsQuestion question{.simulationNames = {},
                                    .window          = request.window,
                                    .document        = request.document,
                                    .executor        = request.executor};
    for (const std::shared_ptr<Simulation>& simulation : request.simulations)
    {
        question.simulationNames.append(simulation == nullptr
                                            ? QStringLiteral("<none>")
                                            : QtStrings::fromUtf8(simulation->getName()));
    }
    m_runSimulationsQuestions.push_back(question);
    m_prompts.push_back(makePrompt(Kind::RUN_SIMULATIONS, {}, question.simulationNames));
    if (!m_script.empty() && m_script.front().kind == Kind::RUN_SIMULATIONS)
    {
        const RunScript run = std::get<RunScript>(std::move(m_script.front().answer));
        m_script.pop_front();
        return run.action ? run.action(parent, request) : run.answer;
    }
    // Not scripted: the simulations run, through the request's executor (O-M4-8).
    return runScriptedBatch(*this, parent, request);
}

std::optional<UserPrompts::WindCsvImportSettings> ScriptedUserPrompts::askWindCsvImportSettings(
    QWidget* /*parent*/, const WindCsvImportSettings& initial)
{
    m_windCsvImportRequests.push_back(initial);
    return next(
        makePrompt(Kind::WIND_CSV_IMPORT_SETTINGS, {},
                   {booleanText(initial.hasHeader), initial.separator, initial.altitude.name,
                    initial.speed.name, initial.direction.name, initial.standardDeviation.name}),
        std::optional<WindCsvImportSettings>());
}

std::optional<QColor> ScriptedUserPrompts::askColor(QWidget* /*parent*/, const QColor& initial,
                                                    const QString& title)
{
    m_colorQuestions.push_back({.initial = initial, .title = title});
    return next(makePrompt(Kind::COLOR, title, {initial.name(QColor::HexArgb)}),
                std::optional<QColor>());
}

std::optional<UserPrompts::ScaleChoice> ScriptedUserPrompts::askScale(QWidget* /*parent*/,
                                                                      const ScaleRequest& request)
{
    m_scaleRequests.push_back(request);
    QStringList texts{scaleScopeName(request.initialScope), numberText(request.initialSize),
                      booleanText(request.scaleMassEnabled)};
    for (const ScaleScope scope : request.scopes)
    {
        texts.append(scaleScopeName(scope));
    }
    const std::optional<ScaleChoice> answer =
        next(makePrompt(Kind::SCALE, {}, texts), std::optional<ScaleChoice>());
    if (answer.has_value())
    {
        if (const QString impossible = impossibleScale(request, *answer); !impossible.isEmpty())
        {
            ADD_FAILURE() << "a scripted scale the dialog cannot give: "
                          << QtStrings::toUtf8(impossible);
            return std::nullopt;
        }
    }
    return answer;
}

std::optional<UserPrompts::CustomMaterialAnswer> ScriptedUserPrompts::askCustomMaterial(
    QWidget* /*parent*/, const CustomMaterialRequest& request)
{
    m_customMaterialRequests.push_back(request);
    const std::optional<Material::Type> type =
        request.material.has_value() ? std::optional(request.material->getType()) : std::nullopt;
    std::optional<CustomMaterialAnswer> answer = next(
        makePrompt(Kind::CUSTOM_MATERIAL, request.title,
                   {request.note,
                    request.material.has_value() ? QtStrings::fromUtf8(request.material->getName())
                                                 : QStringLiteral("none"),
                    materialTypeText(type), booleanText(request.copyTypeOnly),
                    optionalBooleanText(request.addToDatabase)}),
        std::optional<CustomMaterialAnswer>());
    if (answer.has_value())
    {
        if (const QString impossible = impossibleCustomMaterial(request, *answer);
            !impossible.isEmpty())
        {
            ADD_FAILURE() << "a scripted custom material the dialog cannot give: "
                          << QtStrings::toUtf8(impossible);
            return std::nullopt;
        }
    }
    return answer;
}

std::optional<UserPrompts::EditDecalAnswer> ScriptedUserPrompts::askEditDecal(
    QWidget* /*parent*/, const EditDecalRequest& request)
{
    m_editDecalRequests.push_back(request);
    std::optional<EditDecalAnswer> answer =
        next(makePrompt(Kind::EDIT_DECAL, {},
                        {booleanText(request.askForEditor), QString::number(request.usageCount)}),
             std::optional<EditDecalAnswer>());
    if (answer.has_value())
    {
        if (const QString impossible = impossibleEditDecal(request, *answer); !impossible.isEmpty())
        {
            ADD_FAILURE() << "a scripted decal edit the dialog cannot give: "
                          << QtStrings::toUtf8(impossible);
            return std::nullopt;
        }
    }
    return answer;
}

std::optional<UserPrompts::TextureCreationSettings> ScriptedUserPrompts::askTextureCreation(
    QWidget* /*parent*/, const TextureCreationRequest& request)
{
    m_textureCreationRequests.push_back(request);
    std::optional<TextureCreationSettings> answer =
        next(makePrompt(Kind::TEXTURE_CREATION, {},
                        {request.initial.fileName, numberText(request.initial.dpi),
                         booleanText(request.finSet)}),
             std::optional<TextureCreationSettings>());
    if (answer.has_value())
    {
        if (const QString impossible = impossibleTextureCreation(request, *answer);
            !impossible.isEmpty())
        {
            ADD_FAILURE() << "scripted texture settings the dialog cannot give: "
                          << QtStrings::toUtf8(impossible);
            return std::nullopt;
        }
    }
    return answer;
}

std::optional<std::vector<std::shared_ptr<DecalImage>>> ScriptedUserPrompts::askExportDecals(
    QWidget* /*parent*/, const ExportDecalsRequest& request)
{
    ExportDecalsQuestion question;
    for (const std::shared_ptr<DecalImage>& decal : request.decals)
    {
        question.decalNames.append(decal == nullptr ? QStringLiteral("<none>")
                                                    : QtStrings::fromUtf8(decal->getName()));
    }
    m_exportDecalsQuestions.push_back(question);
    const std::optional<QStringList> names = next(
        makePrompt(Kind::EXPORT_DECALS, {}, question.decalNames), std::optional<QStringList>());
    if (!names.has_value())
    {
        return std::nullopt;
    }
    return decalsNamed(request, *names);
}

UserPrompts::OverwriteChoice ScriptedUserPrompts::askOverwriteAll(QWidget* /*parent*/,
                                                                  const QString& fileName)
{
    return next(makePrompt(Kind::OVERWRITE_ALL, {}, {fileName}), OverwriteChoice::CANCEL);
}

std::optional<UserPrompts::CaptureDestination> ScriptedUserPrompts::askCaptureDestination(
    QWidget* /*parent*/)
{
    return next(makePrompt(Kind::CAPTURE_DESTINATION, {}, {}), std::optional<CaptureDestination>());
}

bool ScriptedUserPrompts::askOkCancel(QWidget* /*parent*/, const Question& question)
{
    return next(makePrompt(Kind::OK_CANCEL, question.title,
                           {severityName(question.severity), question.text}),
                false);
}

std::optional<UserPrompts::SvgExportChoice> ScriptedUserPrompts::askSvgExportOptions(
    QWidget* /*parent*/, const SvgExportOptionsRequest& request)
{
    m_svgExportOptionsQuestions.push_back({.offered          = request.offered,
                                           .initialSelection = request.initialSelection,
                                           .options          = request.options,
                                           .document         = request.document,
                                           .preferences      = request.preferences});
    std::optional<SvgExportChoice> answer =
        next(makePrompt(Kind::SVG_EXPORT_OPTIONS, {},
                        {QString::number(request.offered.size()),
                         QString::number(request.initialSelection.size())}),
             std::optional<SvgExportChoice>());
    if (!answer.has_value() || answer->componentIds.empty())
    {
        // Cancel, or the answer without a component that failed the test when it was scripted.
        return std::nullopt;
    }
    for (const Uuid& id : answer->componentIds)
    {
        if (std::ranges::find(request.offered, id) == request.offered.end())
        {
            ADD_FAILURE() << "the scripted SVG export names a component the dialog does not "
                             "offer: "
                          << id.toString();
            return std::nullopt;
        }
    }
    return answer;
}

UserPrompts::RockSimExportAnswer ScriptedUserPrompts::askRockSimExport(QWidget* /*parent*/)
{
    return next(makePrompt(Kind::ROCKSIM_EXPORT, {}, {}), RockSimExportAnswer{});
}

UserPrompts::MonteCarloRunsChoice ScriptedUserPrompts::askMonteCarloRuns(
    QWidget* /*parent*/, const MonteCarloRunsRequest& request)
{
    m_monteCarloRunsRequests.push_back(request);
    return next(
        makePrompt(Kind::MONTE_CARLO_RUNS, {},
                   request.simulations + QStringList{QString::number(request.dispersedRuns)}),
        MonteCarloRunsChoice::CANCEL);
}

void ScriptedUserPrompts::showMessage(QWidget* /*parent*/, const Message& message)
{
    QStringList texts{severityName(message.severity)};
    texts.append(message.lines);
    m_prompts.push_back(makePrompt(Kind::MESSAGE, message.title, texts));
}

void ScriptedUserPrompts::showWarnings(QWidget* /*parent*/, const WarningsMessage& message)
{
    QStringList texts = message.lines;
    texts.append(message.warnings);
    m_prompts.push_back(makePrompt(Kind::WARNINGS, message.title, texts));
}

void ScriptedUserPrompts::showErrorsAndWarnings(QWidget* /*parent*/,
                                                const ErrorsAndWarningsMessage& message)
{
    QStringList texts = message.lines;
    texts.append(message.errors);
    texts.append(message.warnings);
    m_prompts.push_back(makePrompt(Kind::ERRORS_AND_WARNINGS, message.title, texts));
}

void ScriptedUserPrompts::showDatabaseProblems(QWidget* /*parent*/,
                                               std::span<const DatabaseProblem> problems)
{
    QStringList texts;
    for (const DatabaseProblem& problem : problems)
    {
        m_databaseProblems.push_back(problem);
        texts.append(databaseKindName(problem.database));
        texts.append(QtStrings::fromPath(problem.file));
        texts.append(problem.message);
    }
    m_prompts.push_back(makePrompt(Kind::DATABASE_PROBLEMS, {}, texts));
}

UserPrompts::InternalErrorAnswer ScriptedUserPrompts::showInternalError(
    QWidget* /*parent*/, const Guard::Failure& failure)
{
    return next(makePrompt(Kind::INTERNAL_ERROR, {},
                           {failureKindName(failure.kind), failure.message, failure.context}),
                InternalErrorAnswer::CONTINUE);
}

void ScriptedUserPrompts::script(Kind kind, Answer answer)
{
    m_script.push_back(Scripted{.kind = kind, .answer = std::move(answer)});
}

template <class T>
T ScriptedUserPrompts::next(Prompt prompt, T cancel)
{
    const Kind kind = prompt.kind;
    m_prompts.push_back(std::move(prompt));
    if (m_script.empty())
    {
        ADD_FAILURE() << "unexpected " << kindName(kind)
                      << " question: the script has no answer left";
        return cancel;
    }
    if (m_script.front().kind != kind)
    {
        ADD_FAILURE() << "a " << kindName(kind)
                      << " question, but the script's next answer is to a "
                      << kindName(m_script.front().kind) << " question";
        return cancel;
    }
    T answer = std::get<T>(std::move(m_script.front().answer));
    m_script.pop_front();
    return answer;
}

}  // namespace QtRocket::Gui::Test
