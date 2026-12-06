#include "figure3d/Figure3DMaterialPinChecks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "figure3d/Figure3DMaterialPins.h"

namespace QtRocket::Test
{

namespace
{

using Differences = std::vector<std::string>;

/// Whether @p actual differs from @p expected by more than @p tolerance (a NaN equals a NaN alone).
[[nodiscard]] bool differs(double expected, double actual, double tolerance) noexcept
{
    if (std::isnan(expected) || std::isnan(actual))
    {
        return std::isnan(expected) != std::isnan(actual);
    }
    return std::abs(expected - actual) > tolerance;
}

/// The tolerance of a material's or a binding's float @p expected.
[[nodiscard]] double valueTolerance(double expected) noexcept
{
    return kMaterialValueTolerance * std::max(1.0, std::abs(expected));
}

void compareValue(double expected, float actual, std::string_view what, Differences& out)
{
    if (differs(expected, static_cast<double>(actual), valueTolerance(expected)))
    {
        out.push_back(std::format("{}: {} instead of {}", what, actual, expected));
    }
}

template <std::size_t N>
void compareValues(const std::array<double, N>& expected, const std::array<float, N>& actual,
                   std::string_view what, Differences& out)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        if (differs(expected.at(i), static_cast<double>(actual.at(i)),
                    valueTolerance(expected.at(i))))
        {
            out.push_back(
                std::format("{}[{}]: {} instead of {}", what, i, actual.at(i), expected.at(i)));
        }
    }
}

void compareMatrix(const std::array<double, 16>& expected, const std::array<float, 16>& actual,
                   std::string_view what, Differences& out)
{
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        if (differs(expected.at(i), static_cast<double>(actual.at(i)), kMaterialMatrixTolerance))
        {
            out.push_back(
                std::format("{}[{}]: {} instead of {}", what, i, actual.at(i), expected.at(i)));
        }
    }
}

void compareFlag(bool expected, bool actual, std::string_view what, Differences& out)
{
    if (expected != actual)
    {
        out.push_back(std::format("{}: {} instead of {}", what, actual, expected));
    }
}

void compareText(std::string_view expected, std::string_view actual, std::string_view what,
                 Differences& out)
{
    if (expected != actual)
    {
        out.push_back(std::format("{}: '{}' instead of '{}'", what, actual, expected));
    }
}

[[nodiscard]] std::string_view sourceName(TextureSourcePin source) noexcept
{
    return source == TextureSourcePin::BUILTIN ? "builtin" : "document";
}

void compareSource(TextureSourcePin expected, TextureSourcePin actual, std::string_view what,
                   Differences& out)
{
    compareText(sourceName(expected), sourceName(actual), what, out);
}

void compareMaterialTexture(const std::optional<MaterialTexturePin>&    expected,
                            const std::optional<MaterialTextureValues>& actual,
                            std::string_view what, Differences& out)
{
    if (expected.has_value() != actual.has_value())
    {
        out.push_back(std::format("{}: {} instead of {}", what,
                                  actual.has_value() ? "a texture" : "no texture",
                                  expected.has_value() ? "a texture" : "none"));
        return;
    }
    if (!expected.has_value() || !actual.has_value())
    {
        return;
    }
    compareSource(expected->source, actual->source, std::format("{}'s source", what), out);
    compareText(expected->name, actual->name, std::format("{}'s image", what), out);
    compareText(expected->edgeMode, actual->edgeMode, std::format("{}'s edge mode", what), out);
    compareFlag(expected->scaleFromTop, actual->scaleFromTop,
                std::format("{}'s scaleFromTop", what), out);
    compareMatrix(expected->transform, actual->transform, std::format("{}'s transform", what), out);
}

void compareBoundTexture(const std::optional<BoundTexturePin>&    expected,
                         const std::optional<BoundTextureValues>& actual, std::string_view what,
                         Differences& out)
{
    if (expected.has_value() != actual.has_value())
    {
        out.push_back(std::format("{}: {} instead of {}", what,
                                  actual.has_value() ? "a bound texture" : "no texture",
                                  expected.has_value() ? "a bound texture" : "none"));
        return;
    }
    if (!expected.has_value() || !actual.has_value())
    {
        return;
    }
    compareSource(expected->source, actual->source, std::format("{}'s source", what), out);
    compareText(expected->name, actual->name, std::format("{}'s image", what), out);
    compareText(expected->wrap, actual->wrap, std::format("{}'s wrap", what), out);
    if (expected->border.has_value() != actual->border.has_value())
    {
        out.push_back(std::format("{}: a border colour {}", what,
                                  actual->border.has_value() ? "too many" : "missing"));
    }
    else if (expected->border.has_value() && actual->border.has_value())
    {
        compareValues(*expected->border, *actual->border, std::format("{}'s border", what), out);
    }
    compareMatrix(expected->transform, actual->transform, std::format("{}'s transform", what), out);
}

