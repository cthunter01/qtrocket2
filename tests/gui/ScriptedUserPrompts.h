#pragma once

#include <cstddef>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include <QColor>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/util/Uuid.h"

class QObject;
class QWidget;

namespace QtRocket
{
class DecalImage;
class MotorMount;
class OpenRocketDocument;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class GuiServices;
class SimulationExecutor;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The UserPrompts of the tests: every question is answered from a script the test writes
/// beforehand, in the order the questions come, and every question and message is recorded.
/// A question the script has no answer for, or an answer of another kind than the question,
/// fails the test and gives the cancelling answer (Cancel, No, no file), so that no test can hang
/// on a dialog or go on with an answer it did not mean; an answer left unused when the double
/// is destroyed fails the test too. Messages need no answer.
///
/// The questions of Milestone 3 are answered in the same way: the value dialogs (ignition,
/// deployment, separation: a choice, or nullopt for Cancel), the rename (with "Save as default"
/// clicks before the answer), the motor chooser (a motor, or nullopt for Cancel) and the parts
/// library (a preset, none, or closed without a choice); the database load problems are a
/// message. Their requests are kept as values (the motor chooser's mount by its name and id).
///
/// The questions of Milestone 4 too: the deletion of simulations (an answer), the CSV import
/// settings and the colour (a value, or nullopt for Cancel), and the run dialog. The run dialog is
/// no question that needs a script: unless the script's next answer is one of the run dialog's,
/// the simulations really run, as the run dialog runs them (O-M4-8): the run dialog's batch
/// (SimulationBatch) of the request, through the request's executor, with its failures shown
/// through this double (recorded as messages), and the answer is how the batch ended. The tests'
/// executor (ManualSimulationExecutor) runs the jobs in the next turn of the event loop in its
/// IMMEDIATE mode (the double waits for them in the event loop), at once in its STEPPED mode
/// (runAll()), and never in its NEVER mode, which fails the test (the batch is cancelled); a
/// request without a document, an executor or a simulation fails the test and answers a cancelled
/// batch. A script answers the run dialog with how it ended, without running anything
/// (answerRunSimulations(): a run the test cancels, or one that must not run), or with an action
/// of the test that is given the request (answerRunSimulationsWith()). Their requests are kept as
/// values (the simulations of a run by their names).
///
/// The questions of Milestone 5 too: the scale dialog, the custom material, the decal editor's
/// dialog, the texture creation and the capture's destination (a value, or nullopt for Cancel),
/// the decals to export (by their names, picked from the request's decals in the scripted order),
/// the multi-decal export's "Overwrite all" and the OK/Cancel question. An answer the dialog of
/// the request could not give (a scope it does not offer, a material of another type than the
/// one it shows, an editor chosen in a dialog that does not ask for one, ...) fails the test.
/// Their requests are kept as values (the decals by their names).
///
/// From Milestone 7, a save's answer with CSV options its question could not give fails the test
/// too: CSV options to a save that asks none, or another number of ticks than the comment
/// options the request's panel shows (SaveFileRequest::csvCommentOptions; the optimizer's Save
/// path).
///
/// The questions of Milestone 8 too: the RockSim export's warning (whether to export, and its box),
/// the Monte Carlo analyses a printed report lacks (a choice; its request is kept) and the SVG
/// export's options and components (a choice, or nullopt
/// for Cancel). An answer the SVG export's dialog could not give fails the test: one without a
/// component (its OK refuses none) and one with a component the request does not offer. Its
/// request is kept as values (the components by their ids).
class ScriptedUserPrompts final : public UserPrompts
{
public:
    /// What was asked or shown.
    enum class Kind
    {
        INSERT_POSITION,
        DISCARD_CHANGES,
        SAVE_CHANGES,
        OVERWRITE,
        STORAGE_OPTIONS,
        YES_NO,
        DECAL_FILE,
        OPEN_FILES,
        SAVE_FILE,
        DESIGN_INFORMATION,
        MESSAGE,
        WARNINGS,
        ERRORS_AND_WARNINGS,
        INTERNAL_ERROR,
        IGNITION,
        DEPLOYMENT,
        SEPARATION,
        RENAME_CONFIGURATION,
        MOTOR,
        PRESET,
        DATABASE_PROBLEMS,
        DELETE_SIMULATIONS,
        RUN_SIMULATIONS,
        WIND_CSV_IMPORT_SETTINGS,
        COLOR,
        SCALE,
        CUSTOM_MATERIAL,
        EDIT_DECAL,
        TEXTURE_CREATION,
        EXPORT_DECALS,
        OVERWRITE_ALL,
        CAPTURE_DESTINATION,
        OK_CANCEL,
        SVG_EXPORT_OPTIONS,
        ROCKSIM_EXPORT,
        MONTE_CARLO_RUNS,
    };

