#include "QtRocket/print/FinMarkingGuide.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/AffineTransform2D.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/FigureShape.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

using Detail::javaIntAdd;
using Detail::javaIntNegate;
using Detail::javaIntSubtract;

namespace
{

/// TWO_PI, 2 * Math.PI.
constexpr double kTwoPi = 2 * std::numbers::pi;

/// The tick marks' length at the guide's ends (drawMarkingGuide()'s tickLength).
constexpr int kTickLength = 8;

/// The half size of a canted fin's cross (crossSize).
constexpr int kCrossSize = 3;

/// The "Front" tab's arrow: its length and how far its head stops before the tab's slanted edge.
constexpr int kFrontArrowWidth = 50;
constexpr int kFrontArrowInset = 5;

/// How many turns of 2 pi Java's loops below may take before the angle is reduced with
/// std::fmod first. The model keeps its angles within [-pi, pi] and the radial origin within
/// [0, 2 pi], so the loops take a turn or two; a hostile design's huge angle (one that
/// MathUtil::reducePi() leaves huge) would keep Java's loops busy for ages or forever, as adding
/// 2 pi to it changes nothing.
constexpr double kLoopGuard = 64 * kTwoPi;

/// (int) Math.round(value): the long's low 32 bits.
[[nodiscard]] int javaRoundToInt(double value) noexcept
{
    return static_cast<int>(MathUtil::javaRound(value));
}

/// `while (angle < 0) angle += TWO_PI;`
[[nodiscard]] double raiseToZero(double angle) noexcept
{
    double v = angle;
    if (v < -kLoopGuard)
    {
        v = std::fmod(v, kTwoPi);
    }
    while (v < 0)
    {
        v += kTwoPi;
    }
    return v;
}

/// `while (angle > TWO_PI) angle -= TWO_PI;`
[[nodiscard]] double lowerToTwoPi(double angle) noexcept
{
    double v = angle;
    if (v > kLoopGuard)
    {
        v = std::fmod(v, kTwoPi);
    }
    while (v > kTwoPi)
    {
        v -= kTwoPi;
    }
    return v;
}

/// makeZeroTwoPi(value): both loops (a NaN stays NaN).
[[nodiscard]] double makeZeroTwoPi(double value) noexcept
{
    return lowerToTwoPi(raiseToZero(value));
}

/// The pen of a canted fin's aft-end line: the thin stroke dashed 10 on, 10 off.
[[nodiscard]] PrintStroke aftLineStroke()
{
    const PrintStroke thin = PrintStroke::thin();
    return {thin.getLineWidth(),  thin.getEndCap(), thin.getLineJoin(),
            thin.getMiterLimit(), {10.0F, 10.0F},   0.0F};
}

/// The pen of a canted fin's fore-end line: 0.7 of the thin stroke's width (a float product),
/// dashed 4 on, 6 off.
[[nodiscard]] PrintStroke foreLineStroke()
{
    const PrintStroke thin = PrintStroke::thin();
    return {thin.getLineWidth() * 0.7F, thin.getEndCap(), thin.getLineJoin(),
            thin.getMiterLimit(),       {4.0F, 6.0F},     0.0F};
}

/// The snapshot of @p component when a guide marks it (a fin set, tube fin set, launch lug or
/// rail button), else nullopt.
[[nodiscard]] std::optional<FinMarkingGuide::Mark> makeMark(const RocketComponent& component)
{
    FinMarkingGuide::Mark mark;
    if (const auto* const finSet = dynamic_cast<const FinSet*>(&component))
    {
        mark.kind      = FinMarkingGuide::MarkKind::FIN_SET;
        mark.finCount  = finSet->getFinCount();
        mark.angle     = finSet->getBaseRotation();
        mark.cantAngle = finSet->getCantAngle();
        mark.length    = finSet->getLength();
    }
    else if (const auto* const tubeFins = dynamic_cast<const TubeFinSet*>(&component))
    {
        mark.kind     = FinMarkingGuide::MarkKind::TUBE_FIN_SET;
        mark.finCount = tubeFins->getFinCount();
        mark.angle    = tubeFins->getBaseRotation();
    }
    else if (const auto* const lug = dynamic_cast<const LaunchLug*>(&component))
    {
        mark.kind  = FinMarkingGuide::MarkKind::LAUNCH_LUG;
        mark.angle = lug->getAngleOffset();
    }
    else if (const auto* const button = dynamic_cast<const RailButton*>(&component))
    {
        mark.kind  = FinMarkingGuide::MarkKind::RAIL_BUTTON;
        mark.angle = button->getAngleOffset();
    }
    else
    {
        return std::nullopt;
    }
    mark.componentId = component.getId();
    mark.name        = component.getName();
    return mark;
}

/// The nearest body tube above @p component, or null.
[[nodiscard]] const BodyTube* nearestAncestorBodyTube(const RocketComponent& component) noexcept
{
    for (const RocketComponent* parent = component.getParent(); parent != nullptr;
         parent                        = parent->getParent())
    {
        if (const auto* const tube = dynamic_cast<const BodyTube*>(parent))
        {
            return tube;
        }
    }
    return nullptr;
}

/// @p value clamped to the int range: a size or position past Integer.MAX_VALUE stays the
/// largest int (OpenRocket bug 193's sizing; Java's int sums would wrap around).
[[nodiscard]] int saturatedInt(std::int64_t value) noexcept
{
    return static_cast<int>(std::clamp<std::int64_t>(value, std::numeric_limits<int>::min(),
                                                     std::numeric_limits<int>::max()));
}

/// hasFins(list): whether a fin set or tube fin set is among @p marks.
[[nodiscard]] bool hasFins(std::span<const FinMarkingGuide::Mark> marks) noexcept
{
    return std::ranges::any_of(marks, [](const FinMarkingGuide::Mark& mark) {
        return mark.kind == FinMarkingGuide::MarkKind::FIN_SET ||
               mark.kind == FinMarkingGuide::MarkKind::TUBE_FIN_SET;
    });
}

/// The drawing calls of the guide, as a Graphics2D at the page's origin receives them.
class GuideDrawing
{
public:
    /// Adds @p item after the drawing calls so far.
    void add(PrintItem item) { m_items.push_back(std::move(item)); }

