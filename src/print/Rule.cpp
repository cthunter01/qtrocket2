#include "QtRocket/print/Rule.h"

#include <utility>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

using Detail::javaIntAdd;
using Detail::javaIntSubtract;

namespace
{

/// The tick spacings of one scale, in points: the tiny, minor, mid-major and major divisions
/// (tinyEvery, minorEvery, midMajorEvery and majorEvery; a tiny or minor spacing of zero or less
/// draws none of them).
struct TickSpacing
{
    double tinyEvery;
    double minorEvery;
    double midMajorEvery;
    double majorEvery;
};

/// Where a rule's ticks start and end: Java's initial, end and lessThanEqual.
struct TickRange
{
    int  initial;
    int  end;
    bool lessThanEqual;
};

/// The drawing calls of the rule, as a Graphics2D at the origin receives them.
class RuleDrawing
{
public:
    /// Graphics.drawLine(): a Line2D.Double of the ints, black and of the thin stroke.
    void drawLine(int x1, int y1, int x2, int y2)
    {
        FigurePath line;
        line.moveTo(x1, y1);
        line.lineTo(x2, y2);
        m_items.push_back(PrintItem::stroke(std::move(line), PrintStroke::thin(), Color::black()));
    }

    /// Graphics.drawString() of a label at (x, y).
    void drawString(PrintItem::Text text, int x, int y)
    {
        m_items.push_back(PrintItem::text(text, {static_cast<double>(x), static_cast<double>(y)},
                                          Rule::kTextPointSize, Color::black()));
    }

    /// for (double tick = initial; lessThanEqual ? (tick <= end) : (tick >= end); tick +=
    /// increment) drawTick((int) tick): a running sum of doubles, rounded at every step as
    /// Java's.
    template <class DrawTick>
    static void forEachTick(const TickRange& range, double increment, DrawTick drawTick)
    {
        const auto end  = static_cast<double>(range.end);
        auto       tick = static_cast<double>(range.initial);
        while (range.lessThanEqual ? (tick <= end) : (tick >= end))
        {
            drawTick(MathUtil::javaIntCast(tick));
            tick += increment;
        }
    }

    /// drawHorizontalRule(): the line from (x, y) to (x + length, y), then its ticks down (or up)
    /// from it, from the left (or the right).
    void drawHorizontalRule(bool vertexAtLeft, bool drawTicksDown, int x, int y, int length,
                            const TickSpacing& every)
    {
        // Draw solid horizontal line
        drawLine(x, y, javaIntAdd(x, length), y);

        const int tiniest = drawTicksDown ? Rule::kTiniestTickLength : -Rule::kTiniestTickLength;
        const int minor   = drawTicksDown ? Rule::kMinorTickLength : -Rule::kMinorTickLength;
        const int mid     = drawTicksDown ? Rule::kMidMajorTickLength : -Rule::kMidMajorTickLength;
        const int major   = drawTicksDown ? Rule::kMajorTickLength : -Rule::kMajorTickLength;

        const TickRange range =
            vertexAtLeft
                ? TickRange{.initial = x, .end = javaIntAdd(x, length), .lessThanEqual = true}
                : TickRange{.initial = javaIntAdd(x, length), .end = x, .lessThanEqual = false};
        const auto drawTicks = [&](double spacing, int tickLength) {
            forEachTick(range, vertexAtLeft ? spacing : -spacing,
                        [&](int xtick) { drawLine(xtick, y, xtick, javaIntAdd(y, tickLength)); });
        };
        if (every.tinyEvery > 0)
        {
            drawTicks(every.tinyEvery, tiniest);
        }
        if (every.minorEvery > 0)
        {
            drawTicks(every.minorEvery, minor);
        }
        if (every.midMajorEvery > 0)
        {
            drawTicks(every.midMajorEvery, mid);
        }
        drawTicks(every.majorEvery, major);
    }

