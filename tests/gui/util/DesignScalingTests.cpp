#include "QtRocket/gui/util/DesignScaling.h"

#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Gui
{

namespace
{

using DesignScalingTest = Gui::Test::GuiTest;
using ScaleChoice       = UserPrompts::ScaleChoice;
using ScaleRequest      = UserPrompts::ScaleRequest;
using ScaleScope        = UserPrompts::ScaleScope;

/// Rocket > Stage > Nose cone (diameter 4 cm), Body tube (0.3 m, diameter 6 cm, the largest) >
/// Fins (root chord 5 cm), Pods (radius offset 5 cm) > Pod tube (diameter 2 cm, the last
/// symmetric component in tree order), Boosters (a parallel stage, radius offset 7 cm); every
/// radius manual, no mass component and no override.
struct ScaleDesign
{
    std::unique_ptr<OpenRocketDocument> document;
    Rocket*                             rocket{nullptr};
    AxialStage*                         stage{nullptr};
    NoseCone*                           nose{nullptr};
    BodyTube*                           body{nullptr};
    TrapezoidFinSet*                    fins{nullptr};
    PodSet*                             pods{nullptr};
    BodyTube*                           podTube{nullptr};
    ParallelStage*                      boosters{nullptr};

    ScaleDesign()
    {
        auto owned = std::make_unique<Rocket>();
        rocket     = owned.get();
        stage      = &rocket->addChild(std::make_unique<AxialStage>());
        nose     = &stage->addChild(std::make_unique<NoseCone>(TransitionShape::OGIVE, 0.1, 0.02));
        body     = &stage->addChild(std::make_unique<BodyTube>(0.3, 0.03));
        fins     = &body->addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.04));
        pods     = &body->addChild(std::make_unique<PodSet>());
        podTube  = &pods->addChild(std::make_unique<BodyTube>(0.1, 0.01));
        boosters = &body->addChild(std::make_unique<ParallelStage>());
        nose->setBaseRadiusAutomatic(false);
        body->setOuterRadiusAutomatic(false);
        podTube->setOuterRadiusAutomatic(false);
        pods->setRadiusOffset(0.05);
        boosters->setRadiusOffset(0.07);
        rocket->enableEvents();
        document = OpenRocketDocumentFactory::createDocumentFromRocket(std::move(owned));
        document->clearUndo();
    }

    /// The ids of @p components.
    [[nodiscard]] static std::vector<Uuid> ids(
        std::initializer_list<const RocketComponent*> components)
    {
        std::vector<Uuid> result;
        for (const RocketComponent* component : components)
        {
            result.push_back(component->getId());
        }
        return result;
    }

    [[nodiscard]] ScaleRequest request(std::initializer_list<const RocketComponent*> selection,
                                       bool onlySelection = false) const
    {
        return DesignScaling::request(*rocket, ids(selection), onlySelection);
    }
};

/// The change events of a rocket while it lives: their types and sources.
class ScaleEvents
{
public:
    explicit ScaleEvents(Rocket& rocket)
      : m_connection(rocket.addComponentChangeListener([this](const ComponentChangeEvent& event) {
            m_types.push_back(event.getType());
            m_sources.push_back(event.getSource());
        }))
    {
    }

    [[nodiscard]] const std::vector<int>&              types() const noexcept { return m_types; }
    [[nodiscard]] const std::vector<RocketComponent*>& sources() const noexcept
    {
        return m_sources;
    }

private:
    std::vector<int>                        m_types;
    std::vector<RocketComponent*>           m_sources;
    ComponentChangeSignal::ScopedConnection m_connection;
};

/// The undo errors a document reports while this lives.
class UndoErrors
{
public:
    explicit UndoErrors(OpenRocketDocument& document)
      : m_connection(document.undoErrorOccurred().connect(
            [this](const std::string& error) { m_errors.push_back(error); }))
    {
    }

