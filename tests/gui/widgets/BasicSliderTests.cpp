// OpenRocket's BasicSlider as FlatLaf 3.7.2 moves it (FlatSliderUI.FlatTrackListener: a press
// beside the thumb puts the thumb's middle there and drags it; Slider.scrollOnTrackClick is set
// neither by FlatLaf nor by OpenRocket's themes). No pixels are compared: where the thumb stands is
// the style's geometry (QStyle::subControlRect()), with the tolerance of one step of the range.

#include "QtRocket/gui/widgets/BasicSlider.h"

#include <cmath>

#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QSignalSpy>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QTest>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using BasicSliderTest = Test::GuiTest;
using Test::turnWheel;

constexpr int kSliderWidth  = 300;
constexpr int kSliderHeight = 24;

/// A slider of the test: the test reads the style's geometry of the thumb and the groove.
class TestSlider final : public BasicSlider
{
public:
    explicit TestSlider(int maximum) : BasicSlider(nullptr)
    {
        setRange(0, maximum);
        resize(kSliderWidth, kSliderHeight);
    }

    /// The thumb's rectangle (QStyle::SC_SliderHandle).
    [[nodiscard]] QRect thumb() const { return subControl(QStyle::SC_SliderHandle); }

    /// The pixels from one value to the next along the groove.
    [[nodiscard]] double stepPixels() const
    {
        const QRect groove = subControl(QStyle::SC_SliderGroove);
        return static_cast<double>(groove.width() - thumb().width()) /
               static_cast<double>(maximum() - minimum());
    }

    /// The horizontal middle of the thumb.
    [[nodiscard]] double thumbMiddle() const { return QRectF(thumb()).center().x(); }

private:
    [[nodiscard]] QRect subControl(QStyle::SubControl control) const
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        return style()->subControlRect(QStyle::CC_Slider, &option, control, this);
    }
};

/// Whether the thumb of @p slider stands at @p x, within a step of its range and a pixel.
[[nodiscard]] testing::AssertionResult thumbIsAt(const TestSlider& slider, int x)
{
    const double off = std::abs(slider.thumbMiddle() - static_cast<double>(x));
    if (off <= slider.stepPixels() + 1.0)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << "the thumb's middle is at " << slider.thumbMiddle()
                                       << ", not at " << x << " (value " << slider.value() << ")";
}

TEST_F(BasicSliderTest, IsAHorizontalSliderWithoutFocusTicksOrWheel)
{
    // Java's BasicSlider: horizontal, setFocusable(false), setPaintLabels(false).
    TestSlider slider(100);
    EXPECT_EQ(slider.orientation(), Qt::Horizontal);
    EXPECT_EQ(slider.focusPolicy(), Qt::NoFocus);
    EXPECT_EQ(slider.tickPosition(), QSlider::NoTicks);
    // Neither Swing's BasicSliderUI nor FlatLaf's slider takes the wheel.
    EXPECT_FALSE(turnWheel(slider, 120));
    EXPECT_EQ(slider.value(), 0);
}

TEST_F(BasicSliderTest, APressBesideTheThumbPutsItThereAndDragsIt)
{
    TestSlider       slider(100);
    const QSignalSpy moves(&slider, &QSlider::valueChanged);
    ASSERT_LT(slider.thumb().right(), 200);

    // FlatLaf: the thumb's middle jumps to the press (not a block, a tenth of the range, as
    // Swing's BasicSliderUI would move it), and the thumb is being dragged.
    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(200, kSliderHeight / 2));
    EXPECT_TRUE(thumbIsAt(slider, 200));
    EXPECT_GT(slider.value(), slider.pageStep());
    EXPECT_TRUE(slider.isSliderDown());
    EXPECT_EQ(moves.count(), 1);

    // A move with the button held drags it on; the release lets it go where it is.
    QTest::mouseMove(&slider, QPoint(120, kSliderHeight / 2));
    EXPECT_TRUE(thumbIsAt(slider, 120));
    const int dragged = slider.value();
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(120, kSliderHeight / 2));
    EXPECT_FALSE(slider.isSliderDown());
    EXPECT_EQ(slider.value(), dragged);
    EXPECT_EQ(moves.count(), 2);
}

TEST_F(BasicSliderTest, APressOnTheThumbDragsItWithoutAJump)
{
    // Ten values over the groove: a press a few pixels off the thumb's middle is no other value
    // on any style.
    TestSlider slider(10);
    slider.setValue(5);
    const QSignalSpy moves(&slider, &QSlider::valueChanged);
    const QPoint     onThumb = slider.thumb().center() + QPoint(2, 0);
    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, onThumb);
    EXPECT_EQ(slider.value(), 5);
    EXPECT_TRUE(slider.isSliderDown());
    EXPECT_EQ(moves.count(), 0);
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, onThumb);
    EXPECT_FALSE(slider.isSliderDown());
}

}  // namespace

}  // namespace QtRocket::Gui
