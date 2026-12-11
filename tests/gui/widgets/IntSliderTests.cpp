// The slider of a count field (Java: BasicSlider on IntegerModel.getSliderModel(), the Stop
// Simulation configurator's rows).
//
// Expectations marked "probe" are OpenRocket's own results, printed by the Java probe
// tools/openrocket-probes/shared-widgets (SharedWidgetsProbe, its expected.txt, SLIDER lines):
// BasicSlider(new IntegerModel(bean, "Count", 0, 1000).getSliderModel()) over a bean at 500.

#include "QtRocket/gui/widgets/IntSlider.h"

#include <limits>
#include <memory>

#include <QPoint>
#include <QSlider>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "WidgetTestSupport.h"
#include "binding/BindingTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using IntSliderTest = Test::GuiTest;
using Test::IntBeanProperty;
using Test::turnWheel;
using Test::TwoTubeRocket;

/// The probe's model of @p bean on @p component, bounded by [@p min, @p max].
[[nodiscard]] std::shared_ptr<IntBinding> countBinding(RocketComponent& component,
                                                       IntBeanProperty& bean, int min = 0,
                                                       int max = 1000)
{
    return std::make_shared<IntBinding>(std::make_shared<ComponentSelection>(component),
                                        bean.source(), min, max);
}

TEST_F(IntSliderTest, NeedsABinding)
{
    EXPECT_THROW(static_cast<void>(IntSlider(nullptr, nullptr)), BugError);
}

TEST_F(IntSliderTest, IsAHorizontalSliderOverTheBindingsBoundsWithoutFocus)
{
    // probe: SLIDER [0, 1000] at 500: min=0 max=1000 value=500 extent=0 horizontal=true
    // focusable=false paintLabels=false paintTicks=false.
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    const IntSlider     slider(countBinding(*rocket.tubeA, bean), nullptr);
    EXPECT_EQ(slider.orientation(), Qt::Horizontal);
    EXPECT_EQ(slider.minimum(), 0);
    EXPECT_EQ(slider.maximum(), 1000);
    EXPECT_EQ(slider.value(), 500);
    EXPECT_EQ(slider.singleStep(), 1);
    EXPECT_EQ(slider.pageStep(), 100);  // a tenth: Swing's BasicSliderUI.scrollByBlock()
    EXPECT_EQ(slider.focusPolicy(), Qt::NoFocus);
    EXPECT_EQ(slider.tickPosition(), QSlider::NoTicks);
    EXPECT_EQ(bean.sets, 0);
}

TEST_F(IntSliderTest, AMoveSetsTheCountOnce)
{
    // probe: setValue(250): count=250 sets=1 value=250; setValue(250) again: sets=1.
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    IntSlider           slider(countBinding(*rocket.tubeA, bean), nullptr);
    slider.setValue(250);
    EXPECT_EQ(bean.value, 250);
    EXPECT_EQ(bean.sets, 1);
    EXPECT_EQ(slider.value(), 250);
    slider.setValue(250);
    EXPECT_EQ(bean.sets, 1);
}

TEST_F(IntSliderTest, FollowsTheCountWithoutWritingIt)
{
    // probe: count set to 700 elsewhere: value=700.
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    const IntSlider     slider(countBinding(*rocket.tubeA, bean), nullptr);
    bean.value = 700;
    rocket.tubeA->fireComponentChangeEvent(ComponentChangeEvent::kNonFunctionalChange);
    EXPECT_EQ(slider.value(), 700);
    EXPECT_EQ(bean.sets, 0);  // a refresh is no move
}

TEST_F(IntSliderTest, ACountBeyondTheBoundsShowsAtTheBound)
{
    // probe: SLIDER [0, 50000] at 60000: IllegalArgumentException: invalid range properties (Java's
    // configurator cannot be made). QtRocket's slider stands at the bound, writes nothing, and a
    // move brings the count in.
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 60000};
    IntSlider           slider(countBinding(*rocket.tubeA, bean, 0, 50000), nullptr);
    EXPECT_EQ(slider.value(), 50000);
    EXPECT_EQ(bean.value, 60000);
    EXPECT_EQ(bean.sets, 0);
    slider.setValue(40000);
    EXPECT_EQ(bean.value, 40000);
}

TEST_F(IntSliderTest, ABlockIsATenthOfTheRangeAndAtLeastOne)
{
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 2};
    const IntSlider     small(countBinding(*rocket.tubeA, bean, 0, 5), nullptr);
    EXPECT_EQ(small.pageStep(), 1);
    const IntSlider stopStep(countBinding(*rocket.tubeA, bean, 0, 50000), nullptr);
    EXPECT_EQ(stopStep.pageStep(), 5000);
    // The default bounds of an IntBinding, without Java's int overflow.
    const IntSlider unbounded(countBinding(*rocket.tubeA, bean, std::numeric_limits<int>::min(),
                                           std::numeric_limits<int>::max()),
                              nullptr);
    EXPECT_EQ(unbounded.pageStep(), 429496729);
    EXPECT_EQ(unbounded.value(), 2);
}

TEST_F(IntSliderTest, APressBesideTheThumbSetsTheCountThere)
{
    // FlatLaf's slider (BasicSlider): the thumb jumps to the press, not by a block, and the count
    // of its new place is set once; the release sets nothing more.
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    IntSlider           slider(countBinding(*rocket.tubeA, bean), nullptr);
    slider.resize(300, 24);
    const QPoint nearTheStart(slider.width() / 10, slider.height() / 2);
    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, nearTheStart);
    EXPECT_LT(bean.value, 500 - slider.pageStep());
    EXPECT_EQ(bean.value, slider.value());
    EXPECT_EQ(bean.sets, 1);
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, nearTheStart);
    EXPECT_EQ(bean.sets, 1);
}

TEST_F(IntSliderTest, TakesNoTurnOfTheWheel)
{
    // Swing's slider takes no wheel: the turn goes on to the widgets around (a scroll area).
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    IntSlider           slider(countBinding(*rocket.tubeA, bean), nullptr);
    EXPECT_FALSE(turnWheel(slider, 120));
    EXPECT_EQ(slider.value(), 500);
    EXPECT_EQ(bean.sets, 0);
}

TEST_F(IntSliderTest, TheBindingAndTheFieldEnableIt)
{
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    IntSlider           slider(countBinding(*rocket.tubeA, bean), nullptr);
    EXPECT_TRUE(slider.isEnabled());
    slider.setFieldEnabled(false);
    EXPECT_FALSE(slider.isEnabled());
    EXPECT_FALSE(slider.isFieldEnabled());
    slider.setFieldEnabled(true);
    EXPECT_TRUE(slider.isEnabled());
    bean.enabled = false;
    rocket.tubeA->fireComponentChangeEvent(ComponentChangeEvent::kNonFunctionalChange);
    EXPECT_FALSE(slider.isEnabled());
}

TEST_F(IntSliderTest, TheBindingOutlivesTheSlider)
{
    // The slider's connection goes with it (proved under ASan).
    const TwoTubeRocket rocket;
    IntBeanProperty     bean{.value = 500};
    const auto          binding = countBinding(*rocket.tubeA, bean);
    auto                slider  = std::make_unique<IntSlider>(binding, nullptr);
    slider.reset();
    bean.value = 600;
    rocket.tubeA->fireComponentChangeEvent(ComponentChangeEvent::kNonFunctionalChange);
    EXPECT_EQ(binding->value(), 600);
}

}  // namespace

}  // namespace QtRocket::Gui