    /// One question or message, as the code under test asked it.
    struct Prompt
    {
        Kind    kind;
        QString title;
        /// The question's texts: the design's or the file's name, the message lines and
        /// warnings, the request's name filters, ...; the name of the question's enum constant
        /// for the fixed questions.
        QStringList texts;
    };

    /// What editDesignInformation() does with the document (the user's edits); nothing by
    /// default.
    using DesignInformationEdit = std::function<void(OpenRocketDocument&)>;

    /// A question of chooseMotor(), as it was asked: the mount (its name and its component id,
    /// so that nothing keeps a pointer to it) and the flight configuration.
    struct MotorQuestion
    {
        QString               mountName;
        Uuid                  mountId;
        FlightConfigurationId configurationId;
    };

    /// A question of runSimulations(), as it was asked: the simulations by their names (so that
    /// nothing keeps them), the window, the document and the executor, only to compare.
    struct RunSimulationsQuestion
    {
        QStringList               simulationNames;
        const QObject*            window   = nullptr;
        const OpenRocketDocument* document = nullptr;
        const SimulationExecutor* executor = nullptr;
    };

    /// What runSimulations() does with the request when the script says so: the test's own run
    /// of the simulations (through the request's executor), which answers how it ended.
    using RunSimulationsAction =
        std::function<RunSimulationsAnswer(QWidget* parent, const RunSimulationsRequest& request)>;

    /// A question of askColor(), as it was asked.
    struct ColorQuestion
    {
        QColor  initial;
        QString title;
    };

    /// A question of askExportDecals(), as it was asked: the decals by their names, in order (so
    /// that nothing keeps them).
    struct ExportDecalsQuestion
    {
        QStringList decalNames;
    };

    /// A question of askSvgExportOptions(), as it was asked: the components offered and those
    /// selected at first by their ids, in the request's order, and the options, by value (so that
    /// nothing keeps a component); the document and the preferences only to compare.
    struct SvgExportOptionsQuestion
    {
        std::vector<Uuid>         offered;
        std::vector<Uuid>         initialSelection;
        SvgExportOptions          options;
        const OpenRocketDocument* document;
        const Preferences*        preferences;
    };

    ScriptedUserPrompts() = default;
    ~ScriptedUserPrompts() override;
    ScriptedUserPrompts(const ScriptedUserPrompts&)            = delete;
    ScriptedUserPrompts& operator=(const ScriptedUserPrompts&) = delete;
    ScriptedUserPrompts(ScriptedUserPrompts&&)                 = delete;
    ScriptedUserPrompts& operator=(ScriptedUserPrompts&&)      = delete;

