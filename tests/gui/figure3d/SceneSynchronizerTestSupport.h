#pragma once

// The 3D scene's objects in a test of the scene synchronizer (SceneSynchronizer) and of the 3D
// view that owns it (View3D): the zero-time timers settled, the objects' ids, and the scene's
// objects against those made afresh from the design (what "the scene follows the design" means).

#include <span>
#include <string>
#include <vector>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class RenderingConfiguration;
class Rocket;
class RocketRotation;
class SceneObject;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// Delivers the posted events, the zero-time timers among them (the synchronizer's rebuild, the
/// headless surface's frame), and the ones they post in turn, then the deletions.
void settleSceneEvents();

/// The ids of @p objects (SceneObject::getId()), in their order.
[[nodiscard]] std::vector<Uuid> sceneObjectIdsOf(std::span<const SceneObject> objects);

/// The materials of the motor objects of the mount @p mountId in @p objects, in their order.
[[nodiscard]] std::vector<Material3D> motorMaterialsOf(std::span<const SceneObject> objects,
                                                       const Uuid&                  mountId);

/// What differs between the scene's objects @p actual and those made afresh from @p rocket
/// (RocketMeshBuilder::buildSnapshot() at @p config's quality, prepareSnapshot() with @p loads),
/// turned with @p rotation (RocketRotation::applyRocketRotationToRocketObjects()): one line per
/// difference, none when the scene follows the design. Compared per object, in order: the kind,
/// the component, the role, the material (but the edge mode and transform of one without a
/// texture, which an update in place keeps from a removed decal, as Java's Appearance3D does), the
/// subject, the mesh's content and the model matrix (relatively, within 1e-5: an incrementally
/// turned matrix against a whole turn); not the ids, which every rebuild makes anew.
[[nodiscard]] std::vector<std::string> sceneDifferencesFromAFreshBuild(
    std::span<const SceneObject> actual, const Rocket& rocket, const RenderingConfiguration& config,
    const RocketRotation& rotation, const Material3DFactory::TextureLoadCheck& loads);

/// The lines of @p differences, one per line (a failure message).
[[nodiscard]] std::string sceneDifferenceText(const std::vector<std::string>& differences);

}  // namespace QtRocket::Gui::Test
