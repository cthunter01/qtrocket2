// CaliperManagerGolden: the design view's calipers (figure/CaliperManager) of the designs of the
// calipers' pins (the gui-pins family "calipers":
// tests/data/goldens/gui/calipers/snap-targets.json, CaliperSnapPins.h; the sixteen examples,
// makeBeta and makeFalcon9Heavy) against OpenRocket's CaliperManager, through the manager. For each
// scenario (a view and a rotation of the figure fitted to 1000 x 700 pixels as the probe fitted
// OpenRocket's):
// - the fitted figure's scale, origin and size, and the CG and CP of its DesignPhysics' carets (the
//   positions RocketPanel gives the calipers) within 1e-9 relative;
// - the calipers' initial positions in both modes, the distance and its text in the default unit;
// - the manager's snap targets of each mode (its CG and CP included) against the block, and
//   CaliperSnapSearch's searches over them at each target's anchor pixel
//   (checkCaliperSnapSearches);
// - at each target's anchor pixel, with the mouse sent to the figure (FigureMouse) and given to the
//   manager as OpenRocket's RocketPanel gives it (CaliperMouseRouter): the snap mode's hover (the
//   highlighted target) and click (where caliper 1 goes), and a drag of caliper 1 to the pixel (the
//   target it snaps to, and its position), against OpenRocket's answers there (its CaliperManager's
//   searches at the pixel's model point, as the probe called them), equally near targets in tree
//   order (U-M5-7 (10); compareCaliperSnapAnswers()).
// The core's CaliperSnapGolden compares the targets and searches of CaliperSnapRegistry alone, with
// the table's CG and CP.

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QEvent>
#include <QPoint>
#include <QPointF>
#include <QSize>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapSearch.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "figure/CaliperManagerTestSupport.h"
#include "figure/CaliperSnapPinChecks.h"
#include "figure/CaliperSnapPins.h"
#include "figure/DesignPinSupport.h"
#include "figure/FigureMouse.h"
#include "figure/FigureTestSupport.h"
#include "goldens/GoldenData.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::CaliperPositionsPin;
using QtRocket::Test::CaliperSnapAnswer;
using QtRocket::Test::CaliperSnapBlockPin;
using QtRocket::Test::CaliperSnapDesignPin;
using QtRocket::Test::CaliperSnapPins;
using QtRocket::Test::CaliperSnapScenarioPin;
using QtRocket::Test::CaliperSnapTargetPin;
using Test::CaliperTestFigure;

/// The tolerance of the CG and CP of the carets, relative to max(1, |pinned|) (plan risk 4: the
/// mass and aerodynamic calculations differ from Java's in the last bits).
constexpr double kCaretTolerance = 1e-9;
/// The tolerance of the fitted scale and the initial positions, relative: their bounding boxes
/// went through the fins' sin and cos.
constexpr double kFitTolerance = 1e-12;

/// A design of the table: the arguments of loadPinnedDesign().
struct CaliperDesign
{
    std::string_view source;
    std::string_view name;
};

/// What GoogleTest prints for the design of a test that failed: its source and name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const CaliperDesign& design, std::ostream* out)
{
    *out << design.source << " " << design.name;
}

/// The designs of the table, in its order.
constexpr std::array<CaliperDesign, 18> kDesigns{{
    {.source = "example", .name = "3D printable nose cone and fins.ork"},
    {.source = "example", .name = "A simple model rocket.ork"},
    {.source = "example", .name = "ARC payload rocket.ork"},
    {.source = "example", .name = "Airstart timing.ork"},
    {.source = "example", .name = "Chute release.ork"},
    {.source = "example", .name = "Clustered motors.ork"},
    {.source = "example", .name = "Deployable payload.ork"},
    {.source = "example", .name = "Dual parachute deployment.ork"},
    {.source = "example", .name = "Parallel booster staging.ork"},
    {.source = "example", .name = "Pods--airframes and winglets.ork"},
    {.source = "example", .name = "Pods--powered with recovery deployment.ork"},
    {.source = "example", .name = "Simulation extensions.ork"},
    {.source = "example", .name = "Simulation scripting.ork"},
    {.source = "example", .name = "Three stage low power rocket.ork"},
    {.source = "example", .name = "Tube fin rocket.ork"},
    {.source = "example", .name = "Two stage high power rocket.ork"},
    {.source = "testrocket", .name = "makeBeta"},
    {.source = "testrocket", .name = "makeFalcon9Heavy"},
}};

/// The table, or null after reporting why it cannot be read.
[[nodiscard]] const CaliperSnapPins* calipersPinsOrFail()
{
    const Result<CaliperSnapPins>& pins = QtRocket::Test::caliperSnapPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().toString();
        return nullptr;
    }
    return &*pins;
}

