#include "QtRocket/figure/RailButtonSnapProvider.h"

#include <cmath>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Transformation.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::RailButtonSnapProvider
{

namespace
{

/// The dimensions of a button, as both views read them.
struct ButtonDimensions
{
    double baseHeight;
    double innerHeight;
    double flangeHeight;
    double outerRadius;
    double innerRadius;
};

[[nodiscard]] ButtonDimensions dimensionsOf(const RailButton& railButton)
{
    const double baseHeight    = railButton.getBaseHeight();
    const double innerHeight   = railButton.getInnerHeight();
    const double flangeHeight  = railButton.getFlangeHeight();
    const double outerDiameter = railButton.getOuterDiameter();
    const double innerDiameter = railButton.getInnerDiameter();
    return ButtonDimensions{.baseHeight   = baseHeight,
                            .innerHeight  = innerHeight,
                            .flangeHeight = flangeHeight,
                            .outerRadius  = outerDiameter / 2,
                            .innerRadius  = innerDiameter / 2};
}

/// The view angle (matching RailButtonShapes): the angle offset plus PI/2 less the angle of the
/// transformed unit y vector in the (z, y) plane.
[[nodiscard]] double combinedAngle(const RailButton&     railButton,
                                   const Transformation& transformation)
{
    const Coordinate unitOrientation = transformation.transform(Coordinate{0, 1, 0});
    const double     viewRotationRad =
        -std::atan2(unitOrientation.y, unitOrientation.z) + (std::numbers::pi / 2);
    const double angleOffsetRad = railButton.getAngleOffset();
    return angleOffsetRad + viewRotationRad;
}

/// The four points of an ellipse of the side view at @p y: "<ellipse> top", "left", "right" and
/// "bottom", the top and bottom @p radius * @p sinr from @p y.
void addEllipsePoints(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                      const Coordinate& loc, double radius, double y, double sinr,
                      const std::string& ellipse)
{
    targets.emplace_back(Coordinate{loc.x, y - (radius * sinr), loc.z}, CaliperMode::BOTH,
                         component, ellipse + " top");
    targets.emplace_back(Coordinate{loc.x - radius, y, loc.z}, CaliperMode::BOTH, component,
                         ellipse + " left");
    targets.emplace_back(Coordinate{loc.x + radius, y, loc.z}, CaliperMode::BOTH, component,
                         ellipse + " right");
    targets.emplace_back(Coordinate{loc.x, y + (radius * sinr), loc.z}, CaliperMode::BOTH,
                         component, ellipse + " bottom");
}

/// One section of the side view: the vertical edge lines at loc.x -+ @p radius from
/// @p bottomY to @p topY (VERTICAL or BOTH mode), then the four points of the top ellipse and
/// the four of the bottom ellipse.
void addSideSection(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                    const Coordinate& loc, double radius, double bottomY, double topY, double sinr,
                    CaliperMode caliperMode, std::string_view prefix)
{
    const std::string name{prefix};

    // Vertical lines (left and right edges)
    if (caliperMode == CaliperMode::VERTICAL || caliperMode == CaliperMode::BOTH)
    {
        targets.emplace_back(Coordinate{loc.x - radius, bottomY, loc.z},
                             Coordinate{loc.x - radius, topY, loc.z}, CaliperMode::VERTICAL,
                             component, name + " left edge");
        targets.emplace_back(Coordinate{loc.x + radius, bottomY, loc.z},
                             Coordinate{loc.x + radius, topY, loc.z}, CaliperMode::VERTICAL,
                             component, name + " right edge");
    }

    // Circle points (top and bottom ellipses) - add points at top, left, right, bottom
    addEllipsePoints(targets, component, loc, radius, topY, sinr, name + " top ellipse");
    addEllipsePoints(targets, component, loc, radius, bottomY, sinr, name + " bottom ellipse");
}

/// Java's getSideViewSnapTargets: vertical lines for the left/right edges of each section, and
/// points for the circles.
void addSideViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const RailButton& railButton,
                            const Transformation& transformation, CaliperMode caliperMode)
{
    const ButtonDimensions d = dimensionsOf(railButton);

    // Instance absolute location
    const Coordinate loc = transformation.transform(Coordinate::kZero);

    // Calculate view rotation and angle offset (matching RailButtonShapes.getShapesSide)
    const double angle = combinedAngle(railButton, transformation);
    const double sinr  = std::abs(std::sin(angle));
    const double cosr  = std::cos(angle);

    const double baseHeightcos   = d.baseHeight * cosr;
    const double innerHeightcos  = d.innerHeight * cosr;
    const double flangeHeightcos = d.flangeHeight * cosr;
    const Uuid&  id              = railButton.getId();

    // Base section
    if (d.baseHeight > 0)
    {
        const double centerY = loc.y;
        addSideSection(targets, id, loc, d.outerRadius, centerY, centerY + baseHeightcos, sinr,
                       caliperMode, "Base");
    }

    // Inner section
    const double innerCenterY = loc.y + baseHeightcos;
    addSideSection(targets, id, loc, d.innerRadius, innerCenterY, innerCenterY + innerHeightcos,
                   sinr, caliperMode, "Inner");

    // Flange section
    if (d.flangeHeight > 0)
    {
        const double flangeCenterY = loc.y + baseHeightcos + innerHeightcos;
        addSideSection(targets, id, loc, d.outerRadius, flangeCenterY,
                       flangeCenterY + flangeHeightcos, sinr, caliperMode, "Flange");
    }
}

/// Java's addRotatedRectangleSnapTargets: the four corners of the rectangle centred at
/// (@p centerZ, @p centerY) with half width @p radius and @p height, rotated by @p angleRad
/// (matching getRotatedRectangle; in back view, Z is screen X, Y is screen Y, X is 0).
void addRotatedRectangleSnapTargets(std::vector<CaliperSnapTarget>& targets, const Uuid& component,
                                    double centerZ, double centerY, double radius, double height,
                                    double angleRad, std::string_view prefix)
{
    const double      sinr = std::sin(angleRad);
    const double      cosr = std::cos(angleRad);
    const std::string name{prefix};

    // Corner 1: (x-radius*cosr, y+radius*sinr) where x=centerZ, y=centerY
    targets.emplace_back(Coordinate{0, centerY + (radius * sinr), centerZ - (radius * cosr)},
                         CaliperMode::BOTH, component, name + " corner 1");
    // Corner 2: (x-radius*cosr+height*sinr, y+radius*sinr+height*cosr)
    targets.emplace_back(Coordinate{0, centerY + (radius * sinr) + (height * cosr),
                                    centerZ - (radius * cosr) + (height * sinr)},
                         CaliperMode::BOTH, component, name + " corner 2");
    // Corner 3: (x+radius*cosr+height*sinr, y-radius*sinr+height*cosr)
    targets.emplace_back(Coordinate{0, centerY - (radius * sinr) + (height * cosr),
                                    centerZ + (radius * cosr) + (height * sinr)},
                         CaliperMode::BOTH, component, name + " corner 3");
    // Corner 4: (x+radius*cosr, y-radius*sinr)
    targets.emplace_back(Coordinate{0, centerY - (radius * sinr), centerZ + (radius * cosr)},
                         CaliperMode::BOTH, component, name + " corner 4");
}

/// Java's getBackViewSnapTargets: the corners of all rectangles (base, inner, flange).
void addBackViewSnapTargets(std::vector<CaliperSnapTarget>& targets, const RailButton& railButton,
                            const Transformation& transformation)
{
    const ButtonDimensions d = dimensionsOf(railButton);

    // Instance absolute location
    const Coordinate loc = transformation.transform(Coordinate::kZero);

    // Calculate view rotation and angle offset (matching RailButtonShapes.getShapesBack)
    const double angle = combinedAngle(railButton, transformation);
    const double sinr  = std::sin(angle);
    const double cosr  = std::cos(angle);
    const Uuid&  id    = railButton.getId();

    // Base rectangle
    if (d.baseHeight > 0)
    {
        addRotatedRectangleSnapTargets(targets, id, loc.z, loc.y, d.outerRadius, d.baseHeight,
                                       angle, "Base");
    }

    // Inner rectangle
    const double deltaR = d.baseHeight;
    const double deltaY = deltaR * cosr;
    const double deltaZ = deltaR * sinr;
    addRotatedRectangleSnapTargets(targets, id, loc.z + deltaZ, loc.y + deltaY, d.innerRadius,
                                   d.innerHeight, angle, "Inner");

    // Flange rectangle
    if (d.flangeHeight > 0)
    {
        const double flangeDeltaR = d.baseHeight + d.innerHeight;
        const double flangeDeltaY = flangeDeltaR * cosr;
        const double flangeDeltaZ = flangeDeltaR * sinr;
        addRotatedRectangleSnapTargets(targets, id, loc.z + flangeDeltaZ, loc.y + flangeDeltaY,
                                       d.outerRadius, d.flangeHeight, angle, "Flange");
    }
}

}  // namespace

std::vector<CaliperSnapTarget> getSnapTargets(const RocketComponent& component, FigureView view,
                                              CaliperMode           caliperMode,
                                              const Transformation& transformation)
{
    std::vector<CaliperSnapTarget> targets;

    const auto* const railButton = dynamic_cast<const RailButton*>(&component);
    if (railButton == nullptr)
    {
        return targets;
    }

    if (usesSideShapes(view))
    {
        // Side/Top view: vertical lines and circle points
        addSideViewSnapTargets(targets, *railButton, transformation, caliperMode);
    }
    else
    {
        // Back view: rectangle edges
        addBackViewSnapTargets(targets, *railButton, transformation);
    }
    return targets;
}

}  // namespace QtRocket::RailButtonSnapProvider
