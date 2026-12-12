#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include <QString>

#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/gui/widgets/DataTypeAdapter.h"

namespace QtRocket
{
class CADataType;
class DataType;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The component analysis' data types (CADataType, the CADomainDataTypes among them) for the
/// widgets that offer data types (DataTypeAdapter): the Plot / Export tab's plot panel
/// (CAPlotPanel), its rows (CAPlotTypeSelector) and their combo boxes, as OpenRocket's
/// GroupableAndSearchableComboBox<CADataTypeGroup, CADataType> sees them.
/// - The groups: kAllCADataTypeGroups (domain parameter, stability, drag, roll), in their order
///   (their priorities), each titled with its name (util/EnumText's enumText(): "Stability",
///   "Drag Characteristics", ...).
/// - The text: the type's name in the user's language without its HTML tags (CAPlotTypeSelector.
///   getDisplayString(): StringUtils.removeHTMLTags(item.getName()), "Total CD").
/// - The sort key of the combo box's search list: the name with its HTML (Java's
///   CADataType.toString(), which the search list's SortedListModel compares).
/// - equals(), hashCode() and compare(): CADataType::equals(), hashCode() and compareTo().
class CADataTypeAdapter final : public DataTypeAdapter
{
public:
    CADataTypeAdapter()                                    = default;
    ~CADataTypeAdapter() override                          = default;
    CADataTypeAdapter(const CADataTypeAdapter&)            = delete;
    CADataTypeAdapter& operator=(const CADataTypeAdapter&) = delete;
    CADataTypeAdapter(CADataTypeAdapter&&)                 = delete;
    CADataTypeAdapter& operator=(CADataTypeAdapter&&)      = delete;

    /// The adapter of the component analysis' data types: a constant of the process, which every
    /// widget of them shares (it has no state).
    [[nodiscard]] static const CADataTypeAdapter& instance() noexcept;

    [[nodiscard]] std::vector<QString> groupTitles() const override;
    [[nodiscard]] std::size_t          groupOf(const DataType& type) const override;
    [[nodiscard]] QString              text(const DataType& type) const override;
    [[nodiscard]] std::string          sortKey(const DataType& type) const override;
    [[nodiscard]] bool equals(const DataType& left, const DataType& right) const override;
    [[nodiscard]] int  hashCode(const DataType& type) const override;
    [[nodiscard]] int  compare(const DataType& left, const DataType& right) const override;

    /// The group @p group as groupOf() gives it: its index in kAllCADataTypeGroups.
    [[nodiscard]] static std::size_t groupIndex(CADataTypeGroup group);

    /// @p types as the DataTypes the generic widgets take, in their order.
    [[nodiscard]] static std::vector<const DataType*> dataTypes(
        std::span<const CADataType* const> types);
};

}  // namespace QtRocket::Gui
