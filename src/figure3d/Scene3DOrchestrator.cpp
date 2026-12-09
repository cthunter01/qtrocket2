#include "QtRocket/figure3d/Scene3DOrchestrator.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/LightVisualizer.h"
#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
namespace
{

/// The design view's field of view (Scene3DOrchestrator.create(): Math.toRadians(10)).
constexpr double kDesignViewFieldOfViewDegrees = 10.0;
/// Its clipping planes (create(): withClippingPlanes(0.1f, 100f)).
constexpr float kDesignViewZNear = 0.1F;
constexpr float kDesignViewZFar  = 100.0F;

/// create()'s configuration: @p configuration with the design's 3D settings over the
/// application's (Figure3DPreferences.applyDefaults(config, docprefs, prefs)); the application's
/// alone for a rocket of no document (Java: a NullPointerException).
[[nodiscard]] RenderingConfiguration& withDesignViewDefaults(RenderingConfiguration& configuration,
                                                             const Rocket&           rocket,
                                                             const Preferences&      preferences)
{
    const OpenRocketDocument* const document = rocket.getDocument();
    if (document != nullptr)
    {
        View3DPreferences::applyDefaults(configuration, document->getDocumentPreferences(),
                                         preferences);
    }
    else
    {
        View3DPreferences::applyDefaults(configuration, preferences);
    }
    return configuration;
}

}  // namespace

Scene3DOrchestrator::Scene3DOrchestrator(const Rocket& rocket, const Preferences& preferences,
                                         int windowWidth, int windowHeight, int framebufferWidth,
                                         int framebufferHeight)
  : m_rocket(&rocket),
    m_viewport{windowWidth, windowHeight, framebufferWidth, framebufferHeight},
    m_camera{Camera::builder()
                 .withFieldOfView(MathUtil::javaToRadians(kDesignViewFieldOfViewDegrees))
                 .withAspectRatio(m_viewport.getAspectRatio())
                 .withClippingPlanes(kDesignViewZNear, kDesignViewZFar)
                 .withFixedCenterOfInterest(false)
                 .build()},
    // new Scene(rocket, camera, config): its light manager reads the configuration's visualizer
    // setting, which create() has applied by then.
    m_lights{withDesignViewDefaults(m_configuration, rocket, preferences).getVisualEffects()},
    m_controller{m_camera, m_rotation, m_configuration,
                 [&rocket] { return rocket.getBoundingBox(); }},
    m_input{m_controller,    m_rotation, m_lights,
            m_configuration, m_viewport, [this] { return std::span<SceneObject>(m_objects); }}
{
    // The light manager's half that Java keeps in the scene: the visualizers' parts follow the
    // lights. The light's visualizer of the configuration was made by Scene's constructor, before
    // the controller, with the camera as the builder made it.
    m_visualizersConnection =
        m_lights.visualizersChanged().connect([this] { updateLightVisualizers(); });
    m_visualizerMovedConnection = m_lights.visualizerMoved().connect(
        [this](std::size_t index) { moveLightVisualizer(index); });
    updateLightVisualizers();

    m_controller.initialize(rocket.getLength(), m_viewport.getAspectRatio());
    m_cameraConnection = m_controller.cameraChanged().connect(
        [this](const Camera& /*camera*/) { refreshLightVisualizers(); });
}

void Scene3DOrchestrator::updateLightVisualizers()
{
    // The parts of the visualizers that went (a light that lost its visualizer, was replaced or
    // removed): out of the list (LightManager.removeLightVisualizer()).
    const std::span<const Light> lights  = m_lights.getLights();
    const auto                   current = [this, &lights](std::uint64_t serial) {
        for (std::size_t index = 0; index < lights.size(); ++index)
        {
            if (m_lights.visualizerSerial(index) == serial)
            {
                return true;
            }
        }
        return false;
    };
    for (const VisualizerParts& parts : m_visualizers)
    {
        if (!current(parts.serial))
        {
            for (const Uuid& id : parts.objectIds)
            {
                static_cast<void>(removeObject(id));
            }
        }
    }
    std::erase_if(m_visualizers,
                  [&current](const VisualizerParts& parts) { return !current(parts.serial); });

    // The parts of a visualizer the scene does not have yet: made and appended
    // (createVisualsForLight(), scene.addObjects()).
    for (std::size_t index = 0; index < lights.size(); ++index)
    {
        const std::uint64_t serial = m_lights.visualizerSerial(index);
        if (serial == 0 ||
            std::ranges::any_of(m_visualizers, [serial](const VisualizerParts& parts) {
                return parts.serial == serial;
            }))
        {
            continue;
        }
        VisualizerParts parts{.serial = serial, .objectIds = {}};
        for (SceneObject& part : LightVisualizer::createVisualsForLight(
                 lights[index], lightAnchor(), m_camera.getPosition()))
        {
            parts.objectIds.push_back(part.getId());
            m_objects.push_back(std::move(part));
        }
        m_visualizers.push_back(std::move(parts));
    }
}

