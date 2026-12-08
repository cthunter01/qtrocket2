#include "QtRocket/gui/figure3d/GlMeshCache.h"

#include <expected>
#include <memory>
#include <set>
#include <span>
#include <utility>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMesh.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

GlMeshCache::GlMeshCache(GlFunctions gl) : m_gl(std::move(gl)) { }

GlMeshCache::~GlMeshCache() = default;

Result<const GlMesh*> GlMeshCache::meshFor(const SceneObject& object)
{
    const std::shared_ptr<const Mesh>& mesh = object.getMesh();
    QTROCKET_ASSERT(mesh != nullptr);
    if (const auto found = m_meshes.find(mesh.get()); found != m_meshes.end())
    {
        return found->second.gpuMesh.get();
    }
    QTROCKET_ASSERT(m_gl.isCurrent());
    // The flags an earlier draw of the frame left are not the upload's (GlMesh::create()'s check
    // would blame them on it): reported and cleared first.
    static_cast<void>(GlErrors::reportPendingErrors(m_gl, "mesh buffer upload"));
    Result<std::unique_ptr<GlMesh>> uploaded =
        GlMesh::create(m_gl, std::as_bytes(std::span(mesh->vertices())), mesh->indices());
    if (!uploaded.has_value())
    {
        return std::unexpected(std::move(uploaded.error()));
    }
    ++m_uploads;
    const GlMesh* gpuMesh = uploaded->get();
    m_meshes.emplace(mesh.get(), Entry{.mesh = mesh, .gpuMesh = std::move(*uploaded)});
    return gpuMesh;
}

void GlMeshCache::reclaimUnusedMeshes(std::span<const SceneObject> objects)
{
    std::set<const Mesh*> used;
    for (const SceneObject& object : objects)
    {
        used.insert(object.getMeshKey());
    }
    for (auto entry = m_meshes.begin(); entry != m_meshes.end();)
    {
        if (used.contains(entry->first))
        {
            ++entry;
            continue;
        }
        entry->second.gpuMesh->release();
        entry = m_meshes.erase(entry);
    }
}

void GlMeshCache::release()
{
    for (auto& entry : m_meshes)
    {
        entry.second.gpuMesh->release();
    }
    m_meshes.clear();
}

}  // namespace QtRocket::Gui