    // The script: the answer of the next question of that kind, in order.
    void answerInsertPosition(InsertPositionAnswer answer);
    void answerDiscardChanges(DiscardAnswer answer);
    void answerSaveChanges(SaveChangesAnswer answer);
    void answerOverwrite(bool overwrite);
    void answerStorageOptions(std::optional<bool> saveSimulationData);
    void answerYesNo(bool yes);
    void answerDecalFile(std::optional<OpenFileAnswer> answer);
    void answerOpenFiles(std::optional<OpenFileAnswer> answer);
    void answerSaveFile(std::optional<SaveFileAnswer> answer);
    void answerDesignInformation(DesignInformationEdit edit = {});
    void answerInternalError(InternalErrorAnswer answer);
    /// nullopt answers Cancel.
    void answerIgnition(std::optional<IgnitionChoice> answer);
    void answerDeployment(std::optional<DeploymentChoice> answer);
    void answerSeparation(std::optional<SeparationChoice> answer);
    /// Clicks "Save as default" with each of @p saveAsDefault (the text field's text then) in
    /// order, through the request's callback (given the question's parent as the dialog), and
    /// then answers @p answer.
    void answerRenameConfiguration(RenameConfigurationAnswer answer,
                                   QStringList               saveAsDefault = {});
    /// nullopt answers Cancel; a choice needs a motor (a test failure otherwise).
    void answerMotor(std::optional<MotorChoice> answer);
    /// A CHOSEN answer needs a preset and the others none (a test failure otherwise).
    void answerPreset(PresetAnswer answer);
    void answerDeleteSimulations(DeleteSimulationsAnswer answer);
    /// The run dialog ends as @p answer says, and nothing runs.
    void answerRunSimulations(RunSimulationsAnswer answer);
    /// The run dialog is @p action (not empty: a test failure otherwise), with the question's
    /// parent and request; it answers what @p action returns.
    void answerRunSimulationsWith(RunSimulationsAction action);
    /// nullopt answers Cancel; settings need a unit in each column (a test failure otherwise).
    void answerWindCsvImportSettings(std::optional<WindCsvImportSettings> answer);
    /// nullopt answers Cancel.
    void answerColor(std::optional<QColor> answer);
    /// nullopt answers Cancel; a multiplier outside the dialog's range fails the test, and so
    /// does, when asked, a scope the request does not offer.
    void answerScale(std::optional<ScaleChoice> answer);
    /// nullopt answers Cancel; an empty (trimmed) name, a negative density or shear modulus or a
    /// CUSTOM type fails the test, and so do, when asked, another type than the request's
    /// material's and a ticked "Add to database" without the box.
    void answerCustomMaterial(std::optional<CustomMaterialAnswer> answer);
    /// nullopt answers Cancel; when asked, "all" (editOne false) for a decal used once fails the
    /// test, and so does an editor chosen (a command line, "Command Line" or "Always use these
    /// settings") in a dialog that does not ask for one.
    void answerEditDecal(std::optional<EditDecalAnswer> answer);
    /// nullopt answers Cancel; a resolution outside 10 to 2000 or an outline width outside 0 to
    /// 50 fails the test, and so does, when asked, an outline drawn for a component that is no
    /// fin set.
    void answerTextureCreation(std::optional<TextureCreationSettings> answer);
    /// OK with the decals of the request named @p decalNames, in that order (none fails the test,
    /// as the dialog's OK refuses none; and so does, when asked, a name the request does not
    /// have); nullopt answers Cancel.
    void answerExportDecals(std::optional<QStringList> decalNames);
    void answerOverwriteAll(OverwriteChoice answer);
    /// nullopt answers Escape.
    void answerCaptureDestination(std::optional<CaptureDestination> answer);
    void answerOkCancel(bool ok);
    /// OK with the options and the components of @p answer, in its order (no component fails the
    /// test, as the dialog's OK refuses none; and so does, when asked, a component the request
    /// does not offer); nullopt answers Cancel.
    void answerSvgExportOptions(std::optional<SvgExportChoice> answer);
    /// OK (@p exportDesign) or Cancel, with "Do not show this dialog again" ticked or not.
    void answerRockSimExport(bool exportDesign, bool doNotAskAgain = false);
    void answerMonteCarloRuns(MonteCarloRunsChoice answer);

