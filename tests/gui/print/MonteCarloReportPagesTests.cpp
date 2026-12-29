// The Monte Carlo report as Print design info prints it: MonteCarloReportTest, OpenRocket's JUnit
// test of the PDF, on the analysis OpenRocket flew for it (the case junit-a4 of the golden family
// monte-carlo-report). The page's items and the PDF come from PrintPagePainter.

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QRectF>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "figure/RecordingPaintDevice.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PaintedItems.h"
#include "print/PdfReadback.h"
#include "print/PrintPageChecks.h"

namespace QtRocket::Gui
{

namespace
{

using MonteCarloReportPagesTest = Gui::Test::GuiTest;
using Gui::Test::PdfReadback;
using Gui::Test::RecordedPaint;
using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCaseData;

/// The case junit-a4, or null after a failure of the current test.
[[nodiscard]] const MonteCarloReportCaseData* junitCase()
{
    for (const MonteCarloReportCase& reportCase : QtRocket::Test::monteCarloReportCases())
    {
        if (reportCase.name == "junit-a4")
        {
            const Result<MonteCarloReportCaseData>& data =
                QtRocket::Test::loadMonteCarloReportCase(reportCase);
            if (data.has_value())
            {
                return &*data;
            }
        }
    }
    ADD_FAILURE() << "no case junit-a4";
    return nullptr;
}

/// The plan of the report of @p data alone on A4, or null after a failure of the current test. The
/// analyses are the case's, so the design is any.
[[nodiscard]] std::unique_ptr<TemplatePrintPlan> reportPlan(const OpenRocketDocument&       design,
                                                            const MonteCarloReportCaseData& data)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    if (fonts == nullptr)
    {
        return nullptr;
    }
    const InMemoryPreferences preferences;
    PrintSelection            selection;
    selection.add(std::nullopt, PrintableKind::MONTE_CARLO_REPORT);
    Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(ReportInputs{.document    = design,
                                               .preferences = preferences,
                                               .measurer = fonts->measurer(PdfFonts::Face::SERIF),
                                               .monteCarloReportData = data.data},
                                  selection, PrintSettings(PaperSize::A4));
    if (!plan.has_value())
    {
        ADD_FAILURE() << plan.error().toString();
        return nullptr;
    }
    return std::make_unique<TemplatePrintPlan>(std::move(*plan));
}

/// Whether a text of @p pages contains @p text.
[[nodiscard]] bool isPainted(const std::vector<std::vector<RecordedPaint>>& pages,
                             const QString&                                 text)
{
    return std::ranges::any_of(pages, [&](const std::vector<RecordedPaint>& page) {
        return std::ranges::any_of(page, [&](const RecordedPaint& record) {
            return record.kind == RecordedPaint::Kind::TEXT && record.text.contains(text);
        });
    });
}

/// How many calls of @p records in @p box show the data of a chart: those clipped to less than
/// the box.
[[nodiscard]] std::ptrdiff_t dataCallsIn(const std::vector<RecordedPaint>& records,
                                         const Rectangle2D&                box)
{
    const QRectF bounds(box.x, box.y, box.width, box.height);
    return std::ranges::count_if(records, [&](const RecordedPaint& record) {
        const QRectF clip = record.clip.has_value() ? record.clip->boundingRect() : QRectF();
        return !clip.isNull() && bounds.contains(clip) && clip.width() < bounds.width() - 1.0;
    });
}

// Port of the PDF's assertions of MonteCarloReportTest.writesConfigurationLandingAndMetricSections
// (swing gui/print/MonteCarloReportTest.java:75-103), on the result OpenRocket flew of that test's
// scenario. Its other assertions, on the box plot's chart, are the core's
// MonteCarloReportCharts.TheBoxPlotIsAHorizontalCategoryPlot.
//
// One assertion is replaced: assertTrue(output.size() > 50_000, "charts should be embedded in the
// report"). OpenRocket embeds a picture of each chart, QtRocket paints them as vectors, so the
// PDF's size says nothing. What stands for it: every page of the metrics holds two charts whose
// data are painted, the landing chart is painted, and the PDF has no picture.
TEST_F(MonteCarloReportPagesTest, WritesConfigurationLandingAndMetricSections)
{
    const MonteCarloReportCaseData* const data = junitCase();
    ASSERT_NE(data, nullptr);
    const std::unique_ptr<OpenRocketDocument> design = OpenRocketDocumentFactory::createNewRocket();
    const std::unique_ptr<TemplatePrintPlan>  plan   = reportPlan(*design, *data);
    ASSERT_NE(plan, nullptr);
    const InMemoryPreferences preferences;
    const PdfFonts* const     fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const PrintPagePainter painter(
        *fonts, PrintPagePainter::picturesOf(*plan, design->getRocket(), preferences));

    const std::vector<std::vector<RecordedPaint>> pages = Gui::Test::paintedPages(*plan, painter);
    EXPECT_GE(pages.size(), 8U)
        << "the report should include a combined histogram and box-plot page for each metric";
    const Result<std::vector<std::byte>> pdf = painter.toPdf(*plan, QStringLiteral("Report"));
    ASSERT_TRUE(pdf.has_value()) << pdf.error().toString();
    const Result<PdfReadback> read = PdfReadback::read(*pdf);
    ASSERT_TRUE(read.has_value()) << read.error().toString();
    EXPECT_GE(read->pageCount(), 8);

    for (const QString& text :
         {QStringLiteral("Monte Carlo analysis report"), QStringLiteral("Report simulation"),
          QStringLiteral("Input uncertainties"), QStringLiteral("Landing dispersion"),
          QStringLiteral("Flight metrics")})
    {
        EXPECT_TRUE(isPainted(pages, text)) << text.toStdString();
    }

    // In place of the PDF's size.
    std::size_t metricPages = 0;
    std::size_t charts      = 0;
    for (std::size_t index = 0; index < pages.size(); ++index)
    {
        std::vector<MonteCarloReportChart::Kind> kinds;
        for (const PrintItem& item : plan->getPages().at(index)->items)
        {
            if (item.kind() == PrintItem::Kind::CHART)
            {
                kinds.push_back(plan->monteCarloCharts()[static_cast<std::size_t>(item.reference())]
                                    .chart()
                                    .kind);
                EXPECT_GT(dataCallsIn(pages.at(index), item.bounds()), 2) << index;
            }
        }
        charts += kinds.size();
        if (!kinds.empty() && kinds.front() != MonteCarloReportChart::Kind::LANDING)
        {
            ++metricPages;
            EXPECT_EQ(kinds, (std::vector<MonteCarloReportChart::Kind>{
                                 MonteCarloReportChart::Kind::HISTOGRAM,
                                 MonteCarloReportChart::Kind::BOX_PLOT}))
                << index;
        }
    }
    EXPECT_EQ(charts, plan->monteCarloCharts().size());
    EXPECT_EQ(charts, (2 * metricPages) + 1);
    EXPECT_GE(metricPages, 6U);
    EXPECT_EQ(read->imageCount(), 0);
}

}  // namespace

}  // namespace QtRocket::Gui
