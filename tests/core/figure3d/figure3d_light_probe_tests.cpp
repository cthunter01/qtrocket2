// figure3d's light model (Light, LightModel) against OpenRocket's own: every case of the probe
// tools/openrocket-probes/figure3d-light (Figure3DLightProbe), run here on the same inputs, printed
// the same way and compared line by line with what the probe printed
// (Figure3DLightProbeTranscript.h, its expected.txt). A line names its inputs, so a case table that
// drifts from the probe's fails as surely as a result does.
//
// The probe calls the private DefaultSceneInputProcessor.updateMainLightRadialAngle() on a Scene's
// LightManager; here LightModel::rotateMainLight() on a LightModel. Java names a light by its
// object, QtRocket by its index: the probe's removeLight(light) and setDirection() on the managed
// light are removeLight(index) and setLight(index) here, and Java's IndexOutOfBoundsException is
// QtRocket's BugError.
//
// A value through sin or cos ('^' in the transcript: a dragged light's direction) is compared
// within 1e-5 of the line's largest '^' magnitude (at least 1), every other value exactly.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/BugError.h"
#include "figure3d/Figure3DLightProbeTranscript.h"

namespace QtRocket
{
namespace
{

using Lines = std::vector<std::string>;

// ---- the probe's case tables

/// DRAGS: single drags from the design view's light (dx, dy).
constexpr std::array<std::array<float, 2>, 24> kDrags{{
    {0.0F, 0.0F},
    {1.0F, 0.0F},
    {0.0F, 1.0F},
    {-1.0F, 0.0F},
    {0.0F, -1.0F},
    {10.0F, -5.0F},
    {-25.0F, 35.0F},
    {25.0F, -35.0F},
    {100.0F, 0.0F},
    {0.0F, 100.0F},
    {0.0F, 157.07964F},
    {0.0F, -157.07964F},
    {314.15927F, 0.0F},
    {628.31854F, 0.0F},
    {0.5F, 0.25F},
    {2.75F, -1.5F},
    {300.0F, 300.0F},
    {-1000.0F, 2000.0F},
    {1.0e-3F, 1.0e-3F},
    {std::numeric_limits<float>::quiet_NaN(), 0.0F},
    {0.0F, std::numeric_limits<float>::quiet_NaN()},
    {std::numeric_limits<float>::infinity(), 0.0F},
    {0.0F, -std::numeric_limits<float>::infinity()},
    {1.0e7F, 0.0F},
}};

/// SEQUENCE: drags applied one after another to the design view's light.
constexpr std::array<std::array<float, 2>, 12> kSequence{{
    {3.0F, -2.0F},
    {7.0F, 4.0F},
    {-5.0F, 6.0F},
    {12.0F, 0.0F},
    {0.0F, -9.0F},
    {-1.5F, 2.5F},
    {40.0F, 10.0F},
    {-33.0F, -21.0F},
    {8.0F, 8.0F},
    {0.25F, -0.75F},
    {-60.0F, 5.0F},
    {2.0F, 30.0F},
}};

/// DIRECTIONS: lights pointing elsewhere, each dragged by kDragsElsewhere.
constexpr std::array<std::array<float, 3>, 10> kDirections{{
    {0.0F, -1.0F, 0.0F},
    {0.0F, 1.0F, 0.0F},
    {1.0e-3F, -1.0F, 0.0F},
    {1.0e-20F, -1.0F, 0.0F},
    {1.0e-30F, -1.0F, 0.0F},
    {1.0F, 0.0F, 0.0F},
    {-1.0F, 0.0F, 0.0F},
    {0.0F, 0.0F, 1.0F},
    {0.0F, 0.0F, -1.0F},
    {0.3F, -0.8F, 0.5F},
}};

/// DRAGS_ELSEWHERE
constexpr std::array<std::array<float, 2>, 4> kDragsElsewhere{{
    {5.0F, 7.0F},
    {0.0F, 20.0F},
    {0.0F, 30.0F},
    {-12.0F, -40.0F},
}};

/// The directions of lights(): Light::directional() and setDirection() of each.
constexpr std::array<std::array<float, 3>, 10> kLightDirections{{
    {-0.5F, -1.0F, -0.5F},
    {1.0F, 0.0F, 0.0F},
    {3.0F, 4.0F, 0.0F},
    {-2.0F, 0.5F, 7.25F},
    {0.0F, 0.0F, 0.0F},
    {1.0e-30F, 0.0F, 0.0F},
    {1.0e-20F, 0.0F, 0.0F},
    {std::numeric_limits<float>::max(), 0.0F, 0.0F},
    {std::numeric_limits<float>::quiet_NaN(), 1.0F, 0.0F},
    {std::numeric_limits<float>::infinity(), 0.0F, 0.0F},
}};

// ---- printing as the probe prints

/// Float.floatToIntBits as hex (every NaN the canonical 7fc00000).
[[nodiscard]] std::string lightProbeHex(float value)
{
    const std::uint32_t bits =
        std::isnan(value) ? 0x7fc00000U : std::bit_cast<std::uint32_t>(value);
    return std::format("{:08x}", bits);
}

[[nodiscard]] std::string lightProbeHexes(std::initializer_list<float> values)
{
    std::string text;
    for (const float value : values)
    {
        if (!text.empty())
        {
            text += ' ';
        }
        text += lightProbeHex(value);
    }
    return text;
}

template <std::size_t N>
[[nodiscard]] std::string lightProbeHexes(const std::array<float, N>& values)
{
    std::string text;
    for (const float value : values)
    {
        if (!text.empty())
        {
            text += ' ';
        }
        text += lightProbeHex(value);
    }
    return text;
}

[[nodiscard]] std::string lightProbeVectorHexes(const Vector3f& v)
{
    return lightProbeHexes({v.x, v.y, v.z});
}

/// The probe's describe(Light).
[[nodiscard]] std::string describeLight(const Light& light)
{
    return std::format(
        "type {} direction {} position {} color {}", lightTypeShaderValue(light.getType()),
        lightProbeVectorHexes(light.getDirection()), lightProbeVectorHexes(light.getPosition()),
        lightProbeVectorHexes(light.getColor()));
}

/// The probe's rotated(Light): the direction through sin and cos.
[[nodiscard]] std::string rotatedLight(const Light& light)
{
    const Vector3f& d = light.getDirection();
    return std::format("type {} direction ^{} ^{} ^{}", lightTypeShaderValue(light.getType()),
                       lightProbeHex(d.x), lightProbeHex(d.y), lightProbeHex(d.z));
}

/// The probe's outcome() of a call Java answers with an IndexOutOfBoundsException (here a
/// BugError).
template <class Call>
[[nodiscard]] std::string_view outOfRangeOutcome(Call call)
{
    try
    {
        call();
    }
    catch (const BugError&)
    {
        return "IndexOutOfBoundsException";
    }
    return "returned";
}

/// A model of the design view's light (the probe's newScene()) counting its light change events.
class CountingLightModel
{
public:
    CountingLightModel()
    {
        m_model.lightChanged().connect([this](std::size_t /*index*/) { ++m_events; });
    }

