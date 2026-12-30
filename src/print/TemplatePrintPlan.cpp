#include "QtRocket/print/TemplatePrintPlan.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/print/AbstractPrintStrategy.h"
#include "QtRocket/print/CenteringRingStrategy.h"
#include "QtRocket/print/DesignReport.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/FinMarkingGuideStrategy.h"
#include "QtRocket/print/FinSetPrintStrategy.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PageFitLayout.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PageTiling.h"
#include "QtRocket/print/PartsDetail.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableCenteringRing.h"
#include "QtRocket/print/PrintableComponent.h"
#include "QtRocket/print/PrintableFinSet.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/Rule.h"
#include "QtRocket/print/TransitionStrategy.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// @p items moved by (@p dx, @p dy).
[[nodiscard]] std::vector<PrintItem> movedBy(std::vector<PrintItem> items, int dx, int dy)
{
    for (PrintItem& item : items)
    {
        item = item.translated(dx, dy);
    }
    return items;
}

}  // namespace

class TemplatePrintPlan::Builder
{
public:
    /// A plan of @p rocket; with the reports' pages when @p reports is given (its design's
    /// rocket is then @p rocket).
    Builder(const Rocket& rocket, const PrintSettings& settings, const ReportInputs* reports)
      : m_rocket(&rocket),
        m_reports(reports),
        m_settings(settings),
        m_pageFit(settings.getPageSize())
    {
        m_plan.m_pageSize = settings.getPageSize();
    }

    /// PrintController's walk of @p selection's items of @p rocket, then the page-fit pages.
    [[nodiscard]] static Result<TemplatePrintPlan> plan(const Rocket&         rocket,
                                                        const PrintSelection& selection,
                                                        const PrintSettings&  settings,
                                                        const ReportInputs*   reports)
    {
        Builder builder(rocket, settings, reports);
        for (const PrintSelection::Entry& entry : selection.entries())
        {
            if (Result<void> printed = builder.printItem(entry); !printed)
            {
                return std::unexpected(std::move(printed.error()));
            }
        }
        return builder.finish();
    }

    /// PrintController's branch of @p entry: its section, its tiled pages, its parts that fit
    /// handed to the page-fit layout. An error when the tiles take too many pages.
    [[nodiscard]] Result<void> printItem(const PrintSelection::Entry& entry)
    {
        Section      section{.item = entry.kind, .pages = {}};
        Result<void> printed;
        switch (entry.kind)
        {
            case PrintableKind::DESIGN_REPORT:
                printed = printDesignReport(section.pages);
                break;
            case PrintableKind::MONTE_CARLO_REPORT:
                printed = printMonteCarloReport(section.pages);
                break;
            case PrintableKind::PARTS_DETAIL:
                printed = printPartsDetail(entry.stages, section.pages);
                break;
            case PrintableKind::NOSE_CONE_TEMPLATE:
                printed = printTransitions(true, section.pages);
                break;
            case PrintableKind::TRANSITION_TEMPLATE:
                printed = printTransitions(false, section.pages);
                break;
            case PrintableKind::CENTERING_RING_TEMPLATE:
                printed = printCenteringRings(section.pages);
                break;
            case PrintableKind::FIN_TEMPLATE:
                printed = printFinSets(entry.stages, section.pages);
                break;
            case PrintableKind::FIN_MARKING_GUIDE:
                printed = printFinMarkingGuide(section.pages);
                break;
        }
        if (!printed)
        {
            return printed;
        }
        m_plan.m_sections.push_back(std::move(section));
        return {};
    }

