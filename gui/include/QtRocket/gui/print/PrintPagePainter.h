#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "QtRocket/gui/print/MonteCarloReportChartPainter.h"
#include "QtRocket/gui/print/PrintItemPainter.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/util/Error.h"

class QPainter;
class QString;

namespace QtRocket
{
class DesignReportFigure;
class Preferences;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class PdfFonts;

/// Paints the pages of a print plan (the core's TemplatePrintPlan), the templates' and the
/// reports' alike, and writes them into a PDF: the drawing half of OpenRocket's PrintController,
/// whose templates and reports draw themselves onto iText's pages. The core has decided every
/// page, every place and every text; nothing is laid out here. With any QPainter whose unit the
/// caller made one point, y down from the page's top left corner.
///
/// PrintItemPainter draws the lines, areas and texts. The reports' pictures are drawn here, each
/// into its item's box:
/// - FIGURE: the design report's figure, by DesignReportFigurePainter;
/// - CHART: a chart of the Monte Carlo report, by MonteCarloReportChartPainter;
/// - ICON: the component's large icon (ComponentIcons), the picture the parts detail laid out at
///   0.6 points a pixel (OpenRocket's PartsDetailVisitorStrategy adds the ImageIcon's image to
///   its table), pixel for pixel and without loss: a QImage of the file, as a QIcon's pixmap
///   would follow the screen's pixel ratio, and with QPainter::LosslessImageRendering, as
///   QPdfWriter makes a JPEG of a picture otherwise.
///
/// OpenRocket bug 235: Printing switches the application to the light theme and can leave it there;
/// the icons follow the theme. OpenRocket prints the icons of the theme the program shows: in the
/// parts detail alone, which switches no theme, the dark theme's pale ones on white paper. Here
/// they are the light theme's files in every theme.
///
/// The rocket is read only, and nothing of a plan, a rocket or its pictures is kept beyond a call
/// but the Pictures the caller gave.
class PrintPagePainter
{
public:
    /// What the pictures of a report's items are painted from. A plan of templates has none and
    /// needs none.
    struct Pictures
    {
        /// The design report's figure, what a FIGURE shows (TemplatePrintPlan::
        /// designReportFigure()), and with it the rocket it is the figure of and the preferences
        /// that hold the default colours and line styles; all three, or null.
        const DesignReportFigure* figure{nullptr};
        const Rocket*             rocket{nullptr};
        const Preferences*        preferences{nullptr};
        /// The Monte Carlo report's charts, which a CHART's reference is an index into
        /// (TemplatePrintPlan::monteCarloCharts()).
        // NOLINTNEXTLINE(readability-redundant-member-init): a designated initializer omits it
        std::span<const MonteCarloReportCharts::Chart> charts{};
    };

    /// A painter whose texts are in @p fonts (which must outlive it: PdfFonts::instance()), of
    /// pages without pictures.
    explicit PrintPagePainter(const PdfFonts& fonts) noexcept;
    /// The same with @p pictures, what they point to outliving it.
    PrintPagePainter(const PdfFonts& fonts, const Pictures& pictures) noexcept;

    /// The pictures of @p plan, a plan of @p rocket's design, in @p preferences' default colours
    /// and line styles; they point into all three.
    [[nodiscard]] static Pictures picturesOf(const TemplatePrintPlan& plan, const Rocket& rocket,
                                             const Preferences& preferences);

    /// Paints @p page of @p plan: each placement's drawing in turn (TemplatePrintPlan::drawingOf(),
    /// which stands on the page already), a tile's clipped to its crop (clipOf()), then the
    /// page's own items. The painter's state is restored afterwards.
    /// @throws BugError for an item whose picture is not in the Pictures
    void paintPage(QPainter& painter, const TemplatePrintPlan& plan,
                   const TemplatePrintPlan::Page& page) const;

    /// Paints @p items in order. The painter's state is restored afterwards.
    /// @throws BugError for an item whose picture is not in the Pictures
    void paintItems(QPainter& painter, std::span<const PrintItem> items) const;

    /// The PDF of @p plan: its pages (TemplatePrintPlan::getPages()) in their order, each of its
    /// page size, with the title @p title (the design's name). A plan without a page gives one
    /// blank page (PdfDocument). An Error when the PDF cannot be made: a page size a PDF cannot
    /// have, a page Qt does not begin.
    /// @throws BugError for an item whose picture is not in the Pictures
    [[nodiscard]] Result<std::vector<std::byte>> toPdf(const TemplatePrintPlan& plan,
                                                       const QString&           title) const;

private:
    /// The icons already read: a file is read once per call, and Qt writes a picture it was given
    /// before into a PDF once.
    class Icons;

    /// paintPage() with @p icons.
    void paintPage(QPainter& painter, const TemplatePrintPlan& plan,
                   const TemplatePrintPlan::Page& page, Icons& icons) const;
    /// paintItems() with @p icons.
    void paintItems(QPainter& painter, std::span<const PrintItem> items, Icons& icons) const;

    /// Paints the FIGURE @p item.
    void paintFigure(QPainter& painter, const PrintItem& item) const;
    /// Paints the CHART @p item.
    void paintChart(QPainter& painter, const PrintItem& item) const;

    PrintItemPainter             m_items;
    MonteCarloReportChartPainter m_charts;
    Pictures                     m_pictures;
};

}  // namespace QtRocket::Gui
