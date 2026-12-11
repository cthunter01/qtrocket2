#include "QtRocket/componentanalysis/CADataType.h"

#include <array>
#include <cstddef>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/rocket/ComponentAssembly.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Chars.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The number of types of ALL_TYPES: those before the domain types.
constexpr std::size_t kAllTypesCount = 10;

[[nodiscard]] std::size_t indexOf(CADataTypeId id)
{
    const auto index = static_cast<std::size_t>(id);
    if (index >= kCADataTypeCount)
    {
        bug("Unknown component analysis data type id");
    }
    return index;
}

}  // namespace

/// Owns the 14 types, in the order of CADataTypeId.
struct CADataType::Registry
{
    Registry();

    std::array<std::unique_ptr<CADataType>, kCADataTypeCount> types;
    /// ALL_TYPES.
    std::array<const CADataType*, kAllTypesCount> all{};

private:
    /// A type of ALL_TYPES, with the English text of its name (CADataType.java's constructor
    /// arguments).
    void add(CADataTypeId id, std::string name, std::string key, std::string symbol,
             UnitGroupId units, CADataTypeGroup group, int typePriority)
    {
        types.at(indexOf(id)) =
            std::make_unique<CADataType>(Passkey{}, id, std::move(name), std::move(key),
                                         std::move(symbol), units, group, typePriority);
    }

    /// A domain type (CADomainDataType.java's constructor arguments).
    void addDomain(CADataTypeId id, std::string name, std::string key, std::string symbol,
                   UnitGroupId units, double min, double max, double delta, double minDelta,
                   int typePriority)
    {
        types.at(indexOf(id)) = std::make_unique<CADomainDataType>(
            Passkey{}, id, std::move(name), std::move(key), std::move(symbol), units, min, max,
            delta, minDelta, typePriority);
    }
};

CADataType::Registry::Registry()
{
    using std::numbers::pi;
    //// Stability
    add(CADataTypeId::CP_X, "CP", "ComponentAnalysisGeneralTab.TabStability.Col.CP", "CP",
        UnitGroupId::LENGTH, CADataTypeGroup::STABILITY, 10);
    add(CADataTypeId::CNA,
        std::string("<html>C<sub>N<sub>").append(Chars::kAlpha).append("</sub></sub>"), "", "CNa",
        UnitGroupId::NONE, CADataTypeGroup::STABILITY, 11);
    //// Drag
    add(CADataTypeId::PRESSURE_CD, "<html>Pressure C<sub>D</sub>",
        "ComponentAnalysisGeneralTab.dragTableModel.Col.Pressure", "CD,pressure", UnitGroupId::NONE,
        CADataTypeGroup::DRAG, 20);
    add(CADataTypeId::BASE_CD, "<html>Base C<sub>D</sub>",
        "ComponentAnalysisGeneralTab.dragTableModel.Col.Base", "CD,base", UnitGroupId::NONE,
        CADataTypeGroup::DRAG, 21);
    add(CADataTypeId::FRICTION_CD, "<html>Friction C<sub>D</sub>",
        "ComponentAnalysisGeneralTab.dragTableModel.Col.friction", "CD,friction", UnitGroupId::NONE,
        CADataTypeGroup::DRAG, 22);
    add(CADataTypeId::PER_INSTANCE_CD, "<html>Per instance C<sub>D</sub>",
        "ComponentAnalysisGeneralTab.dragTableModel.Col.perInstance", "CD,instance",
        UnitGroupId::NONE, CADataTypeGroup::DRAG, 23);
    add(CADataTypeId::TOTAL_CD, "<html>Total C<sub>D</sub>",
        "ComponentAnalysisGeneralTab.dragTableModel.Col.total", "CD,total", UnitGroupId::NONE,
        CADataTypeGroup::DRAG, 24);
    //// Roll
    add(CADataTypeId::ROLL_FORCING_COEFFICIENT, "Roll forcing coefficient",
        "ComponentAnalysisGeneralTab.rollTableModel.Col.rollforc", "Clf", UnitGroupId::NONE,
        CADataTypeGroup::ROLL, 30);
    add(CADataTypeId::ROLL_DAMPING_COEFFICIENT, "Roll damping coefficient",
        "ComponentAnalysisGeneralTab.rollTableModel.Col.rolldamp", "Cld", UnitGroupId::NONE,
        CADataTypeGroup::ROLL, 31);
    add(CADataTypeId::TOTAL_ROLL_COEFFICIENT, "<html>Total C<sub>l</sub>",
        "ComponentAnalysisGeneralTab.rollTableModel.Col.total", "Cl,tot", UnitGroupId::NONE,
        CADataTypeGroup::ROLL, 32);
    //// Domain parameters (CADomainDataType.java:15-23)
    addDomain(CADataTypeId::WIND_DIRECTION, "Wind direction", "CADomainDataType.lbl.winddir", "d",
              UnitGroupId::ANGLE, 0.0, 2 * pi, pi / 30, pi / 1800, 0);
    addDomain(CADataTypeId::AOA, "Angle of attack", "CADomainDataType.lbl.angleofattack", "a",
              UnitGroupId::ANGLE, 0.0, pi, pi / 30, pi / 1800, 1);
    addDomain(CADataTypeId::MACH, "Mach number", "CADomainDataType.lbl.machnumber", "M",
              UnitGroupId::COEFFICIENT, 0, 5.0, 0.025, 0.001, 2);
    // Java: -20 * 2 * Math.PI, the int -40 times pi.
    addDomain(CADataTypeId::ROLL_RATE, "Roll rate", "CADomainDataType.lbl.rollrate", "r",
              UnitGroupId::ROLL, -20 * 2 * pi, 20 * 2 * pi, pi, pi / 10, 3);

    for (std::size_t i = 0; i < kAllTypesCount; ++i)
    {
        all.at(i) = types.at(i).get();
    }
}

