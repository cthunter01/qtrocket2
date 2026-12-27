#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintableComponent.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class PrintSelection;
class PrintSettings;
class Rocket;
struct ReportInputs;

/// The pages Print design info prints, in the order OpenRocket's Swing gui/print/PrintController
/// writes them (print(), PrintController.java:77-183): the reports' pages, each a list of drawing
/// items, and the templates' pages with the places of the parts on them.
///
/// The plan is made in one of two ways. create() of a rocket makes the templates' pages alone:
/// each report item (the design report, the Monte Carlo report and the parts detail) has its
/// slot, a section without pages. create() of ReportInputs makes the reports' pages too, in
/// PrintController's order (PrintController.java:99-124): the design report's (DesignReport), the
/// Monte Carlo report's (MonteCarloReportModel, of the analyses the inputs hold; without one it
/// is the page that says so) and the parts detail's (PartsDetail, with the stages ticked for the
/// item) are the pages of their sections, pages of the kind REPORT, each with its items and no
/// placement, laid out on the plan's page (the settings' paper in its orientation).
/// PrintController starts a new page after each report (idoc.newPage()); here a report's pages
/// are its own, so whatever follows starts on a new page, and as each report has at least its
/// title no page between is empty. The design report's FIGURE item refers to
/// designReportFigure(), the Monte Carlo report's CHART items to monteCarloCharts().
///
/// PrintController walks the chosen items in their kinds' order (PrintSelection::entries()); so
/// the PDF is [design report][Monte Carlo report][parts detail][oversized nose cones, tiled]
/// [oversized transitions][oversized centering rings][oversized fins][the fin marking guide: a
/// page or tiled][the page-fit pages: every part that fits a page, and the rule]:
/// - NOSE_CONE_TEMPLATE and TRANSITION_TEMPLATE: TransitionStrategy's nose cones or other
///   transitions, CENTERING_RING_TEMPLATE: CenteringRingStrategy's rings, FIN_TEMPLATE:
///   FinSetPrintStrategy's fin sets of the item's stages (none for an empty set); the nose cones,
///   transitions and rings of every stage. Each part (AbstractPrintStrategy.render()) goes to the
///   one page-fit layout, written last (PageFitLayout), when it fits a page within the margins
///   (AbstractPrintStrategy::fitsOnOnePage()), and is otherwise tiled across pages at once
///   (PageTiling), its section's pages, in the strategy's order.
/// - FIN_MARKING_GUIDE: the guide on a page of its own or tiled (FinMarkingGuideStrategy).
/// - The rule (Rule, orientation BOTTOM) joins the page-fit parts after them (addRule) when the
///   centering ring, fin or fin marking guide item is chosen, whatever it printed, or a nose cone
///   or transition template was made.
/// A page of a part that draws nothing is still a page (a zero-size part keeps its place in the
/// page-fit layout and draws nothing, as Java's), but for the guide (OpenRocket bug 194,
/// FinMarkingGuideStrategy::layoutOf()). A PDF of no page at all gets a blank one (iText's
/// setPageEmpty(false), PrintController.java:165-168): the printer's, as a plan without a page
/// has none to give.
///
/// The parts are made from the rocket's values when the plan is made (snapshots, no pointer into
/// the design) and their drawing is given on request (drawingOf()), so that a plan of many pages
/// holds no copy of a drawing per page.
///
/// Deviations from Java: the tiles are vectors (the user's decision U-M8-4 of 2026-12-23): a
/// tile's drawing is the part's, moved so that the crop's corner is at (PageTiling::kMargin,
/// PageTiling::kMargin) and clipped to the crop there (clipOf()), where Java draws a 72-dpi
/// raster of the part (a white image with the part drawn at offset (0, 0)) and the white is not
/// drawn here. A plan whose tiles would take more than kMaxTiledPages pages is refused with an
/// error (a design whose parts are kilometres long), where Java makes the raster of each part,
/// up to Integer.MAX_VALUE points in all, and runs out of memory or throws. A part to tile whose
/// width or height is 0 or negative (an int cast of Java's that wrapped) gets no page, where
/// Java's raster throws; it would draw nothing (JComponent.print()). OpenRocket bug 194 is
/// fixed (above).
class TemplatePrintPlan
{
public:
    /// The most pages the tiled parts and the tiled guide may take in all; more is refused.
    static constexpr std::int64_t kMaxTiledPages = 10000;

