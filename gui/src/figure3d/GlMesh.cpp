#include "QtRocket/gui/figure3d/GlMesh.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <memory>
#include <span>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The floats of each attribute (Vertex.POSITION_FLOATS, NORMAL_FLOATS, TEX_COORD_FLOATS,
/// SURFACE_ID_FLOATS).
constexpr GLint kPositionFloats  = 3;
constexpr GLint kNormalFloats    = 3;
constexpr GLint kTexCoordFloats  = 2;
constexpr GLint kSurfaceIdValues = 1;

// The layout is the core's MeshVertex (figure3d), whose vertices the buffers take as bytes.
static_assert(GlMesh::kVertexStride == MeshVertex::kStride);
static_assert(GlMesh::kPositionOffset == MeshVertex::kPositionOffset);
static_assert(GlMesh::kNormalOffset == MeshVertex::kNormalOffset);
static_assert(GlMesh::kTexCoordOffset == MeshVertex::kUvOffset);
static_assert(GlMesh::kSurfaceIdOffset == MeshVertex::kSurfaceIdOffset);

/// The stride as OpenGL takes it.
constexpr auto kStride = static_cast<GLsizei>(GlMesh::kVertexStride);

/// The byte offset @p offset as OpenGL takes an attribute's offset into the bound buffer.
[[nodiscard]] const void* attributeOffset(std::size_t offset)
{
    return std::bit_cast<const void*>(std::uintptr_t{offset});
}

/// GLRenderableMesh.configureVertexAttributes(): the attribute pointers of the bound vertex array
/// and buffer, in sync with the vertex layout and the main vertex shader's inputs.
void configureVertexAttributes(const GlFunctions& gl)
{
    gl->glVertexAttribPointer(GlMesh::kPositionLocation, kPositionFloats, GL_FLOAT, GL_FALSE,
                              kStride, attributeOffset(GlMesh::kPositionOffset));
    gl->glEnableVertexAttribArray(GlMesh::kPositionLocation);
    gl->glVertexAttribPointer(GlMesh::kNormalLocation, kNormalFloats, GL_FLOAT, GL_FALSE, kStride,
                              attributeOffset(GlMesh::kNormalOffset));
    gl->glEnableVertexAttribArray(GlMesh::kNormalLocation);
    gl->glVertexAttribPointer(GlMesh::kTexCoordLocation, kTexCoordFloats, GL_FLOAT, GL_FALSE,
                              kStride, attributeOffset(GlMesh::kTexCoordOffset));
    gl->glEnableVertexAttribArray(GlMesh::kTexCoordLocation);
    // The surface id is an int: an integer attribute pointer, so that GLSL gets it as it is.
    gl->glVertexAttribIPointer(GlMesh::kSurfaceIdLocation, kSurfaceIdValues, GL_INT, kStride,
                               attributeOffset(GlMesh::kSurfaceIdOffset));
    gl->glEnableVertexAttribArray(GlMesh::kSurfaceIdLocation);
}

/// Deletes the objects named (0: none).
void deleteObjects(const GlFunctions& gl, GLuint vertexArray, GLuint vertexBuffer,
                   GLuint indexBuffer)
{
    if (vertexBuffer != 0)
    {
        gl->glDeleteBuffers(1, &vertexBuffer);
    }
    if (indexBuffer != 0)
    {
        gl->glDeleteBuffers(1, &indexBuffer);
    }
    if (vertexArray != 0)
    {
        gl->glDeleteVertexArrays(1, &vertexArray);
    }
}

}  // namespace

Result<std::unique_ptr<GlMesh>> GlMesh::create(const GlFunctions&             gl,
                                               std::span<const std::byte>     vertexBytes,
                                               std::span<const std::uint32_t> indices)
{
    QTROCKET_ASSERT(gl.isCurrent());
    QTROCKET_ASSERT(vertexBytes.size() % kVertexStride == 0);
    const std::size_t vertexCount = vertexBytes.size() / kVertexStride;
    QTROCKET_ASSERT(std::ranges::all_of(
        indices, [vertexCount](std::uint32_t index) { return index < vertexCount; }));
    QTROCKET_ASSERT(indices.size() <=
                    static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()));
    QTROCKET_ASSERT(vertexBytes.size() <=
                    static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max()));

    GLuint vertexArray  = 0;
    GLuint vertexBuffer = 0;
    GLuint indexBuffer  = 0;
    gl->glGenVertexArrays(1, &vertexArray);
    gl->glBindVertexArray(vertexArray);
    gl->glGenBuffers(1, &vertexBuffer);
    gl->glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    gl->glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertexBytes.size()),
                     vertexBytes.data(), GL_STATIC_DRAW);
    gl->glGenBuffers(1, &indexBuffer);
    gl->glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
    gl->glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size_bytes()),
                     indices.data(), GL_STATIC_DRAW);
    configureVertexAttributes(gl);
    const Result<void> uploaded = GlErrors::check(gl, "mesh buffer upload");
    gl->glBindVertexArray(0);
    if (!uploaded.has_value())
    {
        deleteObjects(gl, vertexArray, vertexBuffer, indexBuffer);
        return std::unexpected(uploaded.error());
    }
    return std::make_unique<GlMesh>(Token{}, gl, vertexArray, vertexBuffer, indexBuffer,
                                    static_cast<GLsizei>(indices.size()));
}

GlMesh::GlMesh(Token /*token*/, GlFunctions gl, GLuint vertexArray, GLuint vertexBuffer,
               GLuint indexBuffer, GLsizei indexCount)
  : m_gl(std::move(gl)),
    m_vertexArray(vertexArray),
    m_vertexBuffer(vertexBuffer),
    m_indexBuffer(indexBuffer),
    m_indexCount(indexCount)
{
}

GlMesh::~GlMesh()
{
    if (m_vertexArray != 0 && m_gl.isCurrent())
    {
        deleteObjects(m_gl, m_vertexArray, m_vertexBuffer, m_indexBuffer);
    }
}

void GlMesh::render() const
{
    m_gl->glBindVertexArray(m_vertexArray);
    m_gl->glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, nullptr);
    m_gl->glBindVertexArray(0);
}

void GlMesh::release()
{
    if (m_vertexArray == 0)
    {
        return;
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    deleteObjects(m_gl, m_vertexArray, m_vertexBuffer, m_indexBuffer);
    m_vertexArray  = 0;
    m_vertexBuffer = 0;
    m_indexBuffer  = 0;
    m_indexCount   = 0;
}

}  // namespace QtRocket::Gui
