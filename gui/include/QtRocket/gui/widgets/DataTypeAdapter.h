#pragma once

#include <concepts>
#include <cstddef>
#include <string>
#include <vector>

#include <QString>

#include "QtRocket/simulation/DataType.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

/// What the widgets that offer data types to choose from (DataTypeComboBox, PlotTypeSelector,
/// GenericPlotPanel) need to know of one kind of data type, which the core's DataType does not
/// tell: OpenRocket's generic parameters T and G of GroupableAndSearchableComboBox<G, T>,
/// PlotTypeSelector<T, G> and PlotPanel<T, B, G, C, S> (swing gui/widgets/, gui/plot/), with what
/// those classes ask of them: T's group (Groupable.getGroup()), its order (Comparable.compareTo()),
/// equals() and hashCode(), and the text the combo box shows (getDisplayString()). The name and
/// the unit group of a type are its own (DataType::getName(), getUnitGroup()).
///
/// FlightDataTypeAdapter is the flight data types' (the simulations' plot tab); Milestone 7's
/// component analysis plots (run 2's CAPlotPanel and CAPlotTypeSelector) have their own over the
/// CADataTypes and CADataTypeGroups (Java: CAPlotTypeSelector.getDisplayString() removes the HTML
/// tags of a type's name, which is that adapter's text()).
///
/// An adapter has no state: the widgets hold it by reference, so it must outlive them (each kind's
/// adapter is a constant of the process, as FlightDataTypeAdapter::instance()). Every type handed
/// to it is one of its kind; typed() checks that.
class DataTypeAdapter
{
public:
    virtual ~DataTypeAdapter() = default;

    /// The titles of the groups the types fall into (Java: Group.toString(), the group's name in
    /// the user's language), in the order of the groups' priorities (Java: a TreeMap by
    /// Group.getPriority(), the lowest first). A group is its index in this list.
    [[nodiscard]] virtual std::vector<QString> groupTitles() const = 0;

    /// The group of @p type: an index into groupTitles() (Java: getGroup()).
    [[nodiscard]] virtual std::size_t groupOf(const DataType& type) const = 0;

    /// The text the widgets show for @p type: the combo box's items and tooltip, the search
    /// (Java: GroupableAndSearchableComboBox.getDisplayString(), PlotTypeSelector's).
    [[nodiscard]] virtual QString text(const DataType& type) const = 0;

    /// The key the combo box's search list sorts @p type by, UTF-8 (Java's SortedListModel: the
    /// item's toString(), compared ignoring case). By default text() (FlightDataType.toString() is
    /// the name the combo box shows); a kind whose toString() is not what it shows overrides it.
    [[nodiscard]] virtual std::string sortKey(const DataType& type) const;

    /// Whether @p left and @p right are the same type (Java: T.equals()).
    [[nodiscard]] virtual bool equals(const DataType& left, const DataType& right) const = 0;

    /// The hash code of @p type (Java: T.hashCode(), equal for equal types), which orders the
    /// combo box's items as Java's HashSet does (GroupableAndSearchableComboBox's model).
    [[nodiscard]] virtual int hashCode(const DataType& type) const = 0;

    /// The order of @p left and @p right within their group (Java: T.compareTo(), which the combo
    /// box's ItemComparator uses): negative, zero or positive.
    [[nodiscard]] virtual int compare(const DataType& left, const DataType& right) const = 0;

protected:
    DataTypeAdapter()                                  = default;
    DataTypeAdapter(const DataTypeAdapter&)            = default;
    DataTypeAdapter& operator=(const DataTypeAdapter&) = default;
    DataTypeAdapter(DataTypeAdapter&&)                 = default;
    DataTypeAdapter& operator=(DataTypeAdapter&&)      = default;

    /// @p type as the @p T it is, for an adapter of the kind @p T.
    /// @throws BugError when @p type is not a @p T (a type of another kind)
    template <std::derived_from<DataType> T>
    [[nodiscard]] static const T& typed(const DataType& type)
    {
        const auto* result = dynamic_cast<const T*>(&type);
        if (result == nullptr)
        {
            bug("A data type of another kind than the adapter's");
        }
        return *result;
    }
};

}  // namespace QtRocket::Gui