    [[nodiscard]] const std::vector<std::string>& errors() const noexcept { return m_errors; }

private:
    std::vector<std::string>                     m_errors;
    Signal<const std::string&>::ScopedConnection m_connection;
};

[[nodiscard]] ScaleChoice choice(ScaleScope scope, double multiplier, bool scaleOffsets = true)
{
    return {
        .scope = scope, .multiplier = multiplier, .scaleMass = true, .scaleOffsets = scaleOffsets};
}

// ------------------------------------------------------------------------------- the request

TEST_F(DesignScalingTest, TheScopesFollowTheSelection)
{
    const ScaleDesign design;
    using enum UserPrompts::ScaleScope;
    // Nothing selected: the whole rocket only.
    EXPECT_EQ(design.request({}).scopes, std::vector<ScaleScope>{ROCKET});
    // A component with children offers its subcomponents.
    EXPECT_EQ(design.request({design.body}).scopes,
              (std::vector<ScaleScope>{ROCKET, SUBSELECTION, SELECTION}));
    EXPECT_EQ(design.request({design.fins}).scopes, (std::vector<ScaleScope>{ROCKET, SELECTION}));
    EXPECT_EQ(design.request({design.fins, design.pods}).scopes,
              (std::vector<ScaleScope>{ROCKET, SUBSELECTION, SELECTION}));
    // Scale Fin's onlySelection takes the whole rocket away.
    EXPECT_EQ(design.request({design.fins}, true).scopes, std::vector<ScaleScope>{SELECTION});
    EXPECT_EQ(design.request({design.body}, true).scopes,
              (std::vector<ScaleScope>{SUBSELECTION, SELECTION}));
    // Nothing to offer: Scale Fin always has its fin set.
    EXPECT_THROW(static_cast<void>(design.request({}, true)), BugError);
}

TEST_F(DesignScalingTest, TheSecondScopeIsChosenUnlessTheRocketOrAnAxialStageIsSelected)
{
    const ScaleDesign design;
    using enum UserPrompts::ScaleScope;
    EXPECT_EQ(design.request({}).initialScope, ROCKET);
    EXPECT_EQ(design.request({design.body}).initialScope, SUBSELECTION);
    EXPECT_EQ(design.request({design.fins}).initialScope, SELECTION);
    // A pod set and a parallel stage (a booster set) are no reason for the whole rocket.
    EXPECT_EQ(design.request({design.pods}).initialScope, SUBSELECTION);
    EXPECT_EQ(design.request({design.boosters}).initialScope, SELECTION);
    // The rocket and an axial stage are.
    EXPECT_EQ(design.request({design.rocket}).initialScope, ROCKET);
    EXPECT_EQ(design.request({design.stage}).initialScope, ROCKET);
    EXPECT_EQ(design.request({design.fins, design.stage}).initialScope, ROCKET);
    // With onlySelection the second of two is "Only selected component(s)" (Java's index 1).
    EXPECT_EQ(design.request({design.body}, true).initialScope, SELECTION);
    EXPECT_EQ(design.request({design.fins}, true).initialScope, SELECTION);
    EXPECT_THROW(static_cast<void>(DesignScaling::initialScope({}, {})), BugError);
}

TEST_F(DesignScalingTest, TheInitialSizeOfOneComponentIsItsDiameterRadiusOffsetOrLength)
{
    const ScaleDesign design;
    // A symmetric component's diameter: the larger of its fore and aft (the nose cone's base).
    EXPECT_EQ(design.request({design.nose}).initialSize, 0.04);
    EXPECT_EQ(design.request({design.body}).initialSize, 0.06);
    // A pod set's and a booster set's radius offset.
    EXPECT_EQ(design.request({design.pods}).initialSize, design.pods->getRadiusOffset());
    EXPECT_EQ(design.request({design.boosters}).initialSize, design.boosters->getRadiusOffset());
    EXPECT_EQ(design.request({design.boosters}).initialSize, 0.07);
    // Any other component's length: a fin set's root chord, the rocket's length.
    EXPECT_EQ(design.request({design.fins}).initialSize, 0.05);
    EXPECT_EQ(design.request({design.rocket}).initialSize, design.rocket->getLength());
}

