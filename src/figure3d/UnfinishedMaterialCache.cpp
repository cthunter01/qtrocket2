#include "QtRocket/figure3d/UnfinishedMaterialCache.h"

#include <utility>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/rocket/ComponentKind.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/rendering/
// DefaultMaterialBinder.java's unfinishedAppearanceCache (commit 5f164fd0e), without its GL state.

namespace QtRocket
{

UnfinishedMaterialCache::UnfinishedMaterialCache(Material3DFactory::TextureLoadCheck loads)
  : m_loads{std::move(loads)}
{
}

const Material3D& UnfinishedMaterialCache::materialFor(ComponentKind kind)
{
    const auto found = m_materials.find(kind);
    if (found != m_materials.end())
    {
        return found->second;
    }
    return m_materials.emplace(kind, Material3DFactory::createDefaultFrom(kind, m_loads))
        .first->second;
}

void UnfinishedMaterialCache::clear() noexcept
{
    m_materials.clear();
}

}  // namespace QtRocket