    /// Every question and message so far, in order.
    [[nodiscard]] const std::vector<Prompt>& prompts() const noexcept { return m_prompts; }
    /// The requests of askOpenFiles() and askSaveFile() so far, in order.
    [[nodiscard]] const std::vector<OpenFileRequest>& openFileRequests() const noexcept
    {
        return m_openFileRequests;
    }
    [[nodiscard]] const std::vector<SaveFileRequest>& saveFileRequests() const noexcept
    {
        return m_saveFileRequests;
    }
    /// The requests of the Milestone 3 questions so far, each kind in order.
    [[nodiscard]] const std::vector<IgnitionRequest>& ignitionRequests() const noexcept
    {
        return m_ignitionRequests;
    }
    [[nodiscard]] const std::vector<DeploymentRequest>& deploymentRequests() const noexcept
    {
        return m_deploymentRequests;
    }
    [[nodiscard]] const std::vector<SeparationRequest>& separationRequests() const noexcept
    {
        return m_separationRequests;
    }
    [[nodiscard]] const std::vector<MotorQuestion>& motorQuestions() const noexcept
    {
        return m_motorQuestions;
    }
    [[nodiscard]] const std::vector<PresetRequest>& presetRequests() const noexcept
    {
        return m_presetRequests;
    }
    /// The problems of every showDatabaseProblems() so far, in order.
    [[nodiscard]] const std::vector<DatabaseProblem>& databaseProblems() const noexcept
    {
        return m_databaseProblems;
    }
    /// The requests of the Milestone 4 questions so far, each kind in order.
    [[nodiscard]] const std::vector<RunSimulationsQuestion>& runSimulationsQuestions()
        const noexcept
    {
        return m_runSimulationsQuestions;
    }
    [[nodiscard]] const std::vector<WindCsvImportSettings>& windCsvImportRequests() const noexcept
    {
        return m_windCsvImportRequests;
    }
    [[nodiscard]] const std::vector<ColorQuestion>& colorQuestions() const noexcept
    {
        return m_colorQuestions;
    }
    /// The requests of the Milestone 5 questions so far, each kind in order.
    [[nodiscard]] const std::vector<ScaleRequest>& scaleRequests() const noexcept
    {
        return m_scaleRequests;
    }
    [[nodiscard]] const std::vector<CustomMaterialRequest>& customMaterialRequests() const noexcept
    {
        return m_customMaterialRequests;
    }
    [[nodiscard]] const std::vector<EditDecalRequest>& editDecalRequests() const noexcept
    {
        return m_editDecalRequests;
    }
    [[nodiscard]] const std::vector<TextureCreationRequest>& textureCreationRequests()
        const noexcept
    {
        return m_textureCreationRequests;
    }
    [[nodiscard]] const std::vector<ExportDecalsQuestion>& exportDecalsQuestions() const noexcept
    {
        return m_exportDecalsQuestions;
    }
    /// The requests of the Milestone 8 questions so far, each kind in order.
    [[nodiscard]] const std::vector<SvgExportOptionsQuestion>& svgExportOptionsQuestions()
        const noexcept
    {
        return m_svgExportOptionsQuestions;
    }
    [[nodiscard]] const std::vector<MonteCarloRunsRequest>& monteCarloRunsRequests() const noexcept
    {
        return m_monteCarloRunsRequests;
    }
    /// The answers of the script not asked for yet.
    [[nodiscard]] std::size_t unusedAnswers() const noexcept { return m_script.size(); }

    /// The name of @p kind ("SAVE_CHANGES").
    [[nodiscard]] static std::string_view kindName(Kind kind);

