#pragma once

#include <limits>

namespace QtRocket
{

class RailButton;
class SvgBuilder;
class SvgExportOptions;

/// Draws the side profile of a rail button for the SVG parts export (OpenRocket's core
/// file/svg/export/RailButtonSvgExporter): three stacked rectangles, each centred on the origin's
/// x and each left out when its height is not above 0: the base from the origin's y up by the
/// base height, the outer diameter wide; the inner part above it, the inner height high and the
/// inner diameter wide; the flange above that, the flange height high and the outer diameter wide.
/// Each rectangle is five points (the first repeated), with no fill, the options' stroke colour and
/// width and square line caps. The screw is not drawn. ("Up" is +y: the SVG shows it downwards.)
///
/// The bounds (calculateBounds()) are x -outer radius to outer radius and y 0 to the total height.
///
/// Differences from Java, none of which changes a drawn value: the class is a C++ class of static
/// functions (Java's private constructor is deleted); Bounds' include() is public (Java's is
/// package-private, which C++ has not).
class RailButtonSvgExporter
{
public:
    RailButtonSvgExporter() = delete;

    /// The extent of a rail button's profile, in m (Java: RailButtonSvgExporter.Bounds). A new
    /// Bounds is empty: its minimum is the largest double and its maximum the most negative one,
    /// and include() compares as Java's ifs do (a NaN widens nothing).
    class Bounds
    {
    public:
        /// Widens the bounds to (@p x, @p y).
        void include(double x, double y) noexcept;

        /// The width, 0 when nothing widened the bounds in x.
        [[nodiscard]] double getWidth() const noexcept;

        /// The height, 0 when nothing widened the bounds in y.
        [[nodiscard]] double getHeight() const noexcept;

        /// The smallest x, the largest double when nothing widened the bounds in x (as Java's).
        [[nodiscard]] double getMinX() const noexcept { return m_minX; }

        /// The smallest y, the largest double when nothing widened the bounds in y (as Java's).
        [[nodiscard]] double getMinY() const noexcept { return m_minY; }

    private:
        double m_minX{std::numeric_limits<double>::max()};
        double m_minY{std::numeric_limits<double>::max()};
        double m_maxX{-std::numeric_limits<double>::max()};
        double m_maxY{-std::numeric_limits<double>::max()};
    };

    /// The bounds of @p railButton's profile (see the class comment).
    [[nodiscard]] static Bounds calculateBounds(const RailButton& railButton);

    /// Adds @p railButton's three rectangles to @p builder, (@p originX, @p originY) the centre of
    /// the button's bottom, in m (see the class comment).
    static void drawRailButtonProfile(const RailButton& railButton, SvgBuilder& builder,
                                      double originX, double originY,
                                      const SvgExportOptions& options);
};

}  // namespace QtRocket
