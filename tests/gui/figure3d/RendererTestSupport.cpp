#include "RendererTestSupport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QImage>
#include <QMatrix4x4>
#include <QOpenGLFunctions_3_2_Core>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QVector3D>
#include <QVector4D>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/CameraPointOfInterestGenerator.h"
#include "QtRocket/figure3d/CaretsPassState.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/MaterialBinding.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RocketRotation.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/AmbientOcclusionPass.h"
#include "QtRocket/gui/figure3d/CameraPointOfInterestPass.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/FxaaPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/OutlinePass.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// A point of a frame in window coordinates (pixels, origin top left, y down; a pixel's centre at
/// its index + 0.5).
struct WindowPoint
{
    double x{0.0};
    double y{0.0};
};

/// @p world taken through @p transform (projection x view x model) onto a frame of @p frameSize, as
/// projectedPixelBounds() maps a point (a test failure behind the camera).
[[nodiscard]] WindowPoint windowPointOf(const QMatrix4x4& transform, const Vector3f& world,
                                        QSize frameSize)
{
    const QVector4D clip = transform.map(QVector4D(world.x, world.y, world.z, 1.0F));
    EXPECT_GT(clip.w(), 0.0F) << "a point behind the camera";
    const float x = ((clip.x() / clip.w()) + 1.0F) / 2.0F * static_cast<float>(frameSize.width());
    const float y = (1.0F - (clip.y() / clip.w())) / 2.0F * static_cast<float>(frameSize.height());
    return {.x = static_cast<double>(x), .y = static_cast<double>(y)};
}

/// The bounding box of the pixels of a frame whose samples triangles cover.
class CoveredPixels
{
public:
    /// The pixels of a frame of @p frameSize whose samples lie at @p samples (offsets within a
    /// pixel, from its top left corner, y down).
    CoveredPixels(QSize frameSize, std::span<const QPointF> samples)
      : m_frameSize(frameSize), m_samples(samples)
    {
    }

    /// Adds the pixels one of whose samples lies in the triangle @p a, @p b, @p c (edges
    /// included).
    void addTriangle(const WindowPoint& a, const WindowPoint& b, const WindowPoint& c)
    {
        for (const QPointF& sample : m_samples)
        {
            addTriangleAt(a, b, c, sample);
        }
    }

    [[nodiscard]] QRect bounds() const noexcept { return m_bounds; }

private:
    /// Where a horizontal line crosses a triangle.
    struct Span
    {
        double left  = std::numeric_limits<double>::infinity();
        double right = -std::numeric_limits<double>::infinity();

        /// Where the line y = @p y crosses the edge @p p, @p q (both ends of a horizontal edge on
        /// it), when it does.
        void add(const WindowPoint& p, const WindowPoint& q, double y)
        {
            if (y < std::min(p.y, q.y) || y > std::max(p.y, q.y))
            {
                return;
            }
            if (p.y == q.y)
            {
                include(p.x);
                include(q.x);
                return;
            }
            include(p.x + ((y - p.y) / (q.y - p.y) * (q.x - p.x)));
        }

        void include(double x)
        {
            left  = std::min(left, x);
            right = std::max(right, x);
        }
    };

    /// Adds the pixels whose sample at @p sample lies in the triangle @p a, @p b, @p c.
    void addTriangleAt(const WindowPoint& a, const WindowPoint& b, const WindowPoint& c,
                       const QPointF& sample)
    {
        const double top    = std::min({a.y, b.y, c.y});
        const double bottom = std::max({a.y, b.y, c.y});
        const int    first  = std::max(0, static_cast<int>(std::ceil(top - sample.y())));
        const int    last =
            std::min(m_frameSize.height() - 1, static_cast<int>(std::floor(bottom - sample.y())));
        for (int row = first; row <= last; ++row)
        {
            const double y = row + sample.y();
            Span         span;
            span.add(a, b, y);
            span.add(b, c, y);
            span.add(c, a, y);
            if (span.left > span.right)
            {
                continue;
            }
            const int left  = std::max(0, static_cast<int>(std::ceil(span.left - sample.x())));
            const int right = std::min(m_frameSize.width() - 1,
                                       static_cast<int>(std::floor(span.right - sample.x())));
            if (left <= right)
            {
                m_bounds = m_bounds.united(QRect(QPoint(left, row), QPoint(right, row)));
            }
        }
    }

