#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>

#include "QtRocket/file/openrocket/OrkWriter.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// An element's text as JAXB's escape handler writes it: `&`, `<`, `>` as entities and a
/// carriage return as a character reference; every other byte as it is.
[[nodiscard]] std::string escapedText(std::string_view text)
{
    std::string escaped;
    escaped.reserve(text.size());
    for (const char c : text)
    {
        switch (c)
        {
            case '&':
                escaped += "&amp;";
                break;
            case '<':
                escaped += "&lt;";
                break;
            case '>':
                escaped += "&gt;";
                break;
            case '\r':
                escaped += "&#13;";
                break;
            default:
                escaped += c;
                break;
        }
    }
    return escaped;
}

/// A double as JAXB prints an xsd:double: Double.toString(), with INF and -INF.
[[nodiscard]] std::string doubleText(double value)
{
    if (std::isinf(value))
    {
        return value > 0.0 ? "INF" : "-INF";
    }
    return Strings::javaDoubleToString(value);
}

}  // namespace

void RockSimXmlWriter::beginLine()
{
    if (!m_text.empty())
    {
        m_text += '\n';
    }
    for (std::size_t level = 0; level < m_open.size(); ++level)
    {
        m_text += kIndent;
    }
    m_startTagIsLast = false;
}

void RockSimXmlWriter::startElement(std::string_view name)
{
    beginLine();
    m_text += std::format("<{}>", name);
    m_open.emplace_back(name);
    m_startTagIsLast = true;
}

void RockSimXmlWriter::endElement()
{
    QTROCKET_ASSERT(!m_open.empty());
    const std::string name = m_open.back();
    m_open.pop_back();
    if (m_startTagIsLast)
    {
        // Nothing was written in the element: its start tag `<Name>` becomes `<Name/>`.
        m_text.pop_back();
        m_text += "/>";
        m_startTagIsLast = false;
        return;
    }
    beginLine();
    m_text += std::format("</{}>", name);
}

void RockSimXmlWriter::elementText(std::string_view name, std::string_view text)
{
    beginLine();
    m_text += std::format("<{}>{}</{}>", name, text, name);
}

void RockSimXmlWriter::element(std::string_view name, std::string_view text)
{
    elementText(name, escapedText(OrkWriter::sanitizeText(text, m_dropped)));
}

void RockSimXmlWriter::element(std::string_view name, double value)
{
    noteNumbers({&value, 1});
    elementText(name, doubleText(value));
}

void RockSimXmlWriter::noteNumbers(std::span<const double> values) noexcept
{
    if (!std::ranges::all_of(values, [](double value) { return std::isfinite(value); }))
    {
        m_wroteNonFinite = true;
    }
}

void RockSimXmlWriter::element(std::string_view name, int value)
{
    elementText(name, std::format("{}", value));
}

}  // namespace QtRocket
