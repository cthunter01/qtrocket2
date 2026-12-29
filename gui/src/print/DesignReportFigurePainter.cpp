#include "QtRocket/gui/print/DesignReportFigurePainter.h"

#include <QPainter>
#include <QTransform>

#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure/RocketFigureGeometry.h"
#include "QtRocket/gui/figure/CGCaret.h"
#include "QtRocket/gui/figure/CPCaret.h"
#include "QtRocket/gui/figure/Caret.h"
#include "QtRocket/gui/figure/RocketFigurePainter.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/ThemePalettes.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Gui
{

namespace
{

/// From the figure's metres to the page's points.
[[nodiscard]] QTransform projectionOf(const DesignReportFigure& figure)
{
    const DesignReportFigure::Transform& transform = figure.transform();
    return {transform.scaleX, 0, 0, transform.scaleY, transform.translateX, transform.translateY};
}

/// Paints @p caret in the light theme's colour; its place is in the painter's coordinates, the
/// figure's metres, of which @p scale pixels of the figure make one.
void paintCaret(QPainter& painter, const Caret& caret, double scale)
{
    caret.paint(painter, scale,
                ThemeColors::themeColor(caret.colorKey(), ThemeColors::Theme::LIGHT));
}

}  // namespace

void DesignReportFigurePainter::paint(QPainter& painter, const DesignReportFigure& figure,
                                      const Rocket& rocket) const
{
    if (!figure.drawn())
    {
        return;
    }
    const QTransform projection = projectionOf(figure);

    // Every stage, on a copy, as DesignReport measured the figure: the design keeps its stages.
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();
    // The geometry points into the rocket: it is painted before anything else can happen to it.
    const RocketFigureGeometry geometry = RocketFigureGeometry::build(
        configuration, FigureView::SIDE, figure.rotation(), {}, m_preferences->isShowMarkers());
    RocketFigurePainter(*m_preferences, ThemePalettes::light(), ThemeColors::Theme::LIGHT)
        .paint(painter, geometry, projection, {}, DesignReportFigure::kFudgeFactor);

    painter.save();
    painter.setWorldTransform(projection, true);
    const Point2D cp = figure.cpCaretMetres();
    const Point2D cg = figure.cgCaretMetres();
    paintCaret(painter, CPCaret(cp.x, cp.y), figure.scale());
    paintCaret(painter, CGCaret(cg.x, cg.y), figure.scale());
    painter.restore();
}

}  // namespace QtRocket::Gui
