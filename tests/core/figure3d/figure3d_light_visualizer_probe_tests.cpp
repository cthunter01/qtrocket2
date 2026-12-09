// figure3d's light visualizer (LightVisualizer, placed by Scene3DOrchestrator) against OpenRocket's
// own on a real scene: every step of the probe tools/openrocket-probes/figure3d-light-visualizer
// (Figure3DLightVisualizerProbe), done again here on "A simple model rocket" in the design view's
// scene of a window of 800 x 400 with "Show light visualizers" on, printed the same way and
// compared line by line with what the probe printed (Figure3DLightVisualizerProbeTranscript.h, its
// expected.txt): the light's direction, the camera's eye and the model matrix of each part.
//
// The probe places its own parts with LightVisualizer.updateVisualsForLight() where Java's light
// manager would (Java's parts need OpenGL to be made); here the orchestrator makes and moves its
// parts itself (the constructor's camera listener, LightModel::visualizerMoved()). The steps: made
// (with the builder's camera), the fit, the light's drag by (40, -25), an orbit by (5, 0), the
// rocket turned by (30, 10) (the parts stay), an orbit by (-3, 2), a point light's two parts.
//
// The probe marks with '^' every value that may come through sin, cos or pow at some step: the
// light's direction, the camera's eye and every entry of a part's model matrix (the exact ones too,
// such as a point light's translation and a sphere's identity rotation). A '^' value is compared
// within 1e-5 of its magnitude (at least 1e-5); the light's position, the only values without '^',
// exactly.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DLightVisualizerProbeTranscript.h"

