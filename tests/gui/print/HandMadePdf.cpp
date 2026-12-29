#include "print/HandMadePdf.h"

#include <cstddef>
#include <format>
#include <map>
#include <string>
#include <string_view>

namespace QtRocket::Gui::Test
{

HandMadePdf& HandMadePdf::object(std::size_t number, std::string_view value)
{
    m_offsets.insert_or_assign(number, m_text.size());
    m_unlisted.insert_or_assign(number, m_text.size());
    m_text += std::format("{} 0 obj\n{}\nendobj\n", number, value);
    return *this;
}

HandMadePdf& HandMadePdf::section(std::string_view entries)
{
    const std::size_t offset = m_text.size();
    m_text += "xref\n";
    if (!m_section.has_value())
    {
        m_text += std::format("0 {}\n0000000000 65535 f \n", m_unlisted.size() + 1);
    }
    for (const auto& [number, place] : m_unlisted)
    {
        const std::string run =
            m_section.has_value() ? std::format("{} 1\n", number) : std::string();
        m_text += std::format("{}{:010} 00000 n \n", run, place);
    }
    const std::string previous =
        m_section.has_value() ? std::format(" /Prev {}", *m_section) : std::string();
    m_text += std::format("trailer\n<< {}{} >>\nstartxref\n{}\n%%EOF\n", entries, previous, offset);
    m_unlisted.clear();
    m_section = offset;
    return *this;
}

std::size_t HandMadePdf::offsetOf(std::size_t number) const
{
    const auto place = m_offsets.find(number);
    return place == m_offsets.end() ? m_text.size() : place->second;
}

HandMadePdf HandMadePdf::withPages(std::size_t pageCount, std::string_view catalogEntries,
                                   std::string_view infoEntries)
{
    constexpr std::size_t kFirstPage = 4;
    std::string           kids;
    for (std::size_t page = 0; page < pageCount; ++page)
    {
        kids += std::format("{} 0 R ", kFirstPage + page);
    }
    HandMadePdf pdf;
    pdf.object(1, std::format("<< /Type /Catalog /Pages 2 0 R {}>>", catalogEntries));
    pdf.object(2, std::format("<< /Type /Pages /Kids [ {}] /Count {} >>", kids, pageCount));
    pdf.object(3, std::format("<< {}>>", infoEntries));
    for (std::size_t page = 0; page < pageCount; ++page)
    {
        pdf.object(kFirstPage + page, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] >>");
    }
    pdf.section(trailerOf(kFirstPage + pageCount));
    return pdf;
}

std::string HandMadePdf::trailerOf(std::size_t size)
{
    return std::format("/Size {} /Info 3 0 R /Root 1 0 R /ID [ <0123> <0123> ]", size);
}

}  // namespace QtRocket::Gui::Test