const CADataType::Registry& CADataType::registry()
{
    // Never destroyed, as OpenRocket's static types are not: a type stays valid during static
    // destruction and on threads still running at exit. (A static pointer keeps it reachable, so
    // LeakSanitizer does not report it.)
    static const Registry* const kRegistry = std::make_unique<Registry>().release();
    return *kRegistry;
}

const CADataType& CADataType::get(CADataTypeId id)
{
    return *registry().types.at(indexOf(id));
}

std::span<const CADataType* const> CADataType::allTypes()
{
    return registry().all;
}

CADataType::CADataType(Passkey /*passkey*/, CADataTypeId id, std::string name,
                       std::string typeDisplayKey, std::string symbol, UnitGroupId units,
                       CADataTypeGroup group, int typePriority)
  : m_id(id),
    m_name(std::move(name)),
    m_displayKey(std::move(typeDisplayKey)),
    m_symbol(std::move(symbol)),
    m_units(units),
    m_group(group),
    m_priority(typePriority),
    m_hashCode(Strings::javaHashCode(Strings::javaCaseFold(m_name)))
{
}

const UnitGroup& CADataType::getUnitGroup() const
{
    return unitGroup(m_units);
}

const CADomainDataType* CADataType::asDomainType() const noexcept
{
    return dynamic_cast<const CADomainDataType*>(this);
}

bool CADataType::equals(const CADataType& other) const noexcept
{
    return Strings::javaEqualsIgnoreCase(m_name, other.m_name);
}

int CADataType::compareTo(const CADataType& other) const noexcept
{
    const int groupCompare = QtRocket::compareTo(m_group, other.m_group);
    if (groupCompare != 0)
    {
        return groupCompare;
    }
    return m_priority - other.m_priority;
}

bool CADataType::isComponentRelevantForType(const RocketComponent& component,
                                            const CADataType&      type)
{
    // Aerodynamic calculations provide aggregate forces for component assemblies, including
    // stages and the entire rocket.
    const bool assembly = dynamic_cast<const ComponentAssembly*>(&component) != nullptr;
    switch (type.getId())
    {
        case CADataTypeId::CP_X:
        case CADataTypeId::CNA:
        case CADataTypeId::PRESSURE_CD:
        case CADataTypeId::BASE_CD:
        case CADataTypeId::FRICTION_CD:
        case CADataTypeId::PER_INSTANCE_CD:
        case CADataTypeId::TOTAL_CD:
            return component.isAerodynamic() || assembly;
        case CADataTypeId::ROLL_FORCING_COEFFICIENT:
        case CADataTypeId::ROLL_DAMPING_COEFFICIENT:
        case CADataTypeId::TOTAL_ROLL_COEFFICIENT:
            return dynamic_cast<const FinSet*>(&component) != nullptr || assembly;
        case CADataTypeId::WIND_DIRECTION:
        case CADataTypeId::AOA:
        case CADataTypeId::MACH:
        case CADataTypeId::ROLL_RATE:
            return false;
    }
    return false;
}

std::vector<RocketComponent*> CADataType::calculateComponentsForType(
    const FlightConfiguration& configuration, const CADataType& type)
{
    // All components in the rocket, but those the given CADataType is not relevant for
    std::vector<RocketComponent*> components = configuration.getAllActiveComponents();
    std::erase_if(components, [&type](const RocketComponent* const component) {
        return !isComponentRelevantForType(*component, type);
    });
    return components;
}

}  // namespace QtRocket
