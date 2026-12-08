#include "SceneSynchronizerTestSupport.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QEvent>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The relative tolerance of a model matrix's entries (an incremental rotation against a whole
/// one: the scene pins and Scene3DOrchestrator's tests compare them so).
constexpr float kMatrixTolerance = 1e-5F;
/// The rounds of settleSceneEvents(): a rebuild's timer, then the frame it asks for.
constexpr int kSettleRounds = 3;

/// Whether @p a and @p b agree within kMatrixTolerance (relative to @p b's entry, at least 1).
[[nodiscard]] bool modelMatricesAgree(const Matrix4f& a, const Matrix4f& b)
{
    for (std::size_t index = 0; index < a.data().size(); ++index)
    {
        const float scale = std::max(1.0F, std::abs(b.data().at(index)));
        if (std::abs(a.data().at(index) - b.data().at(index)) > kMatrixTolerance * scale)
        {
            return false;
        }
    }
    return true;
}

/// @p material as it is drawn (sceneDifferencesFromAFreshBuild()).
[[nodiscard]] Material3D drawnPartOf(Material3D material)
{
    if (!material.getTextureSource().has_value())
    {
        const Material3D fresh;
        material.setEdgeMode(fresh.getEdgeMode());
        material.getTextureTransform() = fresh.getTextureTransform();
    }
    return material;
}

/// What differs between the object @p index, @p actual, and @p expected.
[[nodiscard]] std::vector<std::string> objectDifferences(std::size_t        index,
                                                         const SceneObject& actual,
                                                         const SceneObject& expected)
{
    std::vector<std::string> differences;
    if (actual.getKind() != expected.getKind() ||
        actual.getComponentId() != expected.getComponentId() ||
        actual.getAppearanceRole() != expected.getAppearanceRole())
    {
        differences.push_back(std::format("object {}: another part", index));
    }
    if (!(drawnPartOf(actual.getMaterial()) == drawnPartOf(expected.getMaterial())))
    {
        differences.push_back(std::format("object {}: another material", index));
    }
    if (!(actual.getMaterialSubject() == expected.getMaterialSubject()))
    {
        differences.push_back(std::format("object {}: another subject", index));
    }
    if (actual.getMesh() == nullptr || expected.getMesh() == nullptr ||
        !(*actual.getMesh() == *expected.getMesh()))
    {
        differences.push_back(std::format("object {}: another mesh", index));
    }
    if (!modelMatricesAgree(actual.getModelMatrix(), expected.getModelMatrix()))
    {
        differences.push_back(std::format("object {}: another model matrix", index));
    }
    return differences;
}

}  // namespace

void settleSceneEvents()
{
    for (int round = 0; round < kSettleRounds; ++round)
    {
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

std::vector<Uuid> sceneObjectIdsOf(std::span<const SceneObject> objects)
{
    std::vector<Uuid> ids;
    ids.reserve(objects.size());
    for (const SceneObject& object : objects)
    {
        ids.push_back(object.getId());
    }
    return ids;
}

std::vector<Material3D> motorMaterialsOf(std::span<const SceneObject> objects, const Uuid& mountId)
{
    std::vector<Material3D> materials;
    for (const SceneObject& object : objects)
    {
        if (object.isMotor() && object.getComponentId() == mountId)
        {
            materials.push_back(object.getMaterial());
        }
    }
    return materials;
}

std::vector<std::string> sceneDifferencesFromAFreshBuild(
    std::span<const SceneObject> actual, const Rocket& rocket, const RenderingConfiguration& config,
    const RocketRotation& rotation, const Material3DFactory::TextureLoadCheck& loads)
{
    std::vector<SceneObject> expected = RocketMeshBuilder::prepareSnapshot(
        RocketMeshBuilder::buildSnapshot(rocket, config), config, loads);
    rotation.applyRocketRotationToRocketObjects(expected);
    if (actual.size() != expected.size())
    {
        return {std::format("{} objects, {} expected", actual.size(), expected.size())};
    }
    std::vector<std::string> differences;
    for (std::size_t index = 0; index < actual.size(); ++index)
    {
        for (std::string& difference : objectDifferences(index, actual[index], expected[index]))
        {
            differences.push_back(std::move(difference));
        }
    }
    return differences;
}

std::string sceneDifferenceText(const std::vector<std::string>& differences)
{
    std::string text;
    for (const std::string& difference : differences)
    {
        text += difference;
        text += '\n';
    }
    return text;
}

}  // namespace QtRocket::Gui::Test
