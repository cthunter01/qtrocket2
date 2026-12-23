#pragma once

#include <vector>

namespace QtRocket
{

/// The pen a printed outline is drawn with: java.awt.BasicStroke as OpenRocket's templates use it
/// (Java has no class of its own for it; the plan names it). Widths, the miter limit and the
/// dash lengths are in points and are floats, as BasicStroke's; a dash array holds the lengths
/// of the dashes and the gaps in turn, from the phase on.
///
/// Every template draws with AbstractPrintable.thinStroke, BasicStroke(1.0f): width 1, square
/// caps, miter joins, a miter limit of 10 and no dashes, unless the Java says otherwise (the
/// transition's dashed glue tab, the fin marking guide's bevelled "Front" tab and the canted
/// fins' dashed lines). The GUI paints it with a non-cosmetic QPen in points (Qt's dash lengths
/// are in pen widths: the painter divides them by the width).
///
/// The constructors check what BasicStroke's constructor checks (a negative width, a miter limit
/// below 1 with miter joins, a negative dash phase, a negative dash length, dash lengths all
/// zero), as programming errors: a BugError where Java throws an IllegalArgumentException. An
/// empty dash array is no dash, Java's null (BasicStroke refuses an empty array, all of whose
/// lengths are zero).
class PrintStroke
{
public:
    /// The decoration of the ends of open subpaths and dash segments (BasicStroke.CAP_BUTT,
    /// CAP_ROUND and CAP_SQUARE).
    enum class Cap
    {
        BUTT,
        ROUND,
        SQUARE,
    };

    /// The decoration where two segments meet (BasicStroke.JOIN_MITER, JOIN_ROUND and
    /// JOIN_BEVEL).
    enum class Join
    {
        MITER,
        ROUND,
        BEVEL,
    };

    /// BasicStroke.getMiterLimit()'s default, 10.
    static constexpr float kDefaultMiterLimit = 10.0F;

    /// new BasicStroke(): width 1, square caps, miter joins, miter limit 10, no dashes.
    PrintStroke() noexcept = default;

    /// new BasicStroke(width): square caps, miter joins, miter limit 10, no dashes.
    explicit PrintStroke(float width);

    /// new BasicStroke(width, cap, join): miter limit 10, no dashes.
    PrintStroke(float width, Cap cap, Join join);

    /// new BasicStroke(width, cap, join, miterLimit): no dashes.
    PrintStroke(float width, Cap cap, Join join, float miterLimit);

    /// new BasicStroke(width, cap, join, miterLimit, dash, dashPhase).
    PrintStroke(float width, Cap cap, Join join, float miterLimit, std::vector<float> dash,
                float dashPhase);

    /// AbstractPrintable.thinStroke (and FinMarkingGuide's): new BasicStroke(1.0f).
    [[nodiscard]] static PrintStroke thin() { return PrintStroke(1.0F); }

    /// AbstractPrintable.thickStroke: new BasicStroke(4.0f) (no template draws with it).
    [[nodiscard]] static PrintStroke thick() { return PrintStroke(4.0F); }

    [[nodiscard]] float getLineWidth() const noexcept { return m_width; }
    [[nodiscard]] Cap   getEndCap() const noexcept { return m_cap; }
    [[nodiscard]] Join  getLineJoin() const noexcept { return m_join; }
    [[nodiscard]] float getMiterLimit() const noexcept { return m_miterLimit; }
    /// The dash lengths, empty for a solid line (getDashArray()'s null).
    [[nodiscard]] const std::vector<float>& getDashArray() const noexcept { return m_dash; }
    [[nodiscard]] float                     getDashPhase() const noexcept { return m_dashPhase; }

    /// True when the line is dashed (a dash array is set).
    [[nodiscard]] bool isDashed() const noexcept { return !m_dash.empty(); }

    /// Equal widths, caps, joins, miter limits, dash arrays and phases (compared as floats).
    [[nodiscard]] bool operator==(const PrintStroke&) const = default;

private:
    float              m_width{1.0F};
    Cap                m_cap{Cap::SQUARE};
    Join               m_join{Join::MITER};
    float              m_miterLimit{kDefaultMiterLimit};
    std::vector<float> m_dash;
    float              m_dashPhase{0.0F};
};

}  // namespace QtRocket
