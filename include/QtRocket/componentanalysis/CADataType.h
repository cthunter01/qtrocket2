#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

class CADomainDataType;
class FlightConfiguration;
class RocketComponent;

/// The component analysis' data types, OpenRocket's static CADataType and CADomainDataType fields
/// in their declaration order: the ten values of the analysis' tables, plots and exports
/// (CADataType.ALL_TYPES), then the four domain parameters a sweep runs over
/// (CADomainDataType's fields; CADomainDataType.ALL_DOMAIN_TYPES has another order).
/// CADataType::get() gives the process-wide instance of each.
enum class CADataTypeId
{
    CP_X,                      ///< "CP": the centre of pressure
    CNA,                       ///< "CNa": the normal force coefficient derivative (Java: CNa)
    PRESSURE_CD,               ///< "CD,pressure"
    BASE_CD,                   ///< "CD,base"
    FRICTION_CD,               ///< "CD,friction"
    PER_INSTANCE_CD,           ///< "CD,instance"
    TOTAL_CD,                  ///< "CD,total"
    ROLL_FORCING_COEFFICIENT,  ///< "Clf"
    ROLL_DAMPING_COEFFICIENT,  ///< "Cld"
    TOTAL_ROLL_COEFFICIENT,    ///< "Cl,tot"
    WIND_DIRECTION,            ///< "d", a CADomainDataType
    AOA,                       ///< "a", a CADomainDataType
    MACH,                      ///< "M", a CADomainDataType
    ROLL_RATE,                 ///< "r", a CADomainDataType
};

/// The number of CADataTypeIds: the ten types of ALL_TYPES and the four domain types.
inline constexpr std::size_t kCADataTypeCount = 14;

/// A kind of value the component analysis computes per component (OpenRocket's
/// componentanalysis/CADataType): a name, a symbol, the unit group its values are shown in, and
/// the group and priority that order it among the others. The domain parameters a sweep runs over
/// are CADomainDataTypes, which derive from it as in Java.
///
/// Identity: the 14 types are process-wide objects, made on first use (thread-safely) and never
/// destroyed, reached through get() (Java's static fields); no other CADataType can be made (Java's
/// constructor is protected, and only CADomainDataType derives from it). So a reference or pointer
/// to one stays valid for the whole process, and two types are equal (equals(), ignoring case as
/// in Java) exactly when they are the same object. DataBranch<CADataType> keys its columns by them
/// (CADataBranch).
///
/// Names: getName() is the English name OpenRocket shows, its messages.properties text with the
/// HTML it holds ("<html>Total C<sub>D</sub>"; CNa's name is the literal of CADataType.java,
/// "<html>C<sub>N<sub>" + Chars.ALPHA + "</sub></sub>", the Greek letter alpha U+03B1 in UTF-8);
/// getDisplayKey() is the translation key it comes from, empty for CNa. Where Java strips the HTML
/// (combo boxes, plot labels, legends, CSV) the caller does (Strings::removeHtmlTags()).
///
/// isComponentRelevantForType() and calculateComponentsForType() are Java's statics. Java's
/// Groupable and Comparable interfaces are getGroup() and compareTo().
class CADataType : public DataType
{
protected:
    /// Only CADataType's registry makes types, so that the 14 are the only ones.
    struct Passkey
    {
        explicit Passkey() = default;
    };

public:
    /// The type @p id (Java: CADataType.CP_X, ..., CADomainDataType.MACH, ...); the domain types
    /// are CADomainDataTypes (CADomainDataType::get() gives them as such).
    /// @throws BugError when @p id is not one of the enumerators
    [[nodiscard]] static const CADataType& get(CADataTypeId id);

    /// CADataType.ALL_TYPES: the ten types that are no domain type, in declaration order (CP_X to
    /// TOTAL_ROLL_COEFFICIENT).
    [[nodiscard]] static std::span<const CADataType* const> allTypes();