    [[nodiscard]] LightModel& model() noexcept { return m_model; }

    /// rotateMainLight(); the light change events it fired.
    int drag(float dx, float dy)
    {
        m_events = 0;
        m_model.rotateMainLight(dx, dy);
        return m_events;
    }

private:
    int        m_events{0};
    LightModel m_model{VisualEffectsSettings{}};
};

// ---- the sections

[[nodiscard]] Lines lightLines()
{
    Lines lines;
    for (const std::array<float, 3>& d : kLightDirections)
    {
        lines.push_back(std::format("directional {} -> {}", lightProbeHexes(d),
                                    describeLight(Light::directional(d[0], d[1], d[2]))));
    }
    lines.push_back(std::format(
        "point {} {} -> {}", lightProbeHexes({1.0F, -2.0F, 3.5F}),
        lightProbeHexes({0.5F, 0.25F, 2.0F}),
        describeLight(Light::point(Vector3f{1.0F, -2.0F, 3.5F}, Vector3f{0.5F, 0.25F, 2.0F}))));
    for (const std::array<float, 3>& d : kLightDirections)
    {
        Light light = Light::directional(0.0F, -1.0F, 0.0F);
        light.setDirection(d[0], d[1], d[2]);
        lines.push_back(
            std::format("setDirection {} -> {}", lightProbeHexes(d), describeLight(light)));
    }
    Light moved = Light::directional(0.0F, -1.0F, 0.0F);
    moved.setPosition(4.0F, 5.0F, -6.0F);
    moved.setColor(0.1F, 0.2F, 3.0F);
    lines.push_back(std::format("setPosition setColor {} {} -> {}",
                                lightProbeHexes({4.0F, 5.0F, -6.0F}),
                                lightProbeHexes({0.1F, 0.2F, 3.0F}), describeLight(moved)));
    Light pointMoved = Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{1.0F});
    pointMoved.setDirection(3.0F, 4.0F, 0.0F);
    lines.push_back(std::format("point setDirection {} -> {}", lightProbeHexes({3.0F, 4.0F, 0.0F}),
                                describeLight(pointMoved)));
    return lines;
}

[[nodiscard]] Lines designViewLines()
{
    const LightModel lights{VisualEffectsSettings{}};
    return {std::format("lights -> {} visualizers {}", lights.getLights().size(),
                        lights.areVisualizersVisible()),
            std::format("light 0 -> {}", describeLight(lights.getLight(0)))};
}

[[nodiscard]] Lines managerLines()
{
    Lines      lines;
    LightModel lights{VisualEffectsSettings{}};
    for (int i = 1; i <= 11; ++i)
    {
        lights.addLight(Light::directional(static_cast<float>(i), -1.0F, 0.0F));
        lines.push_back(std::format("addLight {} -> {}", i, lights.getLights().size()));
    }
    lines.push_back(std::format("getLight 9 -> {}", describeLight(lights.getLight(9))));
    lines.push_back(std::format("getLight 10 -> {}", outOfRangeOutcome([&lights] {
                                    static_cast<void>(lights.getLight(10));
                                })));
    // Java's index -1: no light has it.
    lines.push_back(std::format("getLight -1 -> {}", outOfRangeOutcome([&lights] {
                                    static_cast<void>(
                                        lights.getLight(std::numeric_limits<std::size_t>::max()));
                                })));
    lines.push_back(std::format("setLight 10 -> {}", outOfRangeOutcome([&lights] {
                                    lights.setLight(Light::directional(0.0F, 0.0F, 1.0F), 10);
                                })));
    lights.setLight(Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{1.0F}), 3);
    lines.push_back(std::format("setLight 3 point -> {} {}", lights.getLights().size(),
                                describeLight(lights.getLight(3))));
    // The probe's eleventh light was never added: no index names it.
    lights.removeLight(10);
    lines.push_back(std::format("removeLight never added -> {}", lights.getLights().size()));
    lights.removeLight(1);
    lines.push_back(std::format("removeLight 1 -> {} first {}", lights.getLights().size(),
                                describeLight(lights.getLight(1))));
    lights.removeLight(0);
    lines.push_back(std::format("removeLight design view's -> {} first {}",
                                lights.getLights().size(), describeLight(lights.getLight(0))));
    lights.addLight(Light::directional(0.0F, 0.0F, -1.0F));
    lines.push_back(std::format("addLight after remove -> {} last {}", lights.getLights().size(),
                                describeLight(lights.getLights().back())));
    int events = 0;
    lights.lightChanged().connect([&events](std::size_t /*index*/) { ++events; });
    lights.fireLightChanged(0);
    lights.fireLightChanged(1);
    lines.push_back(std::format("fireLightChanged twice -> {}", events));
    lights.setVisualizersVisible(false);
    lines.push_back(
        std::format("setVisualizersVisible false -> {}", lights.areVisualizersVisible()));
    return lines;
}