    QSize                    m_frameSize;
    std::span<const QPointF> m_samples;
    QRect                    m_bounds;
};

/// The pixels of a frame of @p frameSize that @p objects' triangles cover at @p samples through
/// @p viewProjection (projectedCoveredPixels()).
[[nodiscard]] QRect coveredPixelsThrough(std::span<const SceneObject> objects,
                                         const QMatrix4x4& viewProjection, QSize frameSize,
                                         std::span<const QPointF> samples)
{
    CoveredPixels covered(frameSize, samples);
    for (const SceneObject& object : objects)
    {
        const std::vector<MeshVertex>& vertices = object.getMesh()->vertices();
        const QMatrix4x4         transform = viewProjection * qtMatrixOf(object.getModelMatrix());
        std::vector<WindowPoint> points;
        points.reserve(vertices.size());
        for (const MeshVertex& vertex : vertices)
        {
            points.push_back(windowPointOf(transform, vertex.position, frameSize));
        }
        const std::vector<std::uint32_t>& indices = object.getMesh()->indices();
        for (std::size_t index = 0; index + 2 < indices.size(); index += 3)
        {
            covered.addTriangle(points.at(indices.at(index)), points.at(indices.at(index + 1)),
                                points.at(indices.at(index + 2)));
        }
    }
    return covered.bounds();
}

}  // namespace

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

QRect projectedCoveredPixels(std::span<const SceneObject> objects, const Camera& camera,
                             QSize frameSize, std::span<const QPointF> samples)
{
    return coveredPixelsThrough(
        objects, qtMatrixOf(camera.getProjectionMatrix()) * qtMatrixOf(camera.getViewMatrix()),
        frameSize, samples);
}

QRect projectedCoveredPixels(std::span<const SceneObject> objects, const Matrix4f& viewProjection,
                             QSize frameSize, std::span<const QPointF> samples)
{
    return coveredPixelsThrough(objects, qtMatrixOf(viewProjection), frameSize, samples);
}

QImage depthCoverageImage(const GlFunctions& gl, GLuint depthTexture, int size)
{
    const auto           texels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    std::vector<GLfloat> depths(texels, 0.0F);
    GLint                previous = 0;
    gl->glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    gl->glBindTexture(GL_TEXTURE_2D, depthTexture);
    gl->glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depths.data());
    gl->glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
    QImage image(size, size, QImage::Format_RGBA8888);
    for (int row = 0; row < size; ++row)
    {
        for (int column = 0; column < size; ++column)
        {
            // OpenGL's first row is the bottom one.
            const std::size_t index =
                (static_cast<std::size_t>(size - 1 - row) * static_cast<std::size_t>(size)) +
                static_cast<std::size_t>(column);
            image.setPixel(
                column, row,
                depths.at(index) < 1.0F ? qRgba(0, 0, 0, 255) : qRgba(255, 255, 255, 255));
        }
    }
    return image;
}

std::vector<QPointF> sampleOffsetsOf(const GlFunctions& gl, GLuint framebuffer, int samples)
{
    if (samples < 2)
    {
        return {kPixelCentre.begin(), kPixelCentre.end()};
    }
    GLint previous = 0;
    gl->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous);
    gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
    // The samples the driver gave, which may be more than were asked for (llvmpipe: 4 for 2).
    GLint given = 0;
    gl->glGetIntegerv(GL_SAMPLES, &given);
    std::vector<QPointF> offsets;
    for (GLint index = 0; index < given; ++index)
    {
        std::array<GLfloat, 2> position{};
        gl->glGetMultisamplefv(GL_SAMPLE_POSITION, static_cast<GLuint>(index), position.data());
        // OpenGL's y goes up from the pixel's bottom.
        offsets.emplace_back(static_cast<double>(position[0]),
                             1.0 - static_cast<double>(position[1]));
    }
    gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previous));
    return offsets;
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

QRect projectedPointOfInterestPixels(const Vector3f& center, const Camera& camera, QSize frameSize)
{
    // CameraPointOfInterestPass: scaleWithView 0, fixedScaleFactor 25, viewportHeight the
    // frame's height (at least 1).
    const Mesh      marker = CameraPointOfInterestGenerator::create();
    const QVector4D centerView =
        qtMatrixOf(camera.getViewMatrix()) * QVector4D(center.x, center.y, center.z, 1.0F);
    const float distance = std::max(0.001F, -centerView.z());
    const float scale    = distance * CameraPointOfInterestPass::kFixedScreenScale /
                           std::max(1.0F, static_cast<float>(std::max(1, frameSize.height())));
    std::vector<QVector3D> points;
    for (const std::uint32_t index : marker.indices())
    {
        const Vector3f& position = marker.vertices().at(index).position;
        points.emplace_back(centerView.x() + (position.x * scale),
                            centerView.y() + (position.y * scale),
                            centerView.z() + (position.z * scale));
    }
    return projectedPixelBounds(qtMatrixOf(camera.getProjectionMatrix()), points, frameSize);
}

