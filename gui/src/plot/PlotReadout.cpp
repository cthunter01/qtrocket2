#include "QtRocket/gui/plot/PlotReadout.h"

#include <cstddef>
#include <optional>
#include <utility>

#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QToolTip>

#include <rocketplot/PlotWidget.h>
#include <rocketplot/Series.h>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

PlotReadout::PlotReadout(rocketplot::PlotWidget& plot, TextProvider provider, QObject* parent)
  : QObject(parent), m_plot(&plot), m_provider(std::move(provider))
{
    QTROCKET_ASSERT(m_provider);
    m_connection = connect(&plot, &rocketplot::PlotWidget::crosshairMoved, this,
                           guarded([this] { update(); }));
}

PlotReadout::~PlotReadout()
{
    hideOwnToolTip();
}

void PlotReadout::setHook(Hook hook)
{
    m_hook = std::move(hook);
}

void PlotReadout::refresh()
{
    if (!m_stopped)
    {
        update();
    }
}

void PlotReadout::stop()
{
    if (m_stopped)
    {
        return;
    }
    m_stopped = true;
    disconnect(m_connection);
    hideOwnToolTip();
}

void PlotReadout::update()
{
    rocketplot::PlotWidget* const plot = m_plot.data();
    if (plot == nullptr)
    {
        return;
    }
    QString                      text;
    QPoint                       position;
    const std::optional<QPointF> crosshair = plot->crosshairPosition();
    if (crosshair.has_value())
    {
        // On a point: the point, where the plot draws it on its series' axis; else the crosshair.
        Target  target{.series = nullptr, .point = 0, .position = *crosshair};
        QPointF at                               = plot->mapFromData(*crosshair);
        const rocketplot::Series* const  snapped = plot->crosshairSeries();
        const std::optional<std::size_t> index   = plot->crosshairIndex();
        if (snapped != nullptr && index.has_value() && *index < snapped->size())
        {
            target.series = snapped;
            target.point  = *index;
            at            = plot->mapFromData(QPointF(snapped->x(*index), snapped->y(*index)),
                                              snapped->yAxis());
        }
        text = m_provider(target);
        if (!text.isEmpty())
        {
            position = plot->mapToGlobal(at.toPoint());
        }
    }
    if (text.isEmpty() && m_text.isEmpty())
    {
        return;
    }
    m_text = text;
    if (m_hook)
    {
        m_hook(position, text);
    }
    else if (text.isEmpty())
    {
        QToolTip::hideText();
    }
    else
    {
        QToolTip::showText(position, text, plot);
    }
}

void PlotReadout::hideOwnToolTip() const
{
    if (!m_text.isEmpty() && !m_hook)
    {
        QToolTip::hideText();
    }
}

}  // namespace QtRocket::Gui