    /// The rule when it is added, the page-fit pages, and the plan.
    [[nodiscard]] TemplatePrintPlan finish()
    {
        if (m_plan.m_addsRule)
        {
            // Add a ruler to the output.
            const std::size_t rule =
                addPart(PartKind::RULE, nullptr, std::make_unique<Rule>(Rule::Orientation::BOTTOM));
            addToPageFit(rule);
        }

        Section pageFit{.item = std::nullopt, .pages = {}};
        for (const std::vector<std::size_t>& placed : m_pageFit.fitPrintComponents())
        {
            Page page{.kind = PageKind::PAGE_FIT, .placements = {}};
            for (const std::size_t index : placed)
            {
                const std::size_t         part      = m_pageFitParts[index];
                const PrintableComponent& printable = *m_plan.m_printables[part];
                page.placements.push_back(Placement{.part = part,
                                                    .x    = printable.getOffsetX(),
                                                    .y    = printable.getOffsetY(),
                                                    .crop = std::nullopt});
            }
            pageFit.pages.push_back(std::move(page));
        }
        m_plan.m_sections.push_back(std::move(pageFit));
        return std::move(m_plan);
    }

private:
    /// The design report's pages (PrintController.java:101-105); none in a plan without the
    /// reports. An error when the report cannot be laid out on the page.
    [[nodiscard]] Result<void> printDesignReport(std::vector<Page>& pages)
    {
        if (m_reports == nullptr)
        {
            return {};
        }
        Result<DesignReport> report =
            DesignReport::create(m_reports->document, m_plan.m_pageSize, m_reports->figureRotation,
                                 m_reports->preferences, m_reports->measurer,
                                 m_reports->designReportTexts, m_reports->simulationsUpdated);
        if (!report)
        {
            return std::unexpected(std::move(report.error()));
        }
        addReportPages(report->pages(), pages);
        m_plan.m_designReportFigure = report->figure();
        return {};
    }

    /// The Monte Carlo report's pages (PrintController.java:106-112) and its charts; none in a
    /// plan without the reports. An error when the report cannot be laid out on the page.
    [[nodiscard]] Result<void> printMonteCarloReport(std::vector<Page>& pages)
    {
        if (m_reports == nullptr)
        {
            return {};
        }
        const Result<MonteCarloReportModel> report =
            MonteCarloReportModel::create(m_reports->monteCarloReportData, m_plan.m_pageSize,
                                          m_reports->measurer, m_reports->monteCarloReportTexts);
        if (!report)
        {
            return std::unexpected(report.error());
        }
        addReportPages(report->pages(), pages);
        m_plan.m_monteCarloCharts = MonteCarloReportCharts::create(
            m_reports->monteCarloReportData, report->charts(),
            MonteCarloReportCharts::Units::defaults(), m_reports->monteCarloReportChartTexts);
        return {};
    }

    /// The parts detail's pages, of the stages @p stages (PrintController.java:113-124); none in
    /// a plan without the reports. An error when the report cannot be laid out on the page.
    [[nodiscard]] Result<void> printPartsDetail(const std::set<int>& stages,
                                                std::vector<Page>&   pages)
    {
        if (m_reports == nullptr)
        {
            return {};
        }
        Result<PartsDetail> report = PartsDetail::create(
            *m_rocket, stages, m_plan.m_pageSize, m_reports->measurer, m_reports->partsDetailTexts);
        if (!report)
        {
            return std::unexpected(std::move(report.error()));
        }
        addReportPages(report->pages(), pages);
        return {};
    }

    /// A report's pages @p reportPages as pages of the plan. What follows them starts on a new
    /// page, as after PrintController's idoc.newPage().
    static void addReportPages(std::span<const std::vector<PrintItem>> reportPages,
                               std::vector<Page>&                      pages)
    {
        for (const std::vector<PrintItem>& items : reportPages)
        {
            pages.push_back(reportPage(items));
        }
    }

    /// A report's page that draws @p items.
    [[nodiscard]] static Page reportPage(const std::vector<PrintItem>& items)
    {
        return Page{.kind = PageKind::REPORT, .placements = {}, .items = items};
    }

    /// The nose cones' (@p noseCones) or the transitions' templates (TransitionStrategy); the
    /// rule is added when one was made.
    [[nodiscard]] Result<void> printTransitions(bool noseCones, std::vector<Page>& pages)
    {
        for (const Transition* const transition : TransitionStrategy::goDeep(*m_rocket, noseCones))
        {
            QTROCKET_ASSERT(transition != nullptr);
            const PartKind    kind = dynamic_cast<const NoseCone*>(transition) != nullptr
                                         ? PartKind::NOSE_CONE
                                         : PartKind::TRANSITION;
            const std::size_t part =
                addPart(kind, transition, TransitionStrategy::render(*transition));
            if (Result<void> rendered = render(part, pages); !rendered)
            {
                return rendered;
            }
            m_plan.m_addsRule = true;
        }
        return {};
    }

    /// The centering rings' templates (CenteringRingStrategy); the rule is added.
    [[nodiscard]] Result<void> printCenteringRings(std::vector<Page>& pages)
    {
        for (const CenteringRing* const ring : CenteringRingStrategy::goDeep(*m_rocket))
        {
            const std::size_t part =
                addPart(PartKind::CENTERING_RING, ring, CenteringRingStrategy::render(*ring));
            if (Result<void> rendered = render(part, pages); !rendered)
            {
                return rendered;
            }
        }
        m_plan.m_addsRule = true;
        return {};
    }

