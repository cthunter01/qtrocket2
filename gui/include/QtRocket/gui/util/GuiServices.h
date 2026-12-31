#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

#include "QtRocket/gui/util/StartupTimes.h"
#include "QtRocket/gui/util/SystemInformation.h"

namespace QtRocket
{
class ComponentPresetDatabase;
class DocumentLoadingContext;
class MaterialStorage;
class Preferences;
class ThrustCurveMotorSetDatabase;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class DecalFileWatcher;
class ExternalLauncher;
class PlotDefaults;
class PreferencesOpener;
class SimulationDialogs;
class SimulationExecutor;
class TemporaryFiles;
class ThemeController;
class UserPrompts;
class View3DBackend;

/// The application's services that the areas below the application need, handed down by
/// reference (OpenRocket takes them from its global objects: Application.getPreferences(),
/// Databases, the Guice injector with its motor and preset providers). Only the application
/// (app/ApplicationContext) makes one, from the objects it owns, which outlive every window; a
/// test makes its own from test objects. A plain value of borrowed references: copying it copies
/// the references.
///
/// - preferences(): the application's preference store (the QSettings-backed one).
/// - materials(): the application's materials (the built-in and the user's), which the material
///   combo boxes list and the default component materials come from.
/// - motors(): the thrust-curve motor database, loaded at start: its motor sets are what the
///   motor chooser lists (OpenRocket's ThrustCurveMotorSetDatabase, which the motor provider
///   hands out).
/// - presets(): the component presets the parts library and the preset combo boxes list
///   (OpenRocket's ComponentPresetDao), loaded at start: the bundled .orc files and the user's.
/// - loadingContext(): what designs are loaded with (the motor finder over motors(), the
///   materials, the preferences, the component presets, the simulation extensions).
/// - prompts(): every modal question and message box.
/// - startupData(): what the start found that the areas below the application show (StartupData),
///   all of it none until setStartupData() is given some. With the theme controller and the 3D
///   backend it is what a bug report says of the session (SystemInformation::gather()).
/// - simulationExecutor(): what runs the simulations off the GUI thread (SimulationExecutor:
///   the run dialog's runs and the design view's background estimate), the application's one
///   for every window;
/// - plotDefaults(): the plot configuration last plotted, which every simulation's plot tab
///   starts from (PlotDefaults);
/// - simulationDialogs(): the simulation settings dialog and the plot dialog, as the
///   Simulations tab opens them (SimulationDialogs);
/// - externalLauncher() (Milestone 5): what opens a link and starts another program
///   (ExternalLauncher: the decal editor, a link of a DescriptionArea);
/// - decalFileWatcher(): what watches the files decals are edited in (DecalFileWatcher);
/// - themeController(): what applies the UI theme (ThemeController: the UI page, the start);
/// - preferencesOpener(): what opens the preferences dialog on a tab (PreferencesOpener: the
///   material combo box's "Edit materials");
/// - temporaryFiles(): where QtRocket makes the files it needs while it runs (TemporaryFiles: the
///   decal editor's copies of the images, Create texture's textures), removed when it ends;
/// - view3DBackend() (Milestone 6): whether a window offers the 3D views (View3DBackend::
///   viewsOffered(), "Enable 3D Graphics": asked once by each window when it is made, no OpenGL)
///   and whether OpenGL can show one (availability(): asked at a window's first switch to 3D).
/// The last nine are none until they are set (setSimulationExecutor(), ...): the services a
/// test makes of its own objects have none, and whoever would use one does nothing without it
/// (no simulation runs without an executor: neither the tab's Run nor the background estimate;
/// no link opens without a launcher; without temporary files the decal editor cannot make its
/// file and says so, util/DecalEditor; without a 3D backend no window offers a 3D view:
/// View3DBackend::viewsOfferedBy() answers no for none). The tests' services
/// (TestGuiServices) have all nine, as doubles but for the temporary files, which are a test's
/// own (the 3D backend: tests/gui/HeadlessView3DBackend.h, which touches no OpenGL). The
/// application's (app/ApplicationContext) have the simulations' three, the launcher
/// (app/DesktopExternalLauncher), the decal file watcher (util/PollingDecalFileWatcher), the theme
/// controller (app/ApplicationTheme), a preferences opener that forwards to the running
/// application's over its windows (app/WindowPreferencesOpener over WindowManager), its
/// temporary files and the GUI area figure3d's DesktopView3DBackend (which probes OpenGL once, at
/// a window's first switch to 3D, never when a window is made or at the start, and never on the
/// offscreen platform).
///
/// Trivially copyable: a copy refers to the same objects (withPrompts() makes one with other
/// questions).
class GuiServices
{
public:
    /// What the application's start found (app/ApplicationContext fills it in).
    struct StartupData
    {
        /// The directories the preferences' lists of the user's thrust-curve and component
        /// preset files default to (Preferences::getUserThrustCurveFiles(defaultDirectory),
        /// ...; OpenRocket's getDefaultUserThrustCurveFile() and getDefaultUserComponentFile()),
        /// which the General preferences page shows; nullopt when the start has none (a test's).
        std::optional<std::filesystem::path> defaultUserThrustCurveDirectory;
        std::optional<std::filesystem::path> defaultUserComponentDirectory;
        /// The version of the bundled motor database (the database_version of its
        /// metadata.json), which the motor chooser shows ("Motor DB version:"); nullopt for none.
        std::optional<std::int64_t> motorDatabaseVersion;
        /// For the bug report (util/SystemInformation), nullopt when the start has none (a test's):
        /// the UI scale the program was started with, and how much of the user's own thrust curves
        /// and component presets was loaded.
        std::optional<double>                      uiScale              = std::nullopt;
        std::optional<SystemInformation::UserData> userThrustCurves     = std::nullopt;
        std::optional<SystemInformation::UserData> userComponentPresets = std::nullopt;
        /// How long the start took, as far as it was measured by now
        /// (ApplicationContext::setStartupTimes()).
        StartupTimes startupTimes{};
    };

