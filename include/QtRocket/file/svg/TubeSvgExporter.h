#pragma once

#include <limits>

#include "QtRocket/util/BoundingBox.h"

namespace QtRocket
{

class Coaxial;
class SvgBuilder;
class SvgExportOptions;

/// Draws a tube for the SVG parts export (OpenRocket's core file/svg/export/TubeSvgExporter): its
/// side view and, to its right, its back view. The SVG parts export (SvgRocketPartsExporter)
/// draws body tubes, launch lugs, tube fin sets and every ring component (inner tubes, tube
/// couplers, engine blocks, centering rings and bulkheads) here.
///
/// The side view is a rectangle (five points, the first repeated) from the origin to origin +
/// length in x and outer radius above and below the origin in y. The back view is centred
/// 0.01 m to the right of the side view and one outer radius further: a circle of the outer radius
/// and, unless the tube is filled, a circle of the inner radius when that is above 0 (a body tube,
/// the only SymmetricComponent here, is filled when SymmetricComponent::isFilled() says so; any
/// other tube when its inner radius is 0 within 1e-9, MathUtil::equals). With the options'
/// crosshair on, a crosshair in the crosshair colour (and the stroke width) marks the back view's
/// centre: each arm half the crosshair size long, at most 0.9 times the outer radius, and then
/// between 0.5 mm and 50 mm (Java's Math.min and Math.max). Every outline has no fill, the
/// options' stroke colour and width; the rectangle has square line caps.
///
/// The bounds (calculateBounds()) are x 0 to length + 0.01 + 2 * outer radius and y -outer radius
/// to outer radius: the side and the back view side by side.
///
/// Differences from Java, none of which changes a drawn value: the class is a C++ class of static
/// functions (Java's private constructor is deleted); Java's null checks of its arguments
/// (Objects.requireNonNull) have no counterpart, as they are references; Bounds' include() is
/// public (Java's is package-private, which C++ has not).
class TubeSvgExporter
{
public:
    TubeSvgExporter() = delete;

    /// The extent of a tube's two views, in m (Java: TubeSvgExporter.Bounds). A new Bounds is
    /// empty: its minimum is the largest double and its maximum the most negative one, and
    /// include() compares as Java's ifs do (a NaN widens nothing).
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

    private:
        double m_minX{std::numeric_limits<double>::max()};
        double m_minY{std::numeric_limits<double>::max()};
        double m_maxX{-std::numeric_limits<double>::max()};
        double m_maxY{-std::numeric_limits<double>::max()};
    };

    /// The space between the side and the back view, in m (Java: PROFILE_SPACING).
    static constexpr double kProfileSpacing = 0.01;
    /// The shortest arm of the crosshair, in m (Java: MIN_CROSSHAIR_HALF_LENGTH, 0.5 mm).
    static constexpr double kMinCrosshairHalfLength = 0.0005;
    /// The longest arm of the crosshair, in m (Java: MAX_CROSSHAIR_HALF_LENGTH, 50 mm).
    static constexpr double kMaxCrosshairHalfLength = 0.05;

    /// The bounds of @p component's two views for a tube of @p length (see the class comment).
    [[nodiscard]] static Bounds calculateBounds(const Coaxial& component, double length);

    /// Adds @p component's side view at (@p originX, @p originY), its left edge and its axis, and
    /// its back view to @p builder for a tube of @p length (see the class comment); all in m.
    static void drawTubeProfile(const Coaxial& component, double length, SvgBuilder& builder,
                                double originX, double originY, const SvgExportOptions& options);
};

}  // namespace QtRocket