/// What was compared through the manager.
struct ManagerCompared
{
    std::size_t targets{};
    std::size_t answers{};
    std::size_t ties{};
};

/// The lines of a scenario's mismatches, each beginning with where it is.
class ScenarioCheck
{
public:
    ScenarioCheck(const CaliperTestFigure& test, const CaliperSnapScenarioPin& scenario,
                  std::span<const RocketComponent* const> order, std::string where)
      : m_test(&test), m_scenario(&scenario), m_order(order), m_where(std::move(where))
    {
    }

    [[nodiscard]] std::vector<std::string>& lines() noexcept { return m_lines; }
    [[nodiscard]] const ManagerCompared&    compared() const noexcept { return m_compared; }

    /// The fitted figure and the carets.
    void checkFigure()
    {
        const RocketFigure& figure = m_test->figure();
        if (figure.subjectOrigin() != QPoint(m_scenario->origin.x, m_scenario->origin.y) ||
            figure.size() != QSize(m_scenario->size.x, m_scenario->size.y) ||
            !QtRocket::Test::figureValueNear(figure.absoluteScale(), m_scenario->scale,
                                             kFitTolerance))
        {
            add(std::format(
                "the figure is {} px/m at ({}, {}), {} x {}; OpenRocket's {} at ({}, "
                "{}), {} x {}",
                figure.absoluteScale(), figure.subjectOrigin().x(), figure.subjectOrigin().y(),
                figure.width(), figure.height(), m_scenario->scale, m_scenario->origin.x,
                m_scenario->origin.y, m_scenario->size.x, m_scenario->size.y));
        }
        const DesignPhysics& physics = m_test->physics();
        checkCaret("CG", physics.cgCaret().x(), physics.cgCaret().y(), m_scenario->cg);
        checkCaret("CP", physics.cpCaret().x(), physics.cpCaret().y(), m_scenario->cp);
    }

    /// The initial positions and distances of both modes (the manager on).
    void checkInitialPositions()
    {
        CaliperManager& calipers = m_test->calipers();
        for (const CaliperMode mode : {CaliperMode::VERTICAL, CaliperMode::HORIZONTAL})
        {
            calipers.setMode(mode);
            const CaliperPositionsPin& pinned   = m_scenario->calipersOf(mode);
            const DoubleBinding&       binding  = *calipers.currentDistanceBinding();
            const double               distance = binding.value();
            const std::string          text     = binding.text();
            if (!fitNear(calipers.caliperPosition(1), pinned.first) ||
                !fitNear(calipers.caliperPosition(2), pinned.second) ||
                !fitNear(distance, pinned.distance) || text != pinned.text)
            {
                add(std::format(
                    "{}: the calipers at {} and {}, {} ('{}'); OpenRocket's {} and {}, "
                    "{} ('{}')",
                    caliperModeName(mode), calipers.caliperPosition(1), calipers.caliperPosition(2),
                    distance, text, pinned.first, pinned.second, pinned.distance, pinned.text));
            }
        }
    }

    /// The manager's targets and answers of the mode at @p modeIndex of @p block.
    void checkBlock(const CaliperSnapBlockPin& block, std::size_t modeIndex)
    {
        const CaliperMode mode     = block.modes.at(modeIndex);
        CaliperManager&   calipers = m_test->calipers();
        calipers.setMode(mode);
        calipers.enterSnapMode(1);
        const std::vector<CaliperSnapTarget> targets = calipers.currentSnapTargets();
        const std::string here = std::format("{} {}", m_where, caliperModeName(mode));
        append(QtRocket::Test::caliperSnapTargetMismatches(targets, block, m_order, here));
        append(
            QtRocket::Test::checkCaliperSnapSearches(targets, *m_scenario, block, modeIndex, here)
                .mismatches);
        m_compared.targets += targets.size();
        for (std::size_t i = 0; i < block.targets.size(); ++i)
        {
            checkSnapModeAt(targets, block.targets[i], modeIndex,
                            std::format("{} target {}", here, i));
        }
        calipers.exitSnapMode();
        for (std::size_t i = 0; i < block.targets.size(); ++i)
        {
            checkDragTo(targets, block.targets[i], modeIndex, std::format("{} target {}", here, i));
        }
    }

private:
    [[nodiscard]] static bool fitNear(double actual, double expected)
    {
        return QtRocket::Test::figureValueNear(actual, expected, kFitTolerance);
    }

    void add(std::string_view line) { m_lines.push_back(std::format("{}: {}", m_where, line)); }

    void append(std::vector<std::string> lines)
    {
        for (std::string& line : lines)
        {
            m_lines.push_back(std::move(line));
        }
    }