[[nodiscard]] Lines dragLines()
{
    Lines lines;
    for (const std::array<float, 2>& drag : kDrags)
    {
        CountingLightModel lights;
        const int          events = lights.drag(drag[0], drag[1]);
        lines.push_back(std::format("drag {} -> {} events {}", lightProbeHexes(drag),
                                    rotatedLight(lights.model().getLight(0)), events));
    }
    return lines;
}

[[nodiscard]] Lines sequenceLines()
{
    Lines              lines;
    CountingLightModel lights;
    for (std::size_t i = 0; i < kSequence.size(); ++i)
    {
        const std::array<float, 2>& drag   = kSequence.at(i);
        const int                   events = lights.drag(drag[0], drag[1]);
        lines.push_back(std::format("step {} {} -> {} events {}", i, lightProbeHexes(drag),
                                    rotatedLight(lights.model().getLight(0)), events));
    }
    CountingLightModel pole;
    for (int i = 0; i < 12; ++i)
    {
        const int events = pole.drag(0.0F, 15.0F);
        lines.push_back(std::format("pole {} {} -> {} events {}", i, lightProbeHexes({0.0F, 15.0F}),
                                    rotatedLight(pole.model().getLight(0)), events));
    }
    return lines;
}

[[nodiscard]] Lines elsewhereLines()
{
    Lines lines;
    for (const std::array<float, 3>& direction : kDirections)
    {
        for (const std::array<float, 2>& drag : kDragsElsewhere)
        {
            CountingLightModel lights;
            Light              light = lights.model().getLight(0);
            light.setDirection(direction[0], direction[1], direction[2]);
            lights.model().setLight(light, 0);
            const int events = lights.drag(drag[0], drag[1]);
            lines.push_back(std::format("from {} drag {} -> {} events {}",
                                        lightProbeHexes(direction), lightProbeHexes(drag),
                                        rotatedLight(lights.model().getLight(0)), events));
        }
    }
    return lines;
}

