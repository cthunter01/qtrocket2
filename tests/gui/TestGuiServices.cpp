#include "TestGuiServices.h"

#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"

namespace QtRocket::Gui::Test
{

TestGuiServices::TestGuiServices()
  : m_motorFinder(m_motors),
    m_extensions(SimulationExtensionRegistry::bundled(SimulationExtensionOutput::quiet())),
    m_view3DBackend(m_preferences),
    m_services(m_preferences, m_materials, m_motors, m_presets, m_context, m_prompts)
{
    m_context.setMotorFinder(&m_motorFinder);
    m_context.setApplicationMaterials(&m_materials);
    m_context.setPreferences(&m_preferences);
    m_context.setComponentPresetDatabase(&m_presets);
    m_context.setSimulationExtensionRegistry(&m_extensions);
    m_services.setStartupData(m_startupData);
    m_services.setSimulationExecutor(&m_executor);
    m_services.setPlotDefaults(&m_plotDefaults);
    m_services.setSimulationDialogs(&m_simulationDialogs);
    m_services.setExternalLauncher(&m_externalLauncher);
    m_services.setDecalFileWatcher(&m_decalFileWatcher);
    m_services.setThemeController(&m_themeController);
    m_services.setPreferencesOpener(&m_preferencesOpener);
    m_services.setTemporaryFiles(&m_temporaryFiles);
    m_services.setView3DBackend(&m_view3DBackend);
    // A new component's dialog does not open the parts library, and no window runs a simulation
    // on its own (GuiTestSupport.h).
    m_preferences.putBoolean(GuiPreferenceKeys::kAutoOpenPartsLibrary, false);
    m_preferences.putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
}

}  // namespace QtRocket::Gui::Test
