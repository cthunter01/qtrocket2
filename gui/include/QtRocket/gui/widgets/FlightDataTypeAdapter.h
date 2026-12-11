#pragma once

#include <cstddef>
#include <vector>

#include <QString>

#include "QtRocket/gui/widgets/DataTypeAdapter.h"
#include "QtRocket/simulation/FlightDataTypeGroup.h"

namespace QtRocket
{
class DataType;
class FlightDataType;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The flight data types (FlightDataType) for the widgets that offer data types (DataTypeAdapter):
/// the simulations' plot tab (SimulationPlotPanel, PlotPanel, its rows and their combo boxes), as
/// OpenRocket's GroupableAndSearchableComboBox<FlightDataTypeGroup, FlightDataType> sees them.
/// - The groups: kAllFlightDataTypeGroups, in their order (their priorities), each titled with its
///   name (util/EnumText's enumText()).
/// - The text: the type's name in the user's language (util/EnumText's flightDataTypeText();
///   Java: toString(), which is also the search list's key).
/// - equals(), hashCode() and compare(): FlightDataType::equals(), hashCode() and compareTo().
class FlightDataTypeAdapter final : public DataTypeAdapter
{
public:
    FlightDataTypeAdapter()                                        = default;
    ~FlightDataTypeAdapter() override                              = default;
    FlightDataTypeAdapter(const FlightDataTypeAdapter&)            = delete;
    FlightDataTypeAdapter& operator=(const FlightDataTypeAdapter&) = delete;
    FlightDataTypeAdapter(FlightDataTypeAdapter&&)                 = delete;
    FlightDataTypeAdapter& operator=(FlightDataTypeAdapter&&)      = delete;

    /// The adapter of the flight data types: a constant of the process, which every widget of
    /// them shares (it has no state).
    [[nodiscard]] static const FlightDataTypeAdapter& instance() noexcept;

    [[nodiscard]] std::vector<QString> groupTitles() const override;
    [[nodiscard]] std::size_t          groupOf(const DataType& type) const override;
    [[nodiscard]] QString              text(const DataType& type) const override;
    [[nodiscard]] bool equals(const DataType& left, const DataType& right) const override;
    [[nodiscard]] int  hashCode(const DataType& type) const override;
    [[nodiscard]] int  compare(const DataType& left, const DataType& right) const override;

    /// The group @p group as groupOf() gives it: its index in kAllFlightDataTypeGroups.
    [[nodiscard]] static std::size_t groupIndex(FlightDataTypeGroup group);

    /// @p types as the DataTypes the generic widgets take, in their order (null stays null).
    [[nodiscard]] static std::vector<const DataType*> dataTypes(
        const std::vector<const FlightDataType*>& types);
    /// @p types as the FlightDataTypes they are, in their order (null stays null).
    /// @throws BugError when one is a type of another kind
    [[nodiscard]] static std::vector<const FlightDataType*> flightDataTypes(
        const std::vector<const DataType*>& types);
    /// @p type as the FlightDataType it is; null for null.
    /// @throws BugError when it is a type of another kind
    [[nodiscard]] static const FlightDataType* flightDataType(const DataType* type);
};

}  // namespace QtRocket::Gui
