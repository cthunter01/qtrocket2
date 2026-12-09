#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

/// The lights of one 3D view and whether their visualizers show (OpenRocket's
/// figure3d/scene/controllers/LightManager, its interface LightController, and the light drag of
/// DefaultSceneInputProcessor.updateMainLightRadialAngle()), without the visualizers' meshes.
///
/// The design view has one light, made with its scene (Scene.java:54-70, this class's
/// constructor): a white directional light along normalize(-0.5, -1, -0.5) (designViewLight()),
/// the visualizers shown as "Show light visualizers" says (View settings' Advanced tab,
/// VisualEffectsSettings::areLightVisualizersVisible()). A right or Alt drag in the view turns it
/// (rotateMainLight(); the input mapping is SceneInput's, Milestone 6 run 2); nothing stores the
/// turned light: it lasts as long as the view's model, as Java's lasts as long as its scene (the
/// ambient light, 0.1, is VisualEffectsSettings::getAmbientLightFactor(), not a light).
///
/// The visualizers (a "sun" with a ray for a directional light, a sphere for a point light;
/// LightVisualizer) are scene objects the scene (Scene3DOrchestrator) makes from this model: Java's
/// light manager creates, moves and removes them itself; here hasVisualizer() and
/// visualizerSerial() say which lights have them, visualizersChanged() tells the scene that lights
/// gained or lost theirs (it then makes the objects of a visualizer of a new serial and removes
/// those of a serial that went) and visualizerMoved() that a light's existing visualizer must be
/// placed again (the scene moves its objects, LightVisualizer::updateVisualsForLight(), and keeps
/// them: a selected sun is named by its SceneObject::getId(), which a new object would not have;
/// Java's updateVisualsForLight() moves the same objects, LightManager.java:146-156, 172-185).
///
/// Java's LightController interface has this one implementation, so it is not ported as an
/// interface; Java names a light by its object (the manager's map keys its visuals by identity),
/// here by its index in getLights(). Java's cleanup() did nothing; there is nothing to release.
///
/// Identity matters (the listeners hold on to it), so a model is neither copied nor moved. It
/// belongs to the GUI thread (Signal is not thread-safe; QtRocket has no render thread).
class LightModel
{
public:
    /// DefaultSceneInputProcessor's sensitivity of the light drag: radians per pixel.
    static constexpr float kDragSensitivity = 0.01F;

    /// The design view's light (Scene.java:69): Light::directional(-0.5, -1, -0.5).
    [[nodiscard]] static Light designViewLight() noexcept;

    /// No light, the visualizers hidden (a new LightManager).
    LightModel() = default;

    /// The design view's lights (Scene.java:61-63): setVisualizersVisible(@p
    /// effects.areLightVisualizersVisible()), then addLight(designViewLight()).
    explicit LightModel(const VisualEffectsSettings& effects);

    ~LightModel() = default;

    LightModel(const LightModel&)            = delete;
    LightModel& operator=(const LightModel&) = delete;
    LightModel(LightModel&&)                 = delete;
    LightModel& operator=(LightModel&&)      = delete;

    /// addLight(light, addVisualizer): appends @p light, with a visualizer when @p addVisualizer or
    /// the visualizers show; false and nothing added when the model already holds
    /// RenderingConstants::kMaxLights lights (Java logs "Cannot add more than 10 lights." and
    /// returns; QtRocket's core has no logger).
    bool addLight(const Light& light, bool addVisualizer);

    /// addLight(light): addLight(@p light, areVisualizersVisible()).
    bool addLight(const Light& light);

    /// getLights(): every light, in the order they were added.
    [[nodiscard]] std::span<const Light> getLights() const noexcept { return m_lights; }

    /// getLight(index).
    /// @throws BugError when there is no light @p index (Java: IndexOutOfBoundsException).
    [[nodiscard]] const Light& getLight(std::size_t index) const;

    /// setLight(light, index): replaces light @p index with @p light, which has a visualizer when
    /// the visualizers show (the old light's is dropped).
    /// @throws BugError when there is no light @p index (Java: IndexOutOfBoundsException).
    void setLight(const Light& light, std::size_t index);

    /// removeLight(light): removes light @p index and its visualizer; false and nothing removed
    /// when there is no light @p index (Java: removing a light the manager does not hold does
    /// nothing).
    bool removeLight(std::size_t index);

    /// areVisualizersVisible()
    [[nodiscard]] bool areVisualizersVisible() const noexcept { return m_visualizersVisible; }

