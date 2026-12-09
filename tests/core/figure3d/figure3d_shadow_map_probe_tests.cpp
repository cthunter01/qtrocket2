// figure3d's shadow map fit (ShadowPassState::fitLightSpaceMatrix(), OpenRocket's
// ShadowPass.buildLightSpaceMatrix()) against OpenRocket's own on real scenes: what the probe
// tools/openrocket-probes/figure3d-shadow-map (Figure3DShadowMapProbe) printed
// (Figure3DShadowMapProbeTranscript.h, its expected.txt), done again here on the design view's
// scene of four examples in a window of 800 x 400 at LOW quality with shadows on (the casters of
// the frame plan's SHADOWS pass), lit by the scene's main light (the design view's oblique
// default: lookAt with the up vector +y, the padding and the near and far planes of an oblique
// light), for maps of 1024 and 2048 texels (the projection's centre snapped to whole texels,
// which moves the translation by about 1e-3 between the two). ShadowPassStateTests.cpp pins the
// light straight down (the up vector +z) and the snapping by hand.
//
// Each line: the design, the map's size, whether a matrix was fitted and the scene's object count,
// compared exactly; then the light-space matrix in column order (floats as the hex of their bits),
// each value within 1e-5 of its magnitude (at least 1e-5): the meshes' vertices come through sin
// and cos.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/ShadowPassState.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DDesignSupport.h"
#include "figure3d/Figure3DShadowMapProbeTranscript.h"

