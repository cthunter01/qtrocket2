#pragma once

#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class AerodynamicCalculator;
class CAParameters;
class FlightConditions;
class FlightConfiguration;
class MotorConfiguration;
class RocketComponent;

/// The three tables of the component analysis' General tab, Stability, Drag characteristics and
/// Roll dynamics, with the reference length and area and the warnings: what OpenRocket's
/// ComponentAnalysisGeneralPanel.stateChanged() computes (ComponentAnalysisGeneralPanel.java:
/// 635-749), without Swing, and its static helpers (isComponentSupportedIn*Table(),
/// getStabilityTableSources(), getComponentHierarchyDepth(): :754-800). The dialog computes them
/// whenever the rocket or a parameter changes; the values are copied out at once, and every row
/// keeps its component by id (RowComponent), never by pointer: the force analysis' map holds
/// pointers, and a TREE change or an undo replaces every component.
///
/// The computation (compute(), on a configuration, a calculator, the parameters, the Worst toggle
/// and the dialog's FlightConditions, which Java keeps in a field):
/// - the conditions get the parameters' angle of attack, wind direction, Mach number and roll rate
///   and the configuration's reference length and area (FlightConditions::setReference());
/// - with Worst on, the wind direction is the worst one (AerodynamicCalculator::getWorstCP() sets
///   it in the conditions). When it differs from the parameters' (beyond MathUtil::equals()),
///   Java sets it on its theta model, clamped to [0, 2 pi] (a change that leaves Worst on), and
///   computes again from the start with it, which gives the same worst direction: here the tables
///   are computed at once at that direction and worstTheta() gives the theta for the caller to
///   set on the parameters (which, computing again, gets the same tables and no worstTheta());
/// - MassCalculator::getCMAnalysis() and getForceAnalysis() of the configuration;
/// - the stability rows: the sources of getStabilityTableSources() (every component in tree
///   order, the rocket first, each active motor right after its mount), but those without a row
///   in the CM analysis (the components of inactive stages; a motor by its designation) and those
///   isComponentSupportedInStabilityTable() refuses. A component's row: its name ("Total
///   (Rocket)", kRocketTotalName, for the rocket), its hierarchy depth, the mass of one instance,
///   the aggregate mass and its CG (CMAnalysisEntry), and from its forces the CP (NaN for an
///   assembly whose CNa is below MathUtil::kEpsilon) and the CNa, or a CP and CNa of 0 when the
///   force analysis has no entry for it (a component that is not aerodynamic). A motor's row:
///   named after its designation, one level below its mount, with the CM analysis' row of its
///   designation (motors of one designation share it, as in Java) and a CP and CNa of 0;
/// - a drag row for each component with forces whose CD is not NaN that
///   isComponentSupportedInDragTable() takes, and a roll row for each that
///   isComponentSupportedInRollTable() takes, in the order of the stability rows (the rocket
///   first): the forces' pressure, base, friction, per-instance and total CD
///   (AerodynamicForces::getCD() and getCDTotal(), with the CD overrides), and the roll forcing,
///   roll damping and total roll coefficients (getCroll(): the forcing less the damping);
/// - the warnings of the force analysis (Java's list shows "No warnings." when there is none:
///   that text is the dialog's).
///
/// A selection of stages the force analysis cannot handle (an active stage below two inactive
/// ones; see BarrowmanCalculator) is no error here: OpenRocket bug 135. Java's stateChanged()
/// dies of a NullPointerException there (BarrowmanCalculator.java:80) when the dialog opens and at
/// every computation after (the probe ComponentAnalysisTablesProbe). Here the stability rows
/// keep their masses and CGs with no CP and no CNa (nullopt), there are no drag or roll rows, the
/// Error's text (BarrowmanCalculator::unsupportedStageSelectionText()) is a warning of its own
/// after those the analysis added, and forceAnalysisError() holds the Error. The worst wind
/// direction and the CM analysis work for such a selection.
///
/// Values are in SI units (kg, m); the dialog shows them in its units.
class ComponentAnalysisTables
{
public:
    /// The name of the rocket's rows, OpenRocket's English text for the key
    /// kRocketTotalNameKey ("ComponentAnalysisGeneralTab.TOTAL").
    static constexpr std::string_view kRocketTotalName    = "Total (Rocket)";
    static constexpr std::string_view kRocketTotalNameKey = "ComponentAnalysisGeneralTab.TOTAL";

