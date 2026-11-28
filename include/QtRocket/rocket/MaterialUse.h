#pragma once

#include <vector>

#include "QtRocket/material/Material.h"

namespace QtRocket
{

class Rocket;
class RocketComponent;

/// Which components of a design use a material: OpenRocket's in-use test of the Materials page
/// (MaterialEditPanel.getComponentsThatUseMaterial(), MaterialEditPanel.java:462-486), which the
/// page's Delete and Edit ask for every open design before they remove a material or turn an
/// application material into a document material of the designs using it.
///
/// A component uses a material when one of its materials equals it (Material::operator==,
/// Java's equals(): the type, name, density, shear modulus and group; the user-defined and
/// document flags do not count). Its materials are RocketComponent::getAllMaterials() and, for a
/// fin set, the fillet material.
///
/// Deviation from OpenRocket (bug 80): Java's FinSet does not list its fillet material in
/// getAllMaterials() (FinSet.java:1570-1591; only ExternalComponent.java:163 adds the fin's own
/// material), so a material that only fillets use is not in use there: the page deletes an
/// application material a fillet still uses without its warning and without keeping it for the
/// design, and the design's fillets then hold a material that no list shows. Here the fillet's
/// material counts. RocketComponent::getAllMaterials() stays as Java's: it decides which
/// materials the .ork loader registers in the document and the saver lists.
///
/// No state; the class only groups the functions (Java's are private methods of the page).
class MaterialUse
{
public:
    MaterialUse() = delete;

    /// The materials of @p component that count as in use, in this order:
    /// RocketComponent::getAllMaterials(), then the fillet material of a fin set (FinSet; the
    /// fix of bug 80, see the class comment). Empty for a component without a material.
    [[nodiscard]] static std::vector<Material> materialsOf(const RocketComponent& component);

    /// Whether one of materialsOf(@p component) equals @p material (Material::operator==).
    [[nodiscard]] static bool usesMaterial(const RocketComponent& component,
                                           const Material&        material);

    /// The components of @p rocket that use @p material (usesMaterial()), in the order of
    /// Java's iteration of the rocket: pre-order from the rocket itself
    /// (RocketComponent::subtree()). Empty when none does (Java leaves such a design out of its
    /// map). The pointers are the rocket's components: valid until its next TREE or UNDO change.
    [[nodiscard]] static std::vector<const RocketComponent*> componentsUsingMaterial(
        const Rocket& rocket, const Material& material);
};

}  // namespace QtRocket
