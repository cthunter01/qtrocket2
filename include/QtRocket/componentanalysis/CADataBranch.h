#pragma once

#include <cstddef>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <source_location>
#include <string>
#include <unordered_map>
#include <vector>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/simulation/DataBranch.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class CADomainDataType;

/// The data of a component analysis sweep (OpenRocket's componentanalysis/CADataBranch): a
/// DataBranch<CADataType> whose domain types (CADomainDataType, the swept parameter) have the
/// branch's own columns, and whose other types have a column per component, with a running
/// minimum and maximum each. Every column, the components' included, has a value in every row:
/// addPoint() opens a row of NaN in all of them.
///
/// Components: the columns are keyed by component id (Java keys them by the RocketComponent, whose
/// equals() and hashCode() compare its class and id), never by a pointer: the force analysis' map
/// holds pointers, and an undo replaces every component, so the analyses keep ids and copied
/// values. Ids are unique within a rocket, so leaving the class out changes nothing.
///
/// A component the branch has no column for (one removed from the design or made inactive after
/// the choice of components) gives what Java gives for a type the branch lacks: an empty column
/// (get()), no copy (getClone()) and NaN (getLast(), getMinimum(), getMaximum()), never a crash.
/// That is OpenRocket bug 132's core part: Java's plot reads such a column by index and its export
/// dereferences the missing copy (CAPlot.java:226-233, CSVExport.java:229-233).
///
/// The base class' columns: a type that is no domain type also gets a column of the base class
/// (all NaN, as in Java, where it exists so that getTypes() lists the type); the base class'
/// get(), getView(), getByIndex(), getLast(), getMinimum(), getMaximum() and setValue() of one
/// type stay reachable as in Java. addType() and addPoint() override the base class' (Java's
/// overrides; DataBranch.h).
///
/// Immutability and the ModId as in DataBranch: every change checks mutability first, raised at
/// the caller, and draws a new ModId. A copy keeps the component columns.
///
/// Programming errors throw BugError where Java throws IllegalArgumentException: setValue() of a
/// domain type with a component, an index beyond the last row.
class CADataBranch final : public DataBranch<CADataType>
{
public:
    /// A branch without types (Java: CADataBranch(String) with no types); a sweep adds its domain
    /// type and then sets the values.
    explicit CADataBranch(std::string name);

    /// A branch with @p types added in that order through addType() (Java: CADataBranch(String,
    /// CADataType...)): CADataBranch("b", {cpX, mach}).
    CADataBranch(std::string                                                     name,
                 std::initializer_list<std::reference_wrapper<const CADataType>> types);

    using DataBranch<CADataType>::get;
    using DataBranch<CADataType>::getByIndex;
    using DataBranch<CADataType>::getLast;
    using DataBranch<CADataType>::getMaximum;
    using DataBranch<CADataType>::getMinimum;
    using DataBranch<CADataType>::setValue;

    /// Adds the base class' column for @p type, NaN in every existing row, and for a type that is
    /// no domain type an empty set of component columns.
    /// @throws BugError when the branch is immutable or already has the type
    void addType(const CADataType&    type,
                 std::source_location where = std::source_location::current()) override;

    /// Opens a new row: NaN in every column of the base class and of the components.
    /// @throws BugError when the branch is immutable
    void addPoint(std::source_location where = std::source_location::current()) override;

    /// Writes @p value to the last row of the column of @p type and the component @p componentId,
    /// adding the type (addType()) and the column (NaN in every earlier row) when the branch has
    /// neither yet, and updates the column's minimum and maximum as DataBranch does. Before the
    /// first addPoint() no value is written, but the minimum and maximum are updated.
    /// @throws BugError when the branch is immutable or @p type is a domain type ("Use
    ///         setDomainValue for CADomainDataType")
    void setValue(const CADataType& type, const Uuid& componentId, double value,
                  std::source_location where = std::source_location::current());

    /// Writes @p value of the domain type @p domainType to the last row (the base class'
    /// setValue()).
    /// @throws BugError when the branch is immutable
    void setDomainValue(const CADomainDataType& domainType, double value,
                        std::source_location where = std::source_location::current());

    /// A copy of the values of @p type and @p componentId, or nullopt when the branch has no such
    /// column (Java: getClone(), null). For a domain type, the base class' get() (the component is
    /// not looked at).
    [[nodiscard]] std::optional<std::vector<double>> getClone(const CADataType& type,
                                                              const Uuid&       componentId) const;

    /// The values of @p type and @p componentId themselves, read-only, or an empty column when the
    /// branch has no such column (Java: get(type, component), an unmodifiable view or the empty
    /// list). For a domain type, the base class' column (Java: getView(type)), or an empty column
    /// where Java's is null. A column the branch has is live: it grows with addPoint() and changes
    /// with setValue(), and stays at its address while the branch lives, even when other columns
    /// are added, until another branch is assigned to this one; the empty column stays empty.
    [[nodiscard]] const std::vector<double>& get(const CADataType& type,
                                                 const Uuid&       componentId) const;

    /// The value of @p type and @p componentId in row @p index, or nullopt when the branch has no
    /// such column (Java: getByIndex(type, component, index)). For a domain type, the base class'
    /// getByIndex().
    /// @throws BugError when @p index is not below getLength() (checked first, as in Java)
    [[nodiscard]] std::optional<double> getByIndex(const CADataType& type, const Uuid& componentId,
                                                   std::size_t index) const;

    /// The value of @p type and @p componentId in the last row, or NaN when the branch has no
    /// such column or no rows. For a domain type, the base class' getLast().
    [[nodiscard]] double getLast(const CADataType& type, const Uuid& componentId) const;

    /// The smallest value set for @p type and @p componentId, or NaN when none was. For a domain
    /// type, the base class' getMinimum().
    [[nodiscard]] double getMinimum(const CADataType& type, const Uuid& componentId) const;

    /// The largest value set for @p type and @p componentId, or NaN when none was. For a domain
    /// type, the base class' getMaximum().
    [[nodiscard]] double getMaximum(const CADataType& type, const Uuid& componentId) const;

private:
    /// A column of one component.
    struct ComponentColumn
    {
        std::vector<double> values;
        double              minimum{std::numeric_limits<double>::quiet_NaN()};
        double              maximum{std::numeric_limits<double>::quiet_NaN()};
    };

    /// The component columns of one type, by component id. A node container, so that a column
    /// keeps its address when others are added.
    using TypeColumns = std::unordered_map<Uuid, ComponentColumn>;

    /// The column of @p type and @p componentId, or null.
    [[nodiscard]] const ComponentColumn* findColumn(const CADataType& type,
                                                    const Uuid&       componentId) const;

    /// The component columns of every type that is no domain type, by type id (the types are the
    /// 14 process-wide CADataTypes, equal only to themselves, so the id is the type).
    std::map<CADataTypeId, TypeColumns> m_componentColumns;
};

}  // namespace QtRocket
