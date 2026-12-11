#pragma once

#include <algorithm>
#include <cstddef>
#include <ios>
#include <streambuf>
#include <string>

namespace QtRocket::Test
{

/// A stream buffer that takes the number of characters it was made with and then fails, as a full
/// disk does: the tests of a writer that must report a stream failing part of the way (the CSV
/// exports'). text() is what it took.
class LimitedBuffer : public std::streambuf
{
public:
    explicit LimitedBuffer(std::size_t limit) : m_limit(limit) { }

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }

protected:
    int_type overflow(int_type ch) override
    {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
        {
            return traits_type::not_eof(ch);
        }
        if (m_text.size() >= m_limit)
        {
            return traits_type::eof();
        }
        m_text.push_back(traits_type::to_char_type(ch));
        return ch;
    }

    std::streamsize xsputn(const char_type* chars, std::streamsize count) override
    {
        const std::size_t taken =
            std::min(static_cast<std::size_t>(count), m_limit - m_text.size());
        m_text.append(chars, taken);
        return static_cast<std::streamsize>(taken);
    }

private:
    std::size_t m_limit;
    std::string m_text;
};

}  // namespace QtRocket::Test
