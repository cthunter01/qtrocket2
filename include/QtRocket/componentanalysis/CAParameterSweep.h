#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class AerodynamicCalculator;
class CADomainDataType;
class CAParameters;
class Rocket;

/// A parameter sweep of the component analysis (OpenRocket's componentanalysis/CAParameterSweep):
/// the force analysis of a rocket's selected configuration at every value of one of the four
/// domain parameters (CADomainDataType: the wind direction, the angle of attack, the Mach number
/// or the roll rate) over a range, the other conditions those of the analysis' parameters
/// (CAParameters). The Plot / Export tab of the component analysis dialog plots and exports what
/// it gives. It is a pure force analysis without a simulation: synchronous, on the thread that
/// owns the rocket and the parameters (the GUI thread), as Java runs it on the event thread.
///
/// The values (generateSweepValues()): min + i * delta for every i from 0 to
/// floor((max - min) / delta + 1e-9) (stepping off min rather than accumulating the step, so that
/// rounding cannot drop the last value), each rounded half up to the decimals of the step
/// (determineScale(): those of |delta| without trailing zeros, from 0 to kMaxScale) through
/// BigDecimal, as JDK 17's BigDecimal.valueOf(value).setScale(scale, HALF_UP).doubleValue()
/// (tests/core/componentanalysis/CAParameterSweepTests.cpp compares 18 ranges with OpenRocket's
/// own sweep).
///
/// The data (sweep()): a CADataBranch named kBranchName with the domain type's column, and per
/// value a new row (CADataBranch::addPoint()) with the value in the domain column, then, from the
/// force analysis (AerodynamicCalculator::getForceAnalysis()) at a new FlightConditions of the
/// rocket's selected configuration with the parameters' angle of attack, wind direction, Mach
/// number and roll rate, the swept one replaced by the value, in this order (Java's):
/// - for every component of the analysis, in its order: the CP (CADataTypeId::CP_X; NaN for the
///   rocket when its CNa is below MathUtil::kEpsilon) and CNa; the pressure, base, friction,
///   per-instance and total CD when the forces' CD is not NaN; and for a fin set or an assembly
///   (the rocket, a stage, a booster or pod set) the roll forcing, roll damping and total roll
///   coefficients;
/// - for the rocket: its CP and CNa again (without the NaN rule) and its five CDs again; then the
///   roll coefficients as the sums over the fin sets of the analysis (ComponentKind's isFinSet():
///   a tube fin set is none, as TubeFinSet is no FinSet in Java).
/// A column is keyed by the component's id (CADataBranch), never by its pointer: the branch stays
/// good when the rocket changes afterwards. The running minimum and maximum of a column see every
/// value written to it, those written twice in a row too, as in Java.
///
/// Kept from OpenRocket (an inconsistency reported to the user, no bug number yet): the rocket's
/// roll columns are written twice per point, first with the rocket's own forces of the analysis
/// (which merge every component's, the tube fin sets' roll forcing and damping included), then
/// with the sums over the fin sets, which leave the tube fin sets out
/// (CAParameterSweep.java:151-155 and :178-193). So for a design with tube fins the rocket's roll
/// forcing, damping and total columns leave them out, unlike the rocket's row of the General tab's
/// Roll dynamics table and the columns of the stages ("Tube fin rocket", one stage: the rocket's
/// roll damping is 0 at every point, its stage's is not), and the column's running minimum and
/// maximum still hold the rocket's own values, which no point of the column shows (Infinity over a
/// Mach sweep from 0); OpenRocket's plot takes its axis bounds from them
/// (CAPlotConfiguration.java:91-95).
///
/// The total roll coefficient is the roll forcing coefficient less the roll damping coefficient,
/// as AerodynamicForces::getCroll() and the General tab's Roll dynamics table give it. OpenRocket
/// bug 129: Java's sweep adds the two (CAParameterSweep.java:154 and :192), so its plots and
/// exports flip the sign of the damping, which the calculators store positive
/// (TubeFinSetCalc.java:179: setCroll(force - damp)), against the table: at a roll rate of
/// 2 pi rad/s "A simple model rocket" has a Total Cl of -0.1275 in the table and +0.1275 in
/// OpenRocket's plot.
///
/// The parameters: OpenRocket bug 128. Java's sweep clones the parameters once, when it is made
/// (CAParameterSweep.java:28), which the Plot / Export tab does when the dialog opens
/// (ComponentAnalysisPlotExportPanel.java:76), and at the end of every sweep sets the swept
/// parameter of its clone to the initial value it is given (:60-61), the General tab's value of
/// that moment (ComponentAnalysisPlotExportPanel.java:320, :333-346). So a sweep runs at the
/// General tab's conditions of when the dialog opened, except for each parameter that an earlier
/// sweep swept, which is at the General tab's value of the end of that sweep: a change on the
/// General tab reaches the sweeps of the other parameters only after a sweep of the changed one
/// (while the export's "# Parameters" line prints the current values). And as the shallow clone
/// shares the listeners, every value of every sweep drives the design view
/// (CAParameters.java:144-150). Here every sweep() copies the parameters it is given, the live
/// ones, at its start (a copy has no connections, see CAParameters), sets the swept parameter on
/// that copy only and drops it at its end: the parameters themselves are never changed, nothing
/// connected to them hears of the sweep, and Java's reset of its clone to the initial value
/// afterwards has nothing to do.
///
/// The parameters, the calculator and the rocket must outlive the sweep; the parameters belong to
/// the rocket (the selected configuration is the rocket's). Not thread-safe: the rocket's thread.
///
/// Deviations from OpenRocket:
/// - sweep() returns an Error when the force analysis fails at a value (an active stage below two
///   inactive ones: BarrowmanCalculator::unsupportedStageSelectionText()), where Java dies of a
///   NullPointerException; the sweep stops there.
/// - sweep() takes no initial value of the swept parameter (Java's fifth argument, which resets
///   its clone after the sweep): see bug 128 above.
/// - generateSweepValues() gives no value for an infinite bound or step, where Java's BigDecimal
///   throws a NumberFormatException (or the loop runs out of memory); a count beyond the int range
///   saturates as Java's (int) cast does.
/// - Java's forces of a component can be null in its map (it then stores a CP and CNa of 0); a
///   ForceMap holds forces by value, so that case cannot occur. A null component in the force
///   analysis (none of the library's calculators makes one) throws BugError: a column is keyed by
///   the component's id.
class CAParameterSweep
{
public:
    /// The highest number of decimals the sweep values are rounded to (Java: MAX_SCALE).
    static constexpr std::int32_t kMaxScale = 10;

