#include "QtRocket/gui/plot/PlotReadout.h"

#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include <QPoint>
#include <QPointF>
#include <QString>

#include <gtest/gtest.h>
#include <rocketplot/BarSeries.h>
#include <rocketplot/LineSeries.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Series.h>
#include <rocketplot/enums.h>
#include <rocketplot/text.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/plot/PlotInputBindings.h"
#include "QtRocket/util/BugError.h"
#include "plot/PlotReadback.h"

// OpenRocket has no JUnit test of its charts' tool tips. What is expected is a ChartPanel's tool
// tip (its renderers' tool tip generators) as QtRocket's plots show it: the text of the data point
// the snapping crosshair is on (DataPlotTests.cpp and SimulationPlotTests.cpp test DataPlot's
// readout, which is one of these), and for Milestone 7's charts that are no DataPlots the text of
// a place that is no point (a box's body) and of a bar.

namespace QtRocket::Gui
{

namespace
{

using PlotReadoutTest = Gui::Test::GuiTest;

constexpr int kPlotWidth  = 500;
constexpr int kPlotHeight = 350;

/// What a readout hook was given: each text, and where.
struct HookRecorder
{
    void operator()(const QPoint& position, const QString& text) const
    {
        texts->push_back(text);
        positions->push_back(position);
    }

    std::shared_ptr<std::vector<QString>> texts     = std::make_shared<std::vector<QString>>();
    std::shared_ptr<std::vector<QPoint>>  positions = std::make_shared<std::vector<QPoint>>();
};

/// What a provider was asked: each target.
struct ProviderRecorder
{
    [[nodiscard]] QString operator()(const PlotReadout::Target& target) const
    {
        targets->push_back(target);
        if (target.series == nullptr)
        {
            return {};
        }
        return QStringLiteral("%1 point %2").arg(target.series->name()).arg(target.point);
    }

    std::shared_ptr<std::vector<PlotReadout::Target>> targets =
        std::make_shared<std::vector<PlotReadout::Target>>();
};

/// A provider of a text for a place that is no point (a box's body): "inside" there, nothing on a
/// point; it keeps the last place it was asked about.
struct PlaceRecorder
{
    [[nodiscard]] QString operator()(const PlotReadout::Target& target) const
    {
        if (target.series != nullptr)
        {
            return {};
        }
        *place = target.position;
        return QStringLiteral("inside");
    }

    std::shared_ptr<std::optional<QPointF>> place = std::make_shared<std::optional<QPointF>>();
};

/// A provider whose text on a point counts how often it was asked: "answer <n>".
struct CountingProvider
{
    [[nodiscard]] QString operator()(const PlotReadout::Target& target) const
    {
        ++*asked;
        return target.series != nullptr ? QStringLiteral("answer %1").arg(*asked) : QString();
    }

    std::shared_ptr<int> asked = std::make_shared<int>(0);
};

/// A plot with two lines, laid out at its size, its crosshair snapping to the data.
class TwoLines
{
public:
    TwoLines()
    {
        static_cast<void>(m_plot.addLine(std::vector{0.0, 1.0, 2.0, 3.0},
                                         std::vector{0.0, 10.0, 15.0, 12.0},
                                         rocketplot::literalText(QStringLiteral("Low"))));
        static_cast<void>(m_plot.addLine(std::vector{0.0, 1.0, 2.0, 3.0},
                                         std::vector{20.0, 30.0, 40.0, 35.0},
                                         rocketplot::literalText(QStringLiteral("High"))));
        m_plot.resize(kPlotWidth, kPlotHeight);
        m_plot.setCrosshairMode(rocketplot::CrosshairMode::SNAP);
        m_plot.setCrosshairEnabled(true);
    }

    [[nodiscard]] rocketplot::PlotWidget& plot() noexcept { return m_plot; }