    GuiServices(Preferences& preferences, MaterialStorage& materials,
                const ThrustCurveMotorSetDatabase& motors, const ComponentPresetDatabase& presets,
                const DocumentLoadingContext& loadingContext, UserPrompts& prompts) noexcept
      : m_preferences(&preferences),
        m_materials(&materials),
        m_motors(&motors),
        m_presets(&presets),
        m_loadingContext(&loadingContext),
        m_prompts(&prompts)
    {
    }

    [[nodiscard]] Preferences&     preferences() const noexcept { return *m_preferences; }
    [[nodiscard]] MaterialStorage& materials() const noexcept { return *m_materials; }
    [[nodiscard]] const ThrustCurveMotorSetDatabase& motors() const noexcept { return *m_motors; }
    [[nodiscard]] const ComponentPresetDatabase&     presets() const noexcept { return *m_presets; }
    [[nodiscard]] const DocumentLoadingContext&      loadingContext() const noexcept
    {
        return *m_loadingContext;
    }
    [[nodiscard]] UserPrompts& prompts() const noexcept { return *m_prompts; }

    /// What the start found: the StartupData given to setStartupData(), or one of nothing.
    [[nodiscard]] const StartupData& startupData() const noexcept
    {
        return m_startupData != nullptr ? *m_startupData : noStartupData();
    }
    /// Refers to @p data from now on, borrowed as the other objects are (it must outlive these
    /// services and their copies); the copies made before keep what they referred to.
    void setStartupData(const StartupData& data) noexcept { m_startupData = &data; }

    /// The executor of the simulations, or null when the services have none (see the class
    /// comment).
    [[nodiscard]] SimulationExecutor* simulationExecutor() const noexcept
    {
        return m_simulationExecutor;
    }
    /// Refers to @p executor from now on (null: none), borrowed as setStartupData()'s data.
    void setSimulationExecutor(SimulationExecutor* executor) noexcept
    {
        m_simulationExecutor = executor;
    }

    /// The last plotted configuration's keeper, or null when the services have none.
    [[nodiscard]] PlotDefaults* plotDefaults() const noexcept { return m_plotDefaults; }
    /// Refers to @p defaults from now on (null: none), borrowed as setStartupData()'s data.
    void setPlotDefaults(PlotDefaults* defaults) noexcept { m_plotDefaults = defaults; }

