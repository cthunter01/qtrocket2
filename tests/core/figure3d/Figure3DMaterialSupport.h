#pragma once

// QtRocket's 3D materials, bindings and frame plans (QtRocket/figure3d/: Material3D,
// MaterialBinding, FramePlan) as the figure3d-materials pins hold them (Figure3DMaterialPins.h):
// a scene's objects grouped as the pins group them, one per component and material role (a mount's
// motor after its roles), with their instances, their material and, per display mode, what the
// frame plan binds and draws for them, ready for Figure3DMaterialPinChecks.h's
// materialObjectsDifferences(). Test-only, Qt-free: QtRocket_test_support, for the core's
// Figure3DMaterialGolden (Milestone 6 run 2, part M1) and the GUI's headless 3D exit (run 4's E2,
// which compares the frame plans its headless backend records the same way).

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "figure3d/Figure3DMaterialPinChecks.h"
#include "figure3d/Figure3DMaterialPins.h"

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
class RocketComponent;
class SceneObject;
class UnfinishedMaterialCache;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// The RenderMode of a pinned mode.
[[nodiscard]] RenderMode renderModeOf(MaterialPinMode mode) noexcept;

/// The pins' quality name ("LOW", "MEDIUM", "HIGH") as a RenderQuality, or nullopt.
[[nodiscard]] std::optional<RenderQuality> renderQualityNamed(std::string_view name) noexcept;

/// @p material as the checks take it: its colour (linear), opacity, shine, roughness and flags; its
/// texture when it is TEXTURED (source, image, edge mode, scaleFromTop, transform column-major);
/// the image of a decal that did not load (SOLID with a texture source) as missingImage.
[[nodiscard]] Material3DValues material3DValuesOf(const Material3D& material);

/// @p binding as the checks take it, with @p draws (FramePlan::drawsOf()) as its draws: the bound
/// texture's border is the sticker's (kStickerBorderColor) for CLAMP_TO_BORDER, none otherwise.
[[nodiscard]] MaterialBindValues materialBindValuesOf(const MaterialBinding&           binding,
                                                      std::span<const FramePlan::Draw> draws);

/// The TextureLoadCheck of the probe's texture loader for @p document's images (README.md
/// "figure3d-materials"): a built-in image always loads; an image of the design loads when the
/// document has it (OpenRocketDocument::findDecalImage()) and its bytes read, at least one (N's
/// rule 1: a decal whose image cannot be read gives no texture). The document must outlive it.
[[nodiscard]] Material3DFactory::TextureLoadCheck documentTextureLoadCheck(
    const OpenRocketDocument& document);

/// The frame plans of @p objects in each mode of @p modes at @p quality, as the pins bind them: a
/// RenderingConfiguration at its defaults with the mode and the quality, nothing selected, no
/// interaction, an 800 x 400 frame (the scene probe's viewport) with the default background,
/// @p preferences and the one @p unfinishedMaterials of the design or case (one binder).
[[nodiscard]] std::map<MaterialPinMode, FramePlan> figure3DMaterialPlansOf(
    std::span<const SceneObject> objects, std::span<const MaterialPinMode> modes,
    RenderQuality quality, const Preferences& preferences,
    UnfinishedMaterialCache& unfinishedMaterials);

/// A scene's objects as the pins group them.
struct Figure3DMaterialRecord
{
    /// One per component and role, by tree index, then PRIMARY, SECONDARY, MOTOR.
    std::vector<MaterialObjectValues> objects;
    /// The motor of each object (MOTOR's: its manufacturer's simple name, designation and digest).
    std::vector<std::optional<MaterialMotorPin>> motors;
    /// What does not hold: an object of no component of the tree, of no pinned role, or whose
    /// material, binding or draws differ from its group's first object's (Java shares one material
    /// among a component role's instances and makes a mount's motors' alike).
    std::vector<std::string> problems;
};

/// @p objects (a scene's, prepareSnapshotObjects()' order) grouped as the pins group them, with
/// their bindings and draws in each plan of @p plans (figure3DMaterialPlansOf() of the same
/// objects); @p treeOrder is the rocket's components in tree order (the pins' tree indices).
[[nodiscard]] Figure3DMaterialRecord figure3DMaterialRecordOf(
    std::span<const SceneObject> objects, const std::map<MaterialPinMode, FramePlan>& plans,
    std::span<const RocketComponent* const> treeOrder);

/// The differences between the pinned objects' motors and @p record's (manufacturer, designation
/// and digest of every MOTOR object, in order); empty when they agree or the counts differ (which
/// materialObjectsDifferences() reports).
[[nodiscard]] std::vector<std::string> figure3DMaterialMotorDifferences(
    std::span<const MaterialObjectPin> expected, const Figure3DMaterialRecord& record,
    std::string_view what);

}  // namespace QtRocket::Test