    [[nodiscard]] InsertPositionAnswer askInsertPosition(QWidget*               parent,
                                                         InsertPositionQuestion question) override;
    [[nodiscard]] DiscardAnswer        askDiscardChanges(QWidget*        parent,
                                                         DiscardQuestion question) override;
    [[nodiscard]] SaveChangesAnswer    askSaveChanges(QWidget*       parent,
                                                      const QString& designName) override;
    [[nodiscard]] bool askOverwrite(QWidget* parent, const QString& fileName) override;
    [[nodiscard]] std::optional<bool> askStorageOptions(QWidget* parent,
                                                        bool     saveSimulationData) override;
    [[nodiscard]] bool                askYesNo(QWidget* parent, const Question& question) override;
    [[nodiscard]] std::optional<OpenFileAnswer> askDecalFile(
        QWidget* parent, const QString& message, const std::filesystem::path& directory) override;
    [[nodiscard]] std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* parent, const OpenFileRequest& request) override;
    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(
        QWidget* parent, const SaveFileRequest& request) override;
    void editDesignInformation(QWidget* parent, const GuiServices& services,
                               OpenRocketDocument& document) override;
    /// Recorded with the configuration's name, the scope, the event and the delay as the texts.
    [[nodiscard]] std::optional<IgnitionChoice> askIgnition(
        QWidget* parent, const IgnitionRequest& request) override;
    /// Recorded with the configuration's name, the scope, the event, the altitude, the delay
    /// and whether the device is in the bottom stage ("true", "false") as the texts.
    [[nodiscard]] std::optional<DeploymentChoice> askDeployment(
        QWidget* parent, const DeploymentRequest& request) override;
    /// Recorded with the configuration's name, the scope, the event, the altitude and the delay
    /// as the texts.
    [[nodiscard]] std::optional<SeparationChoice> askSeparation(
        QWidget* parent, const SeparationRequest& request) override;
    /// Recorded with the name as the text; the cancelling answer is CANCEL.
    [[nodiscard]] RenameConfigurationAnswer askRenameConfiguration(
        QWidget* parent, const RenameConfigurationRequest& request) override;
    /// Recorded with the mount's name and the configuration's id as the texts.
    [[nodiscard]] std::optional<MotorChoice> chooseMotor(
        QWidget* parent, const GuiServices& services, const MotorMount& mount,
        const FlightConfigurationId& configurationId) override;
    /// Recorded with the component's English name, the preset type, the two diameters ("none"
    /// without one) and whether the nose cone is flipped as the texts; the cancelling answer is
    /// CLOSED.
    [[nodiscard]] PresetAnswer choosePreset(QWidget* parent, const GuiServices& services,
                                            const PresetRequest& request) override;
    /// Recorded with the count as the text; the cancelling answer neither confirms nor ticks.
    [[nodiscard]] DeleteSimulationsAnswer askDeleteSimulations(QWidget*    parent,
                                                               std::size_t count) override;
    /// Recorded with the simulations' names as the texts; without a scripted answer, the
    /// simulations run (see the class comment).
    [[nodiscard]] RunSimulationsAnswer runSimulations(
        QWidget* parent, const RunSimulationsRequest& request) override;
    /// Recorded with the header row ("true", "false"), the separator and the four columns' names
    /// as the texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<WindCsvImportSettings> askWindCsvImportSettings(
        QWidget* parent, const WindCsvImportSettings& initial) override;
    /// Recorded with the title as the title and the initial colour (QColor::name(HexArgb)) as the
    /// text; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<QColor> askColor(QWidget* parent, const QColor& initial,
                                                 const QString& title) override;
    /// Recorded with the initial scope, the initial size, whether masses can be scaled ("true",
    /// "false") and the scopes offered as the texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<ScaleChoice> askScale(QWidget*            parent,
                                                      const ScaleRequest& request) override;
    /// Recorded with the title as the title and the note, the material's name ("none" without
    /// one), its type ("none"), whether only the type is copied and the box's start ("none",
    /// "true", "false") as the texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<CustomMaterialAnswer> askCustomMaterial(
        QWidget* parent, const CustomMaterialRequest& request) override;
    /// Recorded with whether the dialog asks for the editor and the usage count as the texts; the
    /// cancelling answer is nullopt.
    [[nodiscard]] std::optional<EditDecalAnswer> askEditDecal(
        QWidget* parent, const EditDecalRequest& request) override;
    /// Recorded with the initial file name, resolution and whether the component is a fin set as
    /// the texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<TextureCreationSettings> askTextureCreation(
        QWidget* parent, const TextureCreationRequest& request) override;
    /// Recorded with the decals' names as the texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<std::vector<std::shared_ptr<DecalImage>>> askExportDecals(
        QWidget* parent, const ExportDecalsRequest& request) override;
    /// Recorded with the file's name as the text; the cancelling answer is CANCEL.
    [[nodiscard]] OverwriteChoice askOverwriteAll(QWidget*       parent,
                                                  const QString& fileName) override;
    /// Recorded without texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<CaptureDestination> askCaptureDestination(QWidget* parent) override;
    /// Recorded as askYesNo(): the title, and the severity and the text as the texts; the
    /// cancelling answer is false (Cancel).
    [[nodiscard]] bool askOkCancel(QWidget* parent, const Question& question) override;
    /// Recorded with the numbers of the components offered and of those selected at first as the
    /// texts; the cancelling answer is nullopt.
    [[nodiscard]] std::optional<SvgExportChoice> askSvgExportOptions(
        QWidget* parent, const SvgExportOptionsRequest& request) override;
    [[nodiscard]] RockSimExportAnswer askRockSimExport(QWidget* parent) override;
    /// Recorded with the simulations' names and then the number of dispersed runs as the texts; the
    /// cancelling answer is CANCEL.
    [[nodiscard]] MonteCarloRunsChoice askMonteCarloRuns(
        QWidget* parent, const MonteCarloRunsRequest& request) override;
    void showMessage(QWidget* parent, const Message& message) override;
    void showWarnings(QWidget* parent, const WarningsMessage& message) override;
    /// Recorded with the lines, then the errors, then the warnings as the texts.
    void showErrorsAndWarnings(QWidget* parent, const ErrorsAndWarningsMessage& message) override;
    /// Recorded with the failure's kind (BUG, EXCEPTION, UNKNOWN, ERROR_CONDITION), its message
    /// and its context as the texts; the cancelling answer is CONTINUE.
    /// Recorded with the database ("THRUST_CURVES", "COMPONENT_PRESETS"), the file and the
    /// message of each problem as the texts.
    void showDatabaseProblems(QWidget* parent, std::span<const DatabaseProblem> problems) override;
    [[nodiscard]] InternalErrorAnswer showInternalError(QWidget*              parent,
                                                        const Guard::Failure& failure) override;

    /// The name of @p scope ("ALL_CONFIGURATIONS").
    [[nodiscard]] static QString scopeName(ConfigurationScope scope);
    /// The name of @p scope ("SELECTION").
    [[nodiscard]] static QString scaleScopeName(ScaleScope scope);

