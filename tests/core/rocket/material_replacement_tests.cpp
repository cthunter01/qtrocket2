#include <cstddef>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentFactory.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/StructuralComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/preset/ComponentPreset.h"
#include "QtRocket/rocket/preset/ComponentPresetFactory.h"
#include "QtRocket/rocket/preset/ComponentPresetType.h"
#include "QtRocket/rocket/preset/TypedPropertyMap.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Signal.h"

// RocketComponent::replaceMaterial() and its overrides: the core of what OpenRocket's Materials
// page does to a document material the user edits (MaterialEditPanel.java:248-256, m.loadFrom(mat)
// on the instance the components share), in QtRocket's value semantics. OpenRocket has no unit
// test of it; the expectations are its behaviour as the scout's MaterialsProbe printed it for the
// same edits (handoff/m5-scout/evidence/m5-scout-materials/evidence/MaterialsProbe.txt: S1, the
// components' values and flags after the edit; S10, the flags of the edited material reaching
// the components) and the fields Java's loadFrom() reaches: the six material fields of
// ExternalComponent, StructuralComponent, RecoveryDevice, Parachute (its lines), ShockCord and
// FinSet (its fillets).

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::BugError;
using QtRocket::ComponentChangeEvent;
using QtRocket::ComponentFactory;
using QtRocket::ComponentKind;
using QtRocket::ComponentPreset;
using QtRocket::ComponentPresetFactory;
using QtRocket::ComponentPresetType;
using QtRocket::ExternalComponent;
using QtRocket::FinSet;
using QtRocket::Manufacturer;
using QtRocket::Material;
using QtRocket::MaterialGroup;
using QtRocket::MaterialStorage;
using QtRocket::ModId;
using QtRocket::NoseCone;
using QtRocket::Parachute;
using QtRocket::RecoveryDevice;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::ShockCord;
using QtRocket::StructuralComponent;
using QtRocket::TrapezoidFinSet;
using QtRocket::TypedPropertyMap;
using Type = Material::Type;

/// A user-defined document material in the group Custom (Java: Material.newMaterial(type, name,
/// density, true, true), the material the Materials page edits).
[[nodiscard]] Material docMaterial(Type type, std::string name, double density)
{
    return Material::newMaterial(type, std::move(name), density, true, true);
}

/// One material slot of a component: which of the six fields, and what it holds.
struct Slot
{
    std::string name;
    Material    material;
};

/// The material slots of @p component, read through the getters: "material" (ExternalComponent,
/// StructuralComponent, RecoveryDevice, ShockCord), "line" (Parachute) and "fillet" (FinSet).
[[nodiscard]] std::vector<Slot> slotsOf(const RocketComponent& component)
{
    std::vector<Slot> slots;
    if (const auto* external = dynamic_cast<const ExternalComponent*>(&component))
    {
        slots.push_back({.name = "material", .material = external->getMaterial()});
    }
    if (const auto* structural = dynamic_cast<const StructuralComponent*>(&component))
    {
        slots.push_back({.name = "material", .material = structural->getMaterial()});
    }
    if (const auto* device = dynamic_cast<const RecoveryDevice*>(&component))
    {
        slots.push_back({.name = "material", .material = device->getMaterial()});
    }
    if (const auto* cord = dynamic_cast<const ShockCord*>(&component))
    {
        slots.push_back({.name = "material", .material = cord->getMaterial()});
    }
    if (const auto* chute = dynamic_cast<const Parachute*>(&component))
    {
        slots.push_back({.name = "line", .material = chute->getLineMaterial()});
    }
    if (const auto* fins = dynamic_cast<const FinSet*>(&component))
    {
        slots.push_back({.name = "fillet", .material = fins->getFilletMaterial()});
    }
    return slots;
}

/// "name:TYPE|name|density|shear|group" of every slot, the flags as "ud,doc" when set.
[[nodiscard]] std::vector<std::string> describe(const std::vector<Slot>& slots)
{
    std::vector<std::string> lines;
    lines.reserve(slots.size());
    for (const Slot& slot : slots)
    {
        lines.push_back(slot.name + ":" + slot.material.toStorableString() +
                        (slot.material.isUserDefined() ? ",ud" : "") +
                        (slot.material.isDocumentMaterial() ? ",doc" : ""));
    }
    return lines;
}

