#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <deque>
#include <format>
#include <functional>
#include <initializer_list>
#include <limits>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "QtRocket/simulation/DataType.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Mutable.h"

namespace QtRocket
{

/// What DataBranch needs of its data types, the Java methods it relies on: equals() and
/// hashCode() (its map keys; types that are equal must have equal hash codes) and compareTo()
/// (getTypes() sorts with it).
template <class T>
concept BranchDataType = std::derived_from<T, DataType> && requires(const T& a, const T& b) {
    { a.equals(b) } -> std::convertible_to<bool>;
    { a.hashCode() } -> std::convertible_to<int>;
    { a.compareTo(b) } -> std::convertible_to<int>;
};

/// A branch of data (OpenRocket's simulation/DataBranch): a column of doubles per data type, all
/// columns of the same length, one row per data point, plus the running minimum and maximum of
/// every column. FlightDataBranch builds on it with FlightDataType.
///
/// Rows (two phases, as in OpenRocket): addPoint() opens a new row with NaN in every column, then
/// setValue() writes the last row of one column. A type set for the first time gets a new column
/// that is NaN in every earlier row. setValue() before the first addPoint() writes no value but
/// still updates the minimum and maximum.
///
/// Keys: the columns are keyed by the address of their type (const T*) and keep the order the
/// types were added in. As in Java, whose map compares keys with hashCode() and equals(), a type
/// that is a different object but equal to a key (for FlightDataType: the same name ignoring
/// case, such as the replacement FlightDataType::getType() makes when a custom expression's unit
/// changes) finds that key's column; equal types hash alike (FlightDataType's hashCode() folds
/// case as its equals() does). The types must outlive the branch; FlightDataTypes live for the
/// whole process.
///
/// Immutability (Java: Mutable): after immute() every change (addType(), addPoint(), setValue(),
/// and assigning another branch to this one) throws BugError naming where immute() was called,
/// raised at the caller of addType(), addPoint() and setValue(). A copy (or move) keeps the
/// source's immutability and ModId; clone() gives a mutable copy. An assignment replaces the
/// columns, so the vectors getView() handed out do not survive it.
///
/// Monitoring (Java: Monitorable): modId() is ModId::invalid() until the first change and is
/// redrawn on every change.
///
/// Subclasses (Java: DataBranch is abstract; FlightDataBranch and CADataBranch extend it): the
/// destructor is virtual, so a subclass may be deleted through a DataBranch<T> pointer, and so are
/// addType() and addPoint(), which Java's CADataBranch overrides to keep columns of its own in
/// step (an override calls this class's first). The constructors add their types without calling
/// addType(). A subclass method that changes state of its own (FlightDataBranch::addEvent(),
/// CADataBranch::setValue(type, componentId, value)) calls checkMutable() before the change and
/// markModified() after it, as the Java subclasses use the protected mutable and modID. Copying
/// a subclass into a DataBranch<T> keeps only the columns.
///
/// Programming errors throw BugError where Java throws IllegalArgumentException or
/// IllegalStateException: an empty type list given to the constructor, a type added twice, an
/// index beyond the last row, getTypes() of a branch without types.
///
/// Deviation: Java's addType() neither checks mutability nor draws a ModId, and gives the new
/// column no rows even when the others have some (a column shorter than the branch); here it is a
/// change like setValue(): checked, a fresh ModId, and NaN in every existing row.
template <BranchDataType T>
class DataBranch
{
public:
    /// A branch without types (Java: DataBranch(String name)); setValue() adds them.
    explicit DataBranch(std::string name) : m_name(std::move(name)) { }

    /// A branch with columns for @p types, in that order (Java: DataBranch(String, T...)).
    /// @throws BugError when @p types is empty, holds a null pointer or holds a type twice
    DataBranch(std::string name, std::span<const T* const> types) : m_name(std::move(name))
    {
        if (types.empty())
        {
            bug("Must specify at least one data type.");
        }
        for (const T* type : types)
        {
            QTROCKET_ASSERT(type != nullptr);
            addColumn(*type);
        }
    }

    /// The same with the types written in place: DataBranch("b", {timeType, altitudeType}).
    DataBranch(std::string name, std::initializer_list<std::reference_wrapper<const T>> types)
      : m_name(std::move(name))
    {
        if (types.size() == 0)
        {
            bug("Must specify at least one data type.");
        }
        for (const T& type : types)
        {
            addColumn(type);
        }
    }

    virtual ~DataBranch() = default;

    DataBranch(const DataBranch&) = default;
    DataBranch(DataBranch&&)      = default;

    /// Replaces this branch with a copy of @p other, its immutability and ModId included.
    /// @throws BugError when this branch is immutable
    DataBranch& operator=(const DataBranch& other)
    {
        m_mutable.check();
        if (this != &other)
        {
            *this = DataBranch(other);
        }
        return *this;
    }

