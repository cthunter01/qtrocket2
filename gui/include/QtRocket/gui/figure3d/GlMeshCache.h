#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <span>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// The scene's meshes on the GPU: one GlMesh per mesh of the scene's objects, keyed by the mesh's
/// identity (SceneObject::getMeshKey(): the instances of one component and role, the instances of
/// one mount's motor and the three origin axes share theirs), uploaded the first time an object of
/// the mesh is drawn and released when no object of the scene draws it any more. OpenRocket makes
/// the renderables when it prepares the scene's snapshot (RocketMeshBuilder.prepareSnapshot(), an
/// IdentityHashMap<Mesh, SharedRenderable> that uploads each mesh once: GLRenderableMesh) and
/// releases them by reference count when a rebuilt scene replaces the objects; QtRocket's scene
/// objects hold the meshes on the CPU (built on the GUI thread without a context), and the
/// renderer of each OpenGL context holds this cache (O-M6-18: no SharedRenderable, no
/// GpuResourceTracker).
///
/// meshFor() uploads with the context current (the frame's draw); reclaimUnusedMeshes() releases
/// the meshes the scene's objects no longer name (the renderer calls it before it draws a frame,
/// with the frame's objects: after a rebuild, the previous scene's meshes go); release() releases
/// every mesh (the renderer's release, with the context current, on
/// QOpenGLContext::aboutToBeDestroyed()). The cache holds each mesh it uploaded
/// (std::shared_ptr<const Mesh>), so that its address, the key, cannot be another mesh's while it
/// is known.
///
/// Made and used with its context current (GlFunctions); a GlMesh not released goes with the
/// cache, deleted only while its context is current. Neither copied nor moved. For the GUI thread
/// only.
class GlMeshCache
{
public:
    /// An empty cache of meshes in @p gl's context.
    explicit GlMeshCache(GlFunctions gl);
    ~GlMeshCache();

    GlMeshCache(const GlMeshCache&)            = delete;
    GlMeshCache& operator=(const GlMeshCache&) = delete;
    GlMeshCache(GlMeshCache&&)                 = delete;
    GlMeshCache& operator=(GlMeshCache&&)      = delete;

    /// The GPU mesh of @p object's mesh, uploaded now (GlMesh::create() of the mesh's vertices and
    /// indices; the context must be current) when the cache has none yet: the upload's error (the
    /// OpenGL errors left, "mesh buffer upload") when it fails, which the cache does not remember
    /// (the next frame tries again). The errors an earlier draw of the frame left are cleared
    /// before the upload and logged as a warning, not blamed on it
    /// (GlErrors::reportPendingErrors(): Java uploads behind the scene's resource boundary). The
    /// mesh stays valid until reclaimUnusedMeshes() or release() releases it.
    [[nodiscard]] Result<const GlMesh*> meshFor(const SceneObject& object);

    /// Releases the meshes that no object of @p objects draws (the scene's objects of the frame
    /// about to be drawn), and forgets them. The context must be current when one is released.
    void reclaimUnusedMeshes(std::span<const SceneObject> objects);

    /// Releases every mesh and forgets them; the context must be current when there is one.
    void release();

    /// The meshes on the GPU.
    [[nodiscard]] std::size_t size() const noexcept { return m_meshes.size(); }
    /// How many meshes it uploaded so far (released ones included).
    [[nodiscard]] std::size_t uploadCount() const noexcept { return m_uploads; }

private:
    /// One mesh on the GPU, with the CPU mesh it was uploaded from (which keeps the key's address).
    struct Entry
    {
        std::shared_ptr<const Mesh> mesh;
        std::unique_ptr<GlMesh>     gpuMesh;
    };

    GlFunctions                  m_gl;
    std::map<const Mesh*, Entry> m_meshes;
    std::size_t                  m_uploads = 0;
};

}  // namespace QtRocket::Gui
