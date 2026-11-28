#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/MaterialUse.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/preset/ComponentPreset.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"
#include "TestPaths.h"
#include "file/DesignFileEnvironment.h"
#include "file/RocketLoaderTestSupport.h"

// OpenRocketDocument::replaceMaterial() on designs loaded from a file: the core half of the fix
// of OpenRocket bug 73. Java's loader gives every component that names a document material an
// instance of its own and registers the first in the document, so the Materials page's edit
// (m.loadFrom(mat) on the registered instance, MaterialEditPanel.java:248-256) changes one of
// the components: the scout's MaterialsProbe, S2 (handoff/m5-scout/evidence/
// m5-scout-materials/evidence/MaterialsProbe.txt), saved the design of S1 (a nose cone and a body
// tube of one document material "MyMat" of 500 kg/m3), opened it again and edited the density to
// 600: "Nose: (ud) MyMat 600.0", "Tube: (ud) MyMat 500.0". QtRocket replaces by equality, so the
// design behaves as before the save (S1: both 600).

namespace
{

using QtRocket::BodyTube;
using QtRocket::ComponentChangeEvent;
using QtRocket::GeneralRocketLoader;
using QtRocket::GeneralRocketSaver;
using QtRocket::LoadedDocument;
using QtRocket::Material;
using QtRocket::MaterialGroup;
using QtRocket::MaterialUse;
using QtRocket::NoseCone;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::Uuid;
using QtRocket::Test::DesignFileEnvironment;
using Type = Material::Type;

/// The probe's material: a user-defined document material in the group Custom.
[[nodiscard]] Material myMat(double density)
{
    return Material::newMaterial(Type::BULK, "MyMat", density, true, true);
}

/// The ids of @p components.
[[nodiscard]] std::vector<Uuid> idsOf(const std::vector<const RocketComponent*>& components)
{
    std::vector<Uuid> ids;
    ids.reserve(components.size());
    for (const RocketComponent* component : components)
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// The design of MaterialsProbe S1 and S2: a new rocket whose nose cone and body tube are of
/// "MyMat", 500 kg/m3.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> probeDesign()
{
    std::unique_ptr<OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    RocketComponent& stage = document->getRocket().getChild(0);
    stage.addChild(std::make_unique<NoseCone>()).setMaterial(myMat(500.0));
    stage.addChild(std::make_unique<BodyTube>()).setMaterial(myMat(500.0));
    return document;
}

/// The bulk density of the material of the external component @p index of the stage.
[[nodiscard]] double densityOf(const OpenRocketDocument& document, std::size_t index)
{
    const RocketComponent& component = document.getRocket().getChild(0).getChild(index);
    return dynamic_cast<const QtRocket::ExternalComponent&>(component).getMaterial().getDensity();
}

// MaterialsProbe S2 in QtRocket: the design saved and opened again, then the same edit. Both
// components get the new density (Java: the nose only), and the loaded state of the history too:
// an undo keeps it (as in S1).
TEST(MaterialReplacementLoad, EveryComponentOfADesignOpenedFromAFileIsReached)
{
    const std::unique_ptr<OpenRocketDocument> design = probeDesign();
    const QtRocket::InMemoryPreferences       preferences;
    GeneralRocketSaver                        saver(preferences);
    const Result<std::vector<std::byte>>      bytes =
        saver.saveToBytes(*design, design->getDefaultStorageOptions());
    ASSERT_TRUE(bytes.has_value()) << bytes.error().toString();

    QtRocket::Test::LoaderEnvironment environment;
    const Result<LoadedDocument> loaded = GeneralRocketLoader(environment.context()).load(*bytes);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    OpenRocketDocument& document = *loaded->document;
    ASSERT_EQ(densityOf(document, 0), 500.0);
    ASSERT_EQ(densityOf(document, 1), 500.0);
    ASSERT_EQ(MaterialUse::componentsUsingMaterial(document.getRocket(), myMat(500.0)).size(), 2U);
    const QtRocket::ModId loadedModId = document.getRocket().getModId();

    EXPECT_TRUE(document.replaceMaterial(myMat(500.0), myMat(600.0)));
    EXPECT_EQ(densityOf(document, 0), 600.0);
    EXPECT_EQ(densityOf(document, 1), 600.0);
    EXPECT_NE(document.getRocket().getModId(), loadedModId);
    // The edit is no undo step: the undo goes back to the loaded state, which has the new
    // density and the modification id of the load.
    EXPECT_TRUE(document.isUndoAvailable());
    document.undo();
    EXPECT_EQ(densityOf(document, 0), 600.0);
    EXPECT_EQ(densityOf(document, 1), 600.0);
    EXPECT_EQ(document.getRocket().getModId(), loadedModId);
    EXPECT_FALSE(document.isUndoAvailable());
    document.redo();
    EXPECT_EQ(densityOf(document, 0), 600.0);
    EXPECT_EQ(densityOf(document, 1), 600.0);
}

/// The preset of every component of @p rocket, in pre-order.
[[nodiscard]] std::vector<const QtRocket::ComponentPreset*> presetsOf(
    const QtRocket::Rocket& rocket)
{
    std::vector<const QtRocket::ComponentPreset*> presets;
    for (const RocketComponent& component : rocket.subtree())
    {
        presets.push_back(component.getPresetComponent());
    }
    return presets;
}

// An example whose fifteen components share a document material ("Cardboard", 690 kg/m3, group
// Custom): each one gets the edited material, with one change event of the rocket, a mass
// change, and the components' presets kept.
TEST(MaterialReplacementLoad, TheFifteenComponentsOfAnExamplesDocumentMaterialAreReached)
{
    const DesignFileEnvironment  environment;
    const Result<LoadedDocument> loaded =
        GeneralRocketLoader(environment.context())
            .load(QtRocket::Test::dataDir() / "examples" / "Simulation extensions.ork");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    OpenRocketDocument& document = *loaded->document;
    const Material      old =
        Material::newMaterial(Type::BULK, "Cardboard", 690.0, MaterialGroup::CUSTOM, true, true);
    const Material edited =
        Material::newMaterial(Type::BULK, "Cardboard", 720.0, MaterialGroup::CUSTOM, true, true);
    const std::vector<Uuid> users =
        idsOf(MaterialUse::componentsUsingMaterial(document.getRocket(), old));
    ASSERT_EQ(users.size(), 15U);
    const std::vector<const QtRocket::ComponentPreset*> presets = presetsOf(document.getRocket());

    int                                                     events      = 0;
    int                                                     massChanges = 0;
    const QtRocket::ComponentChangeSignal::ScopedConnection listening{
        document.getRocket().addComponentChangeListener(
            [&events, &massChanges](const ComponentChangeEvent& event) {
                ++events;
                massChanges += event.isMassChange() ? 1 : 0;
            })};
    EXPECT_TRUE(document.replaceMaterial(old, edited));
    EXPECT_EQ(events, 1);
    EXPECT_EQ(massChanges, 1);
    EXPECT_TRUE(MaterialUse::componentsUsingMaterial(document.getRocket(), old).empty());
    EXPECT_EQ(idsOf(MaterialUse::componentsUsingMaterial(document.getRocket(), edited)), users);
    EXPECT_EQ(presetsOf(document.getRocket()), presets);
}

}  // namespace
