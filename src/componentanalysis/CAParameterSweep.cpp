#include "QtRocket/componentanalysis/CAParameterSweep.h"

#include <cmath>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/aero/AerodynamicCalculator.h"
#include "QtRocket/aero/AerodynamicForces.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/aero/ForceMap.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BigDecimal.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

[[nodiscard]] const CADataType& typeOf(CADataTypeId id)
{
    return CADataType::get(id);
}

/// Java's setParameterValue(): the swept parameter of @p parameters set to @p value.
void setParameterValue(CAParameters& parameters, const CADomainDataType& parameterType,
                       double value)
{
    switch (parameterType.getId())
    {
        case CADataTypeId::MACH:
            parameters.setMach(value);
            return;
        case CADataTypeId::AOA:
            parameters.setAOA(value);
            return;
        case CADataTypeId::ROLL_RATE:
            parameters.setRollRate(value);
            return;
        case CADataTypeId::WIND_DIRECTION:
            parameters.setTheta(value);
            return;
        default:
            break;
    }
    // Java: IllegalArgumentException; a CADomainDataType is one of the four.
    QTROCKET_UNREACHABLE();
}

/// Java's createFlightConditions(): new conditions of @p rocket's selected configuration at the
/// conditions of @p parameters.
[[nodiscard]] FlightConditions createFlightConditions(const Rocket&       rocket,
                                                      const CAParameters& parameters)
{
    FlightConditions conditions(rocket.getSelectedConfiguration());
    conditions.setAOA(parameters.getAOA());
    conditions.setTheta(parameters.getTheta());
    conditions.setMach(parameters.getMach());
    conditions.setRollRate(parameters.getRollRate());
    return conditions;
}

/// The component of an entry of the force analysis, which a column is keyed by.
[[nodiscard]] const RocketComponent& componentOf(const ForceMap::Entry& entry)
{
    QTROCKET_ASSERT(entry.first != nullptr);
    return *entry.first;
}

/// Java's addComponentData(): the values of every component of the force analysis.
void addComponentData(CADataBranch& branch, const ForceMap& aeroData)
{
    for (const ForceMap::Entry& entry : aeroData)
    {
        const RocketComponent&   component = componentOf(entry);
        const AerodynamicForces& forces    = entry.second;
        const Uuid&              id        = component.getId();

        // (Java's null forces, a CP and CNa of 0, cannot occur: a ForceMap holds forces.)
        const Coordinate cp = forces.getCP();
        const double     cpx =
            (component.kind() == ComponentKind::ROCKET && cp.weight < MathUtil::kEpsilon)
                ? std::numeric_limits<double>::quiet_NaN()
                : cp.x;
        branch.setValue(typeOf(CADataTypeId::CP_X), id, cpx);
        branch.setValue(typeOf(CADataTypeId::CNA), id, cp.weight);

        if (!std::isnan(forces.getCD()))
        {
            branch.setValue(typeOf(CADataTypeId::PRESSURE_CD), id, forces.getPressureCD());
            branch.setValue(typeOf(CADataTypeId::BASE_CD), id, forces.getBaseCD());
            branch.setValue(typeOf(CADataTypeId::FRICTION_CD), id, forces.getFrictionCD());
            branch.setValue(typeOf(CADataTypeId::PER_INSTANCE_CD), id, forces.getCD());
            branch.setValue(typeOf(CADataTypeId::TOTAL_CD), id, forces.getCDTotal());
        }

        // Force analysis aggregates roll values for assemblies, so stages and the rocket can be
        // plotted alongside individual fin sets.
        if (isFinSet(component.kind()) || isAssembly(component.kind()))
        {
            branch.setValue(typeOf(CADataTypeId::ROLL_FORCING_COEFFICIENT), id,
                            forces.getCrollForce());
            branch.setValue(typeOf(CADataTypeId::ROLL_DAMPING_COEFFICIENT), id,
                            forces.getCrollDamp());
            // OpenRocket bug 129: the damping is taken off, as getCroll() has it (Java adds it).
            branch.setValue(typeOf(CADataTypeId::TOTAL_ROLL_COEFFICIENT), id,
                            forces.getCrollForce() - forces.getCrollDamp());
        }
    }
}

/// Java's addStabilityData(): the rocket's CP and CNa.
void addStabilityData(CADataBranch& branch, const ForceMap& aeroData, const Rocket& rocket)
{
    const AerodynamicForces* const totalForces = aeroData.get(&rocket);
    if (totalForces != nullptr)
    {
        const Coordinate cp = totalForces->getCP();
        branch.setValue(typeOf(CADataTypeId::CP_X), rocket.getId(), cp.x);
        branch.setValue(typeOf(CADataTypeId::CNA), rocket.getId(), cp.weight);
    }
}

/// Java's addDragData(): the rocket's CDs.
void addDragData(CADataBranch& branch, const ForceMap& aeroData, const Rocket& rocket)
{
    const AerodynamicForces* const totalForces = aeroData.get(&rocket);
    if (totalForces != nullptr)
    {
        const Uuid& id = rocket.getId();
        branch.setValue(typeOf(CADataTypeId::PRESSURE_CD), id, totalForces->getPressureCD());
        branch.setValue(typeOf(CADataTypeId::BASE_CD), id, totalForces->getBaseCD());
        branch.setValue(typeOf(CADataTypeId::FRICTION_CD), id, totalForces->getFrictionCD());
        branch.setValue(typeOf(CADataTypeId::PER_INSTANCE_CD), id, totalForces->getCD());
        branch.setValue(typeOf(CADataTypeId::TOTAL_CD), id, totalForces->getCDTotal());
    }
}

