#include "QtRocket/gui/app/ApplicationContext.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QWidget>

#include "QtRocket/file/motor/MotorDatabaseLoader.h"
#include "QtRocket/file/preset/ComponentPresetDatabaseLoader.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/app/MotorDatabaseMetadataIO.h"
#include "QtRocket/gui/dialogs/plot/SimulationPlotDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationConfigDialog.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/PollingSimulationExecutor.h"
#include "QtRocket/gui/util/PreferencesOpener.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// @p object, which must not be null (before the services take a reference to it).
template <class T>
[[nodiscard]] std::unique_ptr<T> nonNull(std::unique_ptr<T> object)
{
    QTROCKET_ASSERT(object != nullptr);
    return object;
}

/// Makes @p directory, the default directory of the user's files of the preference @p key, when
/// the preference is unset (the mkdirs() of OpenRocket's getters); a directory that cannot be made
/// is left.
void makeDefaultDirectory(const Preferences& preferences, std::string_view key,
                          const std::optional<std::filesystem::path>& directory)
{
    if (!directory.has_value() || preferences.get(key).has_value())
    {
        return;
    }
    std::error_code error;
    static_cast<void>(std::filesystem::create_directories(*directory, error));
}

/// The user's files of the preference @p key, whose default directory is @p defaultDirectory:
/// none when the preference is unset and there is no default directory, else what @p readFiles
/// reads (Preferences::getUserThrustCurveFiles() or getUserComponentPresetFiles()).
template <class ReadFiles>
[[nodiscard]] std::vector<std::filesystem::path> userFiles(
    const Preferences& preferences, std::string_view key,
    const std::optional<std::filesystem::path>& defaultDirectory, const ReadFiles& readFiles)
{
    if (!defaultDirectory.has_value() && !preferences.get(key).has_value())
    {
        return {};
    }
    return readFiles(defaultDirectory.value_or(std::filesystem::path()));
}

/// The application's simulation dialogs over the context's services: the settings dialog
/// (SimulationConfigDialog::edit(), modal to the window of its parent), the plot dialog
/// (SimulationPlotDialog::showPlot()) and the Monte Carlo setup dialog
/// (LandingDispersionDialog::showDialog(), a child of the window of its parent).
class ApplicationSimulationDialogs final : public SimulationDialogs
{
public:
    /// The dialogs asking their questions through @p services, which outlive them.
    explicit ApplicationSimulationDialogs(const GuiServices& services) : m_services(&services) { }

    void editSimulations(QWidget* parent, OpenRocketDocument& document,
                         const EditRequest& request) override
    {
        SimulationConfigDialog::edit(parent, *m_services, document, request);
    }

    void plotSimulation(QWidget* parent, std::shared_ptr<Simulation> simulation,
                        const SimulationPlotConfiguration& configuration) override
    {
        QTROCKET_ASSERT(parent != nullptr);
        QTROCKET_ASSERT(simulation != nullptr);
        static_cast<void>(
            SimulationPlotDialog::showPlot(*m_services, *simulation, configuration, *parent));
    }

    void showLandingDispersion(QWidget* parent, const LandingDispersionRequest& request) override
    {
        QTROCKET_ASSERT(parent != nullptr);
        QTROCKET_ASSERT(request.cache != nullptr);
        // The context's own services (never a copy): the dialogs keep a pointer to them.
        static_cast<void>(
            LandingDispersionDialog::showDialog(*m_services, request.simulation, *request.cache,
                                                request.pauseBackgroundRuns, *parent->window()));
    }

private:
    const GuiServices* m_services;
};

/// The problem of the database @p database with the file @p file and the message of @p error.
[[nodiscard]] UserPrompts::DatabaseProblem databaseProblem(UserPrompts::DatabaseKind    database,
                                                           const std::filesystem::path& file,
                                                           const Error&                 error)
{
    return {.database = database, .file = file, .message = QtStrings::fromUtf8(error.message)};
}

}  // namespace

/// The context's preferences opener (step 11): the services and all their copies refer to it, and
/// it hands every request to the opener over the windows the running application sets
/// (app/WindowPreferencesOpener over WindowManager::showPreferences(window, tab)); it opens
/// nothing without one (the context has no windows).
class ApplicationContext::ForwardingPreferencesOpener final : public PreferencesOpener
{
public:
    void showPreferences(const OpenRocketDocument& document, PreferencesTab tab) override
    {
        if (m_target != nullptr)
        {
            m_target->showPreferences(document, tab);
        }
    }