TEST_F(DesignScalingTest, Bug71TheInitialSizeOfNoneOrSeveralIsTheLargestDiameter)
{
    // OpenRocket takes the diameter of the last symmetric component in tree order, the pod's
    // tube (2 cm); the fix takes the largest, the body tube's.
    const ScaleDesign design;
    EXPECT_EQ(design.request({}).initialSize, 0.06);
    EXPECT_EQ(design.request({design.fins, design.podTube}).initialSize, 0.06);
    EXPECT_EQ(DesignScaling::initialSize(*design.rocket, {}), 0.06);
}

TEST_F(DesignScalingTest, BelowAMillimetreTheInitialSizeIsTenCentimetresInTheDefaultUnit)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const ScaleDesign                       design;
    design.fins->setRootChord(0.0005);
    EXPECT_EQ(design.request({design.fins}).initialSize, 0.1);
    // 0.1 m is 3.937 in, rounded to 3.9 in.
    ASSERT_TRUE(unitGroup(UnitGroupId::LENGTH).setDefaultUnit("in"));
    EXPECT_DOUBLE_EQ(design.request({design.fins}).initialSize, 3.9 * 0.0254);
    // A rocket without a symmetric component.
    auto rocket = std::make_unique<Rocket>();
    static_cast<void>(rocket->addChild(std::make_unique<AxialStage>()));
    EXPECT_DOUBLE_EQ(DesignScaling::initialSize(*rocket, {}), 3.9 * 0.0254);
}

TEST_F(DesignScalingTest, MassesCanBeScaledWithAMassComponentOrAnOverriddenMass)
{
    const ScaleDesign design;
    EXPECT_FALSE(design.request({}).scaleMassEnabled);
    EXPECT_FALSE(DesignScaling::isMassScalable(*design.rocket));
    design.podTube->setMassOverridden(true);
    EXPECT_TRUE(design.request({}).scaleMassEnabled);
    design.podTube->setMassOverridden(false);
    design.rocket->setMassOverridden(true);
    EXPECT_TRUE(DesignScaling::isMassScalable(*design.rocket));
    design.rocket->setMassOverridden(false);
    static_cast<void>(design.body->addChild(std::make_unique<MassComponent>()));
    EXPECT_TRUE(DesignScaling::isMassScalable(*design.rocket));
}

TEST_F(DesignScalingTest, AnIdThatIsNotInTheRocketIsLeftOut)
{
    const ScaleDesign       design;
    const std::vector<Uuid> ids{Uuid::random(), design.fins->getId()};
    EXPECT_EQ(DesignScaling::request(*design.rocket, ids), design.request({design.fins}));
}

TEST_F(DesignScalingTest, ScaleFinsRequestIsTheMainFinSetsAlone)
{
    const ScaleDesign  design;
    const ScaleRequest request =
        DesignScaling::scaleFinRequest(*design.rocket, design.fins->getId());
    EXPECT_EQ(request, (ScaleRequest{.scopes           = {ScaleScope::SELECTION},
                                     .initialScope     = ScaleScope::SELECTION,
                                     .initialSize      = 0.05,
                                     .scaleMassEnabled = false}));
}

TEST_F(DesignScalingTest, TheUndoTextsAndScopesAreJavas)
{
    EXPECT_EQ(DesignScaling::undoDescription(ScaleScope::ROCKET), QStringLiteral("Scale rocket"));
    EXPECT_EQ(DesignScaling::undoDescription(ScaleScope::SUBSELECTION),
              QStringLiteral("Scale components"));
    EXPECT_EQ(DesignScaling::undoDescription(ScaleScope::SELECTION),
              QStringLiteral("Scale component"));
    EXPECT_EQ(DesignScaling::scalerScope(ScaleScope::ROCKET), ComponentScaler::Scope::ROCKET);
    EXPECT_EQ(DesignScaling::scalerScope(ScaleScope::SUBSELECTION),
              ComponentScaler::Scope::SUBSELECTION);
    EXPECT_EQ(DesignScaling::scalerScope(ScaleScope::SELECTION), ComponentScaler::Scope::SELECTION);
}

