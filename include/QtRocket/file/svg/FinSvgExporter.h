#pragma once

#include <limits>
#include <span>

#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

class FinSet;
class SvgBuilder;
class SvgExportOptions;

/// Draws one fin of a fin set for the SVG parts export (OpenRocket's core
/// file/svg/export/FinSvgExporter): FinSet::generateContinuousFinAndTabShape(), the fin with its
/// root and a tab let into the root, in the fin frame (x aft from the leading edge of the root, y
/// outwards from the parent's surface), moved by the offset; and a tab that lies entirely ahead of
/// or behind the fin (FinSet::isTabBeyondFin()), which that outline leaves out, as a second path:
/// FinSet::getTabPointsWithRoot(), also in the fin frame, moved by the same offset. Both have no
/// fill, the options' stroke colour and width and square line caps. The bounds
/// (calculateBounds()) are those of the points drawn at the offset 0.
///
/// OpenRocket bug 187 (fixed): Java moves the tab that lies beyond the fin by the offset plus
/// FinSet.getFinFront(), the front of the root in the parent's frame (FinSvgExporter.java:17-21 in
/// the bounds, :31-36 in the drawing), although the tab's points are in the fin frame like the
/// fin's: the tab is drawn shifted right by the fin's axial position and down by the parent's
/// radius (a fin 0.25 m down a tube of 25 mm radius has its tab 250 mm too far right and 25 mm too
/// low), and the part's tile grows to reach it. QtRocket moves the tab by the offset alone, so that
/// it sits in line with the fin's root, ahead of the fin or behind it, where the fin set has it.
///
/// Differences from Java but the fix, none of which changes a drawn value: the class is a C++
/// class of static functions (Java's private constructor is deleted); Bounds' include() is private,
/// as Java's, and reached by FinSvgExporter as a friend (Java's nested class shares its outer
/// class's access).
class FinSvgExporter
{
public:
    FinSvgExporter() = delete;

    /// The extent of a fin's outline and tab, in m (Java: FinSvgExporter.Bounds). A new Bounds is
    /// empty: its minimum is the largest double and its maximum the most negative one, and
    /// include() compares as Java's ifs do (a NaN widens nothing).
    class Bounds
    {
    public:
        /// The width, 0 when nothing widened the bounds in x.
        [[nodiscard]] double getWidth() const noexcept;

        /// The height, 0 when nothing widened the bounds in y.
        [[nodiscard]] double getHeight() const noexcept;

        /// The smallest x, 0 when nothing widened the bounds in x.
        [[nodiscard]] double getMinX() const noexcept;

        /// The smallest y, 0 when nothing widened the bounds in y.
        [[nodiscard]] double getMinY() const noexcept;

    private:
        friend class FinSvgExporter;

        /// Widens the bounds to (@p x, @p y) (private, as Java's).
        void include(double x, double y) noexcept;

        double m_minX{std::numeric_limits<double>::max()};
        double m_minY{std::numeric_limits<double>::max()};
        double m_maxX{-std::numeric_limits<double>::max()};
        double m_maxY{-std::numeric_limits<double>::max()};
    };

    /// The bounds of @p finSet's outline and of a tab that lies beyond the fin, unmoved (see the
    /// class comment).
    [[nodiscard]] static Bounds calculateBounds(const FinSet& finSet);

    /// Adds @p finSet's outline and a tab that lies beyond the fin to @p builder, moved by
    /// (@p offsetX, @p offsetY), in m (see the class comment).
    static void drawFinSet(const FinSet& finSet, SvgBuilder& builder, double offsetX,
                           double offsetY, const SvgExportOptions& options);

private:
    /// Java's addPoints(): widens @p bounds to each of @p points moved by the offset.
    static void addPoints(Bounds& bounds, std::span<const Coordinate> points, double offsetX,
                          double offsetY) noexcept;
};

}  // namespace QtRocket