    void checkCaret(std::string_view caret, double x, double y,
                    const std::optional<Point2D>& pinned)
    {
        const bool same = pinned.has_value()
                              ? QtRocket::Test::figureValueNear(x, pinned->x, kCaretTolerance) &&
                                    QtRocket::Test::figureValueNear(y, pinned->y, kCaretTolerance)
                              : std::isnan(x) && std::isnan(y);
        if (!same)
        {
            add(std::format("the {} caret at ({}, {}); OpenRocket's {}", caret, x, y,
                            pinned.has_value() ? std::format("({}, {})", pinned->x, pinned->y)
                                               : std::string("none")));
        }
    }

    /// The index in @p targets of @p target, value for value (nullopt for none), or of no target
    /// (targets.size()) when the list does not hold it.
    [[nodiscard]] static std::optional<std::size_t> indexOf(
        std::span<const CaliperSnapTarget> targets, const std::optional<CaliperSnapTarget>& target)
    {
        if (!target.has_value())
        {
            return std::nullopt;
        }
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            if (targets[i].toString() == target->toString() &&
                targets[i].getComponentId() == target->getComponentId())
            {
                return i;
            }
        }
        return targets.size();
    }

    /// Compares the manager's answer @p ours with OpenRocket's @p theirs at @p pin's pixel.
    void compareAnswer(std::span<const CaliperSnapTarget> targets, const CaliperSnapTargetPin& pin,
                       bool oneDimensional, std::optional<std::size_t> ours,
                       std::optional<std::size_t> theirs, const std::string& here)
    {
        if (ours.has_value() && *ours >= targets.size())
        {
            m_lines.push_back(std::format("{}: the {} found a target of no list", here,
                                          oneDimensional ? "drag" : "snap mode"));
            return;
        }
        const CaliperMode mode       = m_test->calipers().mode();
        const double      pixelsAway = oneDimensional ? CaliperManager::kShiftDragSnapPixelTolerance
                                                      : CaliperManager::kSnapPixelTolerance;
        const Coordinate  point      = CaliperSnapSearch::viewPointCoordinate(
            m_scenario->view, m_scenario->modelPoint(pin.pixel));
        const CaliperSnapAnswer answer = QtRocket::Test::compareCaliperSnapAnswers(
            targets, point, m_scenario->view, mode, oneDimensional, pixelsAway / m_scenario->scale,
            ours, theirs);
        ++m_compared.answers;
        if (answer == CaliperSnapAnswer::TIE)
        {
            ++m_compared.ties;
        }
        else if (answer == CaliperSnapAnswer::MISMATCH)
        {
            const auto text = [](std::optional<std::size_t> index) {
                return index.has_value() ? std::to_string(*index) : std::string("none");
            };
            m_lines.push_back(std::format("{}: the {} found {}, OpenRocket's {}", here,
                                          oneDimensional ? "drag" : "snap mode", text(ours),
                                          text(theirs)));
        }
    }

    /// The snap mode's hover and click at @p pin's pixel (snap mode on, for caliper 1).
    void checkSnapModeAt(std::span<const CaliperSnapTarget> targets,
                         const CaliperSnapTargetPin& pin, std::size_t modeIndex,
                         const std::string& here)
    {
        CaliperManager& calipers = m_test->calipers();
        if (!calipers.isSnapModeActive())
        {
            calipers.enterSnapMode(1);
        }
        const QPoint pixel(pin.pixel.x, pin.pixel.y);
        Test::sendMouse(m_test->figure(), QEvent::MouseMove, pixel, Qt::NoButton, Qt::NoButton);
        const std::optional<CaliperSnapTarget> hovered = calipers.hoveredSnapTarget();
        const std::optional<std::size_t>       ours    = indexOf(targets, hovered);
        compareAnswer(targets, pin, false, ours, pin.searches.at(modeIndex).nearest, here);

        const double before = calipers.caliperPosition(1);
        Test::clickAt(m_test->figure(), pixel);
        const double expected =
            hovered.has_value() ? hovered->getSnapValue(calipers.mode(), m_scenario->view) : before;
        if (calipers.isSnapModeActive() || calipers.caliperPosition(1) != expected)
        {
            m_lines.push_back(std::format("{}: the click put caliper 1 at {}, not {}", here,
                                          calipers.caliperPosition(1), expected));
        }
    }

    /// A drag of caliper 1 from its initial position to @p pin's pixel.
    void checkDragTo(std::span<const CaliperSnapTarget> targets, const CaliperSnapTargetPin& pin,
                     std::size_t modeIndex, const std::string& here)
    {
        CaliperManager&   calipers = m_test->calipers();
        const CaliperMode mode     = calipers.mode();
        const bool        vertical = mode == CaliperMode::VERTICAL;
        calipers.setCaliperPosition(1, m_scenario->calipersOf(mode).first);
        const QTransform transform = calipers.modelToScreenTransform();
        const QPoint     press =
            vertical
                ? QPoint(static_cast<int>(std::lround(calipers.caliperLine(1).screenX(transform))),
                         m_scenario->size.y / 2)
                : QPoint(m_scenario->size.x / 2,
                         static_cast<int>(
                             std::lround(calipers.horizontalCaliperLine(1).screenY(transform))));
        const QPoint  pixel(pin.pixel.x, pin.pixel.y);
        RocketFigure& figure = m_test->figure();
        if (!Test::sendMouse(figure, QEvent::MouseButtonPress, press, Qt::LeftButton,
                             Qt::LeftButton))
        {
            m_lines.push_back(std::format("{}: the press at ({}, {}) took no caliper", here,
                                          press.x(), press.y()));
            return;
        }
        Test::sendMouse(figure, QEvent::MouseMove, pixel, Qt::NoButton, Qt::LeftButton);
        const std::optional<CaliperSnapTarget> snapped = calipers.shiftDragSnappedTarget();
        compareAnswer(targets, pin, true, indexOf(targets, snapped),
                      pin.searches.at(modeIndex).drag, here);
        const Point2D model    = calipers.screenToModel(QPointF(pixel));
        double        expected = vertical ? model.x : model.y;
        if (snapped.has_value())
        {
            expected = snapped->getSnapValue(mode, m_scenario->view);
        }
        if (calipers.caliperPosition(1) != expected)
        {
            m_lines.push_back(std::format("{}: the drag put caliper 1 at {}, not {}", here,
                                          calipers.caliperPosition(1), expected));
        }
        Test::sendMouse(figure, QEvent::MouseButtonRelease, pixel, Qt::LeftButton, Qt::NoButton);
    }

    const CaliperTestFigure*                m_test;
    const CaliperSnapScenarioPin*           m_scenario;
    std::span<const RocketComponent* const> m_order;
    std::string                             m_where;
    std::vector<std::string>                m_lines;
    ManagerCompared                         m_compared;
};

