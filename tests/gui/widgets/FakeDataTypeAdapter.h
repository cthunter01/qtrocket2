#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include <QString>

#include "QtRocket/gui/widgets/DataTypeAdapter.h"

namespace QtRocket
{
class DataType;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// The tests' own kind of data type (FakeDataType) for the widgets that offer data types: the
/// groups "Lengths", "Speeds" and "Unused" (FakeDataType.h's kFakeLengths, ...); a type's text is
/// its name without its HTML tags (as OpenRocket's CAPlotTypeSelector.getDisplayString() shows a
/// component analysis type), its sort key the name as it is (Java's toString()); equals(),
/// hashCode() and compare() are FakeDataType's.
class FakeDataTypeAdapter final : public DataTypeAdapter
{
public:
    FakeDataTypeAdapter()                                      = default;
    ~FakeDataTypeAdapter() override                            = default;
    FakeDataTypeAdapter(const FakeDataTypeAdapter&)            = delete;
    FakeDataTypeAdapter& operator=(const FakeDataTypeAdapter&) = delete;
    FakeDataTypeAdapter(FakeDataTypeAdapter&&)                 = delete;
    FakeDataTypeAdapter& operator=(FakeDataTypeAdapter&&)      = delete;

    /// The adapter, a constant of the process.
    [[nodiscard]] static const FakeDataTypeAdapter& instance() noexcept;

    [[nodiscard]] std::vector<QString> groupTitles() const override;
    [[nodiscard]] std::size_t          groupOf(const DataType& type) const override;
    [[nodiscard]] QString              text(const DataType& type) const override;
    [[nodiscard]] std::string          sortKey(const DataType& type) const override;
    [[nodiscard]] bool equals(const DataType& left, const DataType& right) const override;
    [[nodiscard]] int  hashCode(const DataType& type) const override;
    [[nodiscard]] int  compare(const DataType& left, const DataType& right) const override;
};

}  // namespace QtRocket::Gui::Test