    /// The name of the branch sweep() returns (Java: "Parameter Sweep").
    static constexpr std::string_view kBranchName = "Parameter Sweep";

    /// A sweep of @p rocket's selected configuration with @p aerodynamicCalculator at the
    /// conditions of @p parameters as they are at each sweep() (see the class comment).
    CAParameterSweep(const CAParameters& parameters, AerodynamicCalculator& aerodynamicCalculator,
                     const Rocket& rocket) noexcept;

    /// The force analysis at every value of @p sweepParameter from @p min to @p max in steps of
    /// @p delta (generateSweepValues(); none for an empty range), the other conditions those of
    /// the parameters now (see the class comment). The parameters are left as they are.
    /// @return the branch, or the Error of the force analysis at the first value where it failed
    /// @throws BugError when the parameters are immutable (Java: IllegalStateException), or when
    ///         the force analysis holds a null component
    [[nodiscard]] Result<CADataBranch> sweep(const CADomainDataType& sweepParameter, double min,
                                             double max, double delta) const;

    /// The values of a sweep from @p min to @p max in steps of @p delta (Java's private
    /// generateSweepValues()): none when @p delta is not above 0 (NaN included), a bound is NaN,
    /// @p max is below @p min or a bound or the step is infinite; else min + i * delta for i from
    /// 0 to floor((max - min) / delta + 1e-9), each rounded to determineScale(delta) decimals.
    [[nodiscard]] static std::vector<double> generateSweepValues(double min, double max,
                                                                 double delta);

    /// The decimals the values of a sweep in steps of @p delta are rounded to (Java's private
    /// determineScale()): the scale of BigDecimal.valueOf(|delta|) without trailing zeros, clamped
    /// to 0 .. kMaxScale (0 for a @p delta of 0).
    /// @throws BugError for a @p delta that is NaN or infinite (Java: NumberFormatException)
    [[nodiscard]] static std::int32_t determineScale(double delta);

private:
    const CAParameters*    m_parameters;
    AerodynamicCalculator* m_aerodynamicCalculator;
    const Rocket*          m_rocket;
};

}  // namespace QtRocket
