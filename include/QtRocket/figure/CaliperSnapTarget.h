#pragma once

#include <optional>
#include <string>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

/// A geometry feature the design view's calipers can snap to (OpenRocket's CaliperSnapTarget):
/// either a POINT (a corner, a point of a circle, a fin point, the CG) or a LINE (an edge), with
/// the orientation of the calipers it serves (VERTICAL, HORIZONTAL or BOTH). The coordinates are
/// the figure's, in metres: the component's frame taken through the instance's transformation and
/// the figure's rotation (figureRotation()), so that projectToView() of a coordinate gives where
/// it is drawn ((x, y) in the side and top views, (z, y) in the back view).
///
/// The component is held by its id (RocketComponent::getId()), where Java holds the component
/// itself: the targets of a drag or of the snap mode may outlive a TREE or UNDO event, which
/// replaces every component; a caller that needs the component looks the id up
/// (RocketComponent::findComponent()). The CG and CP targets carry the rocket's id, as Java gives
/// them the rocket. A target is a value: copies are independent and stay valid after the rocket
/// changes.
///
/// The description names the feature in English ("Left edge", "Fin point 2", ...), as Java's
/// providers write it; OpenRocket shows it nowhere (it is for debugging) and neither does
/// QtRocket, but the pins compare it.
class CaliperSnapTarget
{
public:
    /// The type of a target (Java's SnapType).
    enum class SnapType
    {
        POINT,  ///< A specific point (e.g., corner, circle point)
        LINE,   ///< A line/edge (e.g., vertical or horizontal edge)
    };

    /// A point target at @p position (figure coordinates) for the calipers of @p orientation,
    /// belonging to the component of id @p component.
    CaliperSnapTarget(const Coordinate& position, CaliperMode orientation, const Uuid& component,
                      std::string description);

    /// A line target from @p lineStart to @p lineEnd (figure coordinates); its position is the
    /// midpoint, each coordinate (start + end) / 2.0.
    CaliperSnapTarget(const Coordinate& lineStart, const Coordinate& lineEnd,
                      CaliperMode orientation, const Uuid& component, std::string description);

    /// POINT or LINE.
    [[nodiscard]] SnapType getType() const noexcept { return m_type; }

    /// The orientation of the calipers the target serves: VERTICAL, HORIZONTAL or BOTH.
    [[nodiscard]] CaliperMode getOrientation() const noexcept { return m_orientation; }

    /// The point of a POINT target; the midpoint of a LINE target.
    [[nodiscard]] const Coordinate& getPosition() const noexcept { return m_position; }

    /// The id of the component the target belongs to (Java: getComponent()); the rocket's for the
    /// CG and CP targets.
    [[nodiscard]] const Uuid& getComponentId() const noexcept { return m_component; }

    /// The feature's English description, e.g. "Left edge".
    [[nodiscard]] const std::string& getDescription() const noexcept { return m_description; }

    /// The start point of a LINE target; nullopt for a POINT target (Java: null).
    [[nodiscard]] const std::optional<Coordinate>& getLineStart() const noexcept
    {
        return m_lineStart;
    }

    /// The end point of a LINE target; nullopt for a POINT target (Java: null).
    [[nodiscard]] const std::optional<Coordinate>& getLineEnd() const noexcept { return m_lineEnd; }

    /// Whether calipers of @p caliperMode can snap to the target: a BOTH target serves VERTICAL
    /// and HORIZONTAL calipers (but not BOTH), any other target the calipers of its own
    /// orientation.
    [[nodiscard]] bool isCompatibleWith(CaliperMode caliperMode) const noexcept;

    /// The distance from @p point (figure coordinates) to the target in the plane of @p view:
    /// over (x, y) in the side and top views and (z, y) in the back view, Euclidean to a POINT
    /// target and to the nearest point of the segment for a LINE target (the projection of
    /// @p point onto the line, clamped to the segment; a line shorter than 1e-5 m, its squared
    /// length below 1e-10, counts as its start point). In metres.
    [[nodiscard]] double getDistanceToPoint(const Coordinate& point,
                                            FigureView        view) const noexcept;

    /// The position a caliper of @p caliperMode takes when it snaps to the target in @p view:
    /// for VERTICAL calipers x (z in the back view), for any other mode y; of the start point for
    /// a LINE target (a vertical line's x is constant, a horizontal line's y), of the position for
    /// a POINT target.
    [[nodiscard]] double getSnapValue(CaliperMode caliperMode, FigureView view) const noexcept;

    /// A line for test failures and logs, e.g. "LINE VERTICAL [Left edge]
    /// (0.1,-0.0125,0)-(0.1,0.0125,0)" (the coordinates with std::format's shortest form, the
    /// component left out).
    [[nodiscard]] std::string toString() const;

private:
    SnapType                  m_type;
    CaliperMode               m_orientation;
    Coordinate                m_position;
    Uuid                      m_component;
    std::string               m_description;
    std::optional<Coordinate> m_lineStart;
    std::optional<Coordinate> m_lineEnd;
};

}  // namespace QtRocket
