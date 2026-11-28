#pragma once

// The JSON readers the tables of the gui-pins families design-tab and appearance-panel share
// (DesignTabPins.h, AppearancePanelPins.h, SwingEntryPin.h): a member of an object, a value of a
// type, each refusing what the table must not hold with a SwingPinFormatError, which the readers
// turn into the ErrorCode::PARSE of their Result. Test-only, Qt-free.

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

namespace QtRocket::Test
{

/// A member of a table that is missing or of the wrong type, or an index out of range.
class SwingPinFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

/// The member @p key of the object @p object (SwingPinFormatError when there is none).
[[nodiscard]] const nlohmann::json& swingPinMember(const nlohmann::json& object,
                                                   std::string_view      key);

/// The member @p key of @p object, or null when it has none.
[[nodiscard]] const nlohmann::json* swingPinOptionalMember(const nlohmann::json& object,
                                                           std::string_view      key);

[[nodiscard]] std::string swingPinString(const nlohmann::json& value, std::string_view what);
[[nodiscard]] bool        swingPinBool(const nlohmann::json& value, std::string_view what);
[[nodiscard]] long long   swingPinInteger(const nlohmann::json& value, std::string_view what);
/// An int (SwingPinFormatError beyond its range).
[[nodiscard]] int swingPinInt(const nlohmann::json& value, std::string_view what);
/// A non-negative integer.
[[nodiscard]] std::size_t swingPinCount(const nlohmann::json& value, std::string_view what);
/// A number, or one of the strings "NaN", "Infinity" and "-Infinity" (goldenNumber()).
[[nodiscard]] double swingPinNumber(const nlohmann::json& value, std::string_view what);
/// An array of strings.
[[nodiscard]] std::vector<std::string> swingPinStrings(const nlohmann::json& value,
                                                       std::string_view      what);
/// Refuses @p value unless it is an array (of @p size elements when given).
void requireSwingPinArray(const nlohmann::json& value, std::string_view what,
                          std::optional<std::size_t> size = std::nullopt);
/// Refuses @p object unless it is an object whose members are all among @p known.
void requireSwingPinMembers(const nlohmann::json&                object,
                            const std::vector<std::string_view>& known, std::string_view what);

}  // namespace QtRocket::Test
