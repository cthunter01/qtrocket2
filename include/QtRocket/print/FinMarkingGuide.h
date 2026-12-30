#pragma once

#include <span>
#include <string>
#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Rocket;

/// The fin marking guide (OpenRocket's Swing gui/print/FinMarkingGuide, a JPanel): a paper strip
/// per body tube that carries fins, as long as the tube's circumference, to wrap around the tube
/// and mark where each fin, tube fin, launch lug and rail button goes. Two strips 3 inches wide
/// (216 points) stand side by side in a row, 18 points apart and from the edges; each has four
/// alignment ticks and a "Front" tab below its fore end. On a strip, a double arrow across it at
/// each fin (and lug and button) with the component's name above it at a third of the width; the
/// strip starts in the middle of the largest angular gap between them, so that no line falls on
/// the seam. A canted fin's arrow follows its cant, with a dashed line at its aft end, a dashed
/// line at its fore end (when the strip is wider than the root chord), a cross at its centre (when
/// the middle of the root chord is on the strip), and its name turned by the cant.
///
/// The guide is drawn at the page's top left corner (Java prints it at (0, 0) on a page of its
/// own, or rasterises it there and tiles it): paintComponent() gives its drawing calls in page
/// points, the white panel background (JPanel's paintComponent()) first. Every coordinate is
/// Java's: ints and int casts as Java computes them (MathUtil::javaIntCast(),
/// MathUtil::javaRound(), Java's wrapping int arithmetic), the outlines and tabs as Path2D.Float,
/// the arrow heads as java.awt.Polygons (the even-odd rule) turned by the graphics' transform
/// about their tips. "Front" is a TEXT item right-aligned 3 points left of the arrow's start with
/// its baseline half a line below 3 points above the arrow (Java places it by the font's metrics:
/// the GUI measures it). Java's invisible extras are kept: the white background, and the tab
/// drawn a second time over the first when a strip carries more than one component.
///
/// The guide is made from the rocket's values at construction (a snapshot: names, ids, radii,
/// angles) and keeps no pointer into the rocket. OpenRocket bugs 192, 193 and 209 are fixed
/// (below); a guide that differs from OpenRocket's only by bugs 192 and 193 draws the same calls
/// at other places.
///
/// OpenRocket bug 192: Java's init() puts each fin set, tube fin set, launch lug and rail button
/// on the LAST body tube met before it in the rocket's pre-order (FinMarkingGuide.java:116-154),
/// so the fins after a pod set or a booster stage inside a tube land on the pod's or booster's
/// tube ("Parallel booster staging": one guide, the booster tube's, with the sustainer's fins and
/// rail button; "Pods--airframes and winglets": the vertical stabilizer on "Pod body", the ventral
/// fins on "(phantom body)"). Here each goes on its nearest ancestor body tube, and on none when it
/// has none (fins on a nose cone or a transition; Java dropped those only before the first body
/// tube). The guides follow their tubes' pre-order; for a rocket without tubes inside tubes that is
/// Java's order of first appearance.
///
/// OpenRocket bug 193: Java starts the next row below the row's SECOND guide (y += its
/// circumference + 18, FinMarkingGuide.java:474-479), so a taller first guide is overlapped by the
/// next row, and every row overlaps the "Front" tabs above it, which hang 20 points below their
/// guides; its size (init(), :137-156) counts each row as (int) its largest circumference + 18,
/// without the paper thickness, the ceiling and the tab, and counts tubes whose guide is not
/// drawn, so the drawing runs past the size (a guide printed on one page loses its tab off the
/// page). Here a row is as tall as its tallest guide with its tab, the next row starts 18 points
/// below that, and the height is the bottom of the last row plus 18 (0 without a drawn guide), as
/// the width holds the margins on both sides; the rows are summed without Java's int wrap, and a
/// height past Integer.MAX_VALUE (a guide of a tube about 120 km in radius) stays the largest int.
/// Tiled across pages, the guide gets none for a last row of tiles that would start below its last
/// tab (TemplatePrintPlan): Java's raster ends with the drawing.
///
/// OpenRocket bug 209: Java draws a canted fin's cross half the root chord right of the strip's
/// left edge (which the fin's aft end is flush with), however long the chord
/// (FinMarkingGuide.java:376-388), though it draws the fore end's line only when the strip is wider
/// than the chord (:367-371). The middle of a root chord longer than about 432 points (152 mm)
/// lies ahead of the strip: its cross lands on empty paper or past the page ("Simulation
/// extensions", "Simulation scripting": x 951 to 957 of a guide 486 wide), or, from the first
/// strip of a row, on the strip beside it, where it marks a fin's centre that is not there. Here
/// the cross is drawn only when its centre is on the strip (left of its right edge), as Java leaves
/// out the fore end's line; it is not moved to the edge, which would mark another point as the
/// centre. The arrow and the aft end's line still place and turn the fin.
class FinMarkingGuide
{
public:
    /// MARGIN, (int) INCHES.toPoints(0.25f): around and between the guides.
    static constexpr int kMargin = 18;
    /// DEFAULT_GUIDE_WIDTH, in inches.
    static constexpr double kDefaultGuideWidth = 3.0;
    /// A guide's width, (int) INCHES.toPoints(DEFAULT_GUIDE_WIDTH).
    static constexpr int kGuideWidth = 216;
    /// ARROW_SIZE: the arrow heads' length (and twice their half width).
    static constexpr int kArrowSize = 10;
    /// The height of the "Front" tab below a guide (drawFrontIndication()'s tabHeight).
    static constexpr int kTabHeight = 20;
    /// What createImage() adds to the width and the height: Java tiles a guide too large for a
    /// page from a raster of (getWidth() + 25) x (getHeight() + 25).
    static constexpr int kImageMargin = 25;
    /// The colour of the "Front" tab, of a canted fin's fore-end line and of its cross.
    static constexpr Color kTabColor{220, 220, 220};
    /// The colour of a canted fin's aft-end line.
    static constexpr Color kAftLineColor{200, 200, 200};

