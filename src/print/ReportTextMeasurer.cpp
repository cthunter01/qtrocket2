#include "QtRocket/print/ReportTextMeasurer.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The first character that is no control character: one from here up is printed, with the
/// font's glyph 0 when the font lacks it.
constexpr char32_t kFirstPrintedCharacter = 0x20;

/// forFont()'s measurer.
class FontTextMeasurer final : public ReportTextMeasurer
{
public:
    explicit FontTextMeasurer(ReportFontMetrics metrics) : m_metrics(std::move(metrics)) { }

    [[nodiscard]] float textWidth(std::string_view       text,
                                  const ReportTextStyle& style) const override
    {
        int         units    = 0;
        std::size_t position = 0;
        while (position < text.size())
        {
            const char32_t codePoint = Strings::nextCodePoint(text, position);
            if (m_metrics.hasGlyph(codePoint))
            {
                units += m_metrics.glyphWidth(codePoint);
            }
            else if (codePoint >= kFirstPrintedCharacter)
            {
                // The fix of the bug named in the header: iText adds 0 here.
                units += m_metrics.missingGlyphWidth();
            }
        }
        return static_cast<float>(units) * 0.001F * style.size;
    }

private:
    ReportFontMetrics m_metrics;
};

}  // namespace

std::unique_ptr<ReportTextMeasurer> ReportTextMeasurer::forFont(ReportFontMetrics metrics)
{
    return std::make_unique<FontTextMeasurer>(std::move(metrics));
}

}  // namespace QtRocket