    /// The drawing calls, in order, taken out of the drawing.
    [[nodiscard]] std::vector<PrintItem> takeItems() noexcept { return std::move(m_items); }

    /// Graphics.drawLine(): a Line2D.Double of the ints.
    void drawLine(int x1, int y1, int x2, int y2, const PrintStroke& stroke, const Color& color)
    {
        FigurePath line;
        line.moveTo(x1, y1);
        line.lineTo(x2, y2);
        m_items.push_back(PrintItem::stroke(std::move(line), stroke, color));
    }

    /// drawLine() in black with the thin stroke.
    void drawLine(int x1, int y1, int x2, int y2)
    {
        drawLine(x1, y1, x2, y2, PrintStroke::thin(), Color::black());
    }

    /// drawMarkingGuide(): the outline (a closed Path2D.Float of the even-odd rule), a tick 8
    /// long a quarter of the width in from each edge at both ends, and the "Front" tab.
    void drawMarkingGuide(int x, int y, int length, int width)
    {
        FigurePath outline{FigurePath::Precision::FLOAT, WindingRule::EVEN_ODD};
        outline.moveTo(x, y);
        outline.lineTo(javaIntAdd(width, x), y);
        outline.lineTo(javaIntAdd(width, x), javaIntAdd(length, y));
        outline.lineTo(x, javaIntAdd(length, y));
        outline.closePath();
        m_items.push_back(
            PrintItem::stroke(std::move(outline), PrintStroke::thin(), Color::black()));

        const int fromEdge = width / 4;
        const int left     = javaIntAdd(x, fromEdge);
        const int right    = javaIntSubtract(javaIntAdd(x, width), fromEdge);
        const int bottom   = javaIntAdd(y, length);
        drawLine(left, y, left, javaIntAdd(y, kTickLength));
        drawLine(right, y, right, javaIntAdd(y, kTickLength));
        drawLine(left, javaIntSubtract(bottom, kTickLength), left, bottom);
        drawLine(right, javaIntSubtract(bottom, kTickLength), right, bottom);

        drawFrontIndication(x, bottom, width);
    }

