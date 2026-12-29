#include "QtRocket/gui/print/PrintPagePainter.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QImage>
#include <QPainter>
#include <QRectF>
#include <QString>
#include <Qt>

#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/gui/print/DesignReportFigurePainter.h"
#include "QtRocket/gui/print/PdfDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintItemPainter.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReport.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Gui
{

namespace
{

[[nodiscard]] QRectF rectOf(const Rectangle2D& rectangle)
{
    return {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
}

/// Whether a page of @p plan has an item of @p kind.
[[nodiscard]] bool hasItemOf(const TemplatePrintPlan& plan, PrintItem::Kind kind)
{
    return std::ranges::any_of(plan.getPages(), [kind](const TemplatePrintPlan::Page* page) {
        return std::ranges::any_of(page->items,
                                   [kind](const PrintItem& item) { return item.kind() == kind; });
    });
}

}  // namespace

class PrintPagePainter::Icons
{
public:
    /// The large icon of @p kind in the light theme.
    /// @throws BugError for a kind without an icon (the rocket)
    [[nodiscard]] const QImage& of(ComponentKind kind)
    {
        const auto known = m_images.find(kind);
        if (known != m_images.end())
        {
            return known->second;
        }
        const QString name = ComponentIcons::iconName(kind, ThemeColors::Theme::LIGHT);
        QImage        image;
        if (!name.isEmpty())
        {
            image.load(ComponentIcons::resourcePath(name, true));
        }
        if (image.isNull())
        {
            bug(std::format("no icon to print of a {}", className(kind)));
        }
        return m_images.emplace(kind, std::move(image)).first->second;
    }

private:
    std::map<ComponentKind, QImage> m_images;
};

PrintPagePainter::PrintPagePainter(const PdfFonts& fonts) noexcept
  : PrintPagePainter(fonts, Pictures{})
{
}

PrintPagePainter::PrintPagePainter(const PdfFonts& fonts, const Pictures& pictures) noexcept
  : m_items(fonts), m_pictures(pictures)
{
}

PrintPagePainter::Pictures PrintPagePainter::picturesOf(const TemplatePrintPlan& plan,
                                                        const Rocket&            rocket,
                                                        const Preferences&       preferences)
{
    const std::optional<DesignReportFigure>& figure = plan.designReportFigure();
    return {.figure      = figure.has_value() ? &*figure : nullptr,
            .rocket      = &rocket,
            .preferences = &preferences,
            .charts      = plan.monteCarloCharts()};
}

void PrintPagePainter::paintPage(QPainter& painter, const TemplatePrintPlan& plan,
                                 const TemplatePrintPlan::Page& page) const
{
    Icons icons;
    paintPage(painter, plan, page, icons);
}

void PrintPagePainter::paintItems(QPainter& painter, std::span<const PrintItem> items) const
{
    Icons icons;
    paintItems(painter, items, icons);
}

Result<std::vector<std::byte>> PrintPagePainter::toPdf(const TemplatePrintPlan& plan,
                                                       const QString&           title) const
{
    if (hasItemOf(plan, PrintItem::Kind::CHART))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    "The Monte Carlo report's charts cannot be printed.");
    }
    Result<std::unique_ptr<PdfDocument>> document = PdfDocument::create(plan.getPageSize(), title);
    if (!document.has_value())
    {
        return std::unexpected(document.error());
    }
    PdfDocument& pdf = **document;
    Icons        icons;
    for (const TemplatePrintPlan::Page* const page : plan.getPages())
    {
        if (const Result<void> begun = pdf.beginPage(); !begun.has_value())
        {
            return std::unexpected(begun.error());
        }
        paintPage(pdf.painter(), plan, *page, icons);
    }
    return pdf.finish();
}

void PrintPagePainter::paintPage(QPainter& painter, const TemplatePrintPlan& plan,
                                 const TemplatePrintPlan::Page& page, Icons& icons) const
{
    for (const TemplatePrintPlan::Placement& placement : page.placements)
    {
        painter.save();
        if (const std::optional<IntRectangle> clip = TemplatePrintPlan::clipOf(placement))
        {
            painter.setClipRect(QRectF(clip->x, clip->y, clip->width, clip->height),
                                Qt::IntersectClip);
        }
        paintItems(painter, plan.drawingOf(placement), icons);
        painter.restore();
    }
    paintItems(painter, page.items, icons);
}

void PrintPagePainter::paintItems(QPainter& painter, std::span<const PrintItem> items,
                                  Icons& icons) const
{
    for (const PrintItem& item : items)
    {
        switch (item.kind())
        {
            case PrintItem::Kind::STROKE:
            case PrintItem::Kind::FILL:
            case PrintItem::Kind::TEXT:
                m_items.paint(painter, item);
                break;
            case PrintItem::Kind::FIGURE:
                paintFigure(painter, item);
                break;
            case PrintItem::Kind::CHART:
                bug("no chart to print");
            case PrintItem::Kind::ICON:
            {
                const QImage& icon = icons.of(item.iconKind());
                painter.save();
                painter.setRenderHint(QPainter::LosslessImageRendering, true);
                painter.drawImage(rectOf(item.bounds()), icon);
                painter.restore();
                break;
            }
        }
    }
}

void PrintPagePainter::paintFigure(QPainter& painter, const PrintItem& item) const
{
    if (item.reference() != DesignReport::kFigureReference || m_pictures.figure == nullptr ||
        m_pictures.rocket == nullptr || m_pictures.preferences == nullptr)
    {
        bug(std::format("no figure {} to print", item.reference()));
    }
    DesignReportFigurePainter(*m_pictures.preferences)
        .paint(painter, *m_pictures.figure, *m_pictures.rocket);
}

}  // namespace QtRocket::Gui