    /// drawVerticalRule(): the line from (x, y) to (x, y + length), then its ticks to the left
    /// (or right) of it, from the top (or the bottom). Unlike the horizontal rule's, its
    /// mid-major ticks are drawn whatever their spacing.
    void drawVerticalRule(bool vertexAtTop, bool drawTicksRight, int x, int y, int length,
                          const TickSpacing& every)
    {
        const int tiniest = drawTicksRight ? Rule::kTiniestTickLength : -Rule::kTiniestTickLength;
        const int minor   = drawTicksRight ? Rule::kMinorTickLength : -Rule::kMinorTickLength;
        const int mid     = drawTicksRight ? Rule::kMidMajorTickLength : -Rule::kMidMajorTickLength;
        const int major   = drawTicksRight ? Rule::kMajorTickLength : -Rule::kMajorTickLength;

        // Draw solid vertical line
        drawLine(x, y, x, javaIntAdd(y, length));

        const TickRange range =
            vertexAtTop
                ? TickRange{.initial = y, .end = javaIntAdd(y, length), .lessThanEqual = true}
                : TickRange{.initial = javaIntAdd(y, length), .end = y, .lessThanEqual = false};
        const auto drawTicks = [&](double spacing, int tickLength) {
            forEachTick(range, vertexAtTop ? spacing : -spacing,
                        [&](int tick) { drawLine(x, tick, javaIntSubtract(x, tickLength), tick); });
        };
        if (every.tinyEvery > 0)
        {
            drawTicks(every.tinyEvery, tiniest);
        }
        if (every.minorEvery > 0)
        {
            drawTicks(every.minorEvery, minor);
        }
        drawTicks(every.midMajorEvery, mid);
        drawTicks(every.majorEvery, major);
    }

    [[nodiscard]] std::vector<PrintItem> takeItems() { return std::move(m_items); }

private:
    std::vector<PrintItem> m_items;
};

}  // namespace

Rule::Rule(Orientation orientation) : m_orientation(orientation)
{
    const int dim = javaIntAdd(MathUtil::javaIntCast(toPoints(PrintUnit::INCHES, 2)), 32);
    setSize(dim, dim);
}

std::vector<PrintItem> Rule::paintComponent() const
{
    // 1/8 inch increment
    const double div   = toPoints(PrintUnit::INCHES, 1) / 8;
    const int    width = MathUtil::javaIntCast(toPoints(PrintUnit::INCHES, 2));
    const int    x     = 20;
    int          y     = x + 20;
    // mm increment
    const double mm = toPoints(PrintUnit::MILLIMETERS, 1);

    const TickSpacing inches{
        .tinyEvery = 0, .minorEvery = div * 2, .midMajorEvery = div * 4, .majorEvery = div * 8};
    const TickSpacing centimetres{
        .tinyEvery = 0, .minorEvery = 0, .midMajorEvery = mm * 5, .majorEvery = mm * 10};
    constexpr bool kInchOutSide = true;

    RuleDrawing g2;
    if (m_orientation == Orientation::TOP)
    {
        g2.drawString(PrintItem::Text::RULE_IN_CM, x - kMajorTickLength, y + width + 20);
        g2.drawString(PrintItem::Text::RULE_IN, x + width + 4, y + 4);
        g2.drawString(PrintItem::Text::RULE_CM, x + width + 4, y + 18);
        y += 6;

        g2.drawVerticalRule(true, kInchOutSide, x, y, width, inches);
        g2.drawHorizontalRule(true, !kInchOutSide, x, y, width, inches);
        g2.drawVerticalRule(true, !kInchOutSide, x, y, width, centimetres);
        g2.drawHorizontalRule(true, kInchOutSide, x, y, width, centimetres);
    }
    else
    {
        g2.drawString(PrintItem::Text::RULE_IN_CM, x - kMajorTickLength, y);
        g2.drawString(PrintItem::Text::RULE_CM, x + width + 6, y + width + 4);
        g2.drawString(PrintItem::Text::RULE_IN, x + width + 6, y + width + 18);
        y += 6;

        // Draw Inches first, with 1/2", 1/4", and 1/8" tick marks.
        g2.drawVerticalRule(false, kInchOutSide, x, y, width, inches);
        g2.drawHorizontalRule(true, kInchOutSide, x, y + width, width, inches);
        // Draw cm (10mm) and 1/2 cm (5mm) marks
        g2.drawVerticalRule(false, !kInchOutSide, x, y, width, centimetres);
        g2.drawHorizontalRule(true, !kInchOutSide, x, y + width, width, centimetres);
    }

    // g2.translate(getOffsetX(), getOffsetY()) before the drawing.
    std::vector<PrintItem> items = g2.takeItems();
    for (PrintItem& item : items)
    {
        item = item.translated(getOffsetX(), getOffsetY());
    }
    return items;
}

}  // namespace QtRocket