    /// Replaces this branch with @p other, its immutability and ModId included.
    /// @throws BugError when this branch is immutable (deliberately, as Java does, so the move can
    /// throw)
    // NOLINTNEXTLINE(bugprone-unsafe-to-allow-exceptions)
    DataBranch& operator=(DataBranch&& other) noexcept(false)
    {
        m_mutable.check();
        if (this != &other)
        {
            m_name      = std::move(other.m_name);
            m_columns   = std::move(other.m_columns);
            m_index     = std::move(other.m_index);
            m_hashIndex = std::move(other.m_hashIndex);
            m_mutable   = other.m_mutable;
            m_modId     = other.m_modId;
        }
        return *this;
    }

    /// Adds a column for @p type, NaN in every existing row. A refusal is raised at @p where, the
    /// call site by default, as for addPoint() and setValue(). Virtual (see the class comment).
    /// @throws BugError when the branch is immutable or already has the type
    // NOLINTNEXTLINE(portability-template-virtual-member-function): it compiles for every T
    virtual void addType(const T&             type,
                         std::source_location where = std::source_location::current())
    {
        checkMutable(where);
        addColumn(type);
        markModified();
    }

    /// Opens a new row: NaN in every column (Java: addPoint()). Virtual (see the class comment).
    /// @throws BugError when the branch is immutable
    // NOLINTNEXTLINE(portability-template-virtual-member-function): it compiles for every T
    virtual void addPoint(std::source_location where = std::source_location::current())
    {
        checkMutable(where);
        for (Column& column : m_columns)
        {
            column.values.push_back(std::numeric_limits<double>::quiet_NaN());
        }
        markModified();
    }

    /// Writes @p value to the last row of @p type's column, adding the column when the branch
    /// does not have it yet, and updates the column's minimum and maximum: a NaN value becomes
    /// the minimum and maximum only while they are NaN (Java: setValue()).
    /// @throws BugError when the branch is immutable
    void setValue(const T& type, double value,
                  std::source_location where = std::source_location::current())
    {
        checkMutable(where);

        const std::optional<std::size_t> index = indexOf(type);
        Column& column = index.has_value() ? m_columns.at(*index) : addColumn(type);

        if (!column.values.empty())
        {
            column.values.back() = value;
        }
        if (std::isnan(column.minimum) || value < column.minimum)
        {
            column.minimum = value;
        }
        if (std::isnan(column.maximum) || value > column.maximum)
        {
            column.maximum = value;
        }
        markModified();
    }

    /// Whether the branch has a column for @p type (or a type equal to it).
    [[nodiscard]] bool hasType(const T& type) const { return indexOf(type).has_value(); }

    /// A copy of @p type's values, or nullopt when the branch does not have the type (Java:
    /// get(), which returns a clone or null).
    [[nodiscard]] std::optional<std::vector<double>> get(const T& type) const
    {
        const std::optional<std::size_t> index = indexOf(type);
        if (!index.has_value())
        {
            return std::nullopt;
        }
        return m_columns.at(*index).values;
    }

    /// @p type's values themselves, read-only, or null when the branch does not have the type
    /// (Java: getView()). The vector is live: it grows with addPoint() and changes with
    /// setValue(), and stays valid (at the same address) while the branch lives, even when other
    /// columns are added, until another branch is assigned to this one. Hold it no longer than the
    /// branch, and take no iterators or spans into it across an addPoint().
    [[nodiscard]] const std::vector<double>* getView(const T& type) const
    {
        const std::optional<std::size_t> index = indexOf(type);
        return index.has_value() ? &m_columns.at(*index).values : nullptr;
    }

    /// The value of @p type in row @p index, or nullopt when the branch does not have the type
    /// (Java: getByIndex()).
    /// @throws BugError when @p index is not below getLength()
    [[nodiscard]] std::optional<double> getByIndex(const T& type, std::size_t index) const
    {
        if (index >= getLength())
        {
            bug(std::format("Index {} out of bounds (length {})", index, getLength()));
        }
        const std::optional<std::size_t> column = indexOf(type);
        if (!column.has_value())
        {
            return std::nullopt;
        }
        return m_columns.at(*column).values.at(index);
    }

    /// The value of @p type in the last row, or NaN when the branch does not have the type or has
    /// no rows (Java: getLast()).
    [[nodiscard]] double getLast(const T& type) const
    {
        const std::optional<std::size_t> index = indexOf(type);
        if (!index.has_value() || m_columns.at(*index).values.empty())
        {
            return std::numeric_limits<double>::quiet_NaN();
        }
        return m_columns.at(*index).values.back();
    }

    /// The smallest value set for @p type, or NaN when none was (Java: getMinimum()).
    [[nodiscard]] double getMinimum(const T& type) const
    {
        const std::optional<std::size_t> index = indexOf(type);
        return index.has_value() ? m_columns.at(*index).minimum
                                 : std::numeric_limits<double>::quiet_NaN();
    }

