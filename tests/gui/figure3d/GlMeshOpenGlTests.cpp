// The gl suite of GlMesh (gui.opengl): a mesh's upload and its vertex layout as OpenGL holds it
// (36 bytes a vertex, the surface id an integer attribute), drawing and releasing it. That it
// draws where the CPU projects it: FullscreenQuadOpenGlTests.cpp.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlMeshOpenGl = OpenGlTest;

/// A vertex of GlMesh's layout (the core's MeshVertex has the same, Milestone 6 run 2 connects
/// them).
struct LayoutVertex
{
    std::array<float, 3> position;
    std::array<float, 3> normal;
    std::array<float, 2> uv;
    std::int32_t         surfaceId;
};
static_assert(sizeof(LayoutVertex) == GlMesh::kVertexStride);
static_assert(offsetof(LayoutVertex, normal) == GlMesh::kNormalOffset);
static_assert(offsetof(LayoutVertex, uv) == GlMesh::kTexCoordOffset);
static_assert(offsetof(LayoutVertex, surfaceId) == GlMesh::kSurfaceIdOffset);

constexpr std::array<LayoutVertex, 3>  kTriangle{{
    {.position  = {-1.0F, -1.0F, 0.0F},
     .normal    = {0.0F, 0.0F, 1.0F},
     .uv        = {0.0F, 0.0F},
     .surfaceId = 0},
    {.position  = {1.0F, -1.0F, 0.0F},
     .normal    = {0.0F, 0.0F, 1.0F},
     .uv        = {1.0F, 0.0F},
     .surfaceId = 1},
    {.position  = {0.0F, 1.0F, 0.0F},
     .normal    = {0.0F, 0.0F, 1.0F},
     .uv        = {0.5F, 1.0F},
     .surfaceId = 5},
}};
constexpr std::array<std::uint32_t, 3> kIndices{0, 1, 2};

/// An attribute's integer parameter @p name of the bound vertex array.
[[nodiscard]] GLint attributeParameter(const GlFunctions& gl, GLuint attribute, GLenum name)
{
    GLint value = 0;
    gl->glGetVertexAttribiv(attribute, name, &value);
    return value;
}

/// An attribute's offset into its buffer in the bound vertex array.
[[nodiscard]] std::uintptr_t attributeOffset(const GlFunctions& gl, GLuint attribute)
{
    void* pointer = nullptr;
    gl->glGetVertexAttribPointerv(attribute, GL_VERTEX_ATTRIB_ARRAY_POINTER, &pointer);
    return std::bit_cast<std::uintptr_t>(pointer);
}

/// Expects the four attributes of the bound vertex array enabled, 36 bytes apart.
void expectEnabledWithTheStride(const GlFunctions& gl)
{
    for (GLuint attribute = 0; attribute < 4; ++attribute)
    {
        EXPECT_EQ(attributeParameter(gl, attribute, GL_VERTEX_ATTRIB_ARRAY_ENABLED), GL_TRUE)
            << attribute;
        EXPECT_EQ(attributeParameter(gl, attribute, GL_VERTEX_ATTRIB_ARRAY_STRIDE), 36)
            << attribute;
    }
}

TEST_F(GlMeshOpenGl, UploadsTheVerticesInTheirLayout)
{
    const GlFunctions                     gl = currentGlFunctions();
    const Result<std::unique_ptr<GlMesh>> mesh =
        GlMesh::create(gl, std::as_bytes(std::span(kTriangle)), kIndices);
    ASSERT_TRUE(mesh.has_value()) << mesh.error().message;
    EXPECT_EQ((*mesh)->indexCount(), 3);
    ASSERT_NE((*mesh)->vertexArray(), 0U);

    gl->glBindVertexArray((*mesh)->vertexArray());
    expectEnabledWithTheStride(gl);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kPositionLocation, GL_VERTEX_ATTRIB_ARRAY_SIZE), 3);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kNormalLocation, GL_VERTEX_ATTRIB_ARRAY_SIZE), 3);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kTexCoordLocation, GL_VERTEX_ATTRIB_ARRAY_SIZE), 2);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kSurfaceIdLocation, GL_VERTEX_ATTRIB_ARRAY_SIZE), 1);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kSurfaceIdLocation, GL_VERTEX_ATTRIB_ARRAY_INTEGER),
              GL_TRUE);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kSurfaceIdLocation, GL_VERTEX_ATTRIB_ARRAY_TYPE),
              GL_INT);
    EXPECT_EQ(attributeParameter(gl, GlMesh::kNormalLocation, GL_VERTEX_ATTRIB_ARRAY_INTEGER),
              GL_FALSE);
    EXPECT_EQ(attributeOffset(gl, GlMesh::kNormalLocation), GlMesh::kNormalOffset);
    EXPECT_EQ(attributeOffset(gl, GlMesh::kTexCoordLocation), GlMesh::kTexCoordOffset);
    EXPECT_EQ(attributeOffset(gl, GlMesh::kSurfaceIdLocation), GlMesh::kSurfaceIdOffset);
    GLint indexBuffer = 0;
    gl->glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &indexBuffer);
    EXPECT_NE(indexBuffer, 0);
    gl->glBindVertexArray(0);
    expectNoError("after the mesh was uploaded and its layout read");
}

TEST_F(GlMeshOpenGl, ReleasesItsObjects)
{
    const GlFunctions                     gl = currentGlFunctions();
    const Result<std::unique_ptr<GlMesh>> mesh =
        GlMesh::create(gl, std::as_bytes(std::span(kTriangle)), kIndices);
    ASSERT_TRUE(mesh.has_value()) << mesh.error().message;
    const GLuint vertexArray = (*mesh)->vertexArray();
    (*mesh)->release();
    EXPECT_EQ((*mesh)->vertexArray(), 0U);
    EXPECT_EQ((*mesh)->indexCount(), 0);
    EXPECT_EQ(gl->glIsVertexArray(vertexArray), GL_FALSE);
    expectNoError("after the mesh was released");
}

TEST_F(GlMeshOpenGl, AnEmptyMeshDrawsNothing)
{
    const GlFunctions                     gl   = currentGlFunctions();
    const Result<std::unique_ptr<GlMesh>> mesh = GlMesh::create(gl, {}, {});
    ASSERT_TRUE(mesh.has_value()) << mesh.error().message;
    EXPECT_EQ((*mesh)->indexCount(), 0);
    expectNoError("after the empty mesh was uploaded");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