    /// A place in the plot area far from every point.
    [[nodiscard]] QPointF awayFromTheData()
    {
        static_cast<void>(m_plot.grab());
        return m_plot.plotArea().bottomRight() - QPointF(3.0, 3.0);
    }

private:
    rocketplot::PlotWidget m_plot;
};

TEST_F(PlotReadoutTest, ShowsTheProvidersTextOfThePointTheCrosshairIsOn)
{
    TwoLines               lines;
    const HookRecorder     hook;
    const ProviderRecorder provider;
    PlotReadout            readout(lines.plot(), provider, nullptr);
    readout.setHook(hook);
    EXPECT_TRUE(readout.text().isEmpty());

    const Gui::Test::CrosshairReadback on =
        Gui::Test::moveCrosshairToPoint(lines.plot(), 1, 2, QPointF(2.0, -1.0));
    ASSERT_EQ(on, (Gui::Test::CrosshairReadback{.series = 1, .point = 2}));
    const QString expected =
        rocketplot::literalText(QStringLiteral("High")) + QStringLiteral(" point 2");
    EXPECT_EQ(readout.text(), expected);
    ASSERT_EQ(hook.texts->size(), 1U);
    EXPECT_EQ(hook.texts->back(), expected);
    // At the point, where the plot draws it, not at the pointer.
    const QPointF point = lines.plot().mapFromData(QPointF(2.0, 40.0));
    EXPECT_EQ(hook.positions->back(), lines.plot().mapToGlobal(point.toPoint()));
    ASSERT_FALSE(provider.targets->empty());
    EXPECT_EQ(provider.targets->back().series, lines.plot().series().at(1));
    EXPECT_EQ(provider.targets->back().point, 2U);
}

TEST_F(PlotReadoutTest, TheToolTipGoesOnceWhenTheCrosshairLeavesTheData)
{
    TwoLines           lines;
    const HookRecorder hook;
    PlotReadout        readout(lines.plot(), ProviderRecorder(), nullptr);
    readout.setHook(hook);
    static_cast<void>(Gui::Test::moveCrosshairToPoint(lines.plot(), 0, 1));
    ASSERT_FALSE(readout.text().isEmpty());

    const QPointF away = lines.awayFromTheData();
    EXPECT_EQ(Gui::Test::moveCrosshairTo(lines.plot(), away), (Gui::Test::CrosshairReadback{}));
    EXPECT_TRUE(readout.text().isEmpty());
    ASSERT_EQ(hook.texts->size(), 2U);
    EXPECT_TRUE(hook.texts->back().isEmpty());
    // Off the data again: nothing more to hide.
    static_cast<void>(Gui::Test::moveCrosshairTo(lines.plot(), away - QPointF(5.0, 0.0)));
    EXPECT_EQ(hook.texts->size(), 2U);
}

TEST_F(PlotReadoutTest, AProviderCanAnswerForAPlaceThatIsNoPoint)
{
    // A box's body (rocketplot's N24): the crosshair follows the pointer there, on no point, and
    // the provider is told where it is.
    TwoLines            lines;
    const HookRecorder  hook;
    const PlaceRecorder provider;
    PlotReadout         readout(lines.plot(), provider, nullptr);
    readout.setHook(hook);
    const QPointF away = lines.awayFromTheData();
    static_cast<void>(Gui::Test::moveCrosshairTo(lines.plot(), away));
    EXPECT_EQ(readout.text(), QStringLiteral("inside"));
    ASSERT_TRUE(provider.place->has_value());
    const QPointF data  = lines.plot().mapToData(away);
    const QPointF asked = provider.place->value_or(QPointF());
    EXPECT_NEAR(asked.x(), data.x(), (1e-9 * std::abs(data.x())) + 1e-9);
    EXPECT_NEAR(asked.y(), data.y(), (1e-9 * std::abs(data.y())) + 1e-9);
    ASSERT_EQ(hook.positions->size(), 1U);
    // At the crosshair, which is at the pointer.
    EXPECT_EQ(hook.positions->back(), lines.plot().mapToGlobal(away.toPoint()));
}

TEST_F(PlotReadoutTest, RefreshAsksAgainWhereTheCrosshairIs)
{
    TwoLines               lines;
    const HookRecorder     hook;
    const CountingProvider provider;
    PlotReadout            readout(lines.plot(), provider, nullptr);
    readout.setHook(hook);
    static_cast<void>(Gui::Test::moveCrosshairToPoint(lines.plot(), 0, 3));
    const QString first = readout.text();
    readout.refresh();
    EXPECT_NE(readout.text(), first);
    EXPECT_EQ(readout.text(), QStringLiteral("answer %1").arg(*provider.asked));
    EXPECT_EQ(hook.texts->size(), 2U);
}

TEST_F(PlotReadoutTest, AStoppedReadoutAsksAndShowsNothing)
{
    TwoLines               lines;
    const HookRecorder     hook;
    const ProviderRecorder provider;
    PlotReadout            readout(lines.plot(), provider, nullptr);
    readout.setHook(hook);
    EXPECT_FALSE(readout.isStopped());
    readout.stop();
    readout.stop();
    EXPECT_TRUE(readout.isStopped());
    static_cast<void>(Gui::Test::moveCrosshairToPoint(lines.plot(), 0, 1));
    readout.refresh();
    EXPECT_TRUE(provider.targets->empty());
    EXPECT_TRUE(hook.texts->empty());
    EXPECT_TRUE(readout.text().isEmpty());
}

TEST_F(PlotReadoutTest, AnEmptyProviderIsABug)
{
    TwoLines lines;
    EXPECT_THROW(
        { const PlotReadout readout(lines.plot(), PlotReadout::TextProvider(), nullptr); },
        BugError);
}

TEST_F(PlotReadoutTest, OnAReadoutOnlyChartTheCrosshairFindsTheBarUnderThePointer)
{
    // Milestone 7's histogram (MonteCarloMetricsPanel: a ChartPanel with its tool tips alone): a
    // bar's tool tip anywhere over it, as JFreeChart's bar entity is the whole bar.
    rocketplot::PlotWidget             plot;
    const rocketplot::BarSeries* const bars =
        plot.addBars(std::vector{0.0, 1.0, 2.0, 3.0}, std::vector{2.0, 5.0, 3.0},
                     rocketplot::literalText(QStringLiteral("Runs")));
    plot.resize(kPlotWidth, kPlotHeight);
    PlotInputBindings::setReadoutOnly(plot);
    const HookRecorder     hook;
    const ProviderRecorder provider;
    PlotReadout            readout(plot, provider, nullptr);
    readout.setHook(hook);

    static_cast<void>(plot.grab());
    // Low in the middle bar, far below its top (the point its crosshair goes to).
    const QPointF inside = plot.mapFromData(QPointF(1.5, 0.5));
    EXPECT_EQ(Gui::Test::moveCrosshairTo(plot, inside),
              (Gui::Test::CrosshairReadback{.series = 0, .point = 1}));
    ASSERT_FALSE(provider.targets->empty());
    EXPECT_EQ(provider.targets->back().series, bars);
    EXPECT_EQ(provider.targets->back().point, 1U);
    EXPECT_EQ(readout.text(),
              rocketplot::literalText(QStringLiteral("Runs")) + QStringLiteral(" point 1"));
}

}  // namespace

}  // namespace QtRocket::Gui