    /// Forwards to @p target from now on (null: none).
    void setTarget(PreferencesOpener* target) noexcept { m_target = target; }

private:
    PreferencesOpener* m_target{nullptr};
};

ApplicationContext::ApplicationContext(std::unique_ptr<SettingsPreferences> preferences,
                                       DataPaths dataPaths, std::unique_ptr<UserPrompts> prompts,
                                       const SimulationExtensionOutput& extensionOutput)
  : ApplicationContext(std::move(preferences), std::move(dataPaths), std::move(prompts),
                       std::make_unique<PollingSimulationExecutor>(), extensionOutput)
{
}

ApplicationContext::ApplicationContext(std::unique_ptr<SettingsPreferences> preferences,
                                       DataPaths dataPaths, std::unique_ptr<UserPrompts> prompts,
                                       std::unique_ptr<SimulationExecutor> simulationExecutor,
                                       const SimulationExtensionOutput&    extensionOutput)
  : m_preferences(nonNull(std::move(preferences))),
    m_dataPaths(std::move(dataPaths)),
    m_prompts(nonNull(std::move(prompts))),
    m_motorFinder(m_motors),
    // Step 8: the program's output is the standard output and the current directory.
    m_extensions(SimulationExtensionRegistry::bundled(extensionOutput)),
    m_simulationExecutor(nonNull(std::move(simulationExecutor))),
    m_view3DBackend(*m_preferences),
    m_services(*m_preferences, m_materials, m_motors, m_presets, m_loadingContext, *m_prompts)
{
    // SwingStartup.runInEDT(): the default units before any window.
    m_preferences->loadDefaultUnits();
    loadMaterials();
    // GuiModule.startLoader(): the databases.
    makeUserDirectories();
    loadMotorDatabase();
    loadComponentPresets();
    // The loads have counted the user's files in m_startupData already.
    m_startupData.defaultUserThrustCurveDirectory = m_dataPaths.userThrustCurveDirectory();
    m_startupData.defaultUserComponentDirectory   = m_dataPaths.userComponentDirectory();
    m_startupData.motorDatabaseVersion =
        MotorDatabaseMetadataIO::readDatabaseVersion(m_dataPaths.motorMetadata());
    // The program took it from the same store before it made the QApplication (gui/main.cpp).
    m_startupData.uiScale = UiPreferences::uiScale(*m_preferences);
    m_services.setStartupData(m_startupData);
    m_loadingContext.setMotorFinder(&m_motorFinder);
    m_loadingContext.setApplicationMaterials(&m_materials);
    m_loadingContext.setPreferences(m_preferences.get());
    m_loadingContext.setComponentPresetDatabase(&m_presets);
    m_loadingContext.setSimulationExtensionRegistry(&m_extensions);
    // Step 10.
    m_services.setSimulationExecutor(m_simulationExecutor.get());
    m_services.setPlotDefaults(&m_plotDefaults);
    m_simulationDialogs = std::make_unique<ApplicationSimulationDialogs>(m_services);
    m_services.setSimulationDialogs(m_simulationDialogs.get());
    // Step 11.
    m_preferencesOpener = std::make_unique<ForwardingPreferencesOpener>();
    m_services.setExternalLauncher(&m_externalLauncher);
    m_services.setPreferencesOpener(m_preferencesOpener.get());
    m_services.setThemeController(&m_theme);
    m_services.setDecalFileWatcher(&m_decalFileWatcher);
    m_services.setTemporaryFiles(&m_temporaryFiles);
    // Step 12: no probe here.
    m_services.setView3DBackend(&m_view3DBackend);
    // Step 9, once the services are whole.
    m_prompts->setSystemInformationSource([this] { return SystemInformation::gather(m_services); });
}

ApplicationContext::~ApplicationContext() = default;

PreferencesOpener& ApplicationContext::preferencesOpener() const noexcept
{
    return *m_preferencesOpener;
}

void ApplicationContext::setWindowPreferencesOpener(PreferencesOpener* opener) noexcept
{
    m_preferencesOpener->setTarget(opener);
}