// -------------------------------------------------------------------------------- the scale

TEST_F(DesignScalingTest, Bug69AScaleByOneHundredPercentDoesNothing)
{
    // OpenRocket fires its two events and leaves an undo step: the design is marked modified.
    const ScaleDesign design;
    const ScaleEvents events(*design.rocket);
    EXPECT_FALSE(DesignScaling::apply(*design.document, {}, choice(ScaleScope::ROCKET, 1.0)));
    EXPECT_TRUE(events.types().empty());
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_FALSE(design.document->isUndoAvailable());
    EXPECT_EQ(design.body->getLength(), 0.3);
}

TEST_F(DesignScalingTest, TheScaleFiresJavasTwoEventsOfTheRocket)
{
    const ScaleDesign design;
    const ScaleEvents events(*design.rocket);
    EXPECT_TRUE(DesignScaling::apply(*design.document, {}, choice(ScaleScope::ROCKET, 2.0)));
    // Rocket.enableEvents(true)'s and the dialog's own; nothing of the scaled components.
    EXPECT_EQ(events.types(), (std::vector<int>{ComponentChangeEvent::kAeromassChange,
                                                ComponentChangeEvent::kAeromassChange}));
    EXPECT_EQ(events.sources(), (std::vector<RocketComponent*>{design.rocket, design.rocket}));
    EXPECT_TRUE(design.rocket->isEventsEnabled());
    EXPECT_FALSE(design.document->isSaved());
    EXPECT_EQ(design.body->getLength(), 0.6);
    EXPECT_EQ(design.body->getOuterRadius(), 0.06);
}

TEST_F(DesignScalingTest, Bug68TheUndoStepIsTheScaleOfItsScope)
{
    const ScaleDesign design;
    const UndoErrors  errors(*design.document);
    EXPECT_TRUE(DesignScaling::apply(*design.document, {}, choice(ScaleScope::ROCKET, 2.0)));
    EXPECT_EQ(design.document->getUndoDescription(), std::optional<std::string>("Scale rocket"));
    EXPECT_TRUE(DesignScaling::apply(*design.document, ScaleDesign::ids({design.body}),
                                     choice(ScaleScope::SUBSELECTION, 0.5)));
    EXPECT_EQ(design.document->getUndoDescription(),
              std::optional<std::string>("Scale components"));
    // After an edit of its own (OpenRocket: "Undo (Modify Body Tube)").
    design.document->addUndoPosition("Modify Body Tube");
    design.body->setLength(0.4);
    EXPECT_TRUE(DesignScaling::apply(*design.document, ScaleDesign::ids({design.body}),
                                     choice(ScaleScope::SELECTION, 1.5, false)));
    EXPECT_EQ(design.document->getUndoDescription(), std::optional<std::string>("Scale component"));
    design.document->undo();
    EXPECT_EQ(design.document->getUndoDescription(),
              std::optional<std::string>("Modify Body Tube"));
    EXPECT_TRUE(errors.errors().empty());
}

/// The root chord of the trapezoidal fin set @p id of @p document's rocket; NaN without one.
[[nodiscard]] double rootChordOf(const OpenRocketDocument& document, const Uuid& id)
{
    const auto* const fins =
        dynamic_cast<const TrapezoidFinSet*>(document.getRocket().findComponent(id));
    return fins != nullptr ? fins->getRootChord() : std::numeric_limits<double>::quiet_NaN();
}

/// The length of the body tube @p id of @p document's rocket; NaN without one.
[[nodiscard]] double tubeLengthOf(const OpenRocketDocument& document, const Uuid& id)
{
    const auto* const tube = dynamic_cast<const BodyTube*>(document.getRocket().findComponent(id));
    return tube != nullptr ? tube->getLength() : std::numeric_limits<double>::quiet_NaN();
}

