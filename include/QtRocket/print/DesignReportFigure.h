#pragma once

#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

// The comment is formatted by hand: the markers of the OpenRocket bugs stay on one line each,
// unbroken, so that they are found when the bugs get their numbers.
// clang-format off
/// Where the design report has its figure, the design's side view, and where the text below it
/// starts: the numbers of OpenRocket's DesignReport.writeToDocument() and paintRocketDiagram()
/// (DesignReport.java:225-251 and :335-369) with PrintFigure and RocketFigure.updateCanvasOrigin()
/// (RocketFigure.java:658-672), as a value. The GUI paints the figure with it; nothing here draws.
///
/// For a page W by H points (floats, an iText Rectangle) and a subject, the side view's extent in
/// metres (RocketFigureGeometry::subjectBounds(): x from the nose tip, y up, width by height):
/// - PW = (int) W + 2 and PH = (int) H / 2 + 1 (Java's pageImageableWidth and
///   pageImageableHeight: an iText Rectangle's border widths are -1 while none is set; the
///   division is the ints'): 614 and 397 on Letter;
/// - the scale, in pixels per metre: PW x 2.2 / width, or PH / (0.4 x height) when that is
///   smaller (heightLimited(); the first alone for a height of 0);
/// - figureHeightPoints = (int) (toPoints(METERS, height) x 0.4 x (scale / toPoints(METERS, 1))),
///   in Java's order, or PH when the height limits the scale;
/// - the figure is painted by a Graphics2D PW by 2 PH whose origin is the page's point
///   (0, H - 2 PH), under a translation by (20, 72), by (int) (0.4 x height / 2) more in y when
///   the subject's y is negative (a height in metres: 0 for any rocket there is; kept), a scale
///   of 0.4 (kFudgeFactor) and then the figure's own projection, which puts the metres' origin at
///   the pixel updateCanvasOrigin() computes for a figure PW by PH pixels and turns y up:
///   transform() is all of it, from the figure's metres to the page's points (PrintItem's frame);
/// - diagramHeight = 2 PH - 70 - figureHeightPoints, where the first data line stands 16 below:
///   its baseline is H - (diagramHeight - 16) from the page's top. With B, the figure's bottom
///   below the Graphics2D's origin (the translation's y + 0.4 x (the origin's y + scale x height
///   / 2)), and L0 = 70 + figureHeightPoints + 16, that line: when L0 < B, the line on the
///   figure, diagramHeight is 2 PH - (int) ceil(B) - 9 + 16 instead, the line 9 points and its
///   leading below the figure's bottom (the simple model rocket on A4: L0 224, B 225.4).
///
/// The two rules that are not OpenRocket's (the scale's second term and diagramHeight's second
/// form):
///
/// OpenRocket bug (to be numbered): A slim rocket's data lines are printed over the figure; a wide rocket pushes the text off the page
///
/// OpenRocket's scale is PW x 2.2 / width whatever the height, and its lines start 70 +
/// figureHeightPoints + 16 below the Graphics2D's origin, while the figure is centred in a band
/// half a page high: a slim rocket's lines run across its figure, and a rocket with a wide fin
/// span gets a figure higher than the page, which pushes the lines and the tables off it.
///
/// A subject without a width (0, negative or not finite; no design gives one: a design without
/// components has the subject (0, -0, 1, 0)) has no scale:
///
/// OpenRocket bug (to be numbered): An empty design prints 'Stability: 0 cal / NaN %' and divides by a zero figure width
///
/// OpenRocket would divide by it. Here the scale is then 0, and everything else follows from it
/// as above: figureHeightPoints 0, the text where the empty design has it. (The stability text
/// is kept as OpenRocket prints it: DesignReportPhysics.) drawn() is false for it, and for any
/// subject whose box on the page lacks a width or a height (the empty design: its height is 0):
/// the report then has no FIGURE item.
// clang-format on
class DesignReportFigure
{
public:
    /// DesignReport.SCALE_FUDGE_FACTOR: the Graphics2D's scale, so 0.4 points per pixel of the
    /// figure. The carets, which a figure draws at a constant size in pixels, are 0.4 times as
    /// large as in the design view at 100 % (kCaretScale).
    static constexpr double kFudgeFactor = 0.4;
    static constexpr double kCaretScale  = kFudgeFactor;

    /// The translation's x and, before what a subject below the axis adds, its y
    /// (PrintUnit.POINTS_PER_INCH).
    static constexpr int kTranslationX = 20;
    static constexpr int kTranslationY = 72;

    /// How far the first data line's baseline is below diagramHeight, and each further line
    /// below the one before it (canvas.moveTextWithLeading(0, -16)).
    static constexpr float kLineLeading = 16.0F;

    /// From the figure's metres (x along the rocket, y up) to the page's points (y down from the
    /// page's top): x' = scaleX x + translateX, y' = scaleY y + translateY, with scaleY =
    /// -scaleX (java.awt.geom.AffineTransform's m00, m11, m02 and m12; no shear).
    struct Transform
    {
        double scaleX{0.0};
        double scaleY{0.0};
        double translateX{0.0};
        double translateY{0.0};