/// Java's addRollData(): the rocket's roll coefficients, the sums over the fin sets.
///
/// Kept from OpenRocket (reported to the user, no bug number yet): a tube fin set is no fin set
/// (Java's `instanceof FinSet`, isFinSet() here), so the sums leave its roll forcing and damping
/// out, and they overwrite the rocket's own forces that addComponentData() wrote just before,
/// which include them (the column's running minimum and maximum keep those): for a design with
/// tube fins the rocket's roll columns differ from its stage's and from the General tab's Roll
/// dynamics table. See the class comment.
void addRollData(CADataBranch& branch, const ForceMap& aeroData, const Rocket& rocket)
{
    double totalRollForce   = 0;
    double totalRollDamping = 0;

    for (const ForceMap::Entry& entry : aeroData)
    {
        if (isFinSet(componentOf(entry).kind()))
        {
            totalRollForce += entry.second.getCrollForce();
            totalRollDamping += entry.second.getCrollDamp();
        }
    }

    const Uuid& id = rocket.getId();
    branch.setValue(typeOf(CADataTypeId::ROLL_FORCING_COEFFICIENT), id, totalRollForce);
    branch.setValue(typeOf(CADataTypeId::ROLL_DAMPING_COEFFICIENT), id, totalRollDamping);
    // OpenRocket bug 129: the damping is taken off, as getCroll() has it (Java adds it).
    branch.setValue(typeOf(CADataTypeId::TOTAL_ROLL_COEFFICIENT), id,
                    totalRollForce - totalRollDamping);
}

}  // namespace

CAParameterSweep::CAParameterSweep(const CAParameters&    parameters,
                                   AerodynamicCalculator& aerodynamicCalculator,
                                   const Rocket&          rocket) noexcept
  : m_parameters(&parameters), m_aerodynamicCalculator(&aerodynamicCalculator), m_rocket(&rocket)
{
}

Result<CADataBranch> CAParameterSweep::sweep(const CADomainDataType& sweepParameter, double min,
                                             double max, double delta) const
{
    const std::vector<double> sweepValues = generateSweepValues(min, max, delta);
    CADataBranch              dataBranch{std::string(kBranchName)};
    dataBranch.addType(sweepParameter);

    // OpenRocket bug 128: a copy of the parameters as they are now, without their connections
    // (Java clones them once, when the sweep is made, and the clone shares the listeners).
    CAParameters parameters(*m_parameters);
    for (const double value : sweepValues)
    {
        setParameterValue(parameters, sweepParameter, value);
        const FlightConditions conditions = createFlightConditions(*m_rocket, parameters);
        WarningSet             warnings;
        Result<ForceMap>       aeroData = m_aerodynamicCalculator->getForceAnalysis(
            m_rocket->getSelectedConfiguration(), conditions, &warnings);
        if (!aeroData)
        {
            return std::unexpected(std::move(aeroData.error()));
        }

        dataBranch.addPoint();
        dataBranch.setDomainValue(sweepParameter, value);

        addComponentData(dataBranch, *aeroData);
        addStabilityData(dataBranch, *aeroData, *m_rocket);
        addDragData(dataBranch, *aeroData, *m_rocket);
        addRollData(dataBranch, *aeroData, *m_rocket);
    }
    return dataBranch;
}

std::vector<double> CAParameterSweep::generateSweepValues(double min, double max, double delta)
{
    std::vector<double> values;
    if (!(delta > 0) || std::isnan(min) || std::isnan(max) || max < min)
    {
        return values;
    }
    // Java's BigDecimal throws for an infinite value (or the loop runs out of memory).
    if (!std::isfinite(min) || !std::isfinite(max) || !std::isfinite(delta))
    {
        return values;
    }

    const std::int32_t scale = determineScale(delta);

    // Step off min rather than accumulating delta, so that rounding error cannot build up over
    // the sweep and drop the last value.
    const int steps = MathUtil::javaIntCast(std::floor(((max - min) / delta) + 1.0e-9));
    for (int i = 0; i <= steps; i++)
    {
        const double                    value = min + (static_cast<double>(i) * delta);
        const std::optional<BigDecimal> exact = BigDecimal::valueOfDouble(value);
        QTROCKET_ASSERT(exact.has_value());
        values.push_back(exact->setScale(scale, BigDecimal::RoundingMode::HALF_UP).doubleValue());
    }
    return values;
}

std::int32_t CAParameterSweep::determineScale(double delta)
{
    const std::optional<BigDecimal> exact = BigDecimal::valueOfDouble(std::abs(delta));
    if (!exact)
    {
        bug("The step of a parameter sweep must be finite");
    }
    // The scale of a value of valueOfDouble() without its trailing zeros stays within the range of
    // an int (stripTrailingZeros() gives nullopt only beyond it).
    const std::optional<BigDecimal> stripped = exact->stripTrailingZeros();
    QTROCKET_ASSERT(stripped.has_value());
    return MathUtil::clamp(stripped->scale(), 0, kMaxScale);
}

}  // namespace QtRocket