void ApplicationContext::loadMaterials()
{
    // Databases' static initialiser: the built-in materials, the user's, then the listener that
    // stores the user's changes. SwingPreferences.loadDefaultComponentMaterials() reaches the
    // databases first, so they are ready before it.
    addBuiltinMaterials(m_materials);
    addUserMaterials(m_materials, *m_preferences);
    m_materialChanges = storeUserMaterialChanges(m_materials, *m_preferences);
    loadDefaultComponentMaterials(*m_preferences, m_materials);
}

void ApplicationContext::makeUserDirectories() const
{
    // ApplicationPreferences.getUserThrustCurveFiles() and getUserComponentPresetFiles() make
    // their default directory when the list is unset.
    makeDefaultDirectory(*m_preferences, PreferenceKeys::kUserThrustCurvesKey,
                         m_dataPaths.userThrustCurveDirectory());
    makeDefaultDirectory(*m_preferences, PreferenceKeys::kUserComponentPresetsKey,
                         m_dataPaths.userComponentDirectory());
}

void ApplicationContext::loadMotorDatabase()
{
    // MotorDatabaseLoader.loadDatabase(): the internal database, then the user's motors.
    MotorDatabaseLoader loader;
    const Result<void>  loaded = loader.loadInternalMotorDatabase(m_dataPaths.motorDirectory());
    m_motorDatabaseProblems    = loader.getProblems();
    if (!loaded)
    {
        m_motorDatabaseProblems.push_back(
            {.file = m_dataPaths.motorDirectory(), .error = loaded.error()});
    }
    else
    {
        const std::vector<std::filesystem::path> files = userFiles(
            *m_preferences, PreferenceKeys::kUserThrustCurvesKey,
            m_dataPaths.userThrustCurveDirectory(), [this](const std::filesystem::path& directory) {
                return m_preferences->getUserThrustCurveFiles(directory);
            });
        const std::size_t bundledProblems = loader.getProblems().size();
        const int         bundledMotors   = loader.getMotorCount();
        loader.loadUserDefinedMotors(files);
        const std::span<const MotorDatabaseLoader::Problem> problems =
            std::span(loader.getProblems()).subspan(bundledProblems);
        m_userThrustCurveProblems.assign(problems.begin(), problems.end());
        m_startupData.userThrustCurves = {
            .loaded   = static_cast<std::size_t>(loader.getMotorCount() - bundledMotors),
            .problems = problems.size()};
        for (const MotorDatabaseLoader::Problem& problem : problems)
        {
            if (problem.refusedFile)
            {
                m_databaseProblems.push_back(databaseProblem(
                    UserPrompts::DatabaseKind::THRUST_CURVES, problem.file, problem.error));
            }
        }
    }
    m_motors = loader.takeDatabase();
}

void ApplicationContext::loadComponentPresets()
{
    // ComponentPresetDatabaseLoader.loadDatabase(): the bundled presets, then the user's.
    ComponentPresetDatabaseLoader loader(m_materials);
    if (const std::optional<std::filesystem::path>& bundled = m_dataPaths.componentDirectory();
        bundled.has_value())
    {
        loader.loadPresetComponents(*bundled);
    }
    const std::size_t bundledPresets = loader.getPresetCount();
    loader.loadUserComponents(userFiles(
        *m_preferences, PreferenceKeys::kUserComponentPresetsKey,
        m_dataPaths.userComponentDirectory(), [this](const std::filesystem::path& directory) {
            return m_preferences->getUserComponentPresetFiles(directory);
        }));
    m_presets                          = loader.takeDatabase();
    m_componentPresetProblems          = loader.getProblems();
    m_startupData.userComponentPresets = {
        .loaded   = loader.getPresetCount() - bundledPresets,
        .problems = static_cast<std::size_t>(std::ranges::count(
            m_componentPresetProblems, ComponentPresetDatabaseLoader::Origin::USER,
            &ComponentPresetDatabaseLoader::Problem::origin))};
    for (const ComponentPresetDatabaseLoader::Problem& problem : m_componentPresetProblems)
    {
        // showLoadingErrorDialog() of loadUserFile() and loadUserDirectory().
        if (problem.origin == ComponentPresetDatabaseLoader::Origin::USER && problem.refusedFile)
        {
            m_databaseProblems.push_back(databaseProblem(
                UserPrompts::DatabaseKind::COMPONENT_PRESETS, problem.file, problem.error));
        }
    }
}

}  // namespace QtRocket::Gui