/// Gives every slot of @p component of the type of @p material that material, through the
/// setters.
void fillSlots(RocketComponent& component, const Material& material)
{
    if (auto* external = dynamic_cast<ExternalComponent*>(&component);
        external != nullptr && material.getType() == Type::BULK)
    {
        external->setMaterial(material);
    }
    if (auto* structural = dynamic_cast<StructuralComponent*>(&component);
        structural != nullptr && material.getType() == Type::BULK)
    {
        structural->setMaterial(material);
    }
    if (auto* device = dynamic_cast<RecoveryDevice*>(&component);
        device != nullptr && material.getType() == Type::SURFACE)
    {
        device->setMaterial(material);
    }
    if (auto* cord = dynamic_cast<ShockCord*>(&component);
        cord != nullptr && material.getType() == Type::LINE)
    {
        cord->setMaterial(material);
    }
    if (auto* chute = dynamic_cast<Parachute*>(&component);
        chute != nullptr && material.getType() == Type::LINE)
    {
        chute->setLineMaterial(material);
    }
    if (auto* fins = dynamic_cast<FinSet*>(&component);
        fins != nullptr && material.getType() == Type::BULK)
    {
        fins->setFilletMaterial(material);
    }
}

/// The slot names of a component of @p kind, in slotsOf()'s order: Java's six fields.
[[nodiscard]] std::vector<std::string> expectedSlotNames(ComponentKind kind)
{
    switch (kind)
    {
        case ComponentKind::BODY_TUBE:
        case ComponentKind::TRANSITION:
        case ComponentKind::NOSE_CONE:
        case ComponentKind::TUBE_FIN_SET:
        case ComponentKind::LAUNCH_LUG:
        case ComponentKind::RAIL_BUTTON:
        case ComponentKind::INNER_TUBE:
        case ComponentKind::TUBE_COUPLER:
        case ComponentKind::ENGINE_BLOCK:
        case ComponentKind::CENTERING_RING:
        case ComponentKind::BULKHEAD:
        case ComponentKind::SHOCK_CORD:
        case ComponentKind::STREAMER:
            return {"material"};
        case ComponentKind::TRAPEZOID_FIN_SET:
        case ComponentKind::ELLIPTICAL_FIN_SET:
        case ComponentKind::FREEFORM_FIN_SET:
            return {"material", "fillet"};
        case ComponentKind::PARACHUTE:
            return {"material", "line"};
        case ComponentKind::ROCKET:
        case ComponentKind::AXIAL_STAGE:
        case ComponentKind::PARALLEL_STAGE:
        case ComponentKind::POD_SET:
        case ComponentKind::MASS_COMPONENT:
            return {};
    }
    return {};
}

/// The three old materials (one per type) and their replacements: the same names with new
/// densities, as an edit of the density on the Materials page gives them.
struct Edits
{
    std::vector<Material> old{docMaterial(Type::BULK, "MyBulk", 500.0),
                              docMaterial(Type::SURFACE, "MySurface", 0.05),
                              docMaterial(Type::LINE, "MyLine", 0.002)};
    std::vector<Material> replacements{docMaterial(Type::BULK, "MyBulk", 600.0),
                                       docMaterial(Type::SURFACE, "MySurface", 0.06),
                                       docMaterial(Type::LINE, "MyLine", 0.003)};
};

/// The names of the slots of @p component, in slotsOf()'s order.
[[nodiscard]] std::vector<std::string> slotNamesOf(const RocketComponent& component)
{
    const std::vector<Slot>  slots = slotsOf(component);
    std::vector<std::string> names;
    names.reserve(slots.size());
    for (const Slot& slot : slots)
    {
        names.push_back(slot.name);
    }
    return names;
}

