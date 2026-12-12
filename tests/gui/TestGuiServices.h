#pragma once

#include "HeadlessView3DBackend.h"
#include "ManualDecalFileWatcher.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/file/DatabaseMotorFinder.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MemoryPlotDefaults.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/preset/ComponentPresetDatabase.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "RecordingExternalLauncher.h"
#include "RecordingPreferencesOpener.h"
#include "RecordingSimulationDialogs.h"
#include "RecordingThemeController.h"
#include "ScriptedUserPrompts.h"

namespace QtRocket::Gui::Test
{

/// The application's services (GuiServices) for a test, made of test objects it owns: a
/// preference store in memory, no materials, no motors, no component presets, a loading context
/// over these and over the simulation extensions the program knows (extensions(): its own
/// SimulationExtensionRegistry::bundled(), as app/ApplicationContext owns the program's, so that a
/// design's AirStart or RollControl loads as the extension it is, and the extension menus have
/// their providers; with SimulationExtensionOutput::quiet(), so that a run of PrintSimulation,
/// StopSimulation or CSVSave writes nothing: CSVSave's run gets the warning of a file it cannot
/// create), the simulations' services (below) and the scripted questions
/// (ScriptedUserPrompts), which the test answers through prompts(); no motor database version and
/// no default directories of the user's files (startupData()). A test may fill the motor and
/// preset databases (motors(), presets()) and the start's data before anything reads them. A test
/// whose subject is an extension the program does not know loads its file through a loading
/// context of its own without a registry. Declare it before the windows and documents that use it.
///
/// The store holds two preferences from the start: "Automatically open the Parts Library dialog"
/// (GuiPreferenceKeys::kAutoOpenPartsLibrary) is off, so that the configuration dialog of a new
/// component does not ask for a preset (see GuiTestSupport.h); a test of that question turns it
/// on (preferences().putBoolean(GuiPreferenceKeys::kAutoOpenPartsLibrary, true)). And the design
/// view's background estimate (GuiPreferenceKeys::kBackgroundFlight) is off, so that no window of
/// a test runs a simulation on its own (O-M4-12); the tests of the estimate turn it on.
///
/// The simulations' services: the executor runs every job on the calling thread in the next turn
/// of the event loop (ManualSimulationExecutor, in its IMMEDIATE mode; executor().setMode() for
/// the others), the
/// last plotted configuration is kept in memory (MemoryPlotDefaults), and the simulation dialogs
/// are recorded, never shown (RecordingSimulationDialogs).
///
/// Milestone 5's services are doubles that change nothing outside the test: the launcher records
/// the links and programs it would start (RecordingExternalLauncher: no test starts a program or
/// a browser), the decal file watcher fires when the test says (ManualDecalFileWatcher), the
/// theme controller records the themes (RecordingThemeController: only ApplicationThemeTests
/// apply the real theme), and the preferences opener records its requests
/// (RecordingPreferencesOpener). The temporary files (the decal editor's) are the application's
/// kind (TemporaryFiles), in a temporary directory made at the first file and removed with these
/// services.
///
/// Milestone 6's 3D backend touches no OpenGL (HeadlessView3DBackend: the 3D views offered while
/// the store's "Enable 3D Graphics" is on, as it is from the start, and available, with the
/// renderer "headless", until the test says otherwise), so that no GUI test makes an OpenGL
/// context: the offscreen platform has none on macOS and Windows.
class TestGuiServices
{
public:
    TestGuiServices();
    ~TestGuiServices()                                 = default;
    TestGuiServices(const TestGuiServices&)            = delete;
    TestGuiServices& operator=(const TestGuiServices&) = delete;
    TestGuiServices(TestGuiServices&&)                 = delete;
    TestGuiServices& operator=(TestGuiServices&&)      = delete;

