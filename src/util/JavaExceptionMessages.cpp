#include "QtRocket/util/JavaExceptionMessages.h"

#include <cstdint>
#include <format>
#include <string>

namespace QtRocket
{

std::string JavaExceptionMessages::indexOutOfBounds(std::int64_t index, std::int64_t length)
{
    return std::format("Index {} out of bounds for length {}", index, length);
}

std::string JavaExceptionMessages::substringOutOfBounds(std::int64_t begin, std::int64_t end,
                                                        std::int64_t length)
{
    return std::format("begin {}, end {}, length {}", begin, end, length);
}

}  // namespace QtRocket