void Scene3DOrchestrator::moveLightVisualizer(std::size_t index)
{
    const std::uint64_t serial = m_lights.visualizerSerial(index);
    const auto          parts  = std::ranges::find_if(
        m_visualizers, [serial](const VisualizerParts& found) { return found.serial == serial; });
    if (serial == 0 || parts == m_visualizers.end())
    {
        return;
    }
    // updateVisualsForLight(light, visuals, scene) of the same objects (Java's map holds them).
    std::vector<SceneObject*> visuals;
    for (const Uuid& id : parts->objectIds)
    {
        const auto object = std::ranges::find_if(
            m_objects, [&id](const SceneObject& candidate) { return candidate.getId() == id; });
        if (object != m_objects.end())
        {
            visuals.push_back(&*object);
        }
    }
    LightVisualizer::updateVisualsForLight(m_lights.getLight(index), visuals, lightAnchor(),
                                           m_camera.getPosition());
}

Vector3f Scene3DOrchestrator::lightAnchor() const
{
    return LightVisualizer::lightAnchorOf(m_rocket->getBoundingBox(), m_rotation);
}

std::vector<Uuid> Scene3DOrchestrator::lightVisualizerParts(std::size_t index) const
{
    const std::uint64_t serial = m_lights.visualizerSerial(index);
    for (const VisualizerParts& parts : m_visualizers)
    {
        if (serial != 0 && parts.serial == serial)
        {
            return parts.objectIds;
        }
    }
    return {};
}

void Scene3DOrchestrator::refreshLightVisualizers()
{
    if (!m_lights.areVisualizersVisible())
    {
        return;
    }
    for (std::size_t index = 0; index < m_lights.getLights().size(); ++index)
    {
        m_lights.refreshVisualizer(index);
    }
}

void Scene3DOrchestrator::update() noexcept
{
    m_controller.update();
}

void Scene3DOrchestrator::focusOnRocket()
{
    m_controller.focusOnRocket();
}

void Scene3DOrchestrator::refitOnRocketBoundsChange()
{
    m_controller.refitOnRocketBoundsChange();
}

void Scene3DOrchestrator::resetViewAndFocusOnRocket()
{
    m_input.resetViewAndFocusOnRocket();
}

void Scene3DOrchestrator::resize(int windowWidth, int windowHeight, int framebufferWidth,
                                 int framebufferHeight)
{
    const bool wasZoomFitting = m_controller.isZoomFitting();
    m_viewport.update(windowWidth, windowHeight, framebufferWidth, framebufferHeight);
    m_controller.resize(m_viewport.getAspectRatio());
    if (wasZoomFitting)
    {
        m_controller.focusOnRocket();
    }
}

float Scene3DOrchestrator::getDisplayScale() const noexcept
{
    const int windowHeight = m_viewport.getWindowHeight();
    if (windowHeight <= 0)
    {
        return 1.0F;
    }
    return static_cast<float>(m_viewport.getFramebufferHeight()) / static_cast<float>(windowHeight);
}

void Scene3DOrchestrator::replaceRocketObjects(std::vector<SceneObject> objects)
{
    std::erase_if(m_objects, [](const SceneObject& object) {
        return object.isRocketObject() || object.isOriginAxis();
    });
    m_objects.insert(m_objects.end(), std::make_move_iterator(objects.begin()),
                     std::make_move_iterator(objects.end()));
    m_rotation.applyRocketRotationToRocketObjects(m_objects);
}

void Scene3DOrchestrator::addObject(SceneObject object)
{
    m_objects.push_back(std::move(object));
}

bool Scene3DOrchestrator::removeObject(const Uuid& objectId)
{
    return std::erase_if(m_objects, [&objectId](const SceneObject& object) {
               return object.getId() == objectId;
           }) != 0;
}

Raycaster Scene3DOrchestrator::rayAt(int windowX, int windowY) const noexcept
{
    return ScenePicker::rayAt(windowX, windowY, m_viewport, m_camera);
}

std::optional<ScenePicker::Pick> Scene3DOrchestrator::pick(int windowX, int windowY) const
{
    return ScenePicker(m_objects).pickAt(windowX, windowY, m_viewport, m_camera);
}

}  // namespace QtRocket