    /// What a row shows in its Component column and what it leads to (Java's
    /// getComponentForRow(), getHierarchyDepthForRow() and the icon of ComponentIcons).
    struct RowComponent
    {
        /// The component's name (RocketComponent::getName()), kRocketTotalName for the rocket, or
        /// the motor's designation.
        std::string name;
        /// The component, nullopt for a motor (Java's getComponentForRow() gives null for it: a
        /// click on its row clears the selection).
        std::optional<Uuid> componentId;
        /// The component's kind (its icon), nullopt for a motor (no icon).
        std::optional<ComponentKind> kind;
        /// A mass component's type, whose icon it shows; nullopt for any other row.
        std::optional<MassComponent::MassComponentType> massComponentType;
        /// The number of the component's ancestors (getComponentHierarchyDepth()); a motor's is
        /// its mount's plus one.
        int hierarchyDepth{0};

        /// Whether the row is the rocket's ("Total (Rocket)").
        [[nodiscard]] bool isRocket() const noexcept { return kind == ComponentKind::ROCKET; }
        /// Whether the row is a motor's.
        [[nodiscard]] bool isMotor() const noexcept { return !componentId.has_value(); }
    };

    /// A row of the Stability table (Java's LongitudinalStabilityRow).
    struct StabilityRow
    {
        RowComponent component;
        /// The launch mass of one instance (kg).
        double eachMass{std::numeric_limits<double>::quiet_NaN()};
        /// The launch mass of all active instances (kg).
        double aggregateMass{std::numeric_limits<double>::quiet_NaN()};
        /// The CG of the aggregate mass along the rocket axis (m).
        double cg{std::numeric_limits<double>::quiet_NaN()};
        /// The CP along the rocket axis (m): NaN for an assembly without lift, nullopt when the
        /// force analysis failed (bug 135).
        std::optional<double> cp;
        /// CNa, nullopt when the force analysis failed.
        std::optional<double> cna;
    };

    /// A row of the Drag characteristics table: the forces' CDs (AerodynamicForces' getters).
    struct DragRow
    {
        RowComponent component;
        double       pressureCD{std::numeric_limits<double>::quiet_NaN()};
        double       baseCD{std::numeric_limits<double>::quiet_NaN()};
        double       frictionCD{std::numeric_limits<double>::quiet_NaN()};
        /// getCD(): the CD of one instance.
        double perInstanceCD{std::numeric_limits<double>::quiet_NaN()};
        /// getCDTotal(): the CD of one instance times the component's instance count.
        double totalCD{std::numeric_limits<double>::quiet_NaN()};
    };

    /// A row of the Roll dynamics table.
    struct RollRow
    {
        RowComponent component;
        double       rollForcing{std::numeric_limits<double>::quiet_NaN()};
        double       rollDamping{std::numeric_limits<double>::quiet_NaN()};
        /// getCroll(): the forcing less the damping.
        double totalRoll{std::numeric_limits<double>::quiet_NaN()};
    };

    /// A source of a stability row (Java: a RocketComponent or a MotorConfiguration in a
    /// List<Object>).
    using StabilityTableSource = std::variant<const RocketComponent*, const MotorConfiguration*>;

    /// Empty tables: no rows, no warnings, a reference length and area of 0 (what the dialog has
    /// before its first computation).
    ComponentAnalysisTables() = default;