    /// What a mark on a guide is for.
    enum class MarkKind
    {
        FIN_SET,
        TUBE_FIN_SET,
        LAUNCH_LUG,
        RAIL_BUTTON,
    };

    /// A component a guide marks, with the values the guide draws it from.
    struct Mark
    {
        MarkKind    kind{MarkKind::FIN_SET};
        Uuid        componentId;
        std::string name;
        /// The fins of a FIN_SET or TUBE_FIN_SET (getFinCount()); 1 for a lug or a button.
        int finCount{1};
        /// In radians: a fin set's or tube fin set's getBaseRotation(), a lug's or rail button's
        /// getAngleOffset().
        double angle{0.0};
        /// A FIN_SET's getCantAngle() in radians (0 for the others).
        double cantAngle{0.0};
        /// A FIN_SET's getLength(), its root chord, in metres (0 for the others).
        double length{0.0};
    };

    /// A body tube with the components it carries (an entry of Java's markingGuideItems) and,
    /// when it carries fins, where its guide is drawn.
    struct Guide
    {
        Uuid        tubeId;
        std::string tubeName;
        /// The tube's getOuterRadius(), in metres.
        double outerRadius{0.0};
        /// The fin sets, tube fin sets, launch lugs and rail buttons whose nearest ancestor body
        /// tube this is, in the rocket's pre-order.
        std::vector<Mark> marks;
        /// Whether a fin set or tube fin set is among the marks (hasFins()): only then is the
        /// guide drawn, and only then are the fields below set (else 0).
        bool drawn{false};
        /// METERS.toPoints((outerRadius + PAPER_THICKNESS_IN_METERS) * 2 pi): the circumference
        /// of the tube wrapped in paper, in points.
        double circumference{0.0};
        /// The guide's length down the page: (int) Math.ceil(circumference).
        int length{0};
        /// The guide's top left corner.
        int x{0};
        int y{0};
        /// findRadialOrigin(marks): the angle at the guide's top edge, in radians.
        double radialOrigin{0.0};
    };

    /// The guide of @p rocket's body tubes (Java's constructor and init()).
    explicit FinMarkingGuide(const Rocket& rocket);

    /// The width, 486 points: two guides and three margins.
    [[nodiscard]] int getWidth() const noexcept { return m_width; }
    /// The height: the bottom of the last row and a margin, or 0 when no guide is drawn
    /// (OpenRocket bug 193).
    [[nodiscard]] int getHeight() const noexcept { return m_height; }
    /// createImage()'s width and height, getWidth() + 25 and getHeight() + 25 (at most the
    /// largest int): the raster Java tiles across pages when the guide does not fit one
    /// (FinMarkingGuideStrategy).
    [[nodiscard]] int getImageWidth() const noexcept;
    [[nodiscard]] int getImageHeight() const noexcept;

    /// Every body tube that carries a fin set, tube fin set, launch lug or rail button, in the
    /// rocket's pre-order; those without fins are not drawn.
    [[nodiscard]] const std::vector<Guide>& getGuides() const noexcept { return m_guides; }

    /// paintComponent(Graphics): the white background over the size, then each drawn guide (its
    /// outline, ticks and "Front" tab, its marks in order, and the tab again when it has more
    /// than one mark), in page points with the guide's top left corner at the page's.
    [[nodiscard]] std::vector<PrintItem> paintComponent() const;

    /// JComponent.print(Graphics): nothing when the height (or width) is not positive, as
    /// JComponent.paint() returns at once, else paintComponent().
    [[nodiscard]] std::vector<PrintItem> print() const;

    /// PAPER_THICKNESS_IN_METERS, MILLIMETERS.toMeters(0.1): what the wrapped paper adds to the
    /// tube's radius.
    [[nodiscard]] static double paperThickness() noexcept;

    /// findRadialOrigin(): the angle in [0, 2 pi] in the middle of the largest gap between the
    /// angles of @p marks (each fin of a fin set or tube fin set, each lug and button, brought
    /// into [0, 2 pi] and sorted as Java's Doubles), the gap across 2 pi first and a later gap
    /// only when strictly larger; with a single angle, the opposite one. A BugError for no marks
    /// (Java: an ArrayIndexOutOfBoundsException; the guide never asks).
    [[nodiscard]] static double findRadialOrigin(std::span<const Mark> marks);

private:
    std::vector<Guide> m_guides;
    int                m_width{(kGuideWidth * 2) + (3 * kMargin)};
    int                m_height{0};
};

}  // namespace QtRocket
