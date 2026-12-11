#pragma once

#include <span>
#include <string>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

/// A domain parameter of the component analysis (OpenRocket's componentanalysis/CADomainDataType):
/// one of the flight conditions a parameter sweep runs over, the X axis of a component analysis
/// plot and the first column of its export. The four instances are CADataType::get() of
/// CADataTypeId::WIND_DIRECTION, AOA, MACH and ROLL_RATE, in the group DOMAIN_PARAMETER:
///
/// | type            | symbol | units       | min    | max   | step  | smallest step |
/// |-----------------|--------|-------------|--------|-------|-------|---------------|
/// | Wind direction  | d      | ANGLE       | 0      | 2 pi  | pi/30 | pi/1800       |
/// | Angle of attack | a      | ANGLE       | 0      | pi    | pi/30 | pi/1800       |
/// | Mach number     | M      | COEFFICIENT | 0      | 5     | 0.025 | 0.001         |
/// | Roll rate       | r      | ROLL        | -40 pi | 40 pi | pi    | pi/10         |
///
/// The range and step are the defaults of the sweep, constants here. OpenRocket bug 130: Java's
/// min, max and delta are fields of these static objects, which the Plot/Export tab's spinners
/// write (setMin(), setMax(), setDelta()) and then read back as the bounds of the next spinners
/// (ComponentAnalysisPlotExportPanel.java:255-257), so that a range the user narrowed can never
/// be widened again until OpenRocket restarts. Here the defaults never change, and a user's range
/// is a CADomainRange, bounded by them, which the dialog's session keeps.
class CADomainDataType final : public CADataType
{
public:
    /// The domain type @p id, one of WIND_DIRECTION, AOA, MACH and ROLL_RATE.
    /// @throws BugError when @p id names no domain type
    [[nodiscard]] static const CADomainDataType& get(CADataTypeId id);

    /// CADomainDataType.ALL_DOMAIN_TYPES, in its order: wind direction, Mach number, angle of
    /// attack, roll rate.
    [[nodiscard]] static std::span<const CADomainDataType* const> allDomainTypes();

    /// Only CADataType's registry calls this; use get().
    CADomainDataType(Passkey passkey, CADataTypeId id, std::string name, std::string typeDisplayKey,
                     std::string symbol, UnitGroupId units, double min, double max, double delta,
                     double minDelta, int typePriority);

    /// The lowest value of the default range, in SI units.
    [[nodiscard]] double getMin() const noexcept { return m_min; }
    /// The highest value of the default range.
    [[nodiscard]] double getMax() const noexcept { return m_max; }
    /// The default step of the sweep.
    [[nodiscard]] double getDelta() const noexcept { return m_delta; }
    /// The smallest step the user can choose.
    [[nodiscard]] double getMinDelta() const noexcept { return m_minDelta; }

private:
    double m_min;
    double m_max;
    double m_delta;
    double m_minDelta;
};

}  // namespace QtRocket
