#pragma once

#include <memory>
#include <span>
#include <vector>

#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

class CenteringRing;
class InnerTube;

/// The centering ring template (OpenRocket's Swing gui/print/PrintableCenteringRing): the ring's
/// disc, filled light grey (192, 192, 192) and outlined in black, with a white hole outlined in
/// black for each motor mount tube that passes through it, and a cross of 10 points at each
/// hole's centre. Its colours are fixed, as in OpenRocket (the template colours of the print
/// settings are the fin templates' alone). Its size is (int) toPoints(2 R) square, R the ring's
/// outer radius.
///
/// The holes, from the motor mounts the ring supports (CenteringRingStrategy::findMotorMount()):
/// - no mount, or one mount of a single tube: one hole at the centre with the ring's inner
///   radius;
/// - one clustered mount: a hole of the mount's outer radius at each of its cluster points
///   (InnerTube::getClusterPoints(), the radial position included);
/// - several mounts: for each, its cluster points if it is clustered, else one hole of its outer
///   radius at its radial shift.
/// A hole's centre is ((float) toPoints(y) + (float) toPoints(R), (float) toPoints(z) + (float)
/// toPoints(R)), a float sum, and its radius (float) toPoints(r) (Java's visitor/Dimension: width,
/// height and breadth).
///
/// The holes are drawn in the order of the mounts and of their cluster points: Java keeps them in
/// a HashSet of Dimensions, which override neither equals() nor hashCode(), so that its order
/// follows the objects' identity hashes and differs from run to run (PrintableCenteringRing.java:
/// 39, drawn at :158); nothing printed depends on it.
///
/// Fix (the user's decision U-M8-3 of 2026-12-23): OpenRocket bug 197: one mount of a single tube
/// off the axis (a radial position) gets its hole at the centre, with the ring's inner radius
/// (PrintableCenteringRing.java:50-56). Here a single tube's mount off the axis is treated as a
/// clustered one: one hole of its outer radius at its cluster point, which is its radial shift.
/// A single tube on the axis keeps Java's centre hole.
///
/// The part is made from the ring's and the mounts' values at construction and keeps no pointer
/// to them.
class PrintableCenteringRing : public AbstractPrintable
{
public:
    /// One hole: its centre in the ring's frame and its radius, in points (Java's Dimension of
    /// floats: width, height and breadth).
    struct Hole
    {
        float centerX{0.0F};
        float centerY{0.0F};
        float radius{0.0F};

        [[nodiscard]] constexpr bool operator==(const Hole&) const noexcept = default;
    };

    /// create(theRing, theMotorMounts): the template of @p ring with the holes of @p motorMounts
    /// (see the class comment; Java's null list and an empty one are the same here).
    PrintableCenteringRing(const CenteringRing&              ring,
                           std::span<const InnerTube* const> motorMounts);

    /// PrintableCenteringRing.create(): a new template (the constructor's).
    [[nodiscard]] static std::unique_ptr<PrintableCenteringRing> create(
        const CenteringRing& ring, std::span<const InnerTube* const> motorMounts);

    /// The holes in the order they are drawn (Java's innerCenterPoints).
    [[nodiscard]] const std::vector<Hole>& getInnerCenterPoints() const noexcept
    {
        return m_innerCenterPoints;
    }

protected:
    /// draw(Graphics2D): the disc (Ellipse2D.Double(0, 0, 2 R, 2 R), R = toPoints(outer radius),
    /// filled light grey, outlined black), then per hole its circle (filled white, outlined
    /// black) and its cross (lines of the thin stroke from (int) cx - 5 to (int) cx + 5 at (int)
    /// cy, and from (int) cy - 5 to (int) cy + 5 at (int) cx).
    [[nodiscard]] std::vector<PrintItem> draw() const override;

private:
    /// populateCenterPoints(): a hole for each of @p coordinates, (radius, y, z) in metres.
    void populateCenterPoints(std::span<const Coordinate> coordinates);

    /// The holes of one mount's cluster points, each of the mount's outer radius.
    void addClusterHoles(const InnerTube& mount);

    /// The ring's outer radius in metres.
    double            m_outerRadius{0.0};
    std::vector<Hole> m_innerCenterPoints;
};

}  // namespace QtRocket
