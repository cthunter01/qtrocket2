#include <format>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/MaterialUse.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "document/DocumentTestSupport.h"

// OpenRocketDocument::replaceMaterial(): an edit of a document material on OpenRocket's Materials
// page (MaterialEditPanel.java:248-256 and its fireChange()), which reaches the design and its
// undo history and is not undoable itself. The expectations are OpenRocket's behaviour as the
// scout's MaterialsProbe printed it (handoff/m5-scout/evidence/m5-scout-materials/evidence/
// MaterialsProbe.txt, S1: both components that share the material get the new density, the
// edit has no undo step of its own and an undo keeps the new density, since the history's
// copies share the instance), and QtRocket's own rules where it decides (see the header): the
// replacement writes no modification id, and the event comes only when the rocket changed.
// tests/core/file/material_replacement_load_tests.cpp has the same for designs loaded from a
// file (OpenRocket bug 73, MaterialsProbe S2).

namespace
{

using QtRocket::BugError;
using QtRocket::ExternalComponent;
using QtRocket::Material;
using QtRocket::MaterialUse;
using QtRocket::ModId;
using QtRocket::OpenRocketDocument;
using QtRocket::Test::AlphaDocument;
using QtRocket::Test::DocumentRecorder;
using QtRocket::Test::RocketEventRecorder;
using QtRocket::Test::undoState;
using Type = Material::Type;

/// The probe's material: a user-defined document material in the group Custom.
[[nodiscard]] Material myMat(double density)
{
    return Material::newMaterial(Type::BULK, "MyMat", density, true, true);
}

/// The densities of the nose cone and the body tube of @p alpha: "nose/body".
[[nodiscard]] std::string densities(const AlphaDocument& alpha)
{
    return std::format("{}/{}", alpha.nose().getMaterial().getDensity(),
                       alpha.body().getMaterial().getDensity());
}

/// The density of the Alpha III's material before the steps (ExternalComponent's default,
/// "Cardboard"), as densities() prints it.
[[nodiscard]] std::string cardboard()
{
    return std::format("{}", ExternalComponent::defaultMaterial().getDensity());
}

/// The Alpha III with the probe's material given to the nose cone and then to the body tube, each
/// an undo step: the history holds the state before the nose's change and the one before the
/// body's, and the document is dirty.
class MaterialReplacementDocument : public ::testing::Test
{
protected:
    MaterialReplacementDocument()
    {
        m_document->addUndoPosition("Nose material");
        m_alpha.nose().setMaterial(myMat(500.0));
        m_document->addUndoPosition("Body material");
        m_alpha.body().setMaterial(myMat(500.0));
    }

    AlphaDocument       m_alpha;
    OpenRocketDocument* m_document = &m_alpha.document();
};

// The rocket and every state of the history get the new density; one MASS_CHANGE of the rocket
// follows, which the document hears as every change (U D D); the edit is no undo step, and undo
// and redo bring back the states with the new density (MaterialsProbe S1).
TEST_F(MaterialReplacementDocument, TheRocketAndEveryUndoStateGetTheNewMaterial)
{
    ASSERT_EQ(undoState(*m_document),
              "pos=1 hist=2 desc=[Nose material, Body material] next=Body material stored=null");
    DocumentRecorder    recorder(*m_document);
    RocketEventRecorder events(m_alpha.rocket());

    EXPECT_TRUE(m_document->replaceMaterial(myMat(500.0), myMat(600.0)));
    EXPECT_EQ(events.take(), "C[Rocket]");
    EXPECT_EQ(recorder.take(), "U D(Rocket) D(Rocket)");
    EXPECT_EQ(densities(m_alpha), "600/600");
    EXPECT_EQ(undoState(*m_document),
              "pos=1 hist=2 desc=[Nose material, Body material] next=Body material stored=null");
    EXPECT_EQ(m_document->getUndoDescription(), "Body material");

    m_document->undo();
    EXPECT_EQ(densities(m_alpha), "600/" + cardboard());
    m_document->undo();
    EXPECT_EQ(densities(m_alpha), cardboard() + "/" + cardboard());
    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "600/" + cardboard());
    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "600/600");
    EXPECT_FALSE(m_document->isRedoAvailable());
    // The new material's flags came along: still a user-defined document material.
    EXPECT_TRUE(m_alpha.body().getMaterial().isUserDefined());
    EXPECT_TRUE(m_alpha.body().getMaterial().isDocumentMaterial());
}

// The event is a mass change of the rocket: it draws a new mass modification id, and the
// document is unsaved and dirty, as after any change.
TEST_F(MaterialReplacementDocument, OneMassChangeMakesTheDocumentUnsaved)
{
    m_document->setSaved(true);
    const ModId massModId   = m_alpha.rocket().getMassModId();
    int         massChanges = 0;
    const QtRocket::ComponentChangeSignal::ScopedConnection listening{
        m_alpha.rocket().addComponentChangeListener(
            [&massChanges](const QtRocket::ComponentChangeEvent& event) {
                massChanges += event.isMassChange() ? 1 : 0;
            })};
    EXPECT_TRUE(m_document->replaceMaterial(myMat(500.0), myMat(600.0)));
    EXPECT_EQ(massChanges, 1);
    EXPECT_NE(m_alpha.rocket().getMassModId(), massModId);
    EXPECT_FALSE(m_document->isSaved());
}

