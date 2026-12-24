#pragma once

#include <vector>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

class AffineTransform2D;
class Transition;

/// The transition template (OpenRocket's Swing gui/print/PrintableTransition): the development
/// of the transition's frustum, the flat annular sector a strip of paper is cut to and rolled
/// into the transition, with a dashed glue tab along one edge and alignment ticks. It is the
/// development of a cone for every shape type, as in OpenRocket (adapted from J.R. Brohm's "The
/// Properties of Model Rocket Body Tube Transitions"); the shoulders are not drawn.
///
/// With r1 <= r2 the smaller and the larger radius and L the length, v = r2 - r1, the slant
/// factor is sqrt(v^2 + L^2) / v and the sector's angle theta = (float) (360 v / sqrt(v^2 + L^2))
/// degrees; its radii are r1In = (int) toPoints(r1 * factor) and r2In = (int) toPoints(r2 * factor)
/// and its centre is (r2In, y), y = 35, plus r2In for an angle of at least 270 degrees, plus
/// (int) (cos t * r2In * tan t), t = theta - 180 in radians, for one of at least 180 degrees. The
/// outline is the straight edge from (0, y) to (r2In - r1In, y), the outer arc (Arc2D by centre,
/// from 180 degrees through theta, so down and round), the straight edge between the arcs' end
/// points and the inner arc, each appended without connecting to a float path of the even-odd
/// rule; the size is the int bounds of that path (JDK 17's, control points included), 35 points
/// taller for the glue tab.
///
/// Equal radii give an infinite factor: the int casts give Integer.MAX_VALUE (MathUtil::
/// javaIntCast), the angle is 0 and the size 0 x 35, and the part draws nothing when printed
/// (PrintableComponent::print()) but keeps its place, as in OpenRocket. A steep transition's
/// sector, of an angle near 360 degrees, comes round over its own glue tab, as in OpenRocket too.
/// The part is made from the transition's values at construction and keeps no pointer to it.
class PrintableTransition : public AbstractPrintable
{
public:
    /// The template of @p transition (Java's constructor and init()).
    explicit PrintableTransition(const Transition& transition);

    /// paintComponent(Graphics): the drawing with the graphics translated by the translation,
    /// each call through the transform Java's Graphics2D has at that moment (AffineTransform2D's
    /// translate() and rotate()): the alignment marks turn it about the circle's centre and
    /// back, which leaves the calls after them a transform that can differ from the translation
    /// in the last bits, as in Java (moving draw()'s items afterwards would round otherwise).
    [[nodiscard]] std::vector<PrintItem> paintComponent() const override;

    /// The sector's angle in degrees (Java's float field theta).
    [[nodiscard]] float getTheta() const noexcept { return m_theta; }
    /// The circle's centre (circleCenterX, circleCenterY).
    [[nodiscard]] int getCircleCenterX() const noexcept { return m_circleCenterX; }
    [[nodiscard]] int getCircleCenterY() const noexcept { return m_circleCenterY; }
    /// The distances from the centre of the alignment marks on the sector's far edge: r2In and
    /// r1In moved in by a quarter of the edge (tick3X, tick4X).
    [[nodiscard]] int getTick3X() const noexcept { return m_tick3X; }
    [[nodiscard]] int getTick4X() const noexcept { return m_tick4X; }

    /// The glue tab's stroke: new BasicStroke(1.0f, CAP_BUTT, JOIN_MITER, 10.0f, {4.0f}, 0.0f).
    [[nodiscard]] static PrintStroke dashedStroke();

protected:
    /// draw(Graphics2D) on an untranslated graphics: the outline, the two ticks on the straight
    /// edge, the two alignment marks on the far edge (lines 8 long turned by -theta about the
    /// centre), thin and black, then the glue tab dashed.
    [[nodiscard]] std::vector<PrintItem> draw() const override;

private:
    /// The drawing at @p translation (the graphics translated by it).
    [[nodiscard]] std::vector<PrintItem> drawAt(Point2D translation) const;

    /// drawAlignmentMarks(): the line from (-tickX, 0) to (-tickX, -8) drawn into @p items with
    /// @p g2, the graphics' transform, translated to the centre and turned by -theta, which then
    /// turns and translates @p g2 back.
    void drawAlignmentMarks(AffineTransform2D& g2, int tickX, std::vector<PrintItem>& items) const;

    FigurePath m_gp;
    FigurePath m_glueTab1;
    FigurePath m_tick1;
    FigurePath m_tick2;
    int        m_tick3X{0};
    int        m_tick4X{0};
    float      m_theta{0.0F};
    int        m_circleCenterX{0};
    int        m_circleCenterY{0};
};

}  // namespace QtRocket