    /// drawFrontIndication(): the tab below the guide's fore end (a trapezoid 80 % of the width
    /// wide at its bottom, its top edge half the thin stroke's width below the guide's edge,
    /// outlined with a bevel-joined stroke, then filled light grey over the outline), an arrow
    /// to the right, and "Front" before it.
    void drawFrontIndication(int x, int y, int width)
    {
        const int   tabWidth     = javaRoundToInt(width * 0.8);
        const int   tabSpacing   = javaIntSubtract(width, tabWidth) / 2;
        const float strokeOffset = PrintStroke::thin().getLineWidth() / 2;
        // y + strokeOffset is a float sum (int + float), as Java's.
        const float tabTop    = static_cast<float>(y) + strokeOffset;
        const int   tabBottom = javaIntAdd(y, FinMarkingGuide::kTabHeight);

        FigurePath tab{FigurePath::Precision::FLOAT, WindingRule::EVEN_ODD};
        tab.moveTo(x, static_cast<double>(tabTop));
        tab.lineTo(javaIntAdd(x, width), static_cast<double>(tabTop));
        tab.lineTo(javaIntSubtract(javaIntAdd(x, width), tabSpacing), tabBottom);
        tab.lineTo(javaIntAdd(x, tabSpacing), tabBottom);
        tab.closePath();
        const PrintStroke tabStroke{1.0F, PrintStroke::Cap::SQUARE, PrintStroke::Join::BEVEL};
        m_items.push_back(PrintItem::stroke(tab, tabStroke, Color::black()));
        m_items.push_back(PrintItem::fill(std::move(tab), FinMarkingGuide::kTabColor));

        const int arrowXStart =
            javaIntSubtract(javaIntSubtract(javaIntAdd(x, width), tabSpacing), kFrontArrowInset);
        const int arrowStart = javaIntSubtract(arrowXStart, kFrontArrowWidth);
        const int arrowY     = javaIntAdd(y, FinMarkingGuide::kTabHeight / 2);
        drawArrowLine(arrowStart, arrowY, arrowXStart, arrowY, 0.0, false, true);
        // drawString(frontText, arrowXStart - arrowWidth - textWidth - 3,
        //            arrowY + fontHeight / 2 - 3): the text ends 3 points before the arrow, its
        // baseline half a line below arrowY - 3.
        m_items.push_back(PrintItem::text(PrintItem::Text::FIN_MARKING_GUIDE_FRONT,
                                          {static_cast<double>(javaIntSubtract(arrowStart, 3)),
                                           static_cast<double>(javaIntSubtract(arrowY, 3))},
                                          PrintItem::kDefaultPointSize, Color::black())
                              .aligned(PrintItem::HorizontalAlignment::RIGHT,
                                       PrintItem::VerticalAlignment::HALF_LINE_BELOW));
    }