    /// The fin templates of @p stages (FinSetPrintStrategy); the rule is added.
    [[nodiscard]] Result<void> printFinSets(const std::set<int>& stages, std::vector<Page>& pages)
    {
        for (const FinSet* const finSet : FinSetPrintStrategy::goDeep(*m_rocket))
        {
            std::unique_ptr<PrintableFinSet> printable =
                FinSetPrintStrategy::render(*finSet, stages, m_settings);
            if (printable == nullptr)
            {
                continue;
            }
            const std::size_t part = addPart(PartKind::FIN_SET, finSet, std::move(printable));
            if (Result<void> rendered = render(part, pages); !rendered)
            {
                return rendered;
            }
        }
        m_plan.m_addsRule = true;
        return {};
    }

    /// The fin marking guide (FinMarkingGuideStrategy); the rule is added.
    [[nodiscard]] Result<void> printFinMarkingGuide(std::vector<Page>& pages)
    {
        const FinMarkingGuide& guide = m_plan.m_finMarkingGuide.emplace(*m_rocket);
        m_plan.m_parts.push_back(Part{.kind          = PartKind::FIN_MARKING_GUIDE,
                                      .componentId   = std::nullopt,
                                      .componentName = {},
                                      .width         = guide.getWidth(),
                                      .height        = guide.getHeight()});
        m_plan.m_printables.emplace_back();
        const std::size_t part = m_plan.m_parts.size() - 1;
        m_plan.m_addsRule      = true;

        switch (FinMarkingGuideStrategy::layoutOf(guide, m_plan.m_pageSize))
        {
            case FinMarkingGuideStrategy::Layout::NONE:
                return {};
            case FinMarkingGuideStrategy::Layout::ONE_PAGE:
                pages.push_back(Page{
                    .kind       = PageKind::ONE_PAGE,
                    .placements = {Placement{.part = part, .x = 0, .y = 0, .crop = std::nullopt}}});
                return {};
            case FinMarkingGuideStrategy::Layout::TILED:
                // createImage(): getWidth() + 25 by getHeight() + 25, counted without Java's wrap.
                // The height ends a margin below the last "Front" tab (OpenRocket bug 193), where
                // Java's raster ends with the drawing.
                return tile(part, std::int64_t{guide.getWidth()} + FinMarkingGuide::kImageMargin,
                            std::int64_t{guide.getHeight()} + FinMarkingGuide::kImageMargin,
                            guide.getHeight() - FinMarkingGuide::kMargin, pages);
        }
        QTROCKET_UNREACHABLE();
    }

    /// AbstractPrintStrategy.render(): the part @p part to the page-fit layout when it fits a
    /// page, else tiled into @p pages.
    [[nodiscard]] Result<void> render(std::size_t part, std::vector<Page>& pages)
    {
        const Part& made = m_plan.m_parts[part];
        if (AbstractPrintStrategy::fitsOnOnePage(m_plan.m_pageSize, made.width, made.height))
        {
            addToPageFit(part);
            return {};
        }
        return tile(part, made.width, made.height, made.height, pages);
    }

    /// renderImageAcrossPages(): a page per crop of the part @p part's image of @p imageWidth x
    /// @p imageHeight points, but for those that start below @p drawnHeight, where nothing is
    /// drawn; none when a side is not positive. An error when the tiles would
    /// take more than kMaxTiledPages pages in all.
    [[nodiscard]] Result<void> tile(std::size_t part, std::int64_t imageWidth,
                                    std::int64_t imageHeight, int drawnHeight,
                                    std::vector<Page>& pages)
    {
        m_tiledPages += PageTiling::cropCount(imageWidth, imageHeight, m_plan.m_pageSize);
        if (m_tiledPages > kMaxTiledPages)
        {
            return fail(ErrorCode::INVALID_ARGUMENT,
                        std::format("The templates are too large to print: they would need "
                                    "more than {} pages.",
                                    kMaxTiledPages));
        }
        if (imageWidth <= 0 || imageHeight <= 0)
        {
            return {};
        }
        // Within the bound, the image's sides are ints.
        for (const IntRectangle& crop : PageTiling::crops(
                 static_cast<int>(imageWidth), static_cast<int>(imageHeight), m_plan.m_pageSize))
        {
            if (crop.y > drawnHeight)
            {
                continue;
            }
            pages.push_back(Page{
                .kind       = PageKind::TILE,
                .placements = {Placement{.part = part,
                                         .x = Detail::javaIntSubtract(PageTiling::kMargin, crop.x),
                                         .y = Detail::javaIntSubtract(PageTiling::kMargin, crop.y),
                                         .crop = crop}}});
        }
        return {};
    }

