#include "QtRocket/figure3d/LightModel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/BugError.h"

// LightModel: a 3D view's lights (OpenRocket's LightManager without the visualizers' meshes) and
// the light drag (DefaultSceneInputProcessor.updateMainLightRadialAngle()). The probe
// tools/openrocket-probes/figure3d-light pins the drag's directions against Java's
// (figure3d_light_probe_tests.cpp); these tests state the rules.

namespace QtRocket
{
namespace
{

/// A model with its signals counted.
class RecordedLightModel
{
public:
    explicit RecordedLightModel(const VisualEffectsSettings& effects = VisualEffectsSettings{})
      : m_model{effects}
    {
        m_model.lightChanged().connect(
            [this](std::size_t index) { m_changedLights.push_back(index); });
        m_model.visualizersChanged().connect([this] { ++m_visualizerEvents; });
        m_model.visualizerMoved().connect(
            [this](std::size_t index) { m_movedVisualizers.push_back(index); });
    }

    [[nodiscard]] LightModel& model() noexcept { return m_model; }

    /// The light change events since the last call, by index.
    [[nodiscard]] std::vector<std::size_t> takeChangedLights()
    {
        std::vector<std::size_t> taken;
        taken.swap(m_changedLights);
        return taken;
    }

    /// The visualizersChanged() events since the last call.
    [[nodiscard]] int takeVisualizerEvents()
    {
        const int taken    = m_visualizerEvents;
        m_visualizerEvents = 0;
        return taken;
    }