[[nodiscard]] Lines pointLightLines()
{
    CountingLightModel lights;
    lights.model().setLight(Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{0.5F}), 0);
    const int events = lights.drag(10.0F, -5.0F);
    return {std::format("drag {} -> {} events {}", lightProbeHexes({10.0F, -5.0F}),
                        describeLight(lights.model().getLight(0)), events)};
}

// ---- comparing with the probe

/// The lines of the probe's section @p title, without the decimals after " # ".
[[nodiscard]] std::vector<std::string_view> lightProbeSection(std::string_view title)
{
    std::vector<std::string_view> lines;
    bool                          inSection = false;
    for (const std::string_view line : Test::kFigure3DLightProbeTranscript)
    {
        if (line.starts_with("== "))
        {
            inSection = line.substr(3) == title;
            continue;
        }
        if (inSection)
        {
            lines.push_back(line.substr(0, line.find(" # ")));
        }
    }
    return lines;
}

[[nodiscard]] std::vector<std::string_view> lightProbeWords(std::string_view line)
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

[[nodiscard]] float lightProbeFloat(std::string_view hex)
{
    return std::bit_cast<float>(
        static_cast<std::uint32_t>(std::stoul(std::string(hex), nullptr, 16)));
}

/// The largest magnitude of the '^' values of a line's words, at least 1.
[[nodiscard]] float rotationScale(const std::vector<std::string_view>& words)
{
    float scale = 1.0F;
    for (const std::string_view word : words)
    {
        if (word.starts_with('^'))
        {
            const float value = lightProbeFloat(word.substr(1));
            if (std::isfinite(value))
            {
                scale = std::max(scale, std::abs(value));
            }
        }
    }
    return scale;
}