    /// stateChanged(): the tables of @p configuration with @p calculator (which the dialog keeps
    /// for its cache) at the conditions of @p parameters, the wind direction the worst when
    /// @p worst (the Worst toggle). @p conditions are the dialog's (Java's field, made of the
    /// configuration when the dialog opens): they get the conditions computed with, the reference
    /// length and area included, as Java's do (the dialog shows the reference from them).
    /// @p parameters must be those of @p configuration's rocket. See the class comment.
    [[nodiscard]] static ComponentAnalysisTables compute(const FlightConfiguration& configuration,
                                                         AerodynamicCalculator&     calculator,
                                                         const CAParameters& parameters, bool worst,
                                                         FlightConditions& conditions);

    /// Whether @p component has a row in the Stability table: every component but an assembly
    /// without stability data (CADataType::isComponentRelevantForType() of CNa, which every
    /// assembly has).
    [[nodiscard]] static bool isComponentSupportedInStabilityTable(
        const RocketComponent& component);

    /// Whether the force analysis has drag data for @p component (relevance of the total CD: an
    /// aerodynamic component or an assembly).
    [[nodiscard]] static bool isComponentSupportedInDragTable(const RocketComponent& component);

    /// Whether the force analysis has roll data for @p component (relevance of the total roll
    /// coefficient: a fin set or an assembly).
    [[nodiscard]] static bool isComponentSupportedInRollTable(const RocketComponent& component);

    /// The sources of the Stability table: FlightConfiguration::getAllComponents() in tree order,
    /// each followed by the active motors (FlightConfiguration::getActiveMotors()) it is the mount
    /// of. The motor configurations are those of the configuration's list: valid until it changes
    /// (see FlightConfiguration::getAllMotors()); the components until the rocket's next change.
    [[nodiscard]] static std::vector<StabilityTableSource> getStabilityTableSources(
        const FlightConfiguration& configuration);

    /// The number of ancestors of @p component (0 for the rocket), by which a row is indented.
    [[nodiscard]] static int getComponentHierarchyDepth(const RocketComponent& component) noexcept;

    /// With Worst on, the theta the parameters are to take (the worst wind direction, in
    /// [0, 2 pi]) when it is not theirs (beyond MathUtil::equals()); else nullopt.
    [[nodiscard]] const std::optional<double>& worstTheta() const noexcept { return m_worstTheta; }

    /// The wind direction the tables were computed at (the conditions' theta).
    [[nodiscard]] double theta() const noexcept { return m_theta; }

    /// The reference length (m) and area (m^2) of the configuration.
    [[nodiscard]] double referenceLength() const noexcept { return m_referenceLength; }
    [[nodiscard]] double referenceArea() const noexcept { return m_referenceArea; }

    [[nodiscard]] const std::vector<StabilityRow>& stabilityRows() const noexcept
    {
        return m_stability;
    }
    [[nodiscard]] const std::vector<DragRow>& dragRows() const noexcept { return m_drag; }
    [[nodiscard]] const std::vector<RollRow>& rollRows() const noexcept { return m_roll; }

    /// The CD the Drag characteristics table gives every share of (Java's renderer: the first drag
    /// row's per-instance CD, the rocket's); NaN without drag rows.
    [[nodiscard]] double dragShareReference() const noexcept;

    /// The share of @p cd in the reference CD, in percent, as the Drag characteristics table's
    /// cells show it next to every CD but the per-instance one (Java: 100 * cd / totalCD; an
    /// infinity or NaN where Java's is).
    [[nodiscard]] double dragShare(double cd) const noexcept;

    /// The warnings of the force analysis, and the text of its Error last when it failed.
    [[nodiscard]] const WarningSet& warnings() const noexcept { return m_warnings; }

    /// The Error of the force analysis (bug 135), or nullopt when it succeeded.
    [[nodiscard]] const std::optional<Error>& forceAnalysisError() const noexcept
    {
        return m_forceAnalysisError;
    }

private:
    std::optional<double>     m_worstTheta;
    double                    m_theta{0.0};
    double                    m_referenceLength{0.0};
    double                    m_referenceArea{0.0};
    std::vector<StabilityRow> m_stability;
    std::vector<DragRow>      m_drag;
    std::vector<RollRow>      m_roll;
    WarningSet                m_warnings;
    std::optional<Error>      m_forceAnalysisError;
};

}  // namespace QtRocket