    /// The services, which refer to the objects below.
    [[nodiscard]] const GuiServices& services() const noexcept { return m_services; }
    /// What the services' start found (GuiServices::startupData()): nothing, until the test sets
    /// some.
    [[nodiscard]] GuiServices::StartupData&    startupData() noexcept { return m_startupData; }
    [[nodiscard]] InMemoryPreferences&         preferences() noexcept { return m_preferences; }
    [[nodiscard]] ThrustCurveMotorSetDatabase& motors() noexcept { return m_motors; }
    [[nodiscard]] ComponentPresetDatabase&     presets() noexcept { return m_presets; }
    /// The simulation extensions the loading context knows (the bundled ones, quiet).
    [[nodiscard]] const SimulationExtensionRegistry& extensions() const noexcept
    {
        return m_extensions;
    }
    [[nodiscard]] ScriptedUserPrompts&            prompts() noexcept { return m_prompts; }
    [[nodiscard]] const ScriptedUserPrompts&      prompts() const noexcept { return m_prompts; }
    [[nodiscard]] ManualSimulationExecutor&       executor() noexcept { return m_executor; }
    [[nodiscard]] const ManualSimulationExecutor& executor() const noexcept { return m_executor; }
    [[nodiscard]] MemoryPlotDefaults&             plotDefaults() noexcept { return m_plotDefaults; }
    [[nodiscard]] RecordingSimulationDialogs&     simulationDialogs() noexcept
    {
        return m_simulationDialogs;
    }
    [[nodiscard]] const RecordingSimulationDialogs& simulationDialogs() const noexcept
    {
        return m_simulationDialogs;
    }
    [[nodiscard]] RecordingExternalLauncher& externalLauncher() noexcept
    {
        return m_externalLauncher;
    }
    [[nodiscard]] const RecordingExternalLauncher& externalLauncher() const noexcept
    {
        return m_externalLauncher;
    }
    [[nodiscard]] ManualDecalFileWatcher& decalFileWatcher() noexcept { return m_decalFileWatcher; }
    [[nodiscard]] const ManualDecalFileWatcher& decalFileWatcher() const noexcept
    {
        return m_decalFileWatcher;
    }
    [[nodiscard]] RecordingThemeController& themeController() noexcept { return m_themeController; }
    [[nodiscard]] const RecordingThemeController& themeController() const noexcept
    {
        return m_themeController;
    }
    [[nodiscard]] RecordingPreferencesOpener& preferencesOpener() noexcept
    {
        return m_preferencesOpener;
    }
    [[nodiscard]] const RecordingPreferencesOpener& preferencesOpener() const noexcept
    {
        return m_preferencesOpener;
    }
    [[nodiscard]] TemporaryFiles&        temporaryFiles() noexcept { return m_temporaryFiles; }
    [[nodiscard]] HeadlessView3DBackend& view3DBackend() noexcept { return m_view3DBackend; }
    [[nodiscard]] const HeadlessView3DBackend& view3DBackend() const noexcept
    {
        return m_view3DBackend;
    }

private:
    InMemoryPreferences         m_preferences;
    MaterialStorage             m_materials;
    ThrustCurveMotorSetDatabase m_motors;
    ComponentPresetDatabase     m_presets;
    DatabaseMotorFinder         m_motorFinder;
    SimulationExtensionRegistry m_extensions;
    DocumentLoadingContext      m_context;
    ScriptedUserPrompts         m_prompts;
    ManualSimulationExecutor    m_executor;
    MemoryPlotDefaults          m_plotDefaults;
    RecordingSimulationDialogs  m_simulationDialogs;
    RecordingExternalLauncher   m_externalLauncher;
    ManualDecalFileWatcher      m_decalFileWatcher;
    RecordingThemeController    m_themeController;
    RecordingPreferencesOpener  m_preferencesOpener;
    TemporaryFiles              m_temporaryFiles;
    HeadlessView3DBackend       m_view3DBackend;
    GuiServices::StartupData    m_startupData;
    GuiServices                 m_services;
};

}  // namespace QtRocket::Gui::Test