void compareDraws(std::span<const MaterialDrawPin>    expected,
                  std::span<const MaterialDrawValues> actual, std::string_view what,
                  Differences& out)
{
    if (expected.size() != actual.size())
    {
        out.push_back(
            std::format("{}: {} draws instead of {}", what, actual.size(), expected.size()));
        return;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const std::string draw = std::format("{}'s draw {}", what, i);
        compareText(expected[i].pass, actual[i].pass, draw + "'s pass", out);
        compareFlag(expected[i].cull, actual[i].cull, draw + "'s culling", out);
        compareFlag(expected[i].hideInnerSurfaces, actual[i].hideInnerSurfaces,
                    draw + "'s hideInnerSurfaces", out);
    }
}

void compareModes(const MaterialObjectPin& expected, const MaterialObjectValues& actual,
                  std::string_view what, Differences& out)
{
    for (const auto& [mode, bind] : expected.modes)
    {
        const auto        found = actual.modes.find(mode);
        const std::string here  = std::format("{} in {}", what, materialPinModeName(mode));
        if (found == actual.modes.end())
        {
            out.push_back(here + ": not bound");
            continue;
        }
        const Differences differences = materialBindDifferences(bind, found->second, here);
        out.insert(out.end(), differences.begin(), differences.end());
    }
    for (const auto& [mode, bind] : actual.modes)
    {
        if (!expected.modes.contains(mode))
        {
            out.push_back(std::format("{} in {}: bound, which is not pinned", what,
                                      materialPinModeName(mode)));
        }
    }
}

template <std::size_t N>
[[nodiscard]] std::array<float, N> narrowed(const std::array<double, N>& values)
{
    std::array<float, N> result{};
    std::ranges::transform(values, result.begin(),
                           [](double value) { return static_cast<float>(value); });
    return result;
}

}  // namespace

std::vector<std::string> materialDifferences(const Material3DPin&    expected,
                                             const Material3DValues& actual, std::string_view what)
{
    Differences out;
    compareValues(expected.color, actual.color, std::format("{}'s colour", what), out);
    compareValue(expected.opacity, actual.opacity, std::format("{}'s opacity", what), out);
    compareValue(expected.shine, actual.shine, std::format("{}'s shine", what), out);
    compareValue(expected.roughness, actual.roughness, std::format("{}'s roughness", what), out);
    compareFlag(expected.opacityAffectsTexture, actual.opacityAffectsTexture,
                std::format("{}'s opacityAffectsTexture", what), out);
    compareFlag(expected.textured, actual.textured, std::format("{} textured", what), out);
    compareMaterialTexture(expected.texture, actual.texture, std::format("{}'s texture", what),
                           out);
    compareText(expected.missingImage.value_or(""), actual.missingImage.value_or(""),
                std::format("{}'s missing image", what), out);
    return out;
}

std::vector<std::string> materialBindDifferences(const MaterialBindPin&    expected,
                                                 const MaterialBindValues& actual,
                                                 std::string_view          what)
{
    Differences out;
    compareValues(expected.color, actual.color, std::format("{}'s colour", what), out);
    compareValues(expected.specular, actual.specular, std::format("{}'s specular", what), out);
    compareFlag(expected.textured, actual.textured, std::format("{} textured", what), out);
    compareValue(expected.shine, actual.shine, std::format("{}'s shine", what), out);
    compareValue(expected.roughnessScale, actual.roughnessScale,
                 std::format("{}'s roughness scale", what), out);
    compareValue(expected.roughnessStrength, actual.roughnessStrength,
                 std::format("{}'s roughness strength", what), out);
    compareFlag(expected.opacityAffectsTexture, actual.opacityAffectsTexture,
                std::format("{}'s opacityAffectsTexture", what), out);
    compareValue(expected.opacity, actual.opacity, std::format("{}'s opacity", what), out);
    compareFlag(expected.xray, actual.xray, std::format("{}'s x-ray flag", what), out);
    compareBoundTexture(expected.texture, actual.texture, std::format("{}'s texture", what), out);
    compareDraws(expected.draws, actual.draws, what, out);
    return out;
}