    /// The largest value set for @p type, or NaN when none was (Java: getMaximum()).
    [[nodiscard]] double getMaximum(const T& type) const
    {
        const std::optional<std::size_t> index = indexOf(type);
        return index.has_value() ? m_columns.at(*index).maximum
                                 : std::numeric_limits<double>::quiet_NaN();
    }

    /// The number of rows (Java: getLength()); 0 without types.
    [[nodiscard]] std::size_t getLength() const noexcept
    {
        return m_columns.empty() ? 0 : m_columns.front().values.size();
    }

    /// The branch's types sorted by T::compareTo(), types that compare equal in the order they
    /// were added (Java: getTypes(), with Arrays.sort, a stable sort).
    /// @throws BugError when the branch has no types
    [[nodiscard]] std::vector<const T*> getTypes() const
    {
        if (m_columns.empty())
        {
            bug("No data types have been added to branch " + m_name);
        }
        std::vector<const T*> types;
        types.reserve(m_columns.size());
        for (const Column& column : m_columns)
        {
            types.push_back(column.type);
        }
        std::ranges::stable_sort(types,
                                 [](const T* a, const T* b) { return a->compareTo(*b) < 0; });
        return types;
    }

    [[nodiscard]] const std::string& getName() const noexcept { return m_name; }

    /// Makes the branch immutable for good; repeated calls do nothing. @p where, the call site by
    /// default, is what a refused change reports.
    void immute(std::source_location where = std::source_location::current()) noexcept
    {
        m_mutable.immute(where);
    }
    [[nodiscard]] bool isMutable() const noexcept { return m_mutable.isMutable(); }

    /// The modification id (Java: getModID()).
    [[nodiscard]] ModId modId() const noexcept { return m_modId; }

    /// A copy of the branch that is mutable whatever this one is, with the same types, values,
    /// minima, maxima and ModId (what FlightDataBranch.clone() copies).
    [[nodiscard]] DataBranch clone() const
    {
        DataBranch copy(*this);
        copy.m_mutable = Mutable{};
        return copy;
    }

protected:
    /// Throws when the branch is immutable (Java: the protected mutable's check()), raised at
    /// @p where (the caller by default). Every subclass method that changes state calls it first.
    /// @throws BugError "Object has been made immutable at <file>:<line>"
    void checkMutable(std::source_location where = std::source_location::current()) const
    {
        m_mutable.check(where);
    }

    /// Draws a new ModId (Java: modID = new ModID()). Every subclass method that changes state
    /// calls it after the change.
    void markModified() noexcept { m_modId = ModId{}; }

private:
    struct Column
    {
        const T*            type{nullptr};
        std::vector<double> values;
        double              minimum{std::numeric_limits<double>::quiet_NaN()};
        double              maximum{std::numeric_limits<double>::quiet_NaN()};
    };

    /// The column of @p type: the one keyed by its address, else the one whose type equals it
    /// (Java's map compares the hash codes, then equals()). No two columns have equal types, so
    /// at most one does. The columns of a hash code are found through m_hashIndex, so that a
    /// branch of many columns is made in a time that grows with their number and not with its
    /// square (a branch read from a file has as many columns as the file names).
    [[nodiscard]] std::optional<std::size_t> indexOf(const T& type) const
    {
        if (const auto found = m_index.find(&type); found != m_index.end())
        {
            return found->second;
        }
        const auto [first, last] = m_hashIndex.equal_range(type.hashCode());
        for (auto entry = first; entry != last; ++entry)
        {
            if (m_columns.at(entry->second).type->equals(type))
            {
                return entry->second;
            }
        }
        return std::nullopt;
    }

    /// Adds a column for @p type with NaN in every existing row and NaN as minimum and maximum.
    /// When that fails (an allocation), the branch is left as it was.
    Column& addColumn(const T& type)
    {
        if (indexOf(type).has_value())
        {
            bug(std::format("Value type {} already exists.", type.getName()));
        }
        Column& column = m_columns.emplace_back(Column{
            .type   = &type,
            .values = std::vector<double>(getLength(), std::numeric_limits<double>::quiet_NaN())});
        try
        {
            m_index.emplace(&type, m_columns.size() - 1);
            m_hashIndex.emplace(type.hashCode(), m_columns.size() - 1);
        }
        catch (...)
        {
            m_index.erase(&type);
            m_columns.pop_back();
            throw;
        }
        return column;
    }

    std::string m_name;
    /// The columns in the order their types were added. A deque, so that a column (and the
    /// vector getView() hands out) keeps its address when columns are added.
    std::deque<Column> m_columns;
    /// Column index by type address.
    std::unordered_map<const T*, std::size_t> m_index;
    /// Column indices by the hash code of their type, for a type that is no key of m_index.
    std::unordered_multimap<int, std::size_t> m_hashIndex;
    Mutable                                   m_mutable;
    ModId                                     m_modId{ModId::invalid()};
};

}  // namespace QtRocket