/// Whether two words agree: the same text, or two '^' values within 1e-5 of @p scale (two NaNs
/// agree).
[[nodiscard]] bool sameLightProbeWord(std::string_view expected, std::string_view actual,
                                      float scale)
{
    if (expected == actual)
    {
        return true;
    }
    if (!expected.starts_with('^') || !actual.starts_with('^'))
    {
        return false;
    }
    const float expectedValue = lightProbeFloat(expected.substr(1));
    const float actualValue   = lightProbeFloat(actual.substr(1));
    if (std::isnan(expectedValue) || std::isnan(actualValue))
    {
        return std::isnan(expectedValue) && std::isnan(actualValue);
    }
    return std::abs(expectedValue - actualValue) <= 1.0e-5F * scale;
}

[[nodiscard]] bool sameLightProbeLine(std::string_view expected, std::string_view actual)
{
    const std::vector<std::string_view> expectedWords = lightProbeWords(expected);
    const std::vector<std::string_view> actualWords   = lightProbeWords(actual);
    if (expectedWords.size() != actualWords.size())
    {
        return false;
    }
    const float scale = rotationScale(expectedWords);
    for (std::size_t i = 0; i < expectedWords.size(); ++i)
    {
        if (!sameLightProbeWord(expectedWords[i], actualWords[i], scale))
        {
            return false;
        }
    }
    return true;
}

void expectSameAsLightProbe(std::string_view title, const Lines& actual)
{
    const std::vector<std::string_view> expected = lightProbeSection(title);
    ASSERT_FALSE(expected.empty()) << "no section \"" << title << "\" in the probe's transcript";
    ASSERT_EQ(expected.size(), actual.size()) << "section " << title;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        EXPECT_TRUE(sameLightProbeLine(expected[i], actual[i]))
            << "line " << i << " of section " << title << "\n  probe:    " << expected[i]
            << "\n  QtRocket: " << actual[i];
    }
}

/// The titles of the transcript's sections, in order.
[[nodiscard]] std::vector<std::string> lightProbeSectionTitles()
{
    std::vector<std::string> titles;
    for (const std::string_view line : Test::kFigure3DLightProbeTranscript)
    {
        if (line.starts_with("== "))
        {
            titles.emplace_back(line.substr(3));
        }
    }
    return titles;
}

}  // namespace

TEST(Figure3DLightProbe, LightsAsOpenRocket)
{
    expectSameAsLightProbe("light", lightLines());
}

TEST(Figure3DLightProbe, DesignViewLightAsOpenRocket)
{
    expectSameAsLightProbe("design view", designViewLines());
}

TEST(Figure3DLightProbe, LightManagerAsOpenRocket)
{
    expectSameAsLightProbe("light manager", managerLines());
}

TEST(Figure3DLightProbe, DragsAsOpenRocket)
{
    expectSameAsLightProbe("drag", dragLines());
}

TEST(Figure3DLightProbe, DragSequencesAsOpenRocket)
{
    expectSameAsLightProbe("drag sequence", sequenceLines());
}

TEST(Figure3DLightProbe, DragsOfOtherDirectionsAsOpenRocket)
{
    expectSameAsLightProbe("drag elsewhere", elsewhereLines());
}

TEST(Figure3DLightProbe, PointLightIsNotDraggedAsOpenRocket)
{
    expectSameAsLightProbe("point light", pointLightLines());
}

// The transcript's sections, all compared above.
TEST(Figure3DLightProbe, EverySectionIsCompared)
{
    EXPECT_EQ((std::vector<std::string>{"light", "design view", "light manager", "drag",
                                        "drag sequence", "drag elsewhere", "point light"}),
              lightProbeSectionTitles());
}

}  // namespace QtRocket