std::vector<std::string> materialObjectDifferences(const MaterialObjectPin&    expected,
                                                   const MaterialObjectValues& actual,
                                                   std::string_view            what)
{
    Differences out;
    if (expected.tree != actual.tree || expected.role != actual.role)
    {
        out.push_back(std::format("{}: the {} of component {} instead of the {} of {}", what,
                                  actual.role, actual.tree, expected.role, expected.tree));
        return out;
    }
    if (expected.instances != actual.instances)
    {
        out.push_back(std::format("{}: {} instances instead of {}", what, actual.instances,
                                  expected.instances));
    }
    const Differences material =
        materialDifferences(expected.material, actual.material, std::format("{}'s material", what));
    out.insert(out.end(), material.begin(), material.end());
    compareModes(expected, actual, what, out);
    return out;
}

std::vector<std::string> materialObjectsDifferences(std::span<const MaterialObjectPin>    expected,
                                                    std::span<const MaterialObjectValues> actual,
                                                    std::string_view                      what)
{
    Differences out;
    if (expected.size() != actual.size())
    {
        out.push_back(
            std::format("{}: {} objects instead of {}", what, actual.size(), expected.size()));
        return out;
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const Differences differences = materialObjectDifferences(
            expected[i], actual[i],
            std::format("{}: object {} ({} {}, {})", what, i, expected[i].className,
                        expected[i].name, expected[i].role));
        out.insert(out.end(), differences.begin(), differences.end());
    }
    return out;
}

Material3DValues materialValuesOf(const Material3DPin& pin)
{
    Material3DValues values{.color                 = narrowed(pin.color),
                            .opacity               = static_cast<float>(pin.opacity),
                            .shine                 = static_cast<float>(pin.shine),
                            .roughness             = static_cast<float>(pin.roughness),
                            .opacityAffectsTexture = pin.opacityAffectsTexture,
                            .textured              = pin.textured,
                            .texture               = std::nullopt,
                            .missingImage          = pin.missingImage};
    if (pin.texture.has_value())
    {
        values.texture = MaterialTextureValues{.source       = pin.texture->source,
                                               .name         = pin.texture->name,
                                               .edgeMode     = pin.texture->edgeMode,
                                               .scaleFromTop = pin.texture->scaleFromTop,
                                               .transform    = narrowed(pin.texture->transform)};
    }
    return values;
}

MaterialBindValues materialBindValuesOf(const MaterialBindPin& pin)
{
    MaterialBindValues values{.color                 = narrowed(pin.color),
                              .specular              = narrowed(pin.specular),
                              .textured              = pin.textured,
                              .shine                 = static_cast<float>(pin.shine),
                              .roughnessScale        = static_cast<float>(pin.roughnessScale),
                              .roughnessStrength     = static_cast<float>(pin.roughnessStrength),
                              .opacityAffectsTexture = pin.opacityAffectsTexture,
                              .opacity               = static_cast<float>(pin.opacity),
                              .xray                  = pin.xray,
                              .texture               = std::nullopt,
                              .draws                 = {}};
    if (pin.texture.has_value())
    {
        values.texture = BoundTextureValues{.source    = pin.texture->source,
                                            .name      = pin.texture->name,
                                            .wrap      = pin.texture->wrap,
                                            .border    = std::nullopt,
                                            .transform = narrowed(pin.texture->transform)};
        if (pin.texture->border.has_value())
        {
            values.texture->border = narrowed(*pin.texture->border);
        }
    }
    for (const MaterialDrawPin& draw : pin.draws)
    {
        values.draws.push_back(MaterialDrawValues{
            .pass = draw.pass, .cull = draw.cull, .hideInnerSurfaces = draw.hideInnerSurfaces});
    }
    return values;
}

MaterialObjectValues materialObjectValuesOf(const MaterialObjectPin& pin)
{
    MaterialObjectValues values{.tree      = pin.tree,
                                .role      = pin.role,
                                .instances = pin.instances,
                                .material  = materialValuesOf(pin.material),
                                .modes     = {}};
    for (const auto& [mode, bind] : pin.modes)
    {
        values.modes.emplace(mode, materialBindValuesOf(bind));
    }
    return values;
}

}  // namespace QtRocket::Test