        /// The page's point of @p metres.
        [[nodiscard]] constexpr Point2D map(Point2D metres) const noexcept
        {
            return {(scaleX * metres.x) + translateX, (scaleY * metres.y) + translateY};
        }
    };

    /// A figure that is not drawn, on no page.
    DesignReportFigure() = default;

    /// The figure of the subject @p subjectBounds (metres) turned by @p rotation radians about
    /// the rocket's axis, on a page of @p pageSize, with the carets at @p cgCaret and @p cpCaret
    /// (the figure's metres; NaN for a caret that is not shown).
    [[nodiscard]] static DesignReportFigure create(const PageSize& pageSize, double rotation,
                                                   const Rectangle2D& subjectBounds,
                                                   Point2D cgCaret, Point2D cpCaret);

    /// create() for the side view of @p configuration (the subject bounds of its
    /// RocketFigureGeometry at @p rotation) with the carets of @p physics.
    [[nodiscard]] static DesignReportFigure create(const PageSize&            pageSize,
                                                   const FlightConfiguration& configuration,
                                                   double                     rotation,
                                                   const DesignReportPhysics& physics);

    /// True when the report has the figure: its box, bounds(), has a width and a height.
    [[nodiscard]] bool drawn() const noexcept { return m_drawn; }

    /// From the figure's metres to the page.
    [[nodiscard]] const Transform& transform() const noexcept { return m_transform; }

    /// The figure's scale in pixels per metre (a pixel is kFudgeFactor points); 0 for a subject
    /// without a width.
    [[nodiscard]] double scale() const noexcept { return m_scale; }
    /// True when the subject's height gave the scale.
    [[nodiscard]] bool heightLimited() const noexcept { return m_heightLimited; }

    /// PW and PH.
    [[nodiscard]] int pageImageableWidth() const noexcept { return m_pageImageableWidth; }
    [[nodiscard]] int pageImageableHeight() const noexcept { return m_pageImageableHeight; }

    [[nodiscard]] int figureHeightPoints() const noexcept { return m_figureHeightPoints; }
    [[nodiscard]] int diagramHeight() const noexcept { return m_diagramHeight; }

    /// The translation the figure is painted under, before its scale of kFudgeFactor.
    [[nodiscard]] int translationX() const noexcept { return m_translationX; }
    [[nodiscard]] int translationY() const noexcept { return m_translationY; }
    /// The pixel of the figure's metres' origin (AbstractScaleFigure's originLocation_px).
    [[nodiscard]] int originX() const noexcept { return m_originX; }
    [[nodiscard]] int originY() const noexcept { return m_originY; }

    /// B and L0: the figure's bottom and the first data line as OpenRocket would place it, both
    /// below the Graphics2D's origin.
    [[nodiscard]] double figureBottom() const noexcept { return m_figureBottom; }
    [[nodiscard]] int    firstLine() const noexcept { return m_firstLine; }

    /// The baseline of the data line @p index (0 for the first, the design's name) from the
    /// page's top: H - (diagramHeight - 16) + 16 @p index, in float as iText computes it.
    [[nodiscard]] float lineBaseline(int index) const noexcept;

    /// The figure's rotation about the rocket's axis, in radians.
    [[nodiscard]] double rotation() const noexcept { return m_rotation; }

    /// The subject's extent in the figure's metres.
    [[nodiscard]] const Rectangle2D& subjectBounds() const noexcept { return m_subjectBounds; }

    /// The subject's box on the page: subjectBounds() under transform(). The report's FIGURE
    /// item has these bounds when the figure is drawn().
    [[nodiscard]] const Rectangle2D& bounds() const noexcept { return m_bounds; }

    /// The carets' points on the page (NaN for one that is not shown), and in the figure's
    /// metres.
    [[nodiscard]] Point2D cgCaret() const noexcept { return m_transform.map(m_cgCaretMetres); }
    [[nodiscard]] Point2D cpCaret() const noexcept { return m_transform.map(m_cpCaretMetres); }
    [[nodiscard]] Point2D cgCaretMetres() const noexcept { return m_cgCaretMetres; }
    [[nodiscard]] Point2D cpCaretMetres() const noexcept { return m_cpCaretMetres; }

    /// The page the figure is on.
    [[nodiscard]] const PageSize& pageSize() const noexcept { return m_pageSize; }

private:
    PageSize    m_pageSize;
    double      m_rotation{0.0};
    Rectangle2D m_subjectBounds;
    Point2D     m_cgCaretMetres;
    Point2D     m_cpCaretMetres;
    bool        m_drawn{false};
    bool        m_heightLimited{false};
    double      m_scale{0.0};
    int         m_pageImageableWidth{0};
    int         m_pageImageableHeight{0};
    int         m_figureHeightPoints{0};
    int         m_diagramHeight{0};
    int         m_translationX{kTranslationX};
    int         m_translationY{kTranslationY};
    int         m_originX{0};
    int         m_originY{0};
    double      m_figureBottom{0.0};
    int         m_firstLine{0};
    Transform   m_transform;
    Rectangle2D m_bounds;
};

}  // namespace QtRocket