    /// drawArrowLine(): the line between the arrows' bases, then the right and the left arrow
    /// heads (filled Polygons), each turned by @p angle about its tip.
    void drawArrowLine(int x1, int y1, int x2, int y2, double angle, bool leftArrow,
                       bool rightArrow)
    {
        constexpr int kSize     = FinMarkingGuide::kArrowSize;
        constexpr int kHalfSize = FinMarkingGuide::kArrowSize / 2;
        const int     len       = javaIntSubtract(x2, x1);
        const int     xOffset   = javaRoundToInt(kSize * std::abs(std::cos(angle)));
        const int     yOffset   = javaRoundToInt(kSize * std::sin(angle));
        const int     right     = javaIntAdd(x1, len);
        drawLine(javaIntAdd(x1, xOffset), javaIntAdd(y1, yOffset), javaIntSubtract(right, xOffset),
                 javaIntSubtract(y2, yOffset));
        if (rightArrow)
        {
            const int back = javaIntSubtract(right, kSize);
            fillPolygon({right, back, back, right},
                        {y2, javaIntSubtract(y2, kHalfSize), javaIntAdd(y2, kHalfSize), y2}, angle,
                        right, y2);
        }
        if (leftArrow)
        {
            const int back = javaIntAdd(x1, kSize);
            fillPolygon({x1, back, back, x1},
                        {y1, javaIntSubtract(y1, kHalfSize), javaIntAdd(y1, kHalfSize), y1}, angle,
                        x1, y1);
        }
    }

    /// The marks of a fin set: per fin a double arrow at its angle; a canted fin's arrow turned
    /// by the cant, with its aft and fore-end lines and its cross; and the name.
    void drawFinSet(const FinMarkingGuide::Guide& guide, const FinMarkingGuide::Mark& mark)
    {
        const int    x                  = guide.x;
        const int    width              = FinMarkingGuide::kGuideWidth;
        const double baseAngularSpacing = kTwoPi / mark.finCount;
        for (int fin = 0; fin < mark.finCount; ++fin)
        {
            const double angle =
                makeZeroTwoPi((mark.angle + (fin * baseAngularSpacing)) - guide.radialOrigin);
            const int yFinCenter = finCenter(guide, angle);
            int       yStart     = yFinCenter;
            int       yEnd       = yFinCenter;
            // The arrow turns about the fin's aft end, which is most likely at the tube's aft end.
            const double cantAngle = mark.cantAngle;
            const bool   isCanted  = !MathUtil::equals(cantAngle, 0);
            if (isCanted)
            {
                const double finBaseHalfWidth = toPoints(PrintUnit::METERS, mark.length) / 2;
                yStart = javaIntAdd(yFinCenter, javaIntNegate(javaRoundToInt(finBaseHalfWidth *
                                                                             std::sin(cantAngle))));
                yEnd   = javaIntAdd(yStart, javaRoundToInt(width * std::tan(cantAngle)));
            }
            drawArrowLine(x, yStart, javaIntAdd(x, width), yEnd, cantAngle, true, true);
            if (isCanted)
            {
                drawCantMarks(guide, mark, yStart, yFinCenter);
            }
            // A canted fin's name is turned by the cant about its origin, moved down to the arrow.
            const int xText        = javaIntAdd(x, width / 3);
            int       yText        = javaIntSubtract(yStart, 2);
            double    nameRotation = 0.0;
            if (isCanted)
            {
                yText = javaIntAdd(yText,
                                   javaRoundToInt(javaIntSubtract(xText, x) * std::tan(cantAngle)));
                nameRotation = cantAngle;
            }
            drawName(mark, xText, yText, nameRotation);
        }
    }

    /// The marks of a tube fin set: per fin a double arrow at its angle and the name.
    void drawTubeFinSet(const FinMarkingGuide::Guide& guide, const FinMarkingGuide::Mark& mark)
    {
        const double baseAngularSpacing = kTwoPi / mark.finCount;
        for (int fin = 0; fin < mark.finCount; ++fin)
        {
            const double angle =
                makeZeroTwoPi((mark.angle + (fin * baseAngularSpacing)) - guide.radialOrigin);
            drawPlainMark(guide, mark, finCenter(guide, angle));
        }
    }

    /// The mark of a launch lug or rail button: a double arrow at its angle (brought above zero
    /// only, as Java's) and the name.
    void drawLugOrButton(const FinMarkingGuide::Guide& guide, const FinMarkingGuide::Mark& mark)
    {
        const double angle = raiseToZero(mark.angle - guide.radialOrigin);
        drawPlainMark(guide, mark, finCenter(guide, angle));
    }

private:
    /// (int) Math.round(y + angle / TWO_PI * circumferenceInPoints): where @p angle is on the
    /// guide.
    [[nodiscard]] static int finCenter(const FinMarkingGuide::Guide& guide, double angle) noexcept
    {
        return javaRoundToInt(static_cast<double>(guide.y) +
                              ((angle / kTwoPi) * guide.circumference));
    }