    /// The visualizerMoved() events since the last call, by index.
    [[nodiscard]] std::vector<std::size_t> takeMovedVisualizers()
    {
        std::vector<std::size_t> taken;
        taken.swap(m_movedVisualizers);
        return taken;
    }

private:
    std::vector<std::size_t> m_changedLights;
    std::vector<std::size_t> m_movedVisualizers;
    int                      m_visualizerEvents{0};
    LightModel               m_model;
};

[[nodiscard]] VisualEffectsSettings visualizersShown()
{
    VisualEffectsSettings effects;
    effects.setLightVisualizersVisible(true);
    return effects;
}

// A new model: no light, the visualizers hidden (a new LightManager).
TEST(LightModel, NewModelIsEmpty)
{
    const LightModel lights;
    EXPECT_TRUE(lights.getLights().empty());
    EXPECT_FALSE(lights.areVisualizersVisible());
    EXPECT_FALSE(lights.hasVisualizer(0));
}

// The design view's model (Scene.java:61-69): one white directional light along
// normalize(-0.5, -1, -0.5), the visualizers as the settings say.
TEST(LightModel, DesignViewHasOneDirectionalLight)
{
    const LightModel lights{VisualEffectsSettings{}};
    ASSERT_EQ(1U, lights.getLights().size());
    EXPECT_EQ(Light::directional(-0.5F, -1.0F, -0.5F), lights.getLight(0));
    EXPECT_EQ(LightModel::designViewLight(), lights.getLight(0));
    EXPECT_FALSE(lights.areVisualizersVisible());
    EXPECT_FALSE(lights.hasVisualizer(0));

    const LightModel shown{visualizersShown()};
    EXPECT_TRUE(shown.areVisualizersVisible());
    EXPECT_TRUE(shown.hasVisualizer(0));
}

// addLight() refuses a light beyond RenderingConstants::kMaxLights (Java logs a warning).
TEST(LightModel, AddLightStopsAtTheMaximum)
{
    LightModel lights;
    for (int i = 0; i < RenderingConstants::kMaxLights; ++i)
    {
        EXPECT_TRUE(lights.addLight(Light::directional(1.0F, 0.0F, 0.0F)));
    }
    EXPECT_FALSE(lights.addLight(Light::directional(0.0F, 1.0F, 0.0F)));
    EXPECT_EQ(10U, lights.getLights().size());
    EXPECT_EQ(Light::directional(1.0F, 0.0F, 0.0F), lights.getLights().back());
}

// getLight() and setLight() of an index no light has are programming errors (Java:
// IndexOutOfBoundsException); removeLight() of one does nothing.
TEST(LightModel, IndicesOutOfRange)
{
    LightModel lights{VisualEffectsSettings{}};
    EXPECT_THROW(static_cast<void>(lights.getLight(1)), BugError);
    EXPECT_THROW(lights.setLight(Light::directional(1.0F, 0.0F, 0.0F), 1), BugError);
    EXPECT_FALSE(lights.removeLight(1));
    EXPECT_EQ(1U, lights.getLights().size());
}

// A light added with a visualizer while they are hidden has one (Java's addLight(light, true));
// one added without has one only while they show.
TEST(LightModel, AddLightWithAndWithoutVisualizer)
{
    RecordedLightModel recorded;
    LightModel&        lights = recorded.model();
    EXPECT_TRUE(lights.addLight(Light::directional(1.0F, 0.0F, 0.0F), true));
    EXPECT_TRUE(lights.hasVisualizer(1));
    EXPECT_EQ(1, recorded.takeVisualizerEvents());
    EXPECT_TRUE(lights.addLight(Light::directional(0.0F, 1.0F, 0.0F)));
    EXPECT_FALSE(lights.hasVisualizer(2));
    EXPECT_EQ(0, recorded.takeVisualizerEvents());
}

// setVisualizersVisible(): every light gains or loses its visualizer, one event per change, none
// when nothing changes.
TEST(LightModel, VisualizersShowAndHide)
{
    RecordedLightModel recorded;
    LightModel&        lights = recorded.model();
    static_cast<void>(lights.addLight(Light::directional(1.0F, 0.0F, 0.0F)));
    lights.setVisualizersVisible(true);
    EXPECT_TRUE(lights.hasVisualizer(0));
    EXPECT_TRUE(lights.hasVisualizer(1));
    EXPECT_EQ(1, recorded.takeVisualizerEvents());
    lights.setVisualizersVisible(true);
    EXPECT_EQ(0, recorded.takeVisualizerEvents());
    lights.setVisualizersVisible(false);
    EXPECT_FALSE(lights.hasVisualizer(0));
    EXPECT_FALSE(lights.hasVisualizer(1));
    EXPECT_EQ(1, recorded.takeVisualizerEvents());
}

// setLight(): the replaced light's visualizer goes, the new one has one while they show.
TEST(LightModel, SetLightReplacesTheLightAndItsVisualizer)
{
    RecordedLightModel recorded{visualizersShown()};
    LightModel&        lights = recorded.model();
    const Light        point  = Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{1.0F});
    lights.setLight(point, 0);
    EXPECT_EQ(point, lights.getLight(0));
    EXPECT_TRUE(lights.hasVisualizer(0));
    EXPECT_EQ(1, recorded.takeVisualizerEvents());