    /// Only the registry calls this (see Passkey); use get().
    CADataType(Passkey passkey, CADataTypeId id, std::string name, std::string typeDisplayKey,
               std::string symbol, UnitGroupId units, CADataTypeGroup group, int typePriority);

    ~CADataType() override                   = default;
    CADataType(const CADataType&)            = delete;
    CADataType& operator=(const CADataType&) = delete;
    CADataType(CADataType&&)                 = delete;
    CADataType& operator=(CADataType&&)      = delete;

    /// The English name, with Java's HTML (see the class comment).
    [[nodiscard]] const std::string& getName() const override { return m_name; }
    [[nodiscard]] const std::string& getSymbol() const override { return m_symbol; }
    [[nodiscard]] const UnitGroup&   getUnitGroup() const override;
    /// The id of the process-wide unit group getUnitGroup() is.
    [[nodiscard]] UnitGroupId getUnitGroupId() const noexcept { return m_units; }

    [[nodiscard]] CADataTypeId getId() const noexcept { return m_id; }

    /// The translation key of the name ("ComponentAnalysisGeneralTab.dragTableModel.Col.total"),
    /// empty for CNa, whose name Java does not translate.
    [[nodiscard]] const std::string& getDisplayKey() const noexcept { return m_displayKey; }

    [[nodiscard]] CADataTypeGroup getGroup() const noexcept { return m_group; }
    /// The priority within the group.
    [[nodiscard]] int getPriority() const noexcept { return m_priority; }

    /// CADataType.toString: the name.
    [[nodiscard]] const std::string& toString() const noexcept { return m_name; }

    /// Whether the type is a domain type (Java: instanceof CADomainDataType).
    [[nodiscard]] bool isDomainType() const noexcept { return asDomainType() != nullptr; }
    /// The type as the CADomainDataType it is, or null for the ten others.
    [[nodiscard]] const CADomainDataType* asDomainType() const noexcept;

    /// CADataType.equals: the names are equal ignoring case (String.compareToIgnoreCase, here
    /// Strings::javaEqualsIgnoreCase). As the 14 names differ, only a type equals itself.
    [[nodiscard]] bool equals(const CADataType& other) const noexcept;

    /// CADataType.hashCode: the String.hashCode of the name lower-cased
    /// (toLowerCase(Locale.ENGLISH), which for these names is Strings::javaCaseFold()).
    [[nodiscard]] int hashCode() const noexcept { return m_hashCode; }

    /// CADataType.compareTo: by group (compareTo(CADataTypeGroup, CADataTypeGroup)), then by the
    /// difference of the priorities. The domain types sort first.
    [[nodiscard]] int compareTo(const CADataType& other) const noexcept;

    /// CADataType.isComponentRelevantForType: whether the analysis has values of @p type for
    /// @p component. The stability and drag types: an aerodynamic component
    /// (RocketComponent::isAerodynamic()) or a ComponentAssembly (the rocket, a stage, a booster
    /// set or a pod set, whose values the force analysis aggregates); the roll types: a FinSet or
    /// a ComponentAssembly (a TubeFinSet is no FinSet); the domain types: none.
    [[nodiscard]] static bool isComponentRelevantForType(const RocketComponent& component,
                                                         const CADataType&      type);

    /// CADataType.calculateComponentsForType: the components of
    /// FlightConfiguration::getAllActiveComponents() (the rocket first, then every component of
    /// the active stages in pre-order) that @p type is relevant for, in that order. The pointers
    /// are valid until the rocket's next change: the analyses keep component ids (a TREE or UNDO
    /// change replaces every component).
    [[nodiscard]] static std::vector<RocketComponent*> calculateComponentsForType(
        const FlightConfiguration& configuration, const CADataType& type);

private:
    struct Registry;
    [[nodiscard]] static const Registry& registry();

    CADataTypeId    m_id;
    std::string     m_name;
    std::string     m_displayKey;
    std::string     m_symbol;
    UnitGroupId     m_units;
    CADataTypeGroup m_group;
    int             m_priority;
    int             m_hashCode;
};

}  // namespace QtRocket
