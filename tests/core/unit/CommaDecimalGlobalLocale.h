#pragma once

#include <locale>
#include <string>

namespace QtRocket::Test
{

/// Makes a comma-decimal locale the global C++ locale until destroyed: a German-style number
/// format (decimal comma, point grouping) that needs no installed locale. For the tests that pin
/// that QtRocket writes its numbers with a point whatever the process locale is.
class CommaDecimalGlobalLocale
{
public:
    CommaDecimalGlobalLocale()
      : m_previous(std::locale::global(std::locale(std::locale::classic(), &facet())))
    {
    }
    ~CommaDecimalGlobalLocale() { std::locale::global(m_previous); }
    CommaDecimalGlobalLocale(const CommaDecimalGlobalLocale&)            = delete;
    CommaDecimalGlobalLocale& operator=(const CommaDecimalGlobalLocale&) = delete;
    CommaDecimalGlobalLocale(CommaDecimalGlobalLocale&&)                 = delete;
    CommaDecimalGlobalLocale& operator=(CommaDecimalGlobalLocale&&)      = delete;

private:
    /// The number format. Constructed with refs = 1, so no std::locale ever deletes it.
    class CommaDecimalPoint : public std::numpunct<char>
    {
    public:
        CommaDecimalPoint() : std::numpunct<char>(1) { }

    protected:
        [[nodiscard]] char        do_decimal_point() const override { return ','; }
        [[nodiscard]] char        do_thousands_sep() const override { return '.'; }
        [[nodiscard]] std::string do_grouping() const override { return "\3"; }
    };

    [[nodiscard]] static CommaDecimalPoint& facet()
    {
        static CommaDecimalPoint s_facet;
        return s_facet;
    }

    std::locale m_previous;
};

}  // namespace QtRocket::Test