    /// The simulation dialogs, or null when the services have none.
    [[nodiscard]] SimulationDialogs* simulationDialogs() const noexcept
    {
        return m_simulationDialogs;
    }
    /// Refers to @p dialogs from now on (null: none), borrowed as setStartupData()'s data.
    void setSimulationDialogs(SimulationDialogs* dialogs) noexcept
    {
        m_simulationDialogs = dialogs;
    }

    /// The launcher of links and programs, or null when the services have none.
    [[nodiscard]] ExternalLauncher* externalLauncher() const noexcept { return m_externalLauncher; }
    /// Refers to @p launcher from now on (null: none), borrowed as setStartupData()'s data.
    void setExternalLauncher(ExternalLauncher* launcher) noexcept { m_externalLauncher = launcher; }

    /// The watcher of the decals' edited files, or null when the services have none.
    [[nodiscard]] DecalFileWatcher* decalFileWatcher() const noexcept { return m_decalFileWatcher; }
    /// Refers to @p watcher from now on (null: none), borrowed as setStartupData()'s data.
    void setDecalFileWatcher(DecalFileWatcher* watcher) noexcept { m_decalFileWatcher = watcher; }

    /// What applies the UI theme, or null when the services have none.
    [[nodiscard]] ThemeController* themeController() const noexcept { return m_themeController; }
    /// Refers to @p controller from now on (null: none), borrowed as setStartupData()'s data.
    void setThemeController(ThemeController* controller) noexcept
    {
        m_themeController = controller;
    }

    /// What opens the preferences dialog on a tab, or null when the services have none.
    [[nodiscard]] PreferencesOpener* preferencesOpener() const noexcept
    {
        return m_preferencesOpener;
    }
    /// Refers to @p opener from now on (null: none), borrowed as setStartupData()'s data.
    void setPreferencesOpener(PreferencesOpener* opener) noexcept { m_preferencesOpener = opener; }

    /// Where QtRocket makes its temporary files, or null when the services have none.
    [[nodiscard]] TemporaryFiles* temporaryFiles() const noexcept { return m_temporaryFiles; }
    /// Refers to @p files from now on (null: none), borrowed as setStartupData()'s data.
    void setTemporaryFiles(TemporaryFiles* files) noexcept { m_temporaryFiles = files; }

    /// What says whether a window offers and can show a 3D view, or null when the services have
    /// none, which means no 3D view: every user asks through View3DBackend::viewsOfferedBy() and
    /// availabilityOf(), which answer no and unavailable for null.
    [[nodiscard]] View3DBackend* view3DBackend() const noexcept { return m_view3DBackend; }
    /// Refers to @p backend from now on (null: none), borrowed as setStartupData()'s data.
    void setView3DBackend(View3DBackend* backend) noexcept { m_view3DBackend = backend; }

    /// A copy of these services that asks its questions through @p prompts (borrowed as the
    /// other objects are), with everything else of these: a test's prompts that act on one
    /// question of their own.
    [[nodiscard]] GuiServices withPrompts(UserPrompts& prompts) const noexcept
    {
        GuiServices services = *this;
        services.m_prompts   = &prompts;
        return services;
    }

private:
    Preferences*                       m_preferences;
    MaterialStorage*                   m_materials;
    const ThrustCurveMotorSetDatabase* m_motors;
    const ComponentPresetDatabase*     m_presets;
    const DocumentLoadingContext*      m_loadingContext;
    UserPrompts*                       m_prompts;
    const StartupData*                 m_startupData{nullptr};
    SimulationExecutor*                m_simulationExecutor{nullptr};
    PlotDefaults*                      m_plotDefaults{nullptr};
    SimulationDialogs*                 m_simulationDialogs{nullptr};
    ExternalLauncher*                  m_externalLauncher{nullptr};
    DecalFileWatcher*                  m_decalFileWatcher{nullptr};
    ThemeController*                   m_themeController{nullptr};
    PreferencesOpener*                 m_preferencesOpener{nullptr};
    TemporaryFiles*                    m_temporaryFiles{nullptr};
    View3DBackend*                     m_view3DBackend{nullptr};

    /// The StartupData of nothing.
    [[nodiscard]] static const StartupData& noStartupData() noexcept
    {
        static const StartupData kNothing;
        return kNothing;
    }
};

}  // namespace QtRocket::Gui
