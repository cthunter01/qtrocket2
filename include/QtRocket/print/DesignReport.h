#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

// The comment is formatted by hand: the markers of the OpenRocket bugs stay on one line each,
// unbroken, so that they are found when the bugs get their numbers.
// clang-format off
/// The design report of Print design info ("Design Report"): OpenRocket's DesignReport
/// (swing gui/print/DesignReport.java) as pages of PrintItems, Qt-free. The GUI paints the
/// items into the PDF and the figure into the FIGURE item's place.
///
/// create() lays the report out on a ReportFlow in the order of DesignReport.writeToDocument():
/// - the title, big and bold;
/// - the figure, the design's side view with every stage (figure(): DesignReportFigure), as a
///   FIGURE item of the reference kFigureReference whose bounds are the subject's box on the
///   page, on the first page;
/// - six lines of text placed below it at coordinates of their own (x 35,
///   DesignReportFigure::lineBaseline()), each label and its value two items: the design's name,
///   "Stages: " and the rocket's stage count, the mass, the stability, the CG and the CP
///   (physics(): DesignReportPhysics). The mass's label is "Mass (Empty): " for a configuration
///   without motors, else "Mass (with motors): " for a rocket of several stages and "Mass (with
///   motor): " for one of a single stage. (Kept as OpenRocket has it: the label goes by the
///   stage count, not by the motor count; a single stage with a cluster of four motors prints
///   "Mass (with motor): ".);
/// - a paragraph without text whose spacing after takes the flow below the figure and the lines;
/// - for every flight configuration, in the order of Rocket::getIds(): a heading in bold, the
///   configuration's name (strippedOfBrackets()), and a table of two cells, 1 to 3: on the left
///   the flight data's eight labels and values (the data of DesignReportSimulations::
///   flightDataOf()), on the right the motor table, a row per motor mount that has a motor, in
///   the order of the rocket's tree, and a row of sums when there is more than one motor in all.
///
/// The motor table's thrust-to-weight divides a motor's average thrust by the weight of the
/// stages from the top through the motor's own (9.80665 m/s2), and the Total row's is the sum
/// over the motors of the last stage of the tree alone. (Kept as OpenRocket has it,
/// DesignReport.java:431-432: the sum starts again at every stage, also for parallel stages
/// that burn together.)
///
/// The document is const and nothing is flown: whoever wants the simulations run first does
/// that before (DesignReportSimulations::updateActionOf()).
///
/// OpenRocket bug (to be numbered): Printing the design report changes the design: every simulation out of date, the active stages reset
///
/// OpenRocket makes every stage of the selected configuration active (DesignReport.java:233) and
/// activates the stages of every configuration one after the other for its motor table (:428),
/// in the design itself, where they stay: every simulation is out of date after a print, and the
/// design view shows other stages. Here the figure, the physics and each motor table work on
/// clones of the configurations (FlightConfiguration::clone()), a heading that needs every stage
/// active on a copy of the rocket, and no configuration is created (:414).
///
/// OpenRocket bug (to be numbered): The design report drops a configuration that has no simulation data
///
/// OpenRocket adds a configuration's heading and its flight data's cell only when it has flight
/// data (:535); without them the table's row lacks a cell and iText drops it: neither the name
/// nor the motors of the configuration are printed. Here every configuration has its heading,
/// and one without flight data an empty cell with the flight cell's border in place of the
/// flight data.
///
/// OpenRocket bug (to be numbered): A configuration's heading is left alone at a page's foot
///
/// OpenRocket adds the heading before its table is made (:552, :313), and iText moves a table
/// that does not fit to the next page without it. Here a heading starts a new page when its
/// table's row does not fit below it, and a table higher than a page starts below its heading
/// (ReportFlow::add(heading, table)).
///
/// Two more defects of OpenRocket's report have nothing to port, as the report is a model
/// without a view or a theme and its texts are black:
///
/// OpenRocket bug (to be numbered): Each design report makes a hidden design view that is never released
///
/// (DesignReport.java:209: a RocketPanel per report, for its CG, CP and RocketInfo, which stays
/// a listener of the document. DesignReportPhysics computes them.)
///
/// OpenRocket bug (to be numbered): Printing switches the application to the light theme and can leave it there; the parts detail's icons follow the theme
///
/// (DesignReport.java:205 and :371-373, PrintController.java:101-105: the theme is set for the
/// figure's colours and set back outside a finally. The GUI paints the figure in fixed colours.)
// clang-format on
class DesignReport
{
public:
    /// The reference of the report's FIGURE item (PrintItem::reference()): its only figure.
    static constexpr int kFigureReference = 0;

    /// The x of the six data lines: iText's left margin of 36 and the page rectangle's border
    /// width, -1 (canvas.moveText(document.leftMargin() + pageSize.getBorderWidthLeft(), ...)).
    static constexpr float kDataLineX = 35.0F;

    /// The eight values of a configuration's flight table, in SI units.
    struct FlightValues
    {
        double maxAltitude{0.0};
        double flightTime{0.0};
        double timeToApogee{0.0};
        /// The first branch's; an empty branch's (NaN) for flight data without branches.
        double optimumDelay{0.0};
        double launchRodVelocity{0.0};
        double maxVelocity{0.0};
        double deploymentVelocity{0.0};
        double groundHitVelocity{0.0};
    };

