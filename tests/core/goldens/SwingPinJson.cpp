#include "goldens/SwingPinJson.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "goldens/GoldenData.h"

namespace QtRocket::Test
{

const nlohmann::json& swingPinMember(const nlohmann::json& object, std::string_view key)
{
    const nlohmann::json* value = swingPinOptionalMember(object, key);
    if (value == nullptr)
    {
        throw SwingPinFormatError(std::format(R"(missing "{}")", key));
    }
    return *value;
}

const nlohmann::json* swingPinOptionalMember(const nlohmann::json& object, std::string_view key)
{
    if (!object.is_object())
    {
        throw SwingPinFormatError(std::format(R"(not an object where "{}" was looked for)", key));
    }
    const auto found = object.find(key);
    return found == object.end() ? nullptr : &*found;
}

std::string swingPinString(const nlohmann::json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw SwingPinFormatError(
            std::format("{} is not a string: {}", what, nlohmann::to_string(value)));
    }
    return value.get<std::string>();
}

bool swingPinBool(const nlohmann::json& value, std::string_view what)
{
    if (!value.is_boolean())
    {
        throw SwingPinFormatError(
            std::format("{} is not a boolean: {}", what, nlohmann::to_string(value)));
    }
    return value.get<bool>();
}

long long swingPinInteger(const nlohmann::json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw SwingPinFormatError(
            std::format("{} is not an integer: {}", what, nlohmann::to_string(value)));
    }
    return value.get<long long>();
}

int swingPinInt(const nlohmann::json& value, std::string_view what)
{
    const long long number = swingPinInteger(value, what);
    if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max())
    {
        throw SwingPinFormatError(std::format("{} is out of range", what));
    }
    return static_cast<int>(number);
}

std::size_t swingPinCount(const nlohmann::json& value, std::string_view what)
{
    const long long number = swingPinInteger(value, what);
    if (number < 0)
    {
        throw SwingPinFormatError(std::format("{} is negative", what));
    }
    return static_cast<std::size_t>(number);
}

double swingPinNumber(const nlohmann::json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw SwingPinFormatError(
            std::format("{} is not a number: {}", what, nlohmann::to_string(value)));
    }
    return *number;
}

std::vector<std::string> swingPinStrings(const nlohmann::json& value, std::string_view what)
{
    requireSwingPinArray(value, what);
    std::vector<std::string> strings;
    strings.reserve(value.size());
    for (const nlohmann::json& element : value)
    {
        strings.push_back(swingPinString(element, what));
    }
    return strings;
}

void requireSwingPinArray(const nlohmann::json& value, std::string_view what,
                          std::optional<std::size_t> size)
{
    if (!value.is_array())
    {
        throw SwingPinFormatError(std::format("{} is not an array", what));
    }
    if (size.has_value() && value.size() != *size)
    {
        throw SwingPinFormatError(
            std::format("{} has {} elements, not {}", what, value.size(), *size));
    }
}

void requireSwingPinMembers(const nlohmann::json&                object,
                            const std::vector<std::string_view>& known, std::string_view what)
{
    if (!object.is_object())
    {
        throw SwingPinFormatError(std::format("{} is not an object", what));
    }
    for (const auto& [key, value] : object.items())
    {
        if (std::ranges::find(known, std::string_view(key)) == known.end())
        {
            throw SwingPinFormatError(std::format(R"({} has an unknown member "{}")", what, key));
        }
    }
}

}  // namespace QtRocket::Test