    /// setVisualizersVisible(visible): when it changes, every light gets a visualizer (@p visible)
    /// or loses it.
    void setVisualizersVisible(bool visible);

    /// Whether light @p index has a visualizer in the scene (Java: the manager's map holds its
    /// visuals): added with one or while they show, and not since hidden. False for an index no
    /// light has.
    [[nodiscard]] bool hasVisualizer(std::size_t index) const noexcept;

    /// Which visualizer light @p index has: a number of its own (1, 2, ... in the order the model
    /// made them, never given twice), given when the light gained it (its addition with one, its
    /// visualizers shown, setLight()'s new light) and kept while it has it, through the moves and
    /// the index changes of removeLight(); 0 when it has none or there is no light @p index. Java's
    /// manager keys its visuals by the light's identity, which setLight() replaces; the scene
    /// (Scene3DOrchestrator) keeps a visualizer's parts by this number, so that on
    /// visualizersChanged() it makes the parts of a new number alone and removes those of a number
    /// that went (QtRocket's).
    [[nodiscard]] std::uint64_t visualizerSerial(std::size_t index) const noexcept;

    /// refreshVisualizer(light): asks the scene to place light @p index's visualizer again (after
    /// the light or the camera moved; Java places it here): visualizerMoved(@p index) when the
    /// visualizers show and the light has one, nothing otherwise.
    void refreshVisualizer(std::size_t index);

    /// The light change listeners (Java: addLightChangeListener()/removeLightChangeListener() of
    /// Consumer<Light>), called by fireLightChanged() with the light's index.
    [[nodiscard]] Signal<std::size_t>& lightChanged() noexcept { return m_lightChanged; }

    /// fireLightChanged(light): calls the light change listeners with @p index.
    void fireLightChanged(std::size_t index) const;

    /// Emitted when lights gained or lost their visualizers (addLight(), setLight(), which drops
    /// the replaced light's and makes the new one's, removeLight(), which also moves the later
    /// lights' indices, and setVisualizersVisible()): the scene makes or removes their objects
    /// (QtRocket's: Java's manager adds and removes the visualizer objects of its scene itself).
    [[nodiscard]] Signal<>& visualizersChanged() noexcept { return m_visualizersChanged; }

    /// Emitted with a light's index when its existing visualizer must be placed again
    /// (refreshVisualizer(), and setVisualizersVisible(true) for a light that already had one): the
    /// scene moves its objects and keeps them (QtRocket's: Java's manager moves them itself).
    [[nodiscard]] Signal<std::size_t>& visualizerMoved() noexcept { return m_visualizerMoved; }

    /// The right or Alt drag of the view by (@p dx, @p dy) pixels, which turns the main light
    /// (DefaultSceneInputProcessor.updateMainLightRadialAngle(), line by line): nothing when light
    /// 0 is not directional; else its direction turned about the world's y axis by @p dx *
    /// kDragSensitivity (Vector3f::rotateY()), then, when the axis normalize(direction x (0, 1, 0))
    /// has a squared length above 0.001 (compared in double; a direction along y gives NaN and is
    /// not turned), about that axis by @p dy * kDragSensitivity (Vector3f::rotateAxis()), stored
    /// normalized (Light::setDirection()); then refreshVisualizer(0) and fireLightChanged(0).
    /// @throws BugError when the model holds no light (Java: IndexOutOfBoundsException).
    void rotateMainLight(float dx, float dy);

private:
    /// What updateLightVisualizer() did to a light's visualizer.
    enum class VisualizerUpdate : std::uint8_t
    {
        /// It had none and gets none.
        NONE,
        /// It was made or removed (visualizersChanged()).
        MADE_OR_REMOVED,
        /// It had one, to be placed again (visualizerMoved()).
        MOVED,
    };

    /// updateLightVisualizer(light, shouldShow) of light @p index.
    VisualizerUpdate updateLightVisualizer(std::size_t index, bool shouldShow);

    std::vector<Light> m_lights;
    /// Parallel to m_lights: the light's visualizer's serial, 0 for none (Java's lightVisualsMap).
    std::vector<std::uint64_t> m_visualizerSerials;
    /// The serial of the next visualizer made.
    std::uint64_t       m_nextVisualizerSerial{1};
    bool                m_visualizersVisible{false};
    Signal<std::size_t> m_lightChanged;
    Signal<>            m_visualizersChanged;
    Signal<std::size_t> m_visualizerMoved;
};

}  // namespace QtRocket
