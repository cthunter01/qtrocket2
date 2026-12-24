#pragma once

#include <cstdint>
#include <string>

namespace QtRocket
{

/// The messages of the JDK's exceptions that OpenRocket passes on to a user, where a port
/// computes the failure instead of throwing it: what JDK 17's getMessage() gives, word for word,
/// for the bounds checks of an array and of String.substring(). (The messages of a
/// NumberFormatException are DocumentConfig::parseDouble()'s and parseInt()'s.) The RockSim
/// import puts them into its warnings, as OpenRocket's RockSimAppearanceBuilder does ("Could
/// not convert Texture value of ...: begin 0, end -1, length 7").
///
/// The numbers are Java's ints: an index into a Java String counts its UTF-16 code units
/// (Strings::javaLength()), not bytes.
class JavaExceptionMessages final
{
public:
    JavaExceptionMessages() = delete;

    /// The message of the ArrayIndexOutOfBoundsException of an array read at @p index (the
    /// JDK's Preconditions.outOfBoundsCheckIndex(), which also words an IndexOutOfBoundsException
    /// of a List): "Index 2 out of bounds for length 2".
    [[nodiscard]] static std::string indexOutOfBounds(std::int64_t index, std::int64_t length);

    /// The message of the StringIndexOutOfBoundsException of String.substring(@p begin, @p end)
    /// on a String of @p length (String.checkBoundsBeginEnd()): "begin 0, end -1, length 7".
    [[nodiscard]] static std::string substringOutOfBounds(std::int64_t begin, std::int64_t end,
                                                          std::int64_t length);
};

}  // namespace QtRocket
