#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// An indexed triangle mesh on the GPU (OpenRocket's GLRenderableMesh, GLRenderableMesh.java): a
/// vertex array, a vertex buffer and an index buffer, drawn as GL_TRIANGLES with 32-bit indices.
///
/// The vertex layout (OpenRocket's Vertex, the core's MeshVertex of figure3d): 36 bytes a vertex,
/// interleaved, in the machine's byte order: the position (3 floats, offset 0, attribute 0), the
/// normal (3 floats, offset 12, attribute 1), the texture coordinates (2 floats, offset 24,
/// attribute 2) and the surface id (one 32-bit int, offset 32, attribute 3, an integer attribute:
/// glVertexAttribIPointer, so that GLSL's `in int aSurfaceID` gets it as it is). The locations are
/// those ShaderProgram binds for the main vertex shader. create() takes the vertices as raw bytes
/// of that layout (std::as_bytes() of a span of the core's MeshVertex, whose static_asserts hold
/// it).
///
/// Made with its context current and released with it current (GlFunctions). Neither copied nor
/// moved. For the GUI thread only.
class GlMesh
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The bytes of a vertex (Vertex.FLOATS_PER_VERTEX * Float.BYTES).
    static constexpr std::size_t kVertexStride = 36;
    /// The offsets of the attributes in a vertex.
    static constexpr std::size_t kPositionOffset  = 0;
    static constexpr std::size_t kNormalOffset    = 12;
    static constexpr std::size_t kTexCoordOffset  = 24;
    static constexpr std::size_t kSurfaceIdOffset = 32;
    /// The attribute locations (GLRenderableMesh.configureVertexAttributes()).
    static constexpr GLuint kPositionLocation  = 0;
    static constexpr GLuint kNormalLocation    = 1;
    static constexpr GLuint kTexCoordLocation  = 2;
    static constexpr GLuint kSurfaceIdLocation = 3;

    /// Uploads the vertices @p vertexBytes (whole vertices of the layout above) and the indices
    /// @p indices (three a triangle, each below the vertices' count) into new buffers of @p gl's
    /// context, which is current (GLRenderableMesh's constructor): an error with the OpenGL errors
    /// left ("mesh buffer upload"), after which nothing is left in OpenGL. A size that is not whole
    /// vertices or an index out of range is a bug.
    [[nodiscard]] static Result<std::unique_ptr<GlMesh>> create(
        const GlFunctions& gl, std::span<const std::byte> vertexBytes,
        std::span<const std::uint32_t> indices);

    /// Only for create(): the uploaded objects.
    GlMesh(Token /*token*/, GlFunctions gl, GLuint vertexArray, GLuint vertexBuffer,
           GLuint indexBuffer, GLsizei indexCount);
    ~GlMesh();

    GlMesh(const GlMesh&)            = delete;
    GlMesh& operator=(const GlMesh&) = delete;
    GlMesh(GlMesh&&)                 = delete;
    GlMesh& operator=(GlMesh&&)      = delete;

    /// Draws the mesh with the program bound by the caller (GLRenderableMesh.render()).
    void render() const;

    /// The indices it draws.
    [[nodiscard]] GLsizei indexCount() const noexcept { return m_indexCount; }
    /// The OpenGL name of its vertex array, 0 once released.
    [[nodiscard]] GLuint vertexArray() const noexcept { return m_vertexArray; }

    /// Deletes the objects now (GLRenderableMesh.cleanup()); its context must be current. Once
    /// only.
    void release();

private:
    GlFunctions m_gl;
    GLuint      m_vertexArray;
    GLuint      m_vertexBuffer;
    GLuint      m_indexBuffer;
    GLsizei     m_indexCount;
};

}  // namespace QtRocket::Gui