// A material that only a redo state holds: that state gets the new density, with its own
// modification ids, and nothing else happens (no event: the redo state stays, and the design,
// which did not change, stays saved and clean).
TEST_F(MaterialReplacementDocument, AMaterialOnlyARedoStateHoldsIsReplacedSilently)
{
    m_document->undo();
    m_document->undo();
    ASSERT_EQ(densities(m_alpha), cardboard() + "/" + cardboard());
    m_document->setSaved(true);
    const std::string   before = undoState(*m_document);
    DocumentRecorder    recorder(*m_document);
    RocketEventRecorder events(m_alpha.rocket());

    EXPECT_FALSE(m_document->replaceMaterial(myMat(500.0), myMat(600.0)));
    EXPECT_EQ(events.take(), "");
    EXPECT_EQ(recorder.take(), "");
    EXPECT_TRUE(m_document->isSaved());
    EXPECT_TRUE(m_document->getUndoDetail().clean);
    EXPECT_EQ(undoState(*m_document), before);
    EXPECT_TRUE(m_document->isRedoAvailable());

    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "600/" + cardboard());
    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "600/600");
}

// The modification ids of the states are the ones they were made with: a redo to a state the
// replacement rewrote gives the rocket the modification id it had when the state was made.
TEST_F(MaterialReplacementDocument, TheStatesKeepTheirModificationIds)
{
    const ModId latest = m_alpha.rocket().getModId();
    m_document->undo();
    m_document->undo();
    std::ignore = m_document->replaceMaterial(myMat(500.0), myMat(600.0));
    m_document->redo();
    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "600/600");
    EXPECT_EQ(m_alpha.rocket().getModId(), latest);
}

// A material no component holds, in the rocket or the history: nothing at all.
TEST_F(MaterialReplacementDocument, NothingForAMaterialNoComponentUses)
{
    m_document->setSaved(true);
    const std::string   before = undoState(*m_document);
    const ModId         modId  = m_alpha.rocket().getModId();
    DocumentRecorder    recorder(*m_document);
    RocketEventRecorder events(m_alpha.rocket());

    EXPECT_FALSE(m_document->replaceMaterial(myMat(700.0), myMat(800.0)));
    EXPECT_EQ(events.take(), "");
    EXPECT_EQ(recorder.take(), "");
    EXPECT_TRUE(m_document->isSaved());
    EXPECT_EQ(m_alpha.rocket().getModId(), modId);
    EXPECT_EQ(undoState(*m_document), before);
    EXPECT_EQ(densities(m_alpha), "500/500");
    m_document->undo();
    m_document->undo();
    m_document->redo();
    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "500/500");
}

// The old material may be a component's own (a getter returns a reference to its slot, which
// the replacement overwrites first): the body tube after the nose cone and both states of the
// history are still compared with the old material.
TEST_F(MaterialReplacementDocument, AComponentsOwnMaterialReachesEveryComponentAndUndoState)
{
    EXPECT_TRUE(m_document->replaceMaterial(m_alpha.nose().getMaterial(), myMat(600.0)));
    EXPECT_EQ(densities(m_alpha), "600/600");
    m_document->undo();
    EXPECT_EQ(densities(m_alpha), "600/" + cardboard());
    m_document->redo();
    EXPECT_EQ(densities(m_alpha), "600/600");
}

// Another type is a BugError (Java's loadFrom()), before anything is written.
TEST_F(MaterialReplacementDocument, AnotherTypeChangesNothing)
{
    RocketEventRecorder events(m_alpha.rocket());
    EXPECT_THROW(std::ignore = m_document->replaceMaterial(
                     myMat(500.0), Material::newMaterial(Type::SURFACE, "MyMat", 0.5, true, true)),
                 BugError);
    EXPECT_EQ(events.take(), "");
    EXPECT_EQ(densities(m_alpha), "500/500");
    m_document->undo();
    EXPECT_EQ(densities(m_alpha), "500/" + cardboard());
}

// Left alone: the document's material lists (the caller updates them, as Java's page does) and
// a copy of a component outside the document (as a clipboard holds it; Java's copies would
// share the edited instance: a documented deviation).
TEST_F(MaterialReplacementDocument, TheMaterialListsAndACopyOutsideTheDocumentStay)
{
    const std::unique_ptr<QtRocket::RocketComponent> copy = m_alpha.body().copyWithNewIds();
    std::ignore = m_document->replaceMaterial(myMat(500.0), myMat(600.0));

    std::vector<std::string> listed;
    for (const Material& material : m_document->getDocumentMaterials().allMaterials())
    {
        listed.push_back(material.toStorableString());
    }
    EXPECT_EQ(listed, std::vector<std::string>{"BULK|MyMat|500.0|0.0|Custom"});
    EXPECT_EQ(dynamic_cast<const QtRocket::BodyTube&>(*copy).getMaterial().getDensity(), 500.0);
    EXPECT_EQ(MaterialUse::componentsUsingMaterial(m_alpha.rocket(), myMat(500.0)).size(), 0U);
    EXPECT_EQ(MaterialUse::componentsUsingMaterial(m_alpha.rocket(), myMat(600.0)).size(), 2U);
}

}  // namespace