    lights.setVisualizersVisible(false);
    static_cast<void>(recorded.takeVisualizerEvents());
    lights.setLight(LightModel::designViewLight(), 0);
    EXPECT_FALSE(lights.hasVisualizer(0));
    EXPECT_EQ(0, recorded.takeVisualizerEvents());
}

// removeLight(): the light and its visualizer go; the later lights move up.
TEST(LightModel, RemoveLight)
{
    RecordedLightModel recorded{visualizersShown()};
    LightModel&        lights = recorded.model();
    static_cast<void>(lights.addLight(Light::directional(1.0F, 0.0F, 0.0F)));
    static_cast<void>(recorded.takeVisualizerEvents());
    EXPECT_TRUE(lights.removeLight(0));
    ASSERT_EQ(1U, lights.getLights().size());
    EXPECT_EQ(Light::directional(1.0F, 0.0F, 0.0F), lights.getLight(0));
    EXPECT_TRUE(lights.hasVisualizer(0));
    EXPECT_EQ(1, recorded.takeVisualizerEvents());
}

// refreshVisualizer(): a move of the light's visualizer only when the visualizers show and the
// light has one (Java places the visuals only then); never a visualizersChanged(), after which
// the scene would make the objects again and lose a selected sun's id.
TEST(LightModel, RefreshVisualizer)
{
    RecordedLightModel recorded;
    LightModel&        lights = recorded.model();
    static_cast<void>(lights.addLight(Light::directional(1.0F, 0.0F, 0.0F), true));
    static_cast<void>(recorded.takeVisualizerEvents());
    lights.refreshVisualizer(1);  // has one, but they are hidden
    lights.refreshVisualizer(0);
    lights.refreshVisualizer(5);
    EXPECT_EQ(0, recorded.takeVisualizerEvents());
    EXPECT_TRUE(recorded.takeMovedVisualizers().empty());
    lights.setVisualizersVisible(true);
    static_cast<void>(recorded.takeVisualizerEvents());
    static_cast<void>(recorded.takeMovedVisualizers());
    lights.refreshVisualizer(0);
    lights.refreshVisualizer(1);
    EXPECT_EQ(0, recorded.takeVisualizerEvents());
    EXPECT_EQ((std::vector<std::size_t>{0, 1}), recorded.takeMovedVisualizers());
}

// Showing the visualizers makes those of the lights without one (one visualizersChanged()) and
// moves the one a light already had (Java's updateVisualsForLight() on its existing visuals,
// LightManager.java:172-177), which keeps its objects.
TEST(LightModel, ShowingVisualizersMovesAnExistingOne)
{
    RecordedLightModel recorded;
    LightModel&        lights = recorded.model();
    static_cast<void>(lights.addLight(Light::directional(1.0F, 0.0F, 0.0F), true));
    static_cast<void>(lights.addLight(Light::directional(0.0F, 0.0F, 1.0F), false));
    static_cast<void>(recorded.takeVisualizerEvents());
    lights.setVisualizersVisible(true);
    EXPECT_TRUE(lights.hasVisualizer(1));
    EXPECT_TRUE(lights.hasVisualizer(2));
    EXPECT_EQ(1, recorded.takeVisualizerEvents());
    EXPECT_EQ((std::vector<std::size_t>{1}), recorded.takeMovedVisualizers());
}

// fireLightChanged() calls the listeners with the index.
TEST(LightModel, FireLightChanged)
{
    RecordedLightModel recorded;
    recorded.model().fireLightChanged(0);
    recorded.model().fireLightChanged(3);
    EXPECT_EQ((std::vector<std::size_t>{0, 3}), recorded.takeChangedLights());
}

// The light drag turns light 0 (horizontally about the world's y axis), keeps it normalized, places
// its visualizer again and fires one change of light 0.
TEST(LightModel, RotateMainLightTurnsLightZero)
{
    RecordedLightModel recorded{visualizersShown()};
    LightModel&        lights = recorded.model();
    static_cast<void>(recorded.takeVisualizerEvents());
    const Vector3f before = lights.getLight(0).getDirection();
    lights.rotateMainLight(100.0F, 0.0F);
    const Vector3f& after = lights.getLight(0).getDirection();
    // One radian about y: the height stays, the horizontal part turns.
    EXPECT_NEAR(before.y, after.y, 1.0e-6);
    EXPECT_NEAR(1.0, after.length(), 1.0e-6);
    EXPECT_GT(after.z, 0.0F);
    EXPECT_EQ((std::vector<std::size_t>{0}), recorded.takeChangedLights());
    EXPECT_EQ(0, recorded.takeVisualizerEvents());
    EXPECT_EQ((std::vector<std::size_t>{0}), recorded.takeMovedVisualizers());
}

// A vertical drag turns the light towards or away from the vertical, about the horizontal axis
// across it.
TEST(LightModel, RotateMainLightVertically)
{
    LightModel lights{VisualEffectsSettings{}};
    lights.rotateMainLight(0.0F, 10.0F);
    const Vector3f& after = lights.getLight(0).getDirection();
    // The horizontal direction stays (x = z), the light tilts by 0.1 rad.
    EXPECT_NEAR(after.x, after.z, 1.0e-6);
    EXPECT_GT(after.y, LightModel::designViewLight().getDirection().y);
}

// A light straight down has no horizontal axis (NaN): the vertical part of the drag is dropped.
TEST(LightModel, RotateMainLightStraightDownIgnoresTheVerticalDrag)
{
    LightModel lights{VisualEffectsSettings{}};
    lights.setLight(Light::directional(0.0F, -1.0F, 0.0F), 0);
    lights.rotateMainLight(5.0F, 7.0F);
    EXPECT_EQ((Vector3f{0.0F, -1.0F, 0.0F}), lights.getLight(0).getDirection());
}

// A point light at index 0 is not turned and fires nothing.
TEST(LightModel, RotateMainLightLeavesAPointLight)
{
    RecordedLightModel recorded;
    LightModel&        lights = recorded.model();
    const Light        point  = Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{0.5F});
    lights.setLight(point, 0);
    lights.rotateMainLight(10.0F, -5.0F);
    EXPECT_EQ(point, lights.getLight(0));
    EXPECT_TRUE(recorded.takeChangedLights().empty());
}