    /// What a part of the plan is.
    enum class PartKind
    {
        /// A nose cone template (PrintableNoseCone).
        NOSE_CONE,
        /// A transition template (PrintableTransition).
        TRANSITION,
        /// A centering ring template (PrintableCenteringRing).
        CENTERING_RING,
        /// A fin template (PrintableFinSet).
        FIN_SET,
        /// The fin marking guide (FinMarkingGuide).
        FIN_MARKING_GUIDE,
        /// The rule (Rule::Orientation::BOTTOM).
        RULE,
    };

    /// A part the plan prints, in the order the strategies make them (every one made, placed or
    /// not: a part to tile that draws nothing gets no page).
    struct Part
    {
        PartKind kind{PartKind::RULE};
        /// The component of a template (getId()); none for the guide and the rule.
        std::optional<Uuid> componentId;
        /// That component's getName() when the plan was made (empty for the guide and the
        /// rule).
        std::string componentName;
        /// The part's size in points (getWidth(), getHeight()).
        int width{0};
        int height{0};
    };

    /// A part drawn on a page.
    struct Placement
    {
        /// The part, an index into getParts().
        std::size_t part{0};
        /// Where the part is drawn: on a page-fit page its print offset (the part's print() draws
        /// it there; the rule and the templates move themselves as Java's translate() does), on
        /// the guide's own page (0, 0), on a tile the margin less the crop's corner, what the
        /// part's drawing at offset (0, 0) is moved by: (m - crop.x, m - crop.y) with m the
        /// margin PageTiling::kMargin.
        int x{0};
        int y{0};
        /// For a tile, the rectangle of the part's image the page shows (PageTiling::crops());
        /// none on the other pages.
        std::optional<IntRectangle> crop;

        [[nodiscard]] bool operator==(const Placement&) const = default;
    };

    /// What a page is.
    enum class PageKind
    {
        /// One crop of a part too large for a page (a template or the guide).
        TILE,
        /// The fin marking guide on a page of its own (printOnOnePage()).
        ONE_PAGE,
        /// A page of the page-fit layout.
        PAGE_FIT,
        /// A page of a report (the design report, the Monte Carlo report or the parts detail):
        /// its drawing is the page's items, and it has no placement.
        REPORT,
    };

    /// A page of the plan.
    struct Page
    {
        PageKind kind{PageKind::PAGE_FIT};
        /// What is drawn on it, in order: one placement on a tile or the guide's page, the parts
        /// in the order PageFitLayout placed them on a page-fit page; none on a REPORT page.
        std::vector<Placement> placements;
        /// A REPORT page's drawing, in page points, in the order the report laid it out: texts,
        /// a table's border lines, and the boxes the GUI paints a picture into (the design
        /// report's FIGURE item, reference DesignReport::kFigureReference: designReportFigure();
        /// the Monte Carlo report's CHART items, each an index into monteCarloCharts(); the
        /// parts detail's ICON items, each a component kind's icon). Empty on the other pages.
        // NOLINTNEXTLINE(readability-redundant-member-init): a designated initializer omits it
        std::vector<PrintItem> items{};

        [[nodiscard]] bool operator==(const Page&) const = default;
    };

    /// The pages of a chosen item, or the page-fit pages.
    struct Section
    {
        /// The chosen item, or none for the page-fit pages, the last section.
        std::optional<PrintableKind> item;
        /// Its pages: a report item's (DESIGN_REPORT, MONTE_CARLO_REPORT, PARTS_DETAIL) REPORT
        /// pages in a plan made of ReportInputs, and none in a plan made of a rocket alone; a
        /// template item's tiled parts' pages (none when every part went to the page-fit
        /// pages); the guide's page or tiles.
        std::vector<Page> pages;
    };

    /// The plan of printing @p selection's items of @p rocket on @p settings' paper in its
    /// orientation (PrintSettings::getPageSize()), the fin templates in its template colours.
    /// Every chosen item has a section, in the kinds' order, and the page-fit pages are the last
    /// section (without pages when nothing went there). The report items' sections have no
    /// pages. An error (INVALID_ARGUMENT) when the tiles would take more than kMaxTiledPages
    /// pages.
    [[nodiscard]] static Result<TemplatePrintPlan> create(const Rocket&         rocket,
                                                          const PrintSelection& selection,
                                                          const PrintSettings&  settings);

