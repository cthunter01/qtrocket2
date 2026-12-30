#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <QColor>
#include <QString>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"

class QWidget;

namespace QtRocket
{
class DecalImage;
class FlightConfigurationId;
class MotorMount;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// A UserPrompts that passes every question and message on to another one (a test's
/// ScriptedUserPrompts), the base of a test double that does something of its own in one
/// question: it derives from this one and overrides that question (a question that runs an event
/// loop, as a modal dialog does, in which the test closes a window).
class ForwardingUserPrompts : public UserPrompts
{
public:
    explicit ForwardingUserPrompts(UserPrompts& delegate) noexcept : m_delegate(&delegate) { }

    /// The prompts every question goes to.
    [[nodiscard]] UserPrompts& delegate() const noexcept { return *m_delegate; }

    [[nodiscard]] InsertPositionAnswer askInsertPosition(QWidget*               parent,
                                                         InsertPositionQuestion question) override
    {
        return m_delegate->askInsertPosition(parent, question);
    }
    [[nodiscard]] DiscardAnswer askDiscardChanges(QWidget*        parent,
                                                  DiscardQuestion question) override
    {
        return m_delegate->askDiscardChanges(parent, question);
    }
    [[nodiscard]] SaveChangesAnswer askSaveChanges(QWidget*       parent,
                                                   const QString& designName) override
    {
        return m_delegate->askSaveChanges(parent, designName);
    }
    [[nodiscard]] bool askOverwrite(QWidget* parent, const QString& fileName) override
    {
        return m_delegate->askOverwrite(parent, fileName);
    }
    [[nodiscard]] std::optional<bool> askStorageOptions(QWidget* parent,
                                                        bool     saveSimulationData) override
    {
        return m_delegate->askStorageOptions(parent, saveSimulationData);
    }
    [[nodiscard]] bool askYesNo(QWidget* parent, const Question& question) override
    {
        return m_delegate->askYesNo(parent, question);
    }
    [[nodiscard]] std::optional<OpenFileAnswer> askDecalFile(
        QWidget* parent, const QString& message, const std::filesystem::path& directory) override
    {
        return m_delegate->askDecalFile(parent, message, directory);
    }
    [[nodiscard]] std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* parent, const OpenFileRequest& request) override
    {
        return m_delegate->askOpenFiles(parent, request);
    }
    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(QWidget*               parent,
                                                            const SaveFileRequest& request) override
    {
        return m_delegate->askSaveFile(parent, request);
    }
    void editDesignInformation(QWidget* parent, const GuiServices& services,
                               OpenRocketDocument& document) override
    {
        m_delegate->editDesignInformation(parent, services, document);
    }
    [[nodiscard]] std::optional<IgnitionChoice> askIgnition(QWidget*               parent,
                                                            const IgnitionRequest& request) override
    {
        return m_delegate->askIgnition(parent, request);
    }
    [[nodiscard]] std::optional<DeploymentChoice> askDeployment(
        QWidget* parent, const DeploymentRequest& request) override
    {
        return m_delegate->askDeployment(parent, request);
    }
    [[nodiscard]] std::optional<SeparationChoice> askSeparation(
        QWidget* parent, const SeparationRequest& request) override
    {
        return m_delegate->askSeparation(parent, request);
    }
    [[nodiscard]] RenameConfigurationAnswer askRenameConfiguration(
        QWidget* parent, const RenameConfigurationRequest& request) override
    {
        return m_delegate->askRenameConfiguration(parent, request);
    }
    [[nodiscard]] std::optional<MotorChoice> chooseMotor(
        QWidget* parent, const GuiServices& services, const MotorMount& mount,
        const FlightConfigurationId& configurationId) override
    {
        return m_delegate->chooseMotor(parent, services, mount, configurationId);
    }
    [[nodiscard]] PresetAnswer choosePreset(QWidget* parent, const GuiServices& services,
                                            const PresetRequest& request) override
    {
        return m_delegate->choosePreset(parent, services, request);
    }
    [[nodiscard]] DeleteSimulationsAnswer askDeleteSimulations(QWidget*    parent,
                                                               std::size_t count) override
    {
        return m_delegate->askDeleteSimulations(parent, count);
    }
    [[nodiscard]] RunSimulationsAnswer runSimulations(QWidget*                     parent,
                                                      const RunSimulationsRequest& request) override
    {
        return m_delegate->runSimulations(parent, request);
    }
    [[nodiscard]] std::optional<WindCsvImportSettings> askWindCsvImportSettings(
        QWidget* parent, const WindCsvImportSettings& initial) override
    {
        return m_delegate->askWindCsvImportSettings(parent, initial);
    }
    [[nodiscard]] std::optional<QColor> askColor(QWidget* parent, const QColor& initial,
                                                 const QString& title) override
    {
        return m_delegate->askColor(parent, initial, title);
    }
    [[nodiscard]] std::optional<ScaleChoice> askScale(QWidget*            parent,
                                                      const ScaleRequest& request) override
    {
        return m_delegate->askScale(parent, request);
    }
    [[nodiscard]] std::optional<CustomMaterialAnswer> askCustomMaterial(
        QWidget* parent, const CustomMaterialRequest& request) override
    {
        return m_delegate->askCustomMaterial(parent, request);
    }
    [[nodiscard]] std::optional<EditDecalAnswer> askEditDecal(
        QWidget* parent, const EditDecalRequest& request) override
    {
        return m_delegate->askEditDecal(parent, request);
    }
    [[nodiscard]] std::optional<TextureCreationSettings> askTextureCreation(
        QWidget* parent, const TextureCreationRequest& request) override
    {
        return m_delegate->askTextureCreation(parent, request);
    }
    [[nodiscard]] std::optional<std::vector<std::shared_ptr<DecalImage>>> askExportDecals(
        QWidget* parent, const ExportDecalsRequest& request) override
    {
        return m_delegate->askExportDecals(parent, request);
    }
    [[nodiscard]] OverwriteChoice askOverwriteAll(QWidget* parent, const QString& fileName) override
    {
        return m_delegate->askOverwriteAll(parent, fileName);
    }
    [[nodiscard]] std::optional<CaptureDestination> askCaptureDestination(QWidget* parent) override
    {
        return m_delegate->askCaptureDestination(parent);
    }
    [[nodiscard]] bool askOkCancel(QWidget* parent, const Question& question) override
    {
        return m_delegate->askOkCancel(parent, question);
    }
    [[nodiscard]] std::optional<SvgExportChoice> askSvgExportOptions(
        QWidget* parent, const SvgExportOptionsRequest& request) override
    {
        return m_delegate->askSvgExportOptions(parent, request);
    }
    [[nodiscard]] RockSimExportAnswer askRockSimExport(QWidget* parent) override
    {
        return m_delegate->askRockSimExport(parent);
    }
    [[nodiscard]] MonteCarloRunsChoice askMonteCarloRuns(
        QWidget* parent, const MonteCarloRunsRequest& request) override
    {
        return m_delegate->askMonteCarloRuns(parent, request);
    }
    void showMessage(QWidget* parent, const Message& message) override
    {
        m_delegate->showMessage(parent, message);
    }
    void showWarnings(QWidget* parent, const WarningsMessage& message) override
    {
        m_delegate->showWarnings(parent, message);
    }
    void showErrorsAndWarnings(QWidget* parent, const ErrorsAndWarningsMessage& message) override
    {
        m_delegate->showErrorsAndWarnings(parent, message);
    }
    void showDatabaseProblems(QWidget* parent, std::span<const DatabaseProblem> problems) override
    {
        m_delegate->showDatabaseProblems(parent, problems);
    }
    [[nodiscard]] InternalErrorAnswer showInternalError(QWidget*              parent,
                                                        const Guard::Failure& failure) override
    {
        return m_delegate->showInternalError(parent, failure);
    }

private:
    UserPrompts* m_delegate;
};

/// @p services with the questions of @p prompts (GuiServices::withPrompts(): everything else of
/// @p services, the simulations' services and the start's data included).
[[nodiscard]] inline GuiServices withPrompts(const GuiServices& services, UserPrompts& prompts)
{
    return services.withPrompts(prompts);
}

}  // namespace QtRocket::Gui::Test
