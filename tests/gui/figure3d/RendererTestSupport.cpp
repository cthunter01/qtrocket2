#include "RendererTestSupport.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <QMatrix4x4>
#include <QRect>
#include <QSize>
#include <QVector3D>
#include <QVector4D>

#include "FrameCoverage.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui::Test
{

BluntAlphaIII::BluntAlphaIII()
{
    static_cast<void>(alpha.stage->removeChild(alpha.nose));
    static_cast<void>(alpha.body->removeChild(alpha.fins));
    alpha.nose = nullptr;
    alpha.fins = nullptr;
    alpha.rocket->setSelectedConfiguration(QtRocket::Test::testFcid(0));
}

QMatrix4x4 qtMatrixOf(const Matrix4f& matrix)
{
    QMatrix4x4 result;
    for (std::size_t column = 0; column < 4; ++column)
    {
        for (std::size_t row = 0; row < 4; ++row)
        {
            result(static_cast<int>(row), static_cast<int>(column)) =
                matrix.data().at((column * 4) + row);
        }
    }
    return result;
}

QRect projectedObjectPixels(std::span<const SceneObject> objects, const Camera& camera,
                            QSize frameSize)
{
    std::vector<QVector3D> points;
    for (const SceneObject& object : objects)
    {
        const std::vector<MeshVertex>& vertices = object.getMesh()->vertices();
        for (const std::uint32_t index : object.getMesh()->indices())
        {
            Vector3f world;
            object.getModelMatrix().transformPosition(vertices.at(index).position, world);
            points.emplace_back(world.x, world.y, world.z);
        }
    }
    return projectedPixelBounds(
        qtMatrixOf(camera.getProjectionMatrix()) * qtMatrixOf(camera.getViewMatrix()), points,
        frameSize);
}

QRect projectedCaretPixels(const CaretsPassState& state, const VisualEffectsSettings& effects,
                           const RocketRotation& rotation, const Camera& camera, QSize frameSize)
{
    const CaretsPassState::FrameUniforms uniforms = state.frameUniforms(effects);
    const QMatrix4x4                     view     = qtMatrixOf(camera.getViewMatrix());
    std::vector<QVector3D>               points;
    for (const CaretsPassState::Draw& draw : state.draws())
    {
        Vector3f center;
        rotation.transformRocketPoint(draw.center, center);
        const QVector4D centerView = view * QVector4D(center.x, center.y, center.z, 1.0F);
        const float     distance   = std::max(0.001F, -centerView.z());
        const float     scale =
            uniforms.scaleWithView < 0.5F
                ? distance * uniforms.fixedScaleFactor / std::max(1.0F, uniforms.viewportHeight)
                : 1.0F;
        const Mesh& mesh = state.mesh(draw.caret);
        for (const std::uint32_t index : mesh.indices())
        {
            const Vector3f& position = mesh.vertices().at(index).position;
            points.emplace_back(centerView.x() + (position.x * scale),
                                centerView.y() + (position.y * scale),
                                centerView.z() + (position.z * scale));
        }
    }
    return projectedPixelBounds(qtMatrixOf(camera.getProjectionMatrix()), points, frameSize);
}

QRect grownBy(const QRect& rect, int margin)
{
    return rect.adjusted(-margin, -margin, margin, margin);
}

}  // namespace QtRocket::Gui::Test