private:
    /// A scripted rename: the "Save as default" clicks, then the answer.
    struct RenameScript
    {
        RenameConfigurationAnswer answer;
        QStringList               saveAsDefault;
    };

    /// A scripted run dialog: the test's action, or without one the answer.
    struct RunScript
    {
        RunSimulationsAnswer answer;
        RunSimulationsAction action;
    };

    using Answer = std::variant<
        InsertPositionAnswer, DiscardAnswer, SaveChangesAnswer, bool, std::optional<bool>,
        std::optional<OpenFileAnswer>, std::optional<SaveFileAnswer>, DesignInformationEdit,
        InternalErrorAnswer, std::optional<IgnitionChoice>, std::optional<DeploymentChoice>,
        std::optional<SeparationChoice>, RenameScript, std::optional<MotorChoice>, PresetAnswer,
        DeleteSimulationsAnswer, RunScript, std::optional<WindCsvImportSettings>,
        std::optional<QColor>, std::optional<ScaleChoice>, std::optional<CustomMaterialAnswer>,
        std::optional<EditDecalAnswer>, std::optional<TextureCreationSettings>,
        std::optional<QStringList>, OverwriteChoice, std::optional<CaptureDestination>,
        std::optional<SvgExportChoice>, RockSimExportAnswer, MonteCarloRunsChoice>;

    struct Scripted
    {
        Kind   kind;
        Answer answer;
    };

    [[nodiscard]] static Prompt makePrompt(Kind kind, QString title, QStringList texts);
    void                        script(Kind kind, Answer answer);
    /// Records the question and returns the script's next answer, or @p cancel when the script
    /// has none of this kind (a test failure).
    template <class T>
    [[nodiscard]] T next(Prompt prompt, T cancel);

    std::deque<Scripted>                  m_script;
    std::vector<Prompt>                   m_prompts;
    std::vector<OpenFileRequest>          m_openFileRequests;
    std::vector<SaveFileRequest>          m_saveFileRequests;
    std::vector<IgnitionRequest>          m_ignitionRequests;
    std::vector<DeploymentRequest>        m_deploymentRequests;
    std::vector<SeparationRequest>        m_separationRequests;
    std::vector<MotorQuestion>            m_motorQuestions;
    std::vector<PresetRequest>            m_presetRequests;
    std::vector<DatabaseProblem>          m_databaseProblems;
    std::vector<RunSimulationsQuestion>   m_runSimulationsQuestions;
    std::vector<WindCsvImportSettings>    m_windCsvImportRequests;
    std::vector<ColorQuestion>            m_colorQuestions;
    std::vector<ScaleRequest>             m_scaleRequests;
    std::vector<CustomMaterialRequest>    m_customMaterialRequests;
    std::vector<EditDecalRequest>         m_editDecalRequests;
    std::vector<TextureCreationRequest>   m_textureCreationRequests;
    std::vector<ExportDecalsQuestion>     m_exportDecalsQuestions;
    std::vector<SvgExportOptionsQuestion> m_svgExportOptionsQuestions;
    std::vector<MonteCarloRunsRequest>    m_monteCarloRunsRequests;
};

}  // namespace QtRocket::Gui::Test