    /// The plan of printing @p selection's items of @p inputs' design, the reports among them:
    /// what create() of the design's rocket gives, with the design report's pages in the
    /// DESIGN_REPORT section, the Monte Carlo report's in the MONTE_CARLO_REPORT section and the
    /// parts detail's, of the stages ticked for it, in the PARTS_DETAIL section (the class
    /// comment). Nothing of the design is changed.
    ///
    /// An error (INVALID_ARGUMENT) for a paper a report cannot be laid out on
    /// (DesignReport::create(), MonteCarloReportModel::create(), PartsDetail::create()), for a
    /// chosen Monte Carlo report with an entry without a result and when the tiles would take
    /// more than kMaxTiledPages pages.
    [[nodiscard]] static Result<TemplatePrintPlan> create(const ReportInputs&   inputs,
                                                          const PrintSelection& selection,
                                                          const PrintSettings&  settings);

    /// The page the parts are laid out on.
    [[nodiscard]] const PageSize& getPageSize() const noexcept { return m_pageSize; }

    /// Every part made, in order.
    [[nodiscard]] const std::vector<Part>& getParts() const noexcept { return m_parts; }

    /// The sections, in the order of the PDF.
    [[nodiscard]] const std::vector<Section>& getSections() const noexcept { return m_sections; }

    /// Every page of the sections, in order (pointers into getSections(), valid while the plan
    /// lives).
    [[nodiscard]] std::vector<const Page*> getPages() const;

    /// The number of pages of the sections.
    [[nodiscard]] std::size_t getPageCount() const noexcept;

    /// Whether the rule was added to the page-fit parts (PrintController's addRule).
    [[nodiscard]] bool addsRule() const noexcept { return m_addsRule; }

    /// The drawing of @p placement on its page, in page points: the part's print() at its place
    /// on a page-fit page or the guide's page (nothing for a size that is not positive), the
    /// part's paintComponent() at offset (0, 0) moved by (x, y) on a tile, to be clipped to
    /// clipOf(). A BugError for a placement of a part the plan does not have.
    [[nodiscard]] std::vector<PrintItem> drawingOf(const Placement& placement) const;

    /// The rectangle of the page @p placement's drawing is clipped to: for a tile, the crop at
    /// (PageTiling::kMargin, PageTiling::kMargin); none (the page) otherwise.
    [[nodiscard]] static std::optional<IntRectangle> clipOf(const Placement& placement) noexcept;

    /// The part @p part's printable (a template or the rule); null for the guide, and a BugError
    /// for an index the plan does not have.
    [[nodiscard]] const PrintableComponent* getPrintable(std::size_t part) const;

    /// The fin marking guide, when its item is chosen (null otherwise).
    [[nodiscard]] const FinMarkingGuide* getFinMarkingGuide() const noexcept
    {
        return m_finMarkingGuide.has_value() ? &*m_finMarkingGuide : nullptr;
    }

    /// The design report's figure, what the REPORT pages' FIGURE item of the reference
    /// DesignReport::kFigureReference shows, when the plan has the design report's pages (a plan
    /// made of ReportInputs with DESIGN_REPORT chosen); nothing otherwise. A figure that is not
    /// drawn (DesignReportFigure::drawn(), a design without components) has no FIGURE item.
    [[nodiscard]] const std::optional<DesignReportFigure>& designReportFigure() const noexcept
    {
        return m_designReportFigure;
    }

    /// The Monte Carlo report's charts, what the REPORT pages' CHART items show: an item's
    /// reference is an index into it. In the default units of when the plan was made, as the
    /// report's numbers. Empty in a plan without the Monte Carlo report's pages, and when no
    /// analysis gave a chart.
    [[nodiscard]] const std::vector<MonteCarloReportCharts::Chart>& monteCarloCharts()
        const noexcept
    {
        return m_monteCarloCharts;
    }

private:
    /// What create() makes the plan with (the strategies' walk, the page-fit layout, the count
    /// of tiled pages).
    class Builder;

    TemplatePrintPlan() = default;

    PageSize                                         m_pageSize;
    std::vector<Part>                                m_parts;
    std::vector<std::unique_ptr<PrintableComponent>> m_printables;
    std::optional<FinMarkingGuide>                   m_finMarkingGuide;
    std::optional<DesignReportFigure>                m_designReportFigure;
    std::vector<MonteCarloReportCharts::Chart>       m_monteCarloCharts;
    std::vector<Section>                             m_sections;
    bool                                             m_addsRule{false};
};

}  // namespace QtRocket