/// Checks that replacing @p old with @p replacement on @p component, whose slots of that type
/// hold @p old (fillSlots()), writes exactly those slots, and that replaceMaterial() returns
/// whether the component has a slot of that type.
void expectTheSlotsOfItsTypeAreReplaced(RocketComponent& component, const Material& old,
                                        const Material& replacement)
{
    const std::string context =
        std::string{className(component.kind())} + " " + std::string{toString(old.getType())};
    const std::vector<Slot> before    = slotsOf(component);
    bool                    ofTheType = false;
    std::vector<Slot>       expected;
    expected.reserve(before.size());
    for (const Slot& slot : before)
    {
        const bool replaced = slot.material.getType() == old.getType();
        // fillSlots() gave every slot of the type the old material.
        EXPECT_TRUE(!replaced || slot.material == old) << context << " " << slot.name;
        ofTheType = ofTheType || replaced;
        expected.push_back({.name = slot.name, .material = replaced ? replacement : slot.material});
    }
    EXPECT_EQ(component.replaceMaterial(old, replacement), ofTheType) << context;
    EXPECT_EQ(describe(slotsOf(component)), describe(expected)) << context;
}

/// Checks a component of @p kind whose slots hold the old materials of @p edits: its slots are
/// Java's fields of its class, and each replacement writes the slots of its type
/// (expectTheSlotsOfItsTypeAreReplaced()).
void expectEachTypeReplacesItsSlots(ComponentKind kind, const Edits& edits)
{
    std::unique_ptr<RocketComponent> component = ComponentFactory::createWithBuiltinMaterials(kind);
    for (const Material& old : edits.old)
    {
        fillSlots(*component, old);
    }
    EXPECT_EQ(slotNamesOf(*component), expectedSlotNames(kind)) << className(kind);
    for (std::size_t i = 0; i < edits.old.size(); ++i)
    {
        expectTheSlotsOfItsTypeAreReplaced(*component, edits.old[i], edits.replacements[i]);
    }
}

// Every kind: the slots of a component are Java's six fields, and each replacement writes the
// slots of its type that hold the old material and returns whether one did.
TEST(MaterialReplacement, EverySlotOfTheOldMaterialGetsTheReplacement)
{
    const Edits edits;
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        if (kind == ComponentKind::ROCKET)
        {
            continue;
        }
        expectEachTypeReplacesItsSlots(kind, edits);
    }
}

// The base version (the rocket, the stages, a mass component) replaces nothing.
TEST(MaterialReplacement, AComponentWithoutAMaterialReplacesNothing)
{
    Rocket         rocket;
    const Material old         = docMaterial(Type::BULK, "MyBulk", 500.0);
    const Material replacement = docMaterial(Type::BULK, "MyBulk", 600.0);
    EXPECT_FALSE(rocket.replaceMaterial(old, replacement));
    const std::unique_ptr<RocketComponent> mass =
        ComponentFactory::createWithBuiltinMaterials(ComponentKind::MASS_COMPONENT);
    EXPECT_FALSE(mass->replaceMaterial(old, replacement));
}

// Equality is Material::operator== (Java's equals()): another group, density or name is another
// material, and the flags do not count.
TEST(MaterialReplacement, OnlyAnEqualMaterialIsReplaced)
{
    BodyTube       body;
    const Material old         = docMaterial(Type::BULK, "MyBulk", 500.0);
    const Material replacement = docMaterial(Type::BULK, "MyBulk", 600.0);

    body.setMaterial(
        Material::newMaterial(Type::BULK, "MyBulk", 500.0, MaterialGroup::WOODS, true, true));
    EXPECT_FALSE(body.replaceMaterial(old, replacement));
    body.setMaterial(docMaterial(Type::BULK, "MyBulk", 501.0));
    EXPECT_FALSE(body.replaceMaterial(old, replacement));
    body.setMaterial(docMaterial(Type::BULK, "MyBulk2", 500.0));
    EXPECT_FALSE(body.replaceMaterial(old, replacement));
    EXPECT_EQ(body.getMaterial().getName(), "MyBulk2");

    // Not user-defined and no document material, but equal: replaced (as Java's equals()).
    body.setMaterial(
        Material::newMaterial(Type::BULK, "MyBulk", 500.0, MaterialGroup::CUSTOM, false, false));
    EXPECT_TRUE(body.replaceMaterial(old, replacement));
    EXPECT_EQ(body.getMaterial().getDensity(), 600.0);
    // Within MathUtil::equals() of the density: equal.
    body.setMaterial(docMaterial(Type::BULK, "MyBulk", 500.0 * (1 + 1e-12)));
    EXPECT_TRUE(body.replaceMaterial(old, replacement));
    EXPECT_EQ(body.getMaterial().getDensity(), 600.0);
}

