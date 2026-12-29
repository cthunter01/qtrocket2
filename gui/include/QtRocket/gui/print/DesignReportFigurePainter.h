#pragma once

class QPainter;

namespace QtRocket
{
class DesignReportFigure;
class Preferences;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// Paints the design report's figure, the side view of the design with every stage, into the page:
/// the picture of the report's FIGURE item (OpenRocket's DesignReport.paintRocketDiagram() with
/// PrintFigure, a RocketFigure without a window, printed onto iText's Graphics2D). Where it stands
/// and how large it is, the core has decided (DesignReportFigure); this class draws, with any
/// QPainter whose unit the caller made one point, y down from the page's top left corner.
///
/// - The rocket as the design view draws it (RocketFigurePainter): the selected flight
///   configuration of a copy with every stage active, turned by the figure's rotation, nothing
///   selected; without the pod sets' and the booster sets' own shapes when the preferences show
///   those only while selected (Preferences::isShowMarkers(): PrintFigure inherits RocketFigure's
///   rule).
///   A line is one pixel of the figure wide, DesignReportFigure::kFudgeFactor (0.4) points: Java's
///   stroke of 1 / scale metres.
/// - Over it the caret of the CP, then that of the CG, in Java's order (the figure's relative
///   extras), at the design view's size in pixels of the figure: 5.6 points across. A caret at a
///   NaN is not shown (a design without components).
///
/// The figure is not cut at the item's box: OpenRocket sets no clip, and a caret may stand
/// outside the rocket.
///
/// OpenRocket bug 235: Printing switches the application to the light theme and can leave it there;
/// the icons follow the theme. OpenRocket paints the figure in the colours of the theme the
/// program shows, so it applies the light one before it prints (DesignReport.java:205) and the
/// user's when the report is written (PrintController.java:101-105), which a report that fails
/// never reaches. Here the colours are the light theme's by their own names, whatever the
/// application shows: ThemeColors::Theme::LIGHT for the components' default colours and the
/// carets, the light palette's for the motors; the application's palette and theme are neither
/// read nor changed. A colour the user gave a component, or saved as the default of its class,
/// is printed as it is.
///
/// Deviation from OpenRocket: PrintFigure fills its rectangle white first; the page is white
/// already, and nothing is under the figure.
class DesignReportFigurePainter
{
public:
    /// A painter with the default colours and line styles of @p preferences (which must outlive
    /// it).
    explicit DesignReportFigurePainter(const Preferences& preferences) noexcept
      : m_preferences(&preferences)
    {
    }

    /// Paints @p figure, the design report's of @p rocket, the design it was made of. Nothing for
    /// a figure that is not DesignReportFigure::drawn(). The rocket is read alone, and nothing of
    /// it is kept; the painter's state is restored afterwards.
    void paint(QPainter& painter, const DesignReportFigure& figure, const Rocket& rocket) const;

private:
    const Preferences* m_preferences;
};

}  // namespace QtRocket::Gui