namespace QtRocket
{
namespace
{

using Lines = std::vector<std::string>;

/// The window of the probe's scene.
constexpr int kWindowWidth  = 800;
constexpr int kWindowHeight = 400;

/// @p value as the probe prints a float: the hex of its bits, '^' before it when it may come
/// through sin, cos or pow at some step (@p throughTrig: the probe's rule for each kind of value).
[[nodiscard]] std::string visualizerProbeFloat(float value, bool throughTrig)
{
    return std::format("{}{:08x}", throughTrig ? "^" : "", std::bit_cast<std::uint32_t>(value));
}

/// The probe's print(): the step's title, the light's line, and each part's model matrix.
void printVisualizerStep(Lines& lines, std::string_view step, const Light& light,
                         const Camera& camera, std::span<const SceneObject* const> parts)
{
    lines.push_back(std::format("== {}", step));
    const Vector3f eye = camera.getPosition();
    lines.push_back(std::format(
        "light {} direction {} {} {} position {} {} {} eye {} {} {}",
        light.getType() == LightType::DIRECTIONAL ? 0 : 1,
        visualizerProbeFloat(light.getDirection().x, true),
        visualizerProbeFloat(light.getDirection().y, true),
        visualizerProbeFloat(light.getDirection().z, true),
        visualizerProbeFloat(light.getPosition().x, false),
        visualizerProbeFloat(light.getPosition().y, false),
        visualizerProbeFloat(light.getPosition().z, false), visualizerProbeFloat(eye.x, true),
        visualizerProbeFloat(eye.y, true), visualizerProbeFloat(eye.z, true)));
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        std::string line = std::format("part {}", i);
        for (const float value : parts[i]->getModelMatrix().data())
        {
            line += ' ';
            line += visualizerProbeFloat(value, true);
        }
        lines.push_back(std::move(line));
    }
}

/// The parts of light @p index's visualizer in @p scene, in their order.
[[nodiscard]] std::vector<const SceneObject*> partsOf(const Scene3DOrchestrator& scene,
                                                      std::size_t                index)
{
    std::vector<const SceneObject*> parts;
    for (const Uuid& id : scene.lightVisualizerParts(index))
    {
        const auto part = std::ranges::find(scene.getObjects(), id, &SceneObject::getId);
        if (part != scene.getObjects().end())
        {
            parts.push_back(&*part);
        }
    }
    return parts;
}

/// The probe's steps on QtRocket's scene of @p design.
[[nodiscard]] Lines visualizerProbeLines(const Test::Figure3DPinDesign& design)
{
    InMemoryPreferences preferences;
    View3DPreferences::setLightVisualizersVisible(preferences, true);
    Scene3DOrchestrator scene(design.rocket(), preferences, kWindowWidth, kWindowHeight,
                              kWindowWidth, kWindowHeight);
    const Camera&       camera = scene.getCamera();
    LightModel&         lights = scene.getLightModel();
    Lines               lines;
    const auto          print = [&](std::string_view step, std::size_t index) {
        printVisualizerStep(lines, step, lights.getLight(index), camera, partsOf(scene, index));
    };

    print("made", 0);
    scene.focusOnRocket();
    print("fit", 0);
    scene.update();

    // The right drag's light turn (SceneInput's LIGHT mode, DefaultSceneInputProcessor.
    // updateMainLightRadialAngle()).
    lights.rotateMainLight(40.0F, -25.0F);
    print("light drag 40 -25", 0);
    scene.update();

    scene.getCameraController().handleOrbit(5.0F, 0.0F);
    print("orbit 5 0", 0);
    scene.update();

    // Scene.orbitRocket(30, 10, 1): the rocket turns (there are no rocket objects), the parts stay.
    static_cast<void>(scene.getRocketRotation().orbitRocket(30.0F, 10.0F, 1.0F));
    print("rocket turned 30 10", 0);
    scene.getCameraController().handleOrbit(-3.0F, 2.0F);
    print("rocket turned 30 10, orbit -3 2", 0);

    static_cast<void>(lights.addLight(
        Light::point(Vector3f(1.0F, 2.0F, 3.0F), Vector3f(1.0F, 0.5F, 0.25F)), true));
    print("point light", 1);
    return lines;
}

/// The words of a line.
[[nodiscard]] std::vector<std::string_view> visualizerProbeWords(std::string_view line)
{
    std::vector<std::string_view> words;
    std::size_t                   start = 0;
    while (start <= line.size())
    {
        const std::size_t end = std::min(line.find(' ', start), line.size());
        words.push_back(line.substr(start, end - start));
        start = end + 1;
    }
    return words;
}

/// The float of a word's hex (without its '^').
[[nodiscard]] float visualizerProbeValue(std::string_view hex)
{
    return std::bit_cast<float>(
        static_cast<std::uint32_t>(std::stoul(std::string(hex), nullptr, 16)));
}

/// Whether two words agree: the same text, or two '^' values within 1e-5 of the expected one's
/// magnitude, at least 1e-5 (two NaNs agree).
[[nodiscard]] bool sameVisualizerProbeWord(std::string_view expected, std::string_view actual)
{
    if (expected == actual)
    {
        return true;
    }
    if (!expected.starts_with('^') || !actual.starts_with('^'))
    {
        return false;
    }
    const float expectedValue = visualizerProbeValue(expected.substr(1));
    const float actualValue   = visualizerProbeValue(actual.substr(1));
    if (std::isnan(expectedValue) || std::isnan(actualValue))
    {
        return std::isnan(expectedValue) && std::isnan(actualValue);
    }
    return std::abs(expectedValue - actualValue) <=
           1.0e-5F * std::max(1.0F, std::abs(expectedValue));
}

/// Whether two lines agree word by word.
[[nodiscard]] bool sameVisualizerProbeLine(std::string_view expected, std::string_view actual)
{
    const std::vector<std::string_view> expectedWords = visualizerProbeWords(expected);
    const std::vector<std::string_view> actualWords   = visualizerProbeWords(actual);
    return expectedWords.size() == actualWords.size() &&
           std::ranges::equal(expectedWords, actualWords, sameVisualizerProbeWord);
}

/// Expects @p actual to be the probe's transcript, line by line.
void expectSameAsVisualizerProbe(const Lines& actual)
{
    const auto& expected = Test::kFigure3DLightVisualizerProbeTranscript;
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        EXPECT_TRUE(sameVisualizerProbeLine(expected.at(i), actual[i]))
            << "line " << i << "\n  probe:    " << expected.at(i) << "\n  QtRocket: " << actual[i];
    }
}

TEST(Figure3DLightVisualizerProbe, PlacesTheVisualizerAsOpenRocket)
{
    const Result<QtRocket::Test::Figure3DPinDesign> design = QtRocket::Test::loadFigure3DPinDesign(
        "example_a_simple_model_rocket", "example", "data/examples/A simple model rocket.ork");
    ASSERT_TRUE(design.has_value()) << design.error().message;
    expectSameAsVisualizerProbe(visualizerProbeLines(*design));
}

}  // namespace
}  // namespace QtRocket
