#pragma once

#include <cstddef>
#include <functional>

#include <QMetaObject>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QString>

#include <rocketplot/PlotWidget.h>
#include <rocketplot/Series.h>

namespace QtRocket::Gui
{

/// The readout of a plot: the tool tips of OpenRocket's charts (a JFreeChart ChartPanel with tool
/// tips on, its renderers' tool tip generators: SimulationChart's, the component analysis plot's,
/// the Monte Carlo charts' and the optimizer's) on a rocketplot PlotWidget. OpenRocket shows the
/// tool tip of the chart entity under the pointer; here the plot's crosshair, which the readout
/// leaves as the plot has it (on, CrosshairMode::SNAP: DataPlot's constructor,
/// PlotInputBindings::setReadoutOnly()), snaps to the data point nearest the pointer, and a tool
/// tip shows the text the owner's provider gives for where the crosshair is (the critic's G7 of
/// Milestone 4). DataPlot's readout is one; a chart that is no DataPlot (Milestone 7's Monte Carlo
/// and optimizer charts) makes its own.
///
/// At every move of the crosshair (PlotWidget::crosshairMoved(): it moved, appeared or left, or
/// the data under it changed) the readout asks the provider for the text of where the crosshair
/// is now (a Target: the point it is on, or none, and where it is), unless it is not shown, which
/// has no text. A text is shown at the point the crosshair is on (where the plot draws it, on its
/// series' y axis), or else at the crosshair (a provider that answers for a place that is no data
/// point: the body of a box, whose points are its five statistics, rocketplot's N24); an empty
/// text hides the tool tip, once: the readout tells nothing again until it has a text again. It
/// shows them through QToolTip, over the plot, or through the hook a test gives (setHook()),
/// which keeps the tests' QToolTip windows away (a tool tip window is a top-level widget a test
/// must not leave).
///
/// Its owner makes it a child (makeChild()) and calls stop() in its destructor when the provider
/// uses the owner's members: the plot, a child of the owner too, may still signal while it goes,
/// after those members have gone.
class PlotReadout final : public QObject
{
    Q_OBJECT

public:
    /// Where the crosshair is when the readout asks for a text.
    struct Target
    {
        /// The series whose point the crosshair is on (PlotWidget::crosshairSeries()), null while
        /// it is on none, and that point (PlotWidget::crosshairIndex(), one of the series' points;
        /// 0 while on none).
        const rocketplot::Series* series = nullptr;
        std::size_t               point  = 0;
        /// Where the crosshair is in data coordinates, y on the plot's yAxis()
        /// (PlotWidget::crosshairPosition()): on a point, the point's place, as rocketplot draws
        /// the crosshair there.
        QPointF position;
    };

    /// The text of @p target: the tool tip OpenRocket shows there, or an empty text for none.
    using TextProvider = std::function<QString(const Target& target)>;
    /// Shows @p text at @p globalPosition as the readout's tool tip, or hides the tool tip when
    /// @p text is empty.
    using Hook = std::function<void(const QPoint& globalPosition, const QString& text)>;

    /// The readout of @p plot, its texts from @p provider (which must not be empty), a child of
    /// @p parent. It shows nothing until the crosshair moves.
    PlotReadout(rocketplot::PlotWidget& plot, TextProvider provider, QObject* parent);
    /// Hides a tool tip it shows through QToolTip.
    ~PlotReadout() override;
    PlotReadout(const PlotReadout&)            = delete;
    PlotReadout& operator=(const PlotReadout&) = delete;
    PlotReadout(PlotReadout&&)                 = delete;
    PlotReadout& operator=(PlotReadout&&)      = delete;

    /// The tool tip from now on: @p hook, or, for an empty one, QToolTip (the default).
    void setHook(Hook hook);

    /// The text shown now: of where the crosshair was when it last moved; empty while it shows
    /// none.
    [[nodiscard]] const QString& text() const noexcept { return m_text; }

    /// Asks the provider again for where the crosshair is now, as a move of the crosshair does:
    /// for an owner whose texts changed while the crosshair stayed (nothing once stopped).
    void refresh();

    /// Stops following the plot: no more texts are asked for or shown, and a tool tip it shows
    /// through QToolTip goes (a hook is not called). For the owner's destructor; calling it again
    /// does nothing.
    void stop();
    /// Whether stop() was called.
    [[nodiscard]] bool isStopped() const noexcept { return m_stopped; }

private:
    /// The text and the tool tip's place for where the crosshair is now.
    void update();
    /// Hides a tool tip shown through QToolTip.
    void hideOwnToolTip() const;

    QPointer<rocketplot::PlotWidget> m_plot;
    TextProvider                     m_provider;
    Hook                             m_hook;
    QString                          m_text;
    QMetaObject::Connection          m_connection;
    bool                             m_stopped = false;
};

}  // namespace QtRocket::Gui