/// The mismatches of the scenario @p scenario of the design @p pin through its manager.
[[nodiscard]] std::vector<std::string> scenarioMismatches(const CaliperSnapDesignPin&   pin,
                                                          const CaliperSnapScenarioPin& scenario,
                                                          ManagerCompared&              compared)
{
    const CaliperTestFigure test(pin.source, pin.name, scenario.view, scenario.rotation);
    if (!test.isReady())
    {
        return {"the design was not loaded"};
    }
    const std::vector<const RocketComponent*> order = QtRocket::Test::treeOrder(test.rocket());
    ScenarioCheck                             check(
        test, scenario, order,
        std::format("{} rotated by {}", figureViewName(scenario.view), scenario.rotation));
    check.checkFigure();
    test.calipers().setEnabled(true);
    check.checkInitialPositions();
    for (const CaliperSnapBlockPin& block : scenario.blocks)
    {
        for (std::size_t k = 0; k < block.modes.size(); ++k)
        {
            check.checkBlock(block, k);
        }
    }
    compared.targets += check.compared().targets;
    compared.answers += check.compared().answers;
    compared.ties += check.compared().ties;
    return std::move(check.lines());
}

/// One design of the table.
class CaliperManagerGolden : public Test::GuiTest,
                             public ::testing::WithParamInterface<CaliperDesign>
{ };

// Every scenario of the design through the manager, as OpenRocket's CaliperManager has it: the
// fitted figure, the carets, the initial positions, the targets with the CG and CP, and under the
// mouse at every target's pixel the snap mode's hover and click and the drag's snap.
TEST_P(CaliperManagerGolden, AsOpenRocketsCaliperManagerUnderTheMouse)
{
    const CaliperSnapPins* pins = calipersPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const CaliperSnapDesignPin* pin = pins->find(GetParam().source, GetParam().name);
    ASSERT_NE(pin, nullptr) << "the table has no design " << GetParam().name;
    ManagerCompared          compared;
    std::vector<std::string> lines;
    for (const CaliperSnapScenarioPin& scenario : pin->scenarios)
    {
        for (std::string& line : scenarioMismatches(*pin, scenario, compared))
        {
            lines.push_back(std::move(line));
        }
    }
    EXPECT_EQ(lines, QtRocket::Test::noGoldenMismatches());
    EXPECT_GT(compared.targets, 0U);
    RecordProperty("targets", static_cast<int>(compared.targets));
    RecordProperty("answers", static_cast<int>(compared.answers));
    RecordProperty("ties", static_cast<int>(compared.ties));
}

[[nodiscard]] std::string caliperDesignTestName(
    const ::testing::TestParamInfo<CaliperDesign>& param)
{
    return QtRocket::Test::pinnedDesignTestName(param.param.source, param.param.name);
}

INSTANTIATE_TEST_SUITE_P(Pins, CaliperManagerGolden, ::testing::ValuesIn(kDesigns),
                         caliperDesignTestName);

}  // namespace

}  // namespace QtRocket::Gui