// The replacement's values and flags reach the slot (Java's loadFrom() copies them all): a
// document material that the user moves to the application database (MaterialsProbe S10, 'Add
// material to application database' ticked) is an application material on the components.
TEST(MaterialReplacement, TheSlotTakesTheReplacementsFlags)
{
    BodyTube       body;
    const Material old = docMaterial(Type::BULK, "DocMat10", 555.0);
    body.setMaterial(old);
    const Material replacement = Material::newMaterial(Type::BULK, "DocMat10", 556.0, 0.0,
                                                       MaterialGroup::CUSTOM, true, false);
    EXPECT_TRUE(body.replaceMaterial(old, replacement));
    EXPECT_EQ(body.getMaterial().toStorableString(), "BULK|DocMat10|556.0|0.0|Custom");
    EXPECT_TRUE(body.getMaterial().isUserDefined());
    EXPECT_FALSE(body.getMaterial().isDocumentMaterial());
}

// The default materials a preset falls back to are not slots: Java never edits them.
TEST(MaterialReplacement, TheDefaultMaterialsStay)
{
    Parachute      chute;
    const Material canopy = docMaterial(Type::SURFACE, "MySurface", 0.05);
    const Material line   = docMaterial(Type::LINE, "MyLine", 0.002);
    chute.setDefaultMaterial(canopy);
    chute.setDefaultLineMaterial(line);
    chute.setMaterial(canopy);
    chute.setLineMaterial(line);

    EXPECT_TRUE(chute.replaceMaterial(canopy, docMaterial(Type::SURFACE, "MySurface", 0.06)));
    EXPECT_TRUE(chute.replaceMaterial(line, docMaterial(Type::LINE, "MyLine", 0.003)));
    EXPECT_EQ(chute.getMaterial().getDensity(), 0.06);
    EXPECT_EQ(chute.getLineMaterial().getDensity(), 0.003);
    EXPECT_EQ(chute.getDefaultMaterial().getDensity(), 0.05);
    EXPECT_EQ(chute.getDefaultLineMaterial().getDensity(), 0.002);
}

/// A body tube preset of @p material (the tube presets of document_material_tests.cpp).
[[nodiscard]] std::shared_ptr<const ComponentPreset> bodyTubePreset(const Material& material)
{
    TypedPropertyMap props;
    props.put(ComponentPreset::kManufacturer, Manufacturer::getManufacturer("Estes"));
    props.put(ComponentPreset::kPartNo, std::string{"BT-20"});
    props.put(ComponentPreset::kType, ComponentPresetType::BODY_TUBE);
    props.put(ComponentPreset::kLength, 0.3);
    props.put(ComponentPreset::kOuterDiameter, 0.0247);
    props.put(ComponentPreset::kInnerDiameter, 0.0237);
    props.put(ComponentPreset::kMaterial, material);
    const MaterialStorage materials;
    return std::make_shared<const ComponentPreset>(
        ComponentPresetFactory::create(props, materials).value());
}

/// A rocket with its events on: a stage with a nose cone and a body tube, which holds a fin set,
/// a parachute and a shock cord, every slot of them given the old materials of @p edits, the
/// body tube through a preset of the old bulk material.
struct EventfulDesign
{
    explicit EventfulDesign(const Edits& edits) : preset(bodyTubePreset(edits.old[0]))
    {
        auto& stage = rocket.addChild(std::make_unique<AxialStage>());
        nose        = &stage.addChild(std::make_unique<NoseCone>());
        body        = &stage.addChild(std::make_unique<BodyTube>());
        fins        = &body->addChild(std::make_unique<TrapezoidFinSet>());
        chute       = &body->addChild(std::make_unique<Parachute>());
        cord        = &body->addChild(std::make_unique<ShockCord>());
        rocket.enableEvents();
        for (RocketComponent* component : components())
        {
            for (const Material& old : edits.old)
            {
                fillSlots(*component, old);
            }
        }
        body->loadPreset(preset);
    }