    /// A row of a configuration's motor table: a motor mount's motor.
    struct MotorRow
    {
        /// The number of the stage the tree's walk met last before the mount, and the launch
        /// mass of the stages from the top through it, in kg: what the thrust-to-weight is of.
        int    stage{-1};
        double stageMass{0.0};
        /// The motor's designation, without the count the table adds for more than one motor.
        std::string designation;
        /// MotorMount::getMotorCountIncludingAssemblyCopies().
        int    count{0};
        double averageThrust{0.0};
        double burnTime{0.0};
        double maxThrust{0.0};
        double totalImpulse{0.0};
        /// The average thrust over the stage mass's weight, of one motor.
        double thrustToWeight{0.0};
        /// The launch mass less the burnout mass, of one motor.
        double propellantMass{0.0};
        double diameter{0.0};
        double length{0.0};
    };

    /// The motor table's last row, of a configuration with more than one motor.
    struct MotorTotal
    {
        /// The last stage of the tree's walk: the one whose motors alone make thrustToWeight.
        int stage{-1};
        /// Every motor of the configuration, each mount's times its count; so are the sums.
        int    motorCount{0};
        double totalImpulse{0.0};
        double thrustToWeight{0.0};
        double propellantMass{0.0};
    };

    /// A flight configuration as the report prints it: the raw values behind its texts.
    struct Configuration
    {
        FlightConfigurationId id;
        /// The heading as it is printed.
        std::string heading;
        /// Nothing for a configuration without flight data.
        std::optional<FlightValues> flight;
        std::vector<MotorRow>       motors;
        /// Nothing unless the configuration has more than one motor.
        std::optional<MotorTotal> total;
    };

    /// The design report of @p document on pages of @p pageSize, its figure turned by
    /// @p rotation radians about the rocket's axis (the design view's rotation), with
    /// @p preferences' default Mach number, secondary stability switch and motor names, its
    /// texts measured by @p measurer (used only during the call) and its labels @p texts. The
    /// numbers are in the process-wide default units.
    ///
    /// Nothing of @p document changes, and no listener of it hears anything (the configurations'
    /// geometry caches aside).
    ///
    /// An Error (ErrorCode::INVALID_ARGUMENT) for a page that is not larger than iText's margins
    /// (72 points each way) or not finite, and for a rotation that is not finite.
    [[nodiscard]] static Result<DesignReport> create(const OpenRocketDocument& document,
                                                     const PageSize& pageSize, double rotation,
                                                     const Preferences&        preferences,
                                                     const ReportTextMeasurer& measurer,
                                                     const DesignReportTexts&  texts = {});

    // The comment is formatted by hand: the marker stays on one line, unbroken.
    // clang-format off
    /// The heading of a configuration named @p name: without the brackets around the whole name.
    /// A name whose first character is a '[' that its last character, a ']', closes loses the
    /// two (one of each: "[A8-3]" gives "A8-3", "[[x]]" gives "[x]"); any other name stays
    /// ("Test [calm]", "[A8-3] windy", and "[A8-3] [calm]", where two pairs stand side by side).
    ///
    /// OpenRocket bug (to be numbered): stripBrackets removes every bracket of a configuration's name
    ///
    /// OpenRocket removes every '[' and ']' wherever it stands (DesignReport.java:765-789, meant
    /// for the brackets of the default name "[{motors}]"): "Test [calm]" is printed "Test calm".
    // clang-format on
    [[nodiscard]] static std::string strippedOfBrackets(std::string_view name);

    /// The pages, each its items in the order they are drawn (PrintItem's frame: points from
    /// the page's top left corner, y down). At least one: the first holds the title, the figure
    /// and the six lines.
    [[nodiscard]] std::span<const std::vector<PrintItem>> pages() const noexcept { return m_pages; }

    /// The page the report is laid out on.
    [[nodiscard]] const PageSize& pageSize() const noexcept { return m_pageSize; }

    /// Where the figure is and how it is drawn. Its FIGURE item is on the first page when
    /// figure().drawn().
    [[nodiscard]] const DesignReportFigure& figure() const noexcept { return m_figure; }

    /// The mass, the stability, the CG and the CP of the six lines, and the carets.
    [[nodiscard]] const DesignReportPhysics& physics() const noexcept { return m_physics; }

    /// Rocket::getStageCount(), the second line's number.
    [[nodiscard]] int stageCount() const noexcept { return m_stageCount; }
    /// Whether the selected configuration has a motor in any stage: the mass's label.
    [[nodiscard]] bool hasMotors() const noexcept { return m_hasMotors; }

    /// The flight configurations, in the order they are printed.
    [[nodiscard]] const std::vector<Configuration>& configurations() const noexcept
    {
        return m_configurations;
    }

private:
    DesignReport() = default;

    PageSize                            m_pageSize;
    DesignReportFigure                  m_figure;
    DesignReportPhysics                 m_physics;
    int                                 m_stageCount{0};
    bool                                m_hasMotors{false};
    std::vector<Configuration>          m_configurations;
    std::vector<std::vector<PrintItem>> m_pages;
};

}  // namespace QtRocket