    /// An unturned double arrow across the guide at @p yMark, with the name above it.
    void drawPlainMark(const FinMarkingGuide::Guide& guide, const FinMarkingGuide::Mark& mark,
                       int yMark)
    {
        const int x     = guide.x;
        const int width = FinMarkingGuide::kGuideWidth;
        drawArrowLine(x, yMark, javaIntAdd(x, width), yMark, 0.0, true, true);
        drawName(mark, javaIntAdd(x, width / 3), javaIntSubtract(yMark, 2), 0.0);
    }

    /// A canted fin's extra marks: the dashed line where its aft end is (drawn from right to
    /// left, so that the dash at the fore end touches the guide's edge), the dashed line across
    /// the guide where its fore end is (when the root chord is shorter than the guide is wide),
    /// and a cross at its centre, shifted so that the aft end is flush with the guide's left edge
    /// (when that centre is on the guide: OpenRocket bug 209).
    void drawCantMarks(const FinMarkingGuide::Guide& guide, const FinMarkingGuide::Mark& mark,
                       int yStart, int yFinCenter)
    {
        const int x     = guide.x;
        const int y     = guide.y;
        const int width = FinMarkingGuide::kGuideWidth;
        drawLine(javaIntAdd(x, width), yStart, x, yStart, aftLineStroke(),
                 FinMarkingGuide::kAftLineColor);

        const int finBaseWidth = MathUtil::javaIntCast(toPoints(PrintUnit::METERS, mark.length));
        if (finBaseWidth < width)
        {
            const int xFore = javaIntAdd(x, finBaseWidth);
            drawLine(xFore, y, xFore, javaIntAdd(y, guide.length), foreLineStroke(),
                     FinMarkingGuide::kTabColor);
        }

        const double finBaseHalfWidth = toPoints(PrintUnit::METERS, mark.length) / 2;
        int          xFinCenter       = javaIntAdd(x, javaRoundToInt(finBaseHalfWidth));
        xFinCenter                    = javaIntAdd(
            xFinCenter,
            javaIntNegate(javaRoundToInt(finBaseHalfWidth * (1 - std::cos(mark.cantAngle)))));
        // OpenRocket bug 209: Java draws the cross wherever it falls
        // (FinMarkingGuide.java:376-388), that of a root chord longer than about twice the guide's
        // width beside the guide or on the next one. A fin whose centre is ahead of the guide has
        // no cross here, as it has no fore-end line.
        if (xFinCenter < javaIntAdd(x, width))
        {
            const int left   = javaIntSubtract(xFinCenter, kCrossSize);
            const int right  = javaIntAdd(xFinCenter, kCrossSize);
            const int top    = javaIntSubtract(yFinCenter, kCrossSize);
            const int bottom = javaIntAdd(yFinCenter, kCrossSize);
            drawLine(left, top, right, bottom, PrintStroke::thin(), FinMarkingGuide::kTabColor);
            drawLine(left, bottom, right, top, PrintStroke::thin(), FinMarkingGuide::kTabColor);
        }
    }

    /// Graphics.drawString() of the mark's name at (@p x, @p y), turned by @p rotation about that
    /// point (Graphics2D.rotate(theta, x, y) before it).
    void drawName(const FinMarkingGuide::Mark& mark, int x, int y, double rotation)
    {
        m_items.push_back(PrintItem::verbatimText(mark.name,
                                                  {static_cast<double>(x), static_cast<double>(y)},
                                                  PrintItem::kDefaultPointSize, Color::black())
                              .rotated(rotation));
    }