TEST_F(DesignScalingTest, OneUndoGivesTheDesignBackAndRedoTheScale)
{
    // Undo and redo replace every component: the components are looked up by id.
    const ScaleDesign design;
    const Uuid        fins    = design.fins->getId();
    const Uuid        podTube = design.podTube->getId();
    EXPECT_TRUE(DesignScaling::apply(*design.document, ScaleDesign::ids({design.fins}),
                                     choice(ScaleScope::SELECTION, 2.0, false)));
    EXPECT_EQ(rootChordOf(*design.document, fins), 0.1);
    design.document->undo();
    EXPECT_EQ(rootChordOf(*design.document, fins), 0.05);
    EXPECT_FALSE(design.document->isUndoAvailable());
    design.document->redo();
    EXPECT_EQ(rootChordOf(*design.document, fins), 0.1);
    // Only the fins: the pod's tube is as it was.
    EXPECT_EQ(tubeLengthOf(*design.document, podTube), 0.1);
}

TEST_F(DesignScalingTest, TheSelectionIsLookedUpByItsIds)
{
    // A component removed while the dialog was open is left out; with nothing left, nothing at
    // all happens.
    const ScaleDesign                design;
    const std::vector<Uuid>          selection = ScaleDesign::ids({design.podTube, design.fins});
    std::unique_ptr<RocketComponent> removed   = design.pods->removeChild(design.podTube);
    design.document->clearUndo();
    EXPECT_TRUE(DesignScaling::apply(*design.document, selection,
                                     choice(ScaleScope::SELECTION, 2.0, false)));
    EXPECT_EQ(design.fins->getRootChord(), 0.1);
    EXPECT_EQ(dynamic_cast<const BodyTube&>(*removed).getLength(), 0.1);

    const ScaleEvents       events(*design.rocket);
    const std::vector<Uuid> gone{removed->getId()};
    EXPECT_FALSE(DesignScaling::apply(*design.document, gone, choice(ScaleScope::SELECTION, 2.0)));
    EXPECT_FALSE(
        DesignScaling::apply(*design.document, gone, choice(ScaleScope::SUBSELECTION, 2.0)));
    EXPECT_TRUE(events.types().empty());
    EXPECT_EQ(design.document->getUndoDescription(), std::optional<std::string>("Scale component"));
}

TEST_F(DesignScalingTest, TheEntireRocketScalesWhateverIsSelected)
{
    const ScaleDesign design;
    EXPECT_TRUE(DesignScaling::apply(*design.document, ScaleDesign::ids({design.fins}),
                                     choice(ScaleScope::ROCKET, 2.0)));
    EXPECT_EQ(design.nose->getLength(), 0.2);
    EXPECT_EQ(design.podTube->getLength(), 0.2);
    EXPECT_EQ(design.fins->getRootChord(), 0.1);
}

/// Whether DesignScaling::apply() of the whole rocket of @p design by @p multiplier throws a
/// BugError.
[[nodiscard]] bool refusesTheMultiplier(const ScaleDesign& design, double multiplier)
{
    try
    {
        static_cast<void>(
            DesignScaling::apply(*design.document, {}, choice(ScaleScope::ROCKET, multiplier)));
    }
    catch (const BugError&)
    {
        return true;
    }
    return false;
}

TEST_F(DesignScalingTest, AMultiplierOutsideTheDialogsRangeIsABugError)
{
    const ScaleDesign design;
    const UndoErrors  errors(*design.document);
    EXPECT_TRUE(refusesTheMultiplier(design, 0.001));
    EXPECT_TRUE(refusesTheMultiplier(design, 100.5));
    EXPECT_TRUE(refusesTheMultiplier(design, std::numeric_limits<double>::quiet_NaN()));
    EXPECT_TRUE(design.document->isSaved());
    EXPECT_FALSE(design.document->isUndoAvailable());
    // No undo item was left open.
    design.document->startUndo("x");
    design.document->stopUndo();
    EXPECT_TRUE(errors.errors().empty());
}