    /// Adds the part @p printable of @p component (null for the rule) as a part of @p kind and
    /// gives its index.
    std::size_t addPart(PartKind kind, const RocketComponent* component,
                        std::unique_ptr<PrintableComponent> printable)
    {
        QTROCKET_ASSERT(printable != nullptr);
        Part made{.kind          = kind,
                  .componentId   = std::nullopt,
                  .componentName = {},
                  .width         = printable->getWidth(),
                  .height        = printable->getHeight()};
        if (component != nullptr)
        {
            made.componentId   = component->getId();
            made.componentName = component->getName();
        }
        m_plan.m_parts.push_back(std::move(made));
        m_plan.m_printables.push_back(std::move(printable));
        return m_plan.m_parts.size() - 1;
    }

    /// pageFitPrint.addComponent() of the part @p part.
    void addToPageFit(std::size_t part)
    {
        m_pageFit.addComponent(*m_plan.m_printables[part]);
        m_pageFitParts.push_back(part);
    }

    /// The rocket the plan is of (not null).
    const Rocket* m_rocket;
    /// What the reports are made from; null in a plan of the templates alone.
    const ReportInputs* m_reports;
    PrintSettings       m_settings;
    TemplatePrintPlan   m_plan;
    PageFitLayout       m_pageFit;
    /// The part of each component added to the page-fit layout, in its order.
    std::vector<std::size_t> m_pageFitParts;
    /// The pages the tiles take so far.
    std::int64_t m_tiledPages{0};
};

Result<TemplatePrintPlan> TemplatePrintPlan::create(const Rocket&         rocket,
                                                    const PrintSelection& selection,
                                                    const PrintSettings&  settings)
{
    return Builder::plan(rocket, selection, settings, nullptr);
}

Result<TemplatePrintPlan> TemplatePrintPlan::create(const ReportInputs&   inputs,
                                                    const PrintSelection& selection,
                                                    const PrintSettings&  settings)
{
    return Builder::plan(inputs.document.getRocket(), selection, settings, &inputs);
}

std::vector<const TemplatePrintPlan::Page*> TemplatePrintPlan::getPages() const
{
    std::vector<const Page*> pages;
    pages.reserve(getPageCount());
    for (const Section& section : m_sections)
    {
        for (const Page& page : section.pages)
        {
            pages.push_back(&page);
        }
    }
    return pages;
}

std::size_t TemplatePrintPlan::getPageCount() const noexcept
{
    std::size_t count = 0;
    for (const Section& section : m_sections)
    {
        count += section.pages.size();
    }
    return count;
}

std::vector<PrintItem> TemplatePrintPlan::drawingOf(const Placement& placement) const
{
    QTROCKET_ASSERT(placement.part < m_parts.size());
    if (m_parts[placement.part].kind == PartKind::FIN_MARKING_GUIDE)
    {
        QTROCKET_ASSERT(m_finMarkingGuide.has_value());
        const FinMarkingGuide& guide = *m_finMarkingGuide;
        return placement.crop.has_value()
                   ? movedBy(guide.paintComponent(), placement.x, placement.y)
                   : guide.print();
    }
    const PrintableComponent* const printable = m_printables[placement.part].get();
    QTROCKET_ASSERT(printable != nullptr);
    return placement.crop.has_value()
               ? movedBy(printable->paintComponent(), placement.x, placement.y)
               : printable->print();
}

std::optional<IntRectangle> TemplatePrintPlan::clipOf(const Placement& placement) noexcept
{
    if (!placement.crop.has_value())
    {
        return std::nullopt;
    }
    return IntRectangle{.x      = PageTiling::kMargin,
                        .y      = PageTiling::kMargin,
                        .width  = placement.crop->width,
                        .height = placement.crop->height};
}

const PrintableComponent* TemplatePrintPlan::getPrintable(std::size_t part) const
{
    QTROCKET_ASSERT(part < m_printables.size());
    return m_printables[part].get();
}

}  // namespace QtRocket