    /// Graphics.fillPolygon() of the 4 points in black, through the graphics' transform turned by
    /// @p angle about (@p anchorX, @p anchorY) (Graphics2D.rotate(theta, x, y): translate, rotate,
    /// translate back).
    void fillPolygon(const std::array<int, 4>& xs, const std::array<int, 4>& ys, double angle,
                     int anchorX, int anchorY)
    {
        FigurePath polygon{FigurePath::Precision::DOUBLE, WindingRule::EVEN_ODD};
        polygon.moveTo(xs.front(), ys.front());
        for (std::size_t i = 1; i < xs.size(); ++i)
        {
            polygon.lineTo(xs.at(i), ys.at(i));
        }
        polygon.closePath();
        AffineTransform2D g2;
        g2.translate(anchorX, anchorY);
        g2.rotate(angle);
        g2.translate(-static_cast<double>(anchorX), -static_cast<double>(anchorY));
        m_items.push_back(
            PrintItem::fill(g2.createTransformedShape(FigureShape{polygon}), Color::black()));
    }

    std::vector<PrintItem> m_items;
};

}  // namespace

FinMarkingGuide::FinMarkingGuide(const Rocket& rocket)
{
    // OpenRocket bug 192: each component on its nearest ancestor body tube, not on the last body
    // tube met before it (FinMarkingGuide.java:116-154); the guides in their tubes' pre-order.
    std::vector<Guide>                               guides;
    std::unordered_map<const BodyTube*, std::size_t> indexOfTube;
    for (const RocketComponent& component : rocket.subtree(false))
    {
        if (const auto* const tube = dynamic_cast<const BodyTube*>(&component))
        {
            indexOfTube.emplace(tube, guides.size());
            Guide guide;
            guide.tubeId      = tube->getId();
            guide.tubeName    = tube->getName();
            guide.outerRadius = tube->getOuterRadius();
            guides.push_back(std::move(guide));
            continue;
        }
        std::optional<Mark> mark = makeMark(component);
        if (!mark)
        {
            continue;
        }
        if (const BodyTube* const tube = nearestAncestorBodyTube(component))
        {
            guides.at(indexOfTube.at(tube)).marks.push_back(std::move(*mark));
        }
    }
    for (Guide& guide : guides)
    {
        if (!guide.marks.empty())
        {
            m_guides.push_back(std::move(guide));
        }
    }

    // OpenRocket bug 193: a row as tall as its tallest guide with its tab, the next one a margin
    // below it, and the height the drawn extent and a margin (Java: the row's second guide's
    // circumference and a margin, FinMarkingGuide.java:474-479, and a height without the paper
    // thickness, the ceiling and the tabs, counting tubes without fins, :137-156). The rows are
    // summed in 64 bits and saturated to the int range (saturatedInt()): a guide whose length
    // saturates at Integer.MAX_VALUE (a tube of a radius of about 120 km or more) still makes
    // its row the tallest and the height the largest int, where Java's int sums would wrap and
    // leave the guide out of its row.
    int          x         = kMargin;
    std::int64_t y         = kMargin;
    int          column    = 0;
    std::int64_t rowHeight = 0;
    for (Guide& guide : m_guides)
    {
        guide.drawn = hasFins(guide.marks);
        if (!guide.drawn)
        {
            continue;
        }
        guide.circumference =
            toPoints(PrintUnit::METERS, (guide.outerRadius + paperThickness()) * kTwoPi);
        guide.length       = MathUtil::javaIntCast(std::ceil(guide.circumference));
        guide.x            = x;
        guide.y            = saturatedInt(y);
        guide.radialOrigin = findRadialOrigin(guide.marks);
        rowHeight          = std::max(rowHeight, std::int64_t{guide.length} + kTabHeight);
        ++column;
        if (column % 2 == 0)
        {
            // At most two guides side by side: then down and back to the left margin.
            x = kMargin;
            y += rowHeight + kMargin;
            rowHeight = 0;
        }
        else
        {
            x += kMargin + kGuideWidth;
        }
    }
    if (column == 0)
    {
        m_height = 0;
    }
    else
    {
        m_height = saturatedInt(column % 2 == 0 ? y : y + rowHeight + kMargin);
    }
}

