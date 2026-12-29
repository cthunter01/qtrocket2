// The Monte Carlo report of Print design info, painted (print/PrintPagePainter with
// MonteCarloReportChartPainter), against OpenRocket's own: for each of the 19 cases of the golden
// family monte-carlo-report, the case's analyses are laid out by the core on the case's page,
// every page painted on a recording device, and what is painted read back: the texts and the
// tables' lines against OpenRocket's PDF, and in every chart's box the chart with its texts,
// points, bars, boxes and lines against what OpenRocket's JFreeChart chart holds.

#include <cstddef>
#include <format>
#include <string>
#include <vector>

#include <QPainter>
#include <QSizeF>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/util/Error.h"
#include "figure/RecordingPaintDevice.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PaintedItems.h"
#include "print/PrintPageChecks.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCaseData;

using Differences = std::vector<std::string>;

/// The differences of the painted report of @p reportCase from OpenRocket's.
[[nodiscard]] Differences caseDifferences(const MonteCarloReportCase& reportCase)
{
    const Result<MonteCarloReportCaseData>& data =
        QtRocket::Test::loadMonteCarloReportCase(reportCase);
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!data.has_value() || !fonts.has_value())
    {
        return {(data.has_value() ? fonts.error() : data.error()).toString()};
    }
    const Result<MonteCarloReportModel> model = MonteCarloReportModel::create(
        data->data, reportCase.pageSize, fonts->measurer(PdfFonts::Face::SERIF));
    if (!model.has_value())
    {
        return {model.error().toString()};
    }
    if (model->pages().size() != data->pages.size())
    {
        return {
            std::format("{} pages, OpenRocket's {}", model->pages().size(), data->pages.size())};
    }
    const std::vector<MonteCarloReportCharts::Chart> charts = MonteCarloReportCharts::create(
        data->data, model->charts(), MonteCarloReportCharts::Units::defaults());
    const PrintPagePainter painter(*fonts, PrintPagePainter::Pictures{.charts = charts});
    const QSizeF           size(static_cast<double>(reportCase.pageSize.width),
                                static_cast<double>(reportCase.pageSize.height));
    Differences            differences;
    for (std::size_t index = 0; index < data->pages.size(); ++index)
    {
        const std::vector<Test::RecordedPaint> records = Test::paintedOn(
            size, [&](QPainter& device) { painter.paintItems(device, model->pages()[index]); });
        const std::string difference = Test::monteCarloReportPageDifference(
            records, data->pages.at(index), charts, data->chartRecords);
        if (!difference.empty())
        {
            differences.push_back(std::format("page {}: {}", index + 1, difference));
        }
    }
    return differences;
}

class MonteCarloReportPagesGolden : public Gui::Test::GuiTest,
                                    public ::testing::WithParamInterface<MonteCarloReportCase>
{ };

TEST_P(MonteCarloReportPagesGolden, ThePagesArePaintedAsOpenRocketPrintsThem)
{
    EXPECT_EQ(caseDifferences(GetParam()), Differences{});
}

INSTANTIATE_TEST_SUITE_P(Cases, MonteCarloReportPagesGolden,
                         ::testing::ValuesIn(QtRocket::Test::monteCarloReportCases()),
                         QtRocket::Test::monteCarloReportCaseTestName);

}  // namespace

}  // namespace QtRocket::Gui
