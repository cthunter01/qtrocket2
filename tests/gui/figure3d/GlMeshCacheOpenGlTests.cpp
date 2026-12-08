// The gl suite of GlMeshCache (gui.opengl): each scene mesh uploaded once, at its first use, shared
// by the objects that draw it, and released when no object of the scene draws it any more (a
// rebuilt scene replaces the objects); release() takes the rest; an error an earlier draw left is
// reported, not blamed on an upload. Names and counts are read back.

#include <memory>
#include <utility>
#include <vector>

#include <QOpenGLFunctions_3_2_Core>
#include <QString>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlMeshCacheOpenGl = OpenGlTest;

/// A capability OpenGL does not know (glEnable() of it: GL_INVALID_ENUM).
constexpr GLenum kNoCapability = 0x7FFF;

/// A small sphere's mesh of @p radius.
[[nodiscard]] std::shared_ptr<const Mesh> sphere(float radius)
{
    return std::make_shared<const Mesh>(SphereGenerator::create(radius, 8, 4));
}

/// An object of a component of its own that draws @p mesh.
[[nodiscard]] SceneObject objectOf(std::shared_ptr<const Mesh> mesh)
{
    return SceneObject::componentPart(Uuid::random(), ComponentAppearanceRole::PRIMARY,
                                      std::move(mesh), Matrix4f{}, Material3D{}, MaterialSubject{});
}

/// The vertex array of @p object's mesh in @p cache (0 after a test failure).
[[nodiscard]] GLuint vertexArrayOf(GlMeshCache& cache, const SceneObject& object)
{
    const Result<const GlMesh*> mesh = cache.meshFor(object);
    if (!mesh.has_value())
    {
        ADD_FAILURE() << mesh.error().message;
        return 0;
    }
    return (*mesh)->vertexArray();
}

TEST_F(GlMeshCacheOpenGl, UploadsEachMeshOnceAndReleasesItWhenNoObjectDrawsIt)
{
    const GlFunctions gl = currentGlFunctions();
    GlMeshCache       cache(gl);
    const auto        shared = sphere(1.0F);
    // Two instances of one component and role share their mesh; a third object has its own.
    std::vector<SceneObject> scene{objectOf(shared), objectOf(shared), objectOf(sphere(2.0F))};

    const GLuint sharedArray = vertexArrayOf(cache, scene.at(0));
    EXPECT_EQ(vertexArrayOf(cache, scene.at(1)), sharedArray);
    const GLuint ownArray = vertexArrayOf(cache, scene.at(2));
    EXPECT_NE(ownArray, sharedArray);
    EXPECT_EQ(cache.size(), 2U);
    EXPECT_EQ(cache.uploadCount(), 2U);
    const Result<const GlMesh*> drawn = cache.meshFor(scene.at(0));
    ASSERT_TRUE(drawn.has_value());
    EXPECT_EQ((*drawn)->indexCount(), static_cast<GLsizei>(shared->indices().size()));

    // A frame of the same objects keeps them all.
    cache.reclaimUnusedMeshes(scene);
    EXPECT_EQ(cache.size(), 2U);

    // The third object goes: its mesh is released, the shared one stays.
    scene.pop_back();
    cache.reclaimUnusedMeshes(scene);
    EXPECT_EQ(cache.size(), 1U);
    EXPECT_EQ(gl->glIsVertexArray(ownArray), GL_FALSE);
    EXPECT_EQ(gl->glIsVertexArray(sharedArray), GL_TRUE);
    EXPECT_EQ(vertexArrayOf(cache, scene.at(1)), sharedArray);
    EXPECT_EQ(cache.uploadCount(), 2U);

    // A rebuilt scene: new objects of new meshes replace the old ones.
    const std::vector<SceneObject> rebuilt{objectOf(sphere(1.0F))};
    const GLuint                   rebuiltArray = vertexArrayOf(cache, rebuilt.at(0));
    cache.reclaimUnusedMeshes(rebuilt);
    EXPECT_EQ(cache.size(), 1U);
    EXPECT_EQ(gl->glIsVertexArray(sharedArray), GL_FALSE);
    EXPECT_EQ(cache.uploadCount(), 3U);

    cache.release();
    EXPECT_EQ(cache.size(), 0U);
    EXPECT_EQ(gl->glIsVertexArray(rebuiltArray), GL_FALSE);
    expectNoError("after the cache's release");
}

TEST_F(GlMeshCacheOpenGl, AnErrorLeftBeforeAnUploadIsReportedAndNotBlamedOnIt)
{
    const GlFunctions              gl = currentGlFunctions();
    GlMeshCache                    cache(gl);
    const std::vector<SceneObject> scene{objectOf(sphere(1.0F))};
    {
        // An earlier draw's error (a capability OpenGL does not know enabled): logged, cleared,
        // and the mesh uploaded (Java's check would fail the upload for it).
        const ExpectedQtMessage pending(QStringLiteral(
            "^OpenGL errors pending before mesh buffer upload, not its own: GL_INVALID_ENUM$"));
        gl->glEnable(kNoCapability);
        EXPECT_NE(vertexArrayOf(cache, scene.at(0)), 0U);
        EXPECT_EQ(pending.count(), 1);
    }
    // The transient error of a native window alone: cleared silently.
    GLuint framebuffer = 0;
    gl->glGenFramebuffers(1, &framebuffer);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    gl->glClear(GL_COLOR_BUFFER_BIT);
    gl->glBindFramebuffer(GL_FRAMEBUFFER, gl.defaultFramebuffer());
    gl->glDeleteFramebuffers(1, &framebuffer);
    const std::vector<SceneObject> other{objectOf(sphere(2.0F))};
    EXPECT_NE(vertexArrayOf(cache, other.at(0)), 0U);
    EXPECT_EQ(cache.uploadCount(), 2U);
    expectNoError("after the uploads");
    cache.release();
}

TEST_F(GlMeshCacheOpenGl, AnEmptySceneReleasesEveryMesh)
{
    const GlFunctions              gl = currentGlFunctions();
    GlMeshCache                    cache(gl);
    const std::vector<SceneObject> scene{objectOf(sphere(1.0F)), objectOf(sphere(0.5F))};
    const GLuint                   first = vertexArrayOf(cache, scene.at(0));
    static_cast<void>(vertexArrayOf(cache, scene.at(1)));
    cache.reclaimUnusedMeshes({});
    EXPECT_EQ(cache.size(), 0U);
    EXPECT_EQ(gl->glIsVertexArray(first), GL_FALSE);
    expectNoError("after every mesh was released");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
