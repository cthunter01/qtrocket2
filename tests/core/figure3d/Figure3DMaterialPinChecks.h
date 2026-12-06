#pragma once

// The comparisons of the 3D materials' pins (Figure3DMaterialPins.h) with what QtRocket's material
// model computes: the differences between a pinned material, binding or object and an actual one
// within the tolerances of decision O-M6-12, as text (empty when they agree). Test-only, Qt-free:
// QtRocket_test_support. The inputs are plain values, which a test fills from QtRocket's
// Material3D, MaterialBinding and frame plan (Milestone 6, run 2: Figure3DMaterialGolden), so that
// the checks hold whatever types the model chooses.
//
// The tolerances: names, flags, counts, the passes and their order exact; every float of a
// material or a binding (colours in linear light, which go through pow, shine, opacity,
// roughness and its scale and strength) within kMaterialValueTolerance * max(1, |expected|); a
// texture transform's entries within kMaterialMatrixTolerance (a fin set's goes through the float
// sine of (float) Math.PI, 8.74e-8, which a C++ sinf may give otherwise).

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "figure3d/Figure3DMaterialPins.h"

namespace QtRocket::Test
{

/// A float v of a material or a binding: kMaterialValueTolerance * max(1, |v|).
inline constexpr double kMaterialValueTolerance = 1e-5;
/// An entry of a texture transform (a matrix).
inline constexpr double kMaterialMatrixTolerance = 1e-5;

/// A material's texture.
struct MaterialTextureValues
{
    TextureSourcePin source{};
    std::string      name;
    /// "REPEAT", "MIRROR", "CLAMP" or "STICKER".
    std::string           edgeMode;
    bool                  scaleFromTop{};
    std::array<float, 16> transform{};
};

/// A material (QtRocket's Material3D).
struct Material3DValues
{
    std::array<float, 3>                 color{};
    float                                opacity{};
    float                                shine{};
    float                                roughness{};
    bool                                 opacityAffectsTexture{};
    bool                                 textured{};
    std::optional<MaterialTextureValues> texture;
    /// The image of a decal whose bytes could not be read.
    std::optional<std::string> missingImage;
};

/// The texture a binding binds.
struct BoundTextureValues
{
    TextureSourcePin source{};
    std::string      name;
    /// "REPEAT", "MIRRORED_REPEAT", "CLAMP_TO_EDGE" or "CLAMP_TO_BORDER".
    std::string                         wrap;
    std::optional<std::array<float, 4>> border;
    std::array<float, 16>               transform{};
};

/// A draw: its pass ("OPAQUE", "OPAQUE_TEXELS", "TRANSPARENT"), culling and hideInnerSurfaces.
struct MaterialDrawValues
{
    std::string pass;
    bool        cull{};
    bool        hideInnerSurfaces{};
};

/// A binding in one mode (QtRocket's MaterialBinding) and its draws (the frame plan's).
struct MaterialBindValues
{
    std::array<float, 3>              color{};
    std::array<float, 3>              specular{};
    bool                              textured{};
    float                             shine{};
    float                             roughnessScale{};
    float                             roughnessStrength{};
    bool                              opacityAffectsTexture{};
    float                             opacity{};
    bool                              xray{};
    std::optional<BoundTextureValues> texture;
    std::vector<MaterialDrawValues>   draws;
};

/// An object of the scene: its component's tree index, its role ("PRIMARY", "SECONDARY",
/// "MOTOR"), its instances, its material and its bindings by mode.
struct MaterialObjectValues
{
    std::size_t                                   tree{};
    std::string                                   role;
    std::size_t                                   instances{};
    Material3DValues                              material;
    std::map<MaterialPinMode, MaterialBindValues> modes;
};

/// The differences of the material @p actual from the pinned @p expected; @p what names it.
[[nodiscard]] std::vector<std::string> materialDifferences(const Material3DPin&    expected,
                                                           const Material3DValues& actual,
                                                           std::string_view        what);

/// The differences of the binding @p actual from the pinned @p expected (its draws too).
[[nodiscard]] std::vector<std::string> materialBindDifferences(const MaterialBindPin&    expected,
                                                               const MaterialBindValues& actual,
                                                               std::string_view          what);

/// The differences of the object @p actual from the pinned @p expected: its identity, instances,
/// material and the binding of every pinned mode (a mode the actual lacks or adds is one).
[[nodiscard]] std::vector<std::string> materialObjectDifferences(const MaterialObjectPin& expected,
                                                                 const MaterialObjectValues& actual,
                                                                 std::string_view            what);

/// The differences of a scene's objects (a design's, or a case's record) from the pinned ones, in
/// order: the count, then each object.
[[nodiscard]] std::vector<std::string> materialObjectsDifferences(
    std::span<const MaterialObjectPin> expected, std::span<const MaterialObjectValues> actual,
    std::string_view what);

/// The values of a pinned material, as a test would fill them from QtRocket's (the floats the
/// pins hold exactly, the doubles narrowed): for a test of the checks, and for the record of a
/// case a test changes from a pinned one.
[[nodiscard]] Material3DValues materialValuesOf(const Material3DPin& pin);

/// The values of a pinned binding (see materialValuesOf()).
[[nodiscard]] MaterialBindValues materialBindValuesOf(const MaterialBindPin& pin);

/// The values of a pinned object (see materialValuesOf()).
[[nodiscard]] MaterialObjectValues materialObjectValuesOf(const MaterialObjectPin& pin);

}  // namespace QtRocket::Test