::testing::AssertionResult texturesUploaded(const FramePlan&         plan,
                                            const DecalTextureCache& textures)
{
    if (textures.failedUploads() != 0)
    {
        return ::testing::AssertionFailure()
               << textures.failedUploads() << " texture uploads failed: "
               << (textures.lastUploadError().has_value() ? textures.lastUploadError()->message
                                                          : std::string());
    }
    std::set<std::size_t> drawn;
    for (const FramePlan::PassKind kind :
         {FramePlan::PassKind::OPAQUE, FramePlan::PassKind::OPAQUE_TEXELS,
          FramePlan::PassKind::TRANSPARENCY, FramePlan::PassKind::ORIGIN_AXES,
          FramePlan::PassKind::ON_TOP_OPAQUE_TEXELS, FramePlan::PassKind::ON_TOP_OPAQUE})
    {
        for (const FramePlan::Draw& draw : plan.pass(kind).draws)
        {
            drawn.insert(draw.object);
        }
    }
    const std::span<const FramePlan::Object> objects = plan.objects();
    for (const std::size_t index : drawn)
    {
        if (index >= objects.size())
        {
            return ::testing::AssertionFailure() << "a draw of no object " << index;
        }
        const MaterialBinding& binding = objects[index].binding;
        if (binding.texture.has_value() && !binding.xrayMode &&
            textures.cachedTextureFor(binding.texture->source) == nullptr)
        {
            return ::testing::AssertionFailure()
                   << "the object " << index << " draws " << binding.texture->source.name
                   << " without its texture";
        }
    }
    return ::testing::AssertionSuccess();
}

::testing::AssertionResult chainedItsPostProcessing(const RealisticRenderer& renderer)
{
    const std::optional<FramePlan>& plan = renderer.lastPlan();
    if (!plan.has_value())
    {
        return ::testing::AssertionFailure() << "no plan";
    }
    const RealisticRenderer::PostProcessingChain& chain = renderer.lastPostProcessingChain();
    if (chain.sceneColor == 0 || chain.sceneColor != renderer.sceneTarget().colorTexture())
    {
        return ::testing::AssertionFailure()
               << "the chain started from texture " << chain.sceneColor << ", not the scene's "
               << renderer.sceneTarget().colorTexture();
    }
    /// A pass of the chain: its kind, what it took and what it gives.
    struct ChainStep
    {
        FramePlan::PassKind kind;
        GLuint              input;
        GLuint              output;
    };
    const std::array<ChainStep, 3> steps{{
        {.kind   = FramePlan::PassKind::AMBIENT_OCCLUSION,
         .input  = chain.ambientOcclusionInput,
         .output = renderer.ambientOcclusionPass().outputTexture()},
        {.kind   = FramePlan::PassKind::OUTLINE,
         .input  = chain.outlineInput,
         .output = renderer.outlinePass().outputTexture()},
        {.kind   = FramePlan::PassKind::FXAA,
         .input  = chain.fxaaInput,
         .output = renderer.fxaaPass().outputTexture()},
    }};
    GLuint                         current = chain.sceneColor;
    for (const ChainStep& step : steps)
    {
        const bool   ran      = plan->runs(step.kind);
        const GLuint expected = ran ? current : 0U;
        if (step.input != expected)
        {
            return ::testing::AssertionFailure()
                   << FramePlan::passName(step.kind) << " took texture " << step.input << ", not "
                   << expected;
        }
        if (ran)
        {
            current = step.output;
        }
    }
    if (chain.output != current)
    {
        return ::testing::AssertionFailure()
               << "the chain gave texture " << chain.output << ", not " << current;
    }
    return ::testing::AssertionSuccess();
}

QRect grownBy(const QRect& rect, int margin)
{
    return rect.adjusted(-margin, -margin, margin, margin);
}

}  // namespace QtRocket::Gui::Test
