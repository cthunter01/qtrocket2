#include "QtRocket/rocket/MaterialUse.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"

// MaterialUse: OpenRocket's in-use test of the Materials page
// (MaterialEditPanel.getComponentsThatUseMaterial(), MaterialEditPanel.java:462-486), with the
// fin fillet's material counted (OpenRocket bug 80: FinSet.getAllMaterials() does not list it,
// so Java's page deletes an application material that only fillets use without its warning;
// the scout's probe T3c). OpenRocket has no unit test of it.

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::ComponentFactory;
using QtRocket::ComponentKind;
using QtRocket::EllipticalFinSet;
using QtRocket::ExternalComponent;
using QtRocket::FreeformFinSet;
using QtRocket::InnerTube;
using QtRocket::MassComponent;
using QtRocket::Material;
using QtRocket::MaterialGroup;
using QtRocket::MaterialUse;
using QtRocket::NoseCone;
using QtRocket::Parachute;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::ShockCord;
using QtRocket::TrapezoidFinSet;
using Type = Material::Type;

/// A user-defined document material in the group Custom.
[[nodiscard]] Material docMaterial(Type type, std::string name, double density)
{
    return Material::newMaterial(type, std::move(name), density, true, true);
}

/// The names of @p components.
[[nodiscard]] std::vector<std::string> namesOf(
    const std::vector<const RocketComponent*>& components)
{
    std::vector<std::string> names;
    names.reserve(components.size());
    for (const RocketComponent* component : components)
    {
        names.push_back(component->getName());
    }
    return names;
}

/// Checks that a fin set of @p kind with fillets of @p fillet has getAllMaterials() as Java's
/// (the fin's material only; FinSetTests pins it) and the fillet in MaterialUse::materialsOf().
void expectTheFilletCounts(ComponentKind kind, const Material& fillet)
{
    std::unique_ptr<RocketComponent> component = ComponentFactory::createWithBuiltinMaterials(kind);
    auto&                            fins      = dynamic_cast<QtRocket::FinSet&>(*component);
    fins.setFilletMaterial(fillet);
    EXPECT_EQ(fins.getAllMaterials(), std::vector<Material>{fins.getMaterial()}) << className(kind);
    EXPECT_EQ(MaterialUse::materialsOf(fins), (std::vector<Material>{fins.getMaterial(), fillet}))
        << className(kind);
}

// getAllMaterials(), then a fin set's fillet material; nothing for a component without one.
TEST(MaterialUse, TheMaterialsOfAComponentAreGetAllMaterialsAndTheFillet)
{
    const Material fillet = docMaterial(Type::BULK, "Fillet", 1200.0);
    expectTheFilletCounts(ComponentKind::TRAPEZOID_FIN_SET, fillet);
    expectTheFilletCounts(ComponentKind::ELLIPTICAL_FIN_SET, fillet);
    expectTheFilletCounts(ComponentKind::FREEFORM_FIN_SET, fillet);

    const Parachute chute;
    EXPECT_EQ(MaterialUse::materialsOf(chute),
              (std::vector<Material>{chute.getMaterial(), chute.getLineMaterial()}));
    const ShockCord cord;
    EXPECT_EQ(MaterialUse::materialsOf(cord), std::vector<Material>{cord.getMaterial()});
    const MassComponent mass;
    EXPECT_TRUE(MaterialUse::materialsOf(mass).empty());
    const AxialStage stage;
    EXPECT_TRUE(MaterialUse::materialsOf(stage).empty());
}

// usesMaterial(): equality as Java's equals(), the flags not counted; a fin set whose fillets
// alone hold the material uses it (bug 80).
TEST(MaterialUse, AComponentUsesAnEqualMaterialAndItsFilletsCount)
{
    const Material  material = docMaterial(Type::BULK, "MyMat", 500.0);
    TrapezoidFinSet fins;
    EXPECT_FALSE(MaterialUse::usesMaterial(fins, material));
    fins.setFilletMaterial(material);
    EXPECT_TRUE(MaterialUse::usesMaterial(fins, material));
    EXPECT_TRUE(MaterialUse::usesMaterial(
        fins,
        Material::newMaterial(Type::BULK, "MyMat", 500.0, MaterialGroup::CUSTOM, false, false)));
    EXPECT_FALSE(MaterialUse::usesMaterial(
        fins, Material::newMaterial(Type::BULK, "MyMat", 500.0, MaterialGroup::WOODS, true, true)));
    EXPECT_FALSE(MaterialUse::usesMaterial(fins, docMaterial(Type::BULK, "MyMat", 501.0)));

    // A line material of the same name and density is another material.
    Parachute chute;
    chute.setLineMaterial(docMaterial(Type::LINE, "MyMat", 500.0));
    EXPECT_FALSE(MaterialUse::usesMaterial(chute, material));
    EXPECT_TRUE(MaterialUse::usesMaterial(chute, docMaterial(Type::LINE, "MyMat", 500.0)));
}

// componentsUsingMaterial(): the rocket in Java's pre-order, each component once (Java breaks
// after the first equal material), empty when no component uses it.
TEST(MaterialUse, TheComponentsOfARocketThatUseAMaterialInPreOrder)
{
    const Material material = docMaterial(Type::BULK, "MyMat", 500.0);
    Rocket         rocket;
    auto&          stage = rocket.addChild(std::make_unique<AxialStage>());
    auto&          nose  = stage.addChild(std::make_unique<NoseCone>());
    nose.setName("Nose");
    auto& body = stage.addChild(std::make_unique<BodyTube>());
    body.setName("Body");
    auto& fins = body.addChild(std::make_unique<TrapezoidFinSet>());
    fins.setName("Fins");
    auto& ellipticalFins = body.addChild(std::make_unique<EllipticalFinSet>());
    ellipticalFins.setName("Elliptical fins");
    auto& freeform = body.addChild(std::make_unique<FreeformFinSet>());
    freeform.setName("Freeform fins");
    auto& inner = body.addChild(std::make_unique<InnerTube>());
    inner.setName("Inner tube");

    EXPECT_TRUE(MaterialUse::componentsUsingMaterial(rocket, material).empty());

    inner.setMaterial(material);
    fins.setMaterial(material);
    fins.setFilletMaterial(material);
    freeform.setFilletMaterial(material);
    nose.setMaterial(material);
    EXPECT_EQ(namesOf(MaterialUse::componentsUsingMaterial(rocket, material)),
              (std::vector<std::string>{"Nose", "Fins", "Freeform fins", "Inner tube"}));
    EXPECT_EQ(
        namesOf(MaterialUse::componentsUsingMaterial(rocket, ExternalComponent::defaultMaterial())),
        (std::vector<std::string>{"Body", "Elliptical fins", "Freeform fins"}));
}

}  // namespace