    /// The five components with materials.
    [[nodiscard]] std::vector<RocketComponent*> components() const
    {
        return {nose, body, fins, chute, cord};
    }

    Rocket                                 rocket;
    std::shared_ptr<const ComponentPreset> preset;
    NoseCone*                              nose{nullptr};
    BodyTube*                              body{nullptr};
    TrapezoidFinSet*                       fins{nullptr};
    Parachute*                             chute{nullptr};
    ShockCord*                             cord{nullptr};
};

/// Counts the change events of a rocket and the materials it announces to its document
/// (Rocket::documentMaterialSet()).
class RocketSignalCounter
{
public:
    explicit RocketSignalCounter(Rocket& rocket)
      : m_events(rocket.addComponentChangeListener(
            [this](const ComponentChangeEvent& /*event*/) { ++m_eventCount; })),
        m_announcements(rocket.documentMaterialSet().connect(
            [this](const Material& /*material*/) { ++m_announcedCount; }))
    {
    }

    [[nodiscard]] int events() const noexcept { return m_eventCount; }
    [[nodiscard]] int announced() const noexcept { return m_announcedCount; }

private:
    int                                                 m_eventCount{0};
    int                                                 m_announcedCount{0};
    QtRocket::ComponentChangeSignal::ScopedConnection   m_events;
    QtRocket::Signal<const Material&>::ScopedConnection m_announcements;
};

/// replaceMaterial() of every old material of @p edits with its replacement on each of
/// @p components.
void replaceEveryMaterial(const std::vector<RocketComponent*>& components, const Edits& edits)
{
    for (RocketComponent* component : components)
    {
        for (std::size_t i = 0; i < edits.old.size(); ++i)
        {
            std::ignore = component->replaceMaterial(edits.old[i], edits.replacements[i]);
        }
    }
}

// In a rocket with its events on: the slots are written directly, with no event, no new
// modification id, nothing announced to the document and the preset kept (Java's loadFrom()
// calls no setter).
TEST(MaterialReplacement, NoEventNoModificationIdNoAnnouncementAndThePresetStays)
{
    const Edits    edits;
    EventfulDesign design(edits);
    ASSERT_EQ(design.body->getMaterial(), edits.old[0]);
    ASSERT_EQ(design.body->getPresetComponent(), design.preset.get());
    const RocketSignalCounter counter(design.rocket);
    const ModId               modId     = design.rocket.getModId();
    const ModId               massModId = design.rocket.getMassModId();

    replaceEveryMaterial(design.components(), edits);

    EXPECT_EQ(counter.events(), 0);
    EXPECT_EQ(counter.announced(), 0);
    EXPECT_EQ(design.rocket.getModId(), modId);
    EXPECT_EQ(design.rocket.getMassModId(), massModId);
    EXPECT_EQ(design.body->getPresetComponent(), design.preset.get());
    EXPECT_EQ(design.nose->getMaterial().getDensity(), 600.0);
    EXPECT_EQ(design.body->getMaterial().getDensity(), 600.0);
    EXPECT_EQ(design.fins->getFilletMaterial().getDensity(), 600.0);
    EXPECT_EQ(design.chute->getMaterial().getDensity(), 0.06);
    EXPECT_EQ(design.chute->getLineMaterial().getDensity(), 0.003);
    EXPECT_EQ(design.cord->getMaterial().getDensity(), 0.003);
}

// Java's loadFrom() refuses another type ("Material type mismatch"); so does the base version,
// before any slot is compared and on a component without a slot too.
TEST(MaterialReplacement, AnotherTypeIsABugError)
{
    BodyTube       body;
    const Material old = docMaterial(Type::BULK, "MyBulk", 500.0);
    body.setMaterial(old);
    const Material surface = docMaterial(Type::SURFACE, "MyBulk", 0.05);
    EXPECT_THROW(std::ignore = body.replaceMaterial(old, surface), BugError);
    EXPECT_EQ(body.getMaterial(), old);
    Rocket rocket;
    EXPECT_THROW(std::ignore = rocket.replaceMaterial(old, surface), BugError);
}

