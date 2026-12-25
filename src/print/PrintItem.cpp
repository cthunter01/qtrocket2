#include "QtRocket/print/PrintItem.h"

#include <cstddef>
#include <format>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

namespace
{

[[nodiscard]] std::string_view kindName(PrintItem::Kind kind) noexcept
{
    switch (kind)
    {
        case PrintItem::Kind::STROKE:
            return "STROKE";
        case PrintItem::Kind::FILL:
            return "FILL";
        case PrintItem::Kind::TEXT:
            return "TEXT";
        case PrintItem::Kind::FIGURE:
            return "FIGURE";
        case PrintItem::Kind::CHART:
            return "CHART";
        case PrintItem::Kind::ICON:
            return "ICON";
    }
    return "STROKE";  // not reached: the switch covers every kind
}

}  // namespace

PrintItem PrintItem::stroke(FigurePath path, PrintStroke pen, const Color& color)
{
    PrintItem item;
    item.m_kind   = Kind::STROKE;
    item.m_path   = std::move(path);
    item.m_stroke = std::move(pen);
    item.m_color  = color;
    return item;
}

PrintItem PrintItem::fill(FigurePath path, const Color& color)
{
    PrintItem item;
    item.m_kind  = Kind::FILL;
    item.m_path  = std::move(path);
    item.m_color = color;
    return item;
}

PrintItem PrintItem::text(Text fixedText, Point2D origin, float pointSize, const Color& color)
{
    QTROCKET_ASSERT(fixedText != Text::VERBATIM);
    PrintItem item;
    item.m_kind      = Kind::TEXT;
    item.m_text      = fixedText;
    item.m_origin    = origin;
    item.m_pointSize = pointSize;
    item.m_color     = color;
    return item;
}

PrintItem PrintItem::verbatimText(std::string content, Point2D origin, float pointSize,
                                  const Color& color)
{
    PrintItem item;
    item.m_kind         = Kind::TEXT;
    item.m_verbatimText = std::move(content);
    item.m_origin       = origin;
    item.m_pointSize    = pointSize;
    item.m_color        = color;
    return item;
}

PrintItem PrintItem::reportText(std::string content, Point2D baselineStart, float pointSize,
                                bool bold, const Color& color, float width)
{
    PrintItem item = verbatimText(std::move(content), baselineStart, pointSize, color);
    item.m_font    = Font::REPORT_SERIF;
    item.m_bold    = bold;
    item.m_width   = width;
    return item;
}

PrintItem PrintItem::box(Kind kind, const Rectangle2D& bounds, int reference)
{
    PrintItem item;
    item.m_kind = kind;
    QTROCKET_ASSERT(item.isBox());
    if (kind == Kind::ICON)
    {
        // An icon's reference names a kind of component.
        QTROCKET_ASSERT(reference >= 0 &&
                        static_cast<std::size_t>(reference) < kAllComponentKinds.size());
    }
    item.m_bounds    = bounds;
    item.m_reference = reference;
    return item;
}

PrintItem PrintItem::icon(const Rectangle2D& bounds, ComponentKind component)
{
    return box(Kind::ICON, bounds, static_cast<int>(component));
}

ComponentKind PrintItem::iconKind() const
{
    QTROCKET_ASSERT(m_kind == Kind::ICON);
    return kAllComponentKinds.at(static_cast<std::size_t>(m_reference));
}

PrintItem PrintItem::rotated(double rotation) const
{
    QTROCKET_ASSERT(m_kind == Kind::TEXT);
    PrintItem item  = *this;
    item.m_rotation = rotation;
    return item;
}

PrintItem PrintItem::aligned(HorizontalAlignment horizontal, VerticalAlignment vertical) const
{
    QTROCKET_ASSERT(m_kind == Kind::TEXT);
    PrintItem item             = *this;
    item.m_horizontalAlignment = horizontal;
    item.m_verticalAlignment   = vertical;
    return item;
}

PrintItem PrintItem::translated(double dx, double dy) const
{
    PrintItem item = *this;
    if (dx == 0.0 && dy == 0.0)
    {
        return item;
    }
    if (m_kind == Kind::TEXT)
    {
        item.m_origin = {m_origin.x + dx, m_origin.y + dy};
        return item;
    }
    if (isBox())
    {
        item.m_bounds = {.x      = m_bounds.x + dx,
                         .y      = m_bounds.y + dy,
                         .width  = m_bounds.width,
                         .height = m_bounds.height};
        return item;
    }
    std::vector<PathSegment> segments = m_path.segments();
    for (PathSegment& segment : segments)
    {
        for (int i = 0; i < segment.pointCount(); ++i)
        {
            Point2D& point = segment.points.at(static_cast<std::size_t>(i));
            point          = {point.x + dx, point.y + dy};
        }
    }
    FigurePath moved{FigurePath::Precision::DOUBLE, m_path.windingRule()};
    moved.append(segments, false);
    item.m_path = std::move(moved);
    return item;
}

std::string_view PrintItem::textString() const noexcept
{
    if (m_kind != Kind::TEXT)
    {
        return {};
    }
    return m_text == Text::VERBATIM ? std::string_view(m_verbatimText) : englishText(m_text);
}

std::string_view PrintItem::textKey(Text text) noexcept
{
    switch (text)
    {
        case Text::FIN_MARKING_GUIDE_FRONT:
            return "FinMarkingGuide.lbl.Front";
        case Text::VERBATIM:
        case Text::RULE_IN_CM:
        case Text::RULE_CM:
        case Text::RULE_IN:
            return {};
    }
    return {};  // not reached
}

std::string_view PrintItem::englishText(Text text) noexcept
{
    switch (text)
    {
        case Text::VERBATIM:
            return {};
        case Text::FIN_MARKING_GUIDE_FRONT:
            return "Front";
        case Text::RULE_IN_CM:
            return "in  cm";
        case Text::RULE_CM:
            return "cm";
        case Text::RULE_IN:
            return "in";
    }
    return {};  // not reached
}

std::ostream& operator<<(std::ostream& os, const PrintItem& item)
{
    os << kindName(item.kind()) << ' ' << item.color().toString();
    if (item.kind() == PrintItem::Kind::TEXT)
    {
        os << std::format(" \"{}\" at ({}, {}) size {} rotation {} alignment {} {}",
                          item.textString(), item.origin().x, item.origin().y, item.pointSize(),
                          item.rotation(), static_cast<int>(item.horizontalAlignment()),
                          static_cast<int>(item.verticalAlignment()));
        if (item.font() == PrintItem::Font::REPORT_SERIF)
        {
            os << std::format(" report {} width {}", item.bold() ? "bold" : "plain", item.width());
        }
        return os;
    }
    if (item.isBox())
    {
        os << std::format(" reference {} in ", item.reference()) << item.bounds();
        return os;
    }
    if (item.kind() == PrintItem::Kind::STROKE)
    {
        const PrintStroke& stroke = item.stroke();
        os << std::format(" width {} cap {} join {} miter {} dashes {} phase {}",
                          stroke.getLineWidth(), static_cast<int>(stroke.getEndCap()),
                          static_cast<int>(stroke.getLineJoin()), stroke.getMiterLimit(),
                          stroke.getDashArray().size(), stroke.getDashPhase());
    }
    for (const PathSegment& segment : item.path().segments())
    {
        os << " | " << segment;
    }
    return os;
}

}  // namespace QtRocket
