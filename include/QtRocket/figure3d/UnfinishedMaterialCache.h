#pragma once

#include <cstddef>
#include <map>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/rocket/ComponentKind.h"

namespace QtRocket
{

/// The class default materials "3D Unfinished" draws, made once per component class (OpenRocket's
/// DefaultMaterialBinder.unfinishedAppearanceCache: computeIfAbsent(component class,
/// createDefaultAppearance), DefaultMaterialBinder.java:42, 58-62, 179-194, and its cleanup()).
///
/// MaterialBinding::compute() takes one so that a bind in "3D Unfinished" neither rebuilds the
/// class default (its colour through pow, its image name) nor asks the texture check again for
/// every object of every frame: the renderer (Milestone 6 run 3) keeps one for as long as its GL
/// context, as Java keeps one per binder ("unfinished appearances own GL textures, so they must
/// stay scoped to a single renderer/context"), and clears it when it releases its resources. A
/// default's image is a built-in resource (rocket/DefaultAppearance), which never changes, so a
/// cached default stays right; what the texture check answered for it at the first bind stays too,
/// as Java's cached Appearance3D keeps its texture or its SOLID style.
///
/// Only the defaults are cached: the class default colours of "3D Figure" come from the preferences
/// at every bind (OpenRocket bug 117, MaterialBinding::figureSourceColor()).
///
/// It belongs to the GUI thread, as the renderer does.
class UnfinishedMaterialCache
{
public:
    /// An empty cache whose defaults ask @p loads whether their images can be drawn (empty: every
    /// image can; Material3DFactory::TextureLoadCheck).
    explicit UnfinishedMaterialCache(Material3DFactory::TextureLoadCheck loads = {});

    /// The default material of the class @p kind (Material3DFactory::createDefaultFrom(kind,
    /// loads)), made at the first call for @p kind; the reference stays valid until clear() or the
    /// cache's end.
    [[nodiscard]] const Material3D& materialFor(ComponentKind kind);

    /// The number of classes whose default has been made.
    [[nodiscard]] std::size_t size() const noexcept { return m_materials.size(); }

    /// cleanup(): forgets every default (the next materialFor() makes it again).
    void clear() noexcept;

private:
    Material3DFactory::TextureLoadCheck m_loads;
    /// A node container: a default's reference survives the later insertions.
    std::map<ComponentKind, Material3D> m_materials;
};

}  // namespace QtRocket