// A body component's cached CG carries the mass of its density: the replacement clears it, as no
// event reaches the components of an undo state. Its twin, given the new material before any
// getter ran, is what the replaced one must show.
TEST(MaterialReplacement, ABodyComponentsCachedMassFollowsTheNewDensity)
{
    const Material old         = docMaterial(Type::BULK, "MyBulk", 500.0);
    const Material replacement = docMaterial(Type::BULK, "MyBulk", 600.0);
    NoseCone       nose(QtRocket::TransitionShape::OGIVE, 0.1, 0.0125);
    nose.setMaterial(old);
    NoseCone twin(QtRocket::TransitionShape::OGIVE, 0.1, 0.0125);
    twin.setMaterial(replacement);

    const double cachedWeight = nose.getComponentCG().weight;
    EXPECT_TRUE(nose.replaceMaterial(old, replacement));
    EXPECT_NE(nose.getComponentCG().weight, cachedWeight);
    EXPECT_EQ(nose.getComponentCG().weight, twin.getComponentCG().weight);
    EXPECT_EQ(nose.getComponentMass(), twin.getComponentMass());
}

/// A trapezoidal fin set on @p body with fillets of 5 mm in @p fillet.
FinSet& filletedFinsOn(BodyTube& body, const Material& fillet)
{
    auto& fins = body.addChild(std::make_unique<TrapezoidFinSet>());
    fins.setFilletRadius(0.005);
    fins.setFilletMaterial(fillet);
    return fins;
}

// A fin set caches its mass, its fillets' included: replacing the fillet material alone clears
// it.
TEST(MaterialReplacement, AFinSetsCachedMassFollowsTheNewFilletDensity)
{
    const Material old         = docMaterial(Type::BULK, "MyBulk", 500.0);
    const Material replacement = docMaterial(Type::BULK, "MyBulk", 600.0);
    BodyTube       body(0.3, 0.0125, 0.0005);
    FinSet&        fins = filletedFinsOn(body, old);
    BodyTube       twinBody(0.3, 0.0125, 0.0005);
    const FinSet&  twin = filletedFinsOn(twinBody, replacement);

    const double cachedMass = fins.getComponentMass();
    EXPECT_TRUE(fins.replaceMaterial(old, replacement));
    EXPECT_NE(fins.getComponentMass(), cachedMass);
    EXPECT_EQ(fins.getComponentMass(), twin.getComponentMass());
    EXPECT_EQ(fins.getComponentCG().weight, twin.getComponentCG().weight);
    EXPECT_EQ(fins.getComponentVolume(), twin.getComponentVolume());
    // The fin's own material is another one: it stays.
    EXPECT_EQ(fins.getMaterial(), ExternalComponent::defaultMaterial());
}

// The old material may be the component's own (a getter returns a reference to its slot): the
// fin's material is replaced first, and the fillet, which held the same material, is still
// compared with the old one, not with the new values the reference then shows.
TEST(MaterialReplacement, AFinSetsOwnMaterialAlsoReachesItsFillet)
{
    const Material old         = docMaterial(Type::BULK, "MyBulk", 500.0);
    const Material replacement = docMaterial(Type::BULK, "MyBulk", 600.0);
    BodyTube       body(0.3, 0.0125, 0.0005);
    FinSet&        fins = filletedFinsOn(body, old);
    fins.setMaterial(old);

    EXPECT_TRUE(fins.replaceMaterial(fins.getMaterial(), replacement));
    EXPECT_EQ(fins.getMaterial(), replacement);
    EXPECT_EQ(fins.getFilletMaterial(), replacement);

    // The replacement may be a slot's too: the fillet's, given to the fin's other material.
    const Material other = docMaterial(Type::BULK, "Other", 700.0);
    fins.setMaterial(other);
    EXPECT_TRUE(fins.replaceMaterial(fins.getMaterial(), fins.getFilletMaterial()));
    EXPECT_EQ(fins.getMaterial(), replacement);
    EXPECT_EQ(fins.getFilletMaterial(), replacement);
}

}  // namespace