namespace QtRocket
{
namespace
{

/// An example the probe fits the map over: its name in the transcript and its file.
struct ShadowMapProbeDesign
{
    std::string_view name;
    std::string_view file;
};

/// The probe's examples, in its order.
constexpr std::array<ShadowMapProbeDesign, 4> kShadowMapProbeDesigns{{
    {.name = "example_a_simple_model_rocket", .file = "data/examples/A simple model rocket.ork"},
    {.name = "example_parallel_booster_staging",
     .file = "data/examples/Parallel booster staging.ork"},
    {.name = "example_pods_airframes_and_winglets",
     .file = "data/examples/Pods--airframes and winglets.ork"},
    {.name = "example_three_stage_low_power_rocket",
     .file = "data/examples/Three stage low power rocket.ork"},
}};

/// The probe's map sizes, in its order.
constexpr std::array<int, 2> kShadowMapProbeSizes{1024, 2048};

/// The window of the probe's scene.
constexpr int kShadowMapProbeWindowWidth  = 800;
constexpr int kShadowMapProbeWindowHeight = 400;

/// The words of a line before the matrix: the design, the size, whether fitted, the objects.
constexpr std::size_t kShadowMapProbeExactWords = 4;

/// The probe's line of a fit: @p name, @p size, whether @p matrix was fitted, @p objects, then the
/// matrix's values in column order as the hex of their bits (the identity when none was fitted).
[[nodiscard]] std::string shadowMapProbeLine(std::string_view name, int size,
                                             const std::optional<Matrix4f>& matrix,
                                             std::size_t                    objects)
{
    std::string line =
        std::format("{} {} {} {}", name, size, matrix.has_value() ? "true" : "false", objects);
    for (const float value : matrix.value_or(Matrix4f{}).data())
    {
        line += std::format(" {:08x}", std::bit_cast<std::uint32_t>(value));
    }
    return line;
}

/// The probe's lines of @p design: its scene at LOW quality with shadows on, the light-space
/// matrix fitted for each map size (none after a failure to load it).
[[nodiscard]] std::vector<std::string> shadowMapProbeLinesOf(const ShadowMapProbeDesign& design)
{
    const Result<Test::Figure3DPinDesign> loaded =
        Test::loadFigure3DPinDesign(design.name, "example", design.file);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << design.name << ": " << loaded.error().message;
        return {};
    }
    const InMemoryPreferences preferences;
    Scene3DOrchestrator       scene(loaded->rocket(), preferences, kShadowMapProbeWindowWidth,
                                    kShadowMapProbeWindowHeight, kShadowMapProbeWindowWidth,
                                    kShadowMapProbeWindowHeight);
    RenderingConfiguration&   config = scene.getRenderingConfiguration();
    config.getQuality().setQuality(RenderQuality::LOW);
    config.getQuality().setShadowsEnabled(true);
    scene.replaceRocketObjects(RocketMeshBuilder::prepareSnapshot(
        RocketMeshBuilder::buildSnapshot(loaded->rocket(), config), config, {}));
    const SceneSelection     selection;
    UnfinishedMaterialCache  materials;
    const FramePlan          plan = FramePlan::create(scene.getObjects(), selection, config,
                                                      FramePlan::Frame{}, preferences, materials);
    std::vector<std::string> lines;
    lines.reserve(kShadowMapProbeSizes.size());
    for (const int size : kShadowMapProbeSizes)
    {
        lines.push_back(
            shadowMapProbeLine(design.name, size,
                               ShadowPassState::fitLightSpaceMatrix(
                                   plan, scene.getObjects(),
                                   scene.getLightModel().getLights().front().getDirection(), size),
                               scene.getObjects().size()));
    }
    return lines;
}

/// Every line the probe printed, done again on QtRocket's scenes.
[[nodiscard]] std::vector<std::string> shadowMapProbeLines()
{
    std::vector<std::string> lines;
    for (const ShadowMapProbeDesign& design : kShadowMapProbeDesigns)
    {
        std::ranges::move(shadowMapProbeLinesOf(design), std::back_inserter(lines));
    }
    return lines;
}

/// The words of a line.
[[nodiscard]] std::vector<std::string_view> shadowMapProbeWords(std::string_view line)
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

/// The float of a word's hex.
[[nodiscard]] float shadowMapProbeValue(std::string_view hex)
{
    return std::bit_cast<float>(
        static_cast<std::uint32_t>(std::stoul(std::string(hex), nullptr, 16)));
}

/// Whether two values of the matrix agree: within 1e-5 of the expected one's magnitude, at least
/// 1e-5.
[[nodiscard]] bool sameShadowMapProbeValue(std::string_view expected, std::string_view actual)
{
    const float expectedValue = shadowMapProbeValue(expected);
    const float actualValue   = shadowMapProbeValue(actual);
    return std::abs(expectedValue - actualValue) <=
           1.0e-5F * std::max(1.0F, std::abs(expectedValue));
}

/// Whether two lines agree: the same words before the matrix, the matrix's values within the
/// tolerance.
[[nodiscard]] bool sameShadowMapProbeLine(std::string_view expected, std::string_view actual)
{
    const std::vector<std::string_view> expectedWords = shadowMapProbeWords(expected);
    const std::vector<std::string_view> actualWords   = shadowMapProbeWords(actual);
    if (expectedWords.size() != actualWords.size() ||
        expectedWords.size() < kShadowMapProbeExactWords)
    {
        return false;
    }
    for (std::size_t i = 0; i < expectedWords.size(); ++i)
    {
        const bool same = i < kShadowMapProbeExactWords
                              ? expectedWords[i] == actualWords[i]
                              : sameShadowMapProbeValue(expectedWords[i], actualWords[i]);
        if (!same)
        {
            return false;
        }
    }
    return true;
}

/// Expects @p actual to be the probe's transcript, line by line.
void expectSameAsShadowMapProbe(const std::vector<std::string>& actual)
{
    const auto& expected = Test::kFigure3DShadowMapProbeTranscript;
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        EXPECT_TRUE(sameShadowMapProbeLine(expected.at(i), actual[i]))
            << "line " << i << "\n  probe:    " << expected.at(i) << "\n  QtRocket: " << actual[i];
    }
}

TEST(Figure3DShadowMapProbe, FitsTheLightSpaceMatrixAsOpenRocket)
{
    expectSameAsShadowMapProbe(shadowMapProbeLines());
}

}  // namespace
}  // namespace QtRocket
