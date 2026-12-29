// The design report and the parts detail of Print design info, painted (print/PrintPagePainter),
// against OpenRocket's own pages: for each of the 71 cases of the golden family print-report (47
// design reports, 24 parts details), the design's report is planned on the case's paper, every
// page painted on a recording device, and what is painted read back: the texts, the tables'
// lines, the icons and the figure, the figure's drawing calls one by one for the 26 design
// reports whose files hold them.

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/util/Error.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PrintPageChecks.h"
#include "print/PrintReportGoldens.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::kPrintReportDesignReport;
using QtRocket::Test::kPrintReportPartsDetail;
using QtRocket::Test::PrintReportCase;
using QtRocket::Test::PrintReportCaseData;
using QtRocket::Test::printReportCases;

using Differences = std::vector<std::string>;

/// The report of @p reportCase alone, a parts detail of its stages.
[[nodiscard]] PrintSelection selectionOf(const PrintReportCase& reportCase)
{
    PrintSelection selection;
    if (reportCase.kind == kPrintReportDesignReport)
    {
        selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    }
    for (const int stage : reportCase.stages)
    {
        selection.add(stage, PrintableKind::PARTS_DETAIL);
    }
    return selection;
}

/// The settings that print on the paper of @p reportCase.
[[nodiscard]] PrintSettings settingsOf(const PrintReportCase& reportCase)
{
    PrintSettings settings(reportCase.paper);
    settings.setPaperOrientation(reportCase.orientation);
    return settings;
}

/// The differences of the painted pages @p pages from @p data.
[[nodiscard]] Differences pageDifferences(
    const std::vector<std::vector<Test::RecordedPaint>>& pages, const PrintReportCaseData& data)
{
    if (pages.size() != data.pages.size())
    {
        return {std::format("{} pages, OpenRocket's {}", pages.size(), data.pages.size())};
    }
    Differences differences;
    for (std::size_t index = 0; index < pages.size(); ++index)
    {
        const std::string difference =
            Test::reportPageDifference(pages.at(index), data.pages.at(index),
                                       data.figure.has_value() ? &*data.figure : nullptr);
        if (!difference.empty())
        {
            differences.push_back(std::format("page {}: {}", index + 1, difference));
        }
    }
    return differences;
}

/// The differences of the painted report of @p reportCase from OpenRocket's.
[[nodiscard]] Differences caseDifferences(const PrintReportCase& reportCase)
{
    const Result<PrintReportCaseData>& data   = QtRocket::Test::loadPrintReportCase(reportCase);
    const Result<LoadedDocument>       loaded = QtRocket::Test::loadPrintReportDesign(reportCase);
    const Result<PdfFonts>&            fonts  = PdfFonts::instance();
    if (!data.has_value() || !loaded.has_value() || !fonts.has_value())
    {
        return {"the case, its design or the fonts cannot be loaded"};
    }
    // As the generator's: nothing stored.
    const InMemoryPreferences       preferences;
    const Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(ReportInputs{.document       = *loaded->document,
                                               .figureRotation = reportCase.rotation,
                                               .preferences    = preferences,
                                               .measurer = fonts->measurer(PdfFonts::Face::SERIF)},
                                  selectionOf(reportCase), settingsOf(reportCase));
    if (!plan.has_value())
    {
        return {plan.error().toString()};
    }
    const PrintPagePainter painter(
        *fonts, PrintPagePainter::picturesOf(*plan, loaded->document->getRocket(), preferences));
    return pageDifferences(Test::paintedPages(*plan, painter), *data);
}

class PrintReportPagesGolden : public Gui::Test::GuiTest,
                               public ::testing::WithParamInterface<PrintReportCase>
{ };

TEST_P(PrintReportPagesGolden, ThePagesArePaintedAsOpenRocketPrintsThem)
{
    EXPECT_EQ(caseDifferences(GetParam()), Differences{});
}

INSTANTIATE_TEST_SUITE_P(DesignReports, PrintReportPagesGolden,
                         ::testing::ValuesIn(printReportCases(kPrintReportDesignReport)),
                         QtRocket::Test::printReportCaseTestName);
INSTANTIATE_TEST_SUITE_P(PartsDetails, PrintReportPagesGolden,
                         ::testing::ValuesIn(printReportCases(kPrintReportPartsDetail)),
                         QtRocket::Test::printReportCaseTestName);

using PrintReportPagesGoldenFamily = Gui::Test::GuiTest;

TEST_F(PrintReportPagesGoldenFamily, TheDrawingCallsOfTwentySixFiguresAreCompared)
{
    int figures = 0;
    for (const PrintReportCase& reportCase : printReportCases(kPrintReportDesignReport))
    {
        const Result<PrintReportCaseData>& data = QtRocket::Test::loadPrintReportCase(reportCase);
        ASSERT_TRUE(data.has_value()) << data.error().toString();
        if (data->figure.has_value() && !data->figure->drawing.empty())
        {
            ++figures;
        }
    }
    EXPECT_EQ(figures, 26);
}

}  // namespace

}  // namespace QtRocket::Gui