/// A listener that throws a BugError at its first event.
struct ThrowOnce
{
    bool* thrown;

    void operator()(const ComponentChangeEvent& /*event*/) const
    {
        if (!*thrown)
        {
            *thrown = true;
            bug("a listener's programming error");
        }
    }
};

TEST_F(DesignScalingTest, AThrowStillTurnsTheEventsOnAndEndsTheUndoItem)
{
    // A listener of the rocket throws at the first event (Rocket.enableEvents(true)'s).
    const ScaleDesign                             design;
    const UndoErrors                              errors(*design.document);
    bool                                          thrown = false;
    const ComponentChangeSignal::ScopedConnection throwing(
        design.rocket->addComponentChangeListener(ThrowOnce{.thrown = &thrown}));
    EXPECT_THROW(static_cast<void>(
                     DesignScaling::apply(*design.document, {}, choice(ScaleScope::ROCKET, 2.0))),
                 BugError);
    EXPECT_TRUE(thrown);
    EXPECT_TRUE(design.rocket->isEventsEnabled());
    design.document->startUndo("x");
    design.document->stopUndo();
    EXPECT_TRUE(errors.errors().empty());
}

// ------------------------------------------------------------------------------- Scale Fin

/// Two freeform fin sets on the body tube of ScaleDesign, of different points.
struct TwoFreeformFinSets
{
    ScaleDesign     design;
    FreeformFinSet* main{nullptr};
    FreeformFinSet* other{nullptr};

    TwoFreeformFinSets()
    {
        main  = &design.body->addChild(std::make_unique<FreeformFinSet>());
        other = &design.body->addChild(std::make_unique<FreeformFinSet>());
        const std::vector<Coordinate> mainPoints{Coordinate(0, 0), Coordinate(0.02, 0.03),
                                                 Coordinate(0.05, 0)};
        const std::vector<Coordinate> otherPoints{Coordinate(0, 0), Coordinate(0.04, 0.02),
                                                  Coordinate(0.08, 0)};
        main->setPoints(mainPoints);
        other->setPoints(otherPoints);
        design.document->clearUndo();
    }
};

TEST_F(DesignScalingTest, ScaleFinScalesEveryFinSetByItsOwnValues)
{
    const TwoFreeformFinSets fins;
    const ScaleRequest       request =
        DesignScaling::scaleFinRequest(*fins.design.rocket, fins.main->getId());
    EXPECT_EQ(request.initialSize, 0.05);
    const std::vector<Uuid> others{fins.other->getId()};
    EXPECT_TRUE(DesignScaling::applyScaleFin(*fins.design.document, fins.main->getId(), others,
                                             choice(ScaleScope::SELECTION, 2.0, false)));
    EXPECT_EQ(
        fins.main->getFinPoints(),
        (std::vector<Coordinate>{Coordinate(0, 0), Coordinate(0.04, 0.06), Coordinate(0.1, 0)}));
    EXPECT_EQ(
        fins.other->getFinPoints(),
        (std::vector<Coordinate>{Coordinate(0, 0), Coordinate(0.08, 0.04), Coordinate(0.16, 0)}));
    EXPECT_EQ(fins.design.document->getUndoDescription(),
              std::optional<std::string>("Scale component"));
    EXPECT_EQ(fins.design.body->getLength(), 0.3);
}

TEST_F(DesignScalingTest, ScaleFinScalesTheSelectedFinSetsOnly)
{
    const TwoFreeformFinSets fins;
    EXPECT_THROW(
        static_cast<void>(DesignScaling::applyScaleFin(*fins.design.document, fins.main->getId(),
                                                       {}, choice(ScaleScope::ROCKET, 2.0))),
        BugError);
    EXPECT_FALSE(fins.design.document->isUndoAvailable());
}

}  // namespace

}  // namespace QtRocket::Gui
