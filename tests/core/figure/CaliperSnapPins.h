#pragma once

// The calipers' pins: OpenRocket's snap targets of the design view's calipers, which the gui-pins
// family "calipers" (tools/openrocket-gui-pins/calipers, CaliperSnapProbe; README.md, "calipers")
// writes into tests/data/goldens/gui/calipers/snap-targets.json. Test-only, Qt-free:
// QtRocket_test_support, so that the core's CaliperSnapGolden and the GUI's caliper tests compare
// with the same table.
//
// For each design (the sixteen examples and the test rockets makeBeta and makeFalcon9Heavy), each
// scenario (a 2D view and a rotation of a figure fitted to 1000 x 700) holds the figure's scale,
// origin and size, the CG and CP the calipers get (the carets of a RocketPanel over the design
// after RocketPanel.updateExtras()), the calipers' initial positions in both modes, and the
// targets of each mode in blocks (a block serves the modes it names: the back view's one block
// both, since its targets do not depend on the mode), in QtRocket's tree order. Each target carries
// its anchor pixel and, per mode of its block, what OpenRocket's CaliperManager searches find there
// over that list (the snap mode's 2D search within 8 px, the drag's 1D search within 20 px).
//
// The coordinates are QtRocket's: OpenRocket's but where QtRocket fixes OpenRocket's bugs 86 (the
// transitions' and nose cones' end and shoulder targets) and 87 (an elliptical fin set's "Fin
// top"), which the probe computes by the fixes' rules; such a target also holds OpenRocket's own
// coordinates (CaliperSnapTargetPin::openRocket). A target's coordinates are rounded to 15
// significant digits; the scenarios' doubles are the probe's to the last bit.

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Test
{

/// The schema version of the calipers' pins (gen_caliper_snap_pins.py's SCHEMA_VERSION).
inline constexpr int kCaliperSnapPinsSchemaVersion = 1;

/// A pixel of the figure: whole device pixels, x to the right and y down.
struct CaliperSnapPixel
{
    int x{};
    int y{};
};

/// What CaliperManager's two searches found at a target's anchor pixel, for one mode: the indices
/// of the targets in the block, or nullopt for none.
struct CaliperSnapSearchPin
{
    /// findNearestSnapTarget(): the snap mode's hover and click (2D, strictly within 8 px).
    std::optional<std::size_t> nearest;
    /// findNearestSnapTargetForCaliper() for a caliper of the mode dragged to the model point under
    /// the pixel (1D, strictly within 20 px).
    std::optional<std::size_t> drag;
};

/// OpenRocket's own coordinates of a target that one of QtRocket's fixes changes.
struct CaliperSnapOpenRocketPin
{
    /// The bug the fix is of: 86 or 87.
    int bug{};
    /// A point's position or a line's start.
    Coordinate start;
    /// A line's end; nullopt for a point.
    std::optional<Coordinate> end;
};

/// A target, as QtRocket finds it.
struct CaliperSnapTargetPin
{
    /// The index of its component in tree order (CaliperSnapDesignPin::components; 0, the
    /// rocket, for the CG and CP).
    std::size_t treeIndex{};
    /// VERTICAL, HORIZONTAL or BOTH.
    CaliperMode orientation{CaliperMode::BOTH};
    std::string description;
    /// A point's position or a line's start (figure coordinates, metres).
    Coordinate start;
    /// A line's end; nullopt for a point.
    std::optional<Coordinate> end;
    /// The anchor pixel: the projection of its position (a line's midpoint), rounded down.
    CaliperSnapPixel pixel;
    /// The searches' answers at the anchor pixel, one per mode of the block, in its order.
    std::vector<CaliperSnapSearchPin> searches;
    /// OpenRocket's own coordinates where a fix changes them.
    std::optional<CaliperSnapOpenRocketPin> openRocket;

    /// Whether the target is a LINE (a POINT otherwise).
    [[nodiscard]] bool isLine() const noexcept { return end.has_value(); }
};

/// The targets of one or both modes: VERTICAL, HORIZONTAL, or VERTICAL and HORIZONTAL when they
/// have the same targets.
struct CaliperSnapBlockPin
{
    std::vector<CaliperMode>          modes;
    std::vector<CaliperSnapTargetPin> targets;
};

/// The calipers' initial positions in a mode (CaliperManager.getCaliperPosition(1) and (2) after
/// loadCaliperStateForView() and setEnabled(true)), the distance model's value and the distance
/// field's text in its unit.
struct CaliperPositionsPin
{
    double      first{};
    double      second{};
    double      distance{};
    std::string text;
};

/// A view and rotation of a design's figure.
struct CaliperSnapScenarioPin
{
    FigureView view{FigureView::SIDE};
    /// The figure's own rotation (RocketFigure.setRotation(), as RocketFigureGeometry takes it).
    double rotation{};
    /// The figure's absolute scale (pixels per metre) and the pixel of the model's origin, fitted
    /// to 1000 x 700 at 96 dpi; and the figure's size in pixels.
    double           scale{};
    CaliperSnapPixel origin;
    CaliperSnapPixel size;
    /// The CG and CP the calipers get (figure positions), nullopt where there are none (the back
    /// view, a design without length).
    std::optional<Point2D> cg;
    std::optional<Point2D> cp;
    /// The calipers' initial positions: VERTICAL, then HORIZONTAL.
    std::array<CaliperPositionsPin, 2> calipers;
    std::vector<CaliperSnapBlockPin>   blocks;

    /// The model point under @p pixel, as RocketFigure.screenToModel() gives it ((pixel.x -
    /// origin.x) / scale, (pixel.y - origin.y) / -scale: the probe checked it to the last bit).
    [[nodiscard]] Point2D modelPoint(CaliperSnapPixel pixel) const noexcept;

    /// The initial positions in @p mode (VERTICAL or HORIZONTAL).
    [[nodiscard]] const CaliperPositionsPin& calipersOf(CaliperMode mode) const;
};

/// A design: its source ("example", a file of data/examples, or "testrocket", a TestRockets
/// maker; the arguments of loadPinnedDesign()), its components in tree order (the rocket first)
/// by their Java class names, and its scenarios.
struct CaliperSnapDesignPin
{
    std::string                         source;
    std::string                         name;
    std::vector<std::string>            components;
    std::vector<CaliperSnapScenarioPin> scenarios;
};

/// snap-targets.json.
struct CaliperSnapPins
{
    int                               schemaVersion{};
    std::string                       openrocketCommit;
    std::vector<CaliperSnapDesignPin> designs;

    /// The design @p name of @p source, or null.
    [[nodiscard]] const CaliperSnapDesignPin* find(std::string_view source,
                                                   std::string_view name) const;
};

/// Interprets parsed snap-targets.json (ErrorCode::PARSE, with the place, when a member is
/// missing or of the wrong type, an index is out of range or the schema is another).
[[nodiscard]] Result<CaliperSnapPins> parseCaliperSnapPins(const nlohmann::json& document);

/// parseCaliperSnapPins() of the JSON text @p text (ErrorCode::PARSE also when it is not JSON).
[[nodiscard]] Result<CaliperSnapPins> parseCaliperSnapPinsText(std::string_view text);

/// tests/data/goldens/gui/calipers/snap-targets.json, read and interpreted once per test process.
[[nodiscard]] const Result<CaliperSnapPins>& caliperSnapPins();

}  // namespace QtRocket::Test
