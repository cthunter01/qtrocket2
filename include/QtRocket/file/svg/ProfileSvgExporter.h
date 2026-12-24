#pragma once

#include <limits>

#include "QtRocket/util/BoundingBox.h"

namespace QtRocket
{

class SvgBuilder;
class SvgExportOptions;
class SymmetricComponent;

/// Draws the side profile of a nose cone or a transition for the SVG parts export (OpenRocket's
/// core file/svg/export/ProfileSvgExporter). The SVG parts export (SvgRocketPartsExporter) sends
/// nose cones and transitions here, body tubes to TubeSvgExporter.
///
/// The profile is one closed path: a rectangle (five points, the first repeated) when the fore
/// and the aft radius agree within 1e-9 (MathUtil::equals), its radius getRadius(0); otherwise
/// the radius sampled at segments + 1 positions, length * i / segments for i = 0 to segments, with
/// segments = ceil(length in mm / 0.5) (Java's (int) cast) between 100 and 500: the top edge from
/// the front to the back (y = origin + radius), the bottom edge back to the front (y = origin -
/// radius) and the first point again, 2 * segments + 3 points. A transition's shoulders (a nose
/// cone's too, it is a Transition) follow as rectangles of the shoulder's radius: the fore
/// shoulder from origin - its length to the origin, to the left of the profile, the aft shoulder
/// from origin + length to origin + length + its length, each only when its length is above 0.
/// Every outline has no fill, the options' stroke colour and width and square line caps.
///
/// The bounds (calculateBounds()) are the component's instance bounding box (x 0 to the length, y
/// -r to r with r the larger of the fore and the aft radius) and the shoulders' far corners; the
/// parts export sizes a profile's tile with getWidth() and getMaxAbsY().
///
/// Differences from Java, none of which changes a drawn value: the class is a C++ class of static
/// functions (Java's private constructor is deleted); Bounds' include() is public (Java's is
/// package-private, which C++ has not), and Bounds has getMinX(), which Java's has not (QtRocket's:
/// the left edge of a fore shoulder, which the parts export needs to keep the shoulder inside the
/// part's tile, its fix of OpenRocket bug 188).
class ProfileSvgExporter
{
public:
    ProfileSvgExporter() = delete;

    /// The extent of a profile, in m (Java: ProfileSvgExporter.Bounds). A new Bounds is empty:
    /// its minimum is the largest double and its maximum the most negative one, and include()
    /// compares as Java's ifs do (a NaN widens nothing).
    class Bounds
    {
    public:
        /// Empty bounds.
        Bounds() = default;

        /// The x and y of @p box's corners (Java: Bounds(BoundingBox)).
        explicit Bounds(const BoundingBox& box) noexcept;

        /// Widens the bounds to (@p x, @p y).
        void include(double x, double y) noexcept;

        /// The width, 0 when nothing widened the bounds in x.
        [[nodiscard]] double getWidth() const noexcept;

        /// The height, 0 when nothing widened the bounds in y.
        [[nodiscard]] double getHeight() const noexcept;

        /// The larger of |maxY| and |minY| (Java's Math.max), 0 when nothing widened the bounds in
        /// y.
        [[nodiscard]] double getMaxAbsY() const noexcept;

        /// The smallest x, 0 when nothing widened the bounds in x (as FinSvgExporter::Bounds::
        /// getMinX()). QtRocket's: Java's ProfileSvgExporter.Bounds has no such getter.
        [[nodiscard]] double getMinX() const noexcept;

    private:
        double m_minX{std::numeric_limits<double>::max()};
        double m_minY{std::numeric_limits<double>::max()};
        double m_maxX{-std::numeric_limits<double>::max()};
        double m_maxY{-std::numeric_limits<double>::max()};
    };

    /// The fewest segments of a sampled profile (Java: computeSegments()'s min).
    static constexpr int kMinSegments = 100;
    /// The most segments of a sampled profile (Java: computeSegments()'s max).
    static constexpr int kMaxSegments = 500;
    /// The length of a segment the sampling aims at, in mm.
    static constexpr double kTargetSegmentLengthMm = 0.5;

    /// The bounds of @p component's profile with its shoulders (see the class comment).
    [[nodiscard]] static Bounds calculateBounds(const SymmetricComponent& component);

    /// Adds @p component's closed profile at (@p originX, @p originY) to @p builder, and for a
    /// transition its shoulders (see the class comment); all in m.
    static void drawClosedProfile(const SymmetricComponent& component, SvgBuilder& builder,
                                  double originX, double originY, const SvgExportOptions& options);
};

}  // namespace QtRocket
