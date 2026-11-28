// The model of a colour field: a component's 2D figure colour, null meaning the default (Java:
// AppearancePanel's ColorActionListener and HexColorListener, which call setColor() themselves).

#include "QtRocket/gui/binding/ColorBinding.h"

#include <array>
#include <memory>
#include <optional>
#include <tuple>

#include <gtest/gtest.h>

#include "BindingTestSupport.h"
#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Gui
{

namespace
{

using ColorBindingTest = Test::GuiTest;
using Test::ChangeCounter;
using Test::RocketEventRecorder;
using Test::TwoTubeRocket;

/// A binding of @p source on @p component alone.
[[nodiscard]] std::shared_ptr<ColorBinding> bindOn(RocketComponent&   component,
                                                   const ColorSource& source)
{
    return std::make_shared<ColorBinding>(std::make_shared<ComponentSelection>(component), source);
}

/// A colour that is not a component's, with a count of the setter's calls; the setter fires a
/// NONFUNCTIONAL change of the component it is called for.
struct ColorBean
{
    std::optional<Color> value;
    bool                 enabled{true};
    int                  sets{0};

    [[nodiscard]] ColorSource source()
    {
        return ColorSource::of<RocketComponent>({
            .get = [this](const RocketComponent&) { return value; },
            .set =
                [this](RocketComponent& component, const std::optional<Color>& color) {
                    ++sets;
                    value = color;
                    component.fireComponentChangeEvent(ComponentChangeEvent::kNonFunctionalChange);
                },
            .isEnabled = [this](const RocketComponent&) { return enabled; },
        });
    }
};

/// An object that is no component (as the preferences or a document's preferences): a colour and
/// its change signal.
struct ColorObject
{
    std::optional<Color> color;
    Signal<>             changedSignal;

    [[nodiscard]] Signal<>& changed() noexcept { return changedSignal; }
};

TEST_F(ColorBindingTest, NeedsASelectionAndASetter)
{
    const TwoTubeRocket design;
    EXPECT_THROW(std::ignore = std::make_shared<ColorBinding>(nullptr, componentColorSource()),
                 BugError);
    const ColorSource readOnly = ColorSource::of<RocketComponent>({
        .get = [](const RocketComponent& component) { return component.getColor(); },
    });
    EXPECT_THROW(std::ignore = bindOn(*design.tubeA, readOnly), BugError);
}

TEST_F(ColorBindingTest, ShowsTheMainComponentsColourOrTheDefault)
{
    // Java: c.getColor(), null for the default (the dialog then shows the class's default colour).
    const TwoTubeRocket design;
    const auto          binding = bindOn(*design.tubeA, componentColorSource());
    EXPECT_TRUE(binding->isDefault());
    EXPECT_EQ(binding->value(), std::nullopt);
    EXPECT_TRUE(binding->isEnabled());
    design.tubeA->setColor(Color(10, 20, 30, 40));
    EXPECT_FALSE(binding->isDefault());
    EXPECT_EQ(binding->value(), Color(10, 20, 30, 40));
}

TEST_F(ColorBindingTest, SetsAColourThatDiffersFromTheMainComponents)
{
    // The red, green, blue and alpha values count; nullopt equals nullopt.
    const TwoTubeRocket design;
    ColorBean           bean{.value = Color(1, 2, 3)};
    const auto          binding = bindOn(*design.tubeA, bean.source());
    const ChangeCounter changes(*binding);
    EXPECT_FALSE(binding->setColor(Color(1, 2, 3)));
    EXPECT_EQ(bean.sets, 0);
    EXPECT_TRUE(binding->setColor(Color(1, 2, 3, 128)));
    EXPECT_EQ(bean.sets, 1);
    EXPECT_EQ(binding->value(), Color(1, 2, 3, 128));
    EXPECT_EQ(changes.count(), 1);
    // The default.
    EXPECT_TRUE(binding->setColor(std::nullopt));
    EXPECT_EQ(bean.value, std::nullopt);
    EXPECT_TRUE(binding->isDefault());
    EXPECT_FALSE(binding->setColor(std::nullopt));
    EXPECT_EQ(bean.sets, 2);
    EXPECT_EQ(changes.count(), 2);
}

TEST_F(ColorBindingTest, AMultiEditColoursEverySelectedComponentInOneEvent)
{
    // Java's setColor() forwards the colour to every config listener.
    const TwoTubeRocket design;
    design.tubeB->setColor(Color(9, 9, 9));
    const std::array<RocketComponent*, 1> others{design.tubeB};
    const auto selection = std::make_shared<ComponentSelection>(*design.tubeA, others);
    const auto binding   = std::make_shared<ColorBinding>(selection, componentColorSource());
    const RocketEventRecorder events(*design.rocket);
    EXPECT_TRUE(binding->setColor(Color(200, 0, 0)));
    EXPECT_EQ(design.tubeA->getColor(), Color(200, 0, 0));
    EXPECT_EQ(design.tubeB->getColor(), Color(200, 0, 0));
    EXPECT_EQ(events.count(), 1U);
    // The default for both ("Use default style").
    EXPECT_TRUE(binding->setColor(std::nullopt));
    EXPECT_EQ(design.tubeA->getColor(), std::nullopt);
    EXPECT_EQ(design.tubeB->getColor(), std::nullopt);
    // The main component's colour again: the others are left alone.
    design.tubeB->setColor(Color(9, 9, 9));
    EXPECT_FALSE(binding->setColor(std::nullopt));
    EXPECT_EQ(design.tubeB->getColor(), Color(9, 9, 9));
}

TEST_F(ColorBindingTest, FollowsChangesElsewhere)
{
    const TwoTubeRocket design;
    const auto          binding = bindOn(*design.tubeA, componentColorSource());
    const ChangeCounter changes(*binding);
    design.tubeA->setColor(Color(5, 6, 7));
    EXPECT_EQ(binding->value(), Color(5, 6, 7));
    EXPECT_EQ(changes.count(), 1);
    design.tubeB->setLength(0.9);  // another component: the colour is the same
    EXPECT_EQ(changes.count(), 1);
    design.tubeA->setColor(std::nullopt);
    EXPECT_TRUE(binding->isDefault());
    EXPECT_EQ(changes.count(), 2);
}

TEST_F(ColorBindingTest, AnInvalidSelectionTakesNothing)
{
    const TwoTubeRocket design;
    ColorBean           bean{.value = Color(1, 2, 3)};
    const auto          binding = bindOn(*design.tubeA, bean.source());
    std::ignore                 = design.stage->addChild(std::make_unique<BodyTube>());
    EXPECT_FALSE(binding->isValid());
    EXPECT_FALSE(binding->isEnabled());
    EXPECT_FALSE(binding->setColor(Color(4, 5, 6)));
    EXPECT_EQ(bean.sets, 0);
    EXPECT_EQ(binding->value(), Color(1, 2, 3));
}

TEST_F(ColorBindingTest, AWriteWhileTheBindingNotifiesIsDropped)
{
    // A colour button refreshing itself cannot write back what it was told (OpenRocket bug 56's
    // other half: its own colorChosen() signal never fires on a refresh).
    const TwoTubeRocket design;
    ColorBean           bean{.value = Color(1, 2, 3)};
    const auto          binding = bindOn(*design.tubeA, bean.source());
    struct Echo
    {
        bool taken{true};
    } echo;
    const Signal<>::ScopedConnection connection(binding->addChangeListener(
        [&binding, &echo] { echo.taken = binding->setColor(Color(7, 7, 7)); }));
    bean.value = std::nullopt;
    design.tubeA->fireComponentChangeEvent(ComponentChangeEvent::kNonFunctionalChange);
    EXPECT_FALSE(echo.taken);
    EXPECT_EQ(bean.value, std::nullopt);
    EXPECT_EQ(bean.sets, 0);
}

TEST_F(ColorBindingTest, TheSourcesIsEnabledDisablesTheField)
{
    const TwoTubeRocket design;
    ColorBean           bean{.value = std::nullopt, .enabled = false};
    const auto          binding = bindOn(*design.tubeA, bean.source());
    EXPECT_FALSE(binding->isEnabled());
    bean.enabled = true;
    design.tubeA->fireComponentChangeEvent(ComponentChangeEvent::kNonFunctionalChange);
    EXPECT_TRUE(binding->isEnabled());
}

TEST_F(ColorBindingTest, BindsAnObjectsColour)
{
    // An ObjectSelection: the one object is read and written, and its signal refreshes.
    ColorObject object;
    object.color             = Color(1, 1, 1);
    const ColorSource source = ColorSource::ofObject<ColorObject>({
        .get = [](const ColorObject& settings) { return settings.color; },
        .set =
            [](ColorObject& settings, const std::optional<Color>& color) {
                settings.color = color;
                settings.changedSignal.emit();
            },
    });
    const auto        binding =
        std::make_shared<ColorBinding>(ObjectSelection::make<ColorObject>(object), source);
    EXPECT_EQ(binding->value(), Color(1, 1, 1));
    EXPECT_TRUE(binding->setColor(Color(2, 2, 2)));
    EXPECT_EQ(object.color, Color(2, 2, 2));
    object.color = std::nullopt;
    object.changedSignal.emit();
    EXPECT_TRUE(binding->isDefault());
}

}  // namespace

}  // namespace QtRocket::Gui