// Without a light the drag is a programming error (Java: IndexOutOfBoundsException).
TEST(LightModel, RotateMainLightWithoutLightIsABug)
{
    LightModel lights;
    EXPECT_THROW(lights.rotateMainLight(1.0F, 1.0F), BugError);
}

// visualizerSerial(): a number per visualizer made, kept while the light keeps it (a move, the
// index change of a removal), new when it gains one again or is replaced; 0 without one.
TEST(LightModel, EachVisualizerHasASerialOfItsOwn)
{
    LightModel lights;
    EXPECT_EQ(lights.visualizerSerial(0), 0U);
    lights.addLight(Light::directional(0.0F, -1.0F, 0.0F), false);
    EXPECT_EQ(lights.visualizerSerial(0), 0U);
    lights.addLight(Light::directional(1.0F, -1.0F, 0.0F), true);
    const std::uint64_t first = lights.visualizerSerial(1);
    EXPECT_NE(first, 0U);
    EXPECT_TRUE(lights.hasVisualizer(1));

    // Shown: light 0 gains one, light 1 keeps its own (a move).
    lights.setVisualizersVisible(true);
    const std::uint64_t second = lights.visualizerSerial(0);
    EXPECT_NE(second, 0U);
    EXPECT_NE(second, first);
    EXPECT_EQ(lights.visualizerSerial(1), first);
    lights.refreshVisualizer(1);
    lights.rotateMainLight(4.0F, 2.0F);
    EXPECT_EQ(lights.visualizerSerial(0), second);
    EXPECT_EQ(lights.visualizerSerial(1), first);

    // Replaced: a new visualizer; removed: the later light's moves to its index with its serial.
    lights.setLight(Light::directional(0.0F, 1.0F, 0.0F), 0);
    const std::uint64_t replaced = lights.visualizerSerial(0);
    EXPECT_NE(replaced, second);
    EXPECT_NE(replaced, first);
    EXPECT_TRUE(lights.removeLight(0));
    EXPECT_EQ(lights.visualizerSerial(0), first);
    EXPECT_EQ(lights.visualizerSerial(1), 0U);

    // Hidden, then shown again: a new one.
    lights.setVisualizersVisible(false);
    EXPECT_EQ(lights.visualizerSerial(0), 0U);
    lights.setVisualizersVisible(true);
    EXPECT_NE(lights.visualizerSerial(0), 0U);
    EXPECT_NE(lights.visualizerSerial(0), first);
    EXPECT_NE(lights.visualizerSerial(0), replaced);
}

}  // namespace
}  // namespace QtRocket