int FinMarkingGuide::getImageWidth() const noexcept
{
    return saturatedInt(std::int64_t{m_width} + kImageMargin);
}

int FinMarkingGuide::getImageHeight() const noexcept
{
    return saturatedInt(std::int64_t{m_height} + kImageMargin);
}

std::vector<PrintItem> FinMarkingGuide::paintComponent() const
{
    GuideDrawing drawing;
    // JPanel.paintComponent(): the opaque panel's white background, Graphics.fillRect(0, 0,
    // width, height) (a Rectangle's outline: four corners and back to the first).
    FigurePath background;
    background.moveTo(0, 0);
    background.lineTo(m_width, 0);
    background.lineTo(m_width, m_height);
    background.lineTo(0, m_height);
    background.lineTo(0, 0);
    background.closePath();
    drawing.add(PrintItem::fill(std::move(background), Color{255, 255, 255}));

    for (const Guide& guide : m_guides)
    {
        if (!guide.drawn)
        {
            continue;
        }
        drawing.drawMarkingGuide(guide.x, guide.y, guide.length, kGuideWidth);
        for (const Mark& mark : guide.marks)
        {
            switch (mark.kind)
            {
                case MarkKind::FIN_SET:
                    drawing.drawFinSet(guide, mark);
                    break;
                case MarkKind::TUBE_FIN_SET:
                    drawing.drawTubeFinSet(guide, mark);
                    break;
                case MarkKind::LAUNCH_LUG:
                case MarkKind::RAIL_BUTTON:
                    drawing.drawLugOrButton(guide, mark);
                    break;
            }
        }
        // Only a guide with several components needs its orientation: Java draws the tab again.
        if (guide.marks.size() > 1)
        {
            drawing.drawFrontIndication(guide.x, javaIntAdd(guide.y, guide.length), kGuideWidth);
        }
    }
    return drawing.takeItems();
}

std::vector<PrintItem> FinMarkingGuide::print() const
{
    // JComponent.paint(): "if ((getWidth() <= 0) || (getHeight() <= 0)) return;"
    if (m_width <= 0 || m_height <= 0)
    {
        return {};
    }
    return paintComponent();
}

double FinMarkingGuide::paperThickness() noexcept
{
    return toMeters(PrintUnit::MILLIMETERS, 0.1);
}

double FinMarkingGuide::findRadialOrigin(std::span<const Mark> marks)
{
    std::vector<double> positions;
    positions.reserve(3 * marks.size());
    for (const Mark& mark : marks)
    {
        if (mark.kind == MarkKind::LAUNCH_LUG || mark.kind == MarkKind::RAIL_BUTTON)
        {
            positions.push_back(makeZeroTwoPi(mark.angle));
            continue;
        }
        double       basePosition = mark.angle;
        const double angle        = kTwoPi / mark.finCount;
        for (int i = mark.finCount; i > 0; --i)
        {
            positions.push_back(makeZeroTwoPi(basePosition));
            basePosition += angle;
        }
    }
    QTROCKET_ASSERT(!positions.empty());
    // Collections.sort() of Doubles: Double.compareTo's order, stable.
    std::ranges::stable_sort(
        positions, [](double a, double b) { return MathUtil::javaDoubleCompare(a, b) < 0; });

    if (positions.size() == 1)
    {
        return makeZeroTwoPi(positions.front() + std::numbers::pi);
    }
    double biggestDistance = (kTwoPi - positions.back()) + positions.front();
    double center          = makeZeroTwoPi(positions.front() - (biggestDistance / 2.0));
    for (std::size_t i = 1; i < positions.size(); ++i)
    {
        const double d = positions[i] - positions[i - 1];
        if (d > biggestDistance)
        {
            biggestDistance = d;
            center          = makeZeroTwoPi(positions[i - 1] + (biggestDistance / 2.0));
        }
    }
    return center;
}

}  // namespace QtRocket
