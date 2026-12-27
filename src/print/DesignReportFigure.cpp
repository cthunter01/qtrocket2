#include "QtRocket/print/DesignReportFigure.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure/RocketFigureGeometry.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// The height of AbstractScaleFigure's border (borderThickness_px), in pixels.
constexpr int kBorderHeight = 20;

/// The numerator of OpenRocket's scale: the figure is 2.2 times the imageable width wide in
/// pixels, 0.88 times in points.
constexpr double kWidthFactor = 2.2;

/// What the text keeps free above the figure's band and below the figure (DesignReport.java:249
/// and the fix's distance of the first line from the figure).
constexpr int kBandOffset     = 70;
constexpr int kBelowFigure    = 9;
constexpr int kFirstLineBelow = 16;

/// @p a * @p b as Java's int multiplication, wrapping around.
[[nodiscard]] constexpr int javaIntMultiply(int a, int b) noexcept
{
    return static_cast<int>(static_cast<std::int64_t>(a) * static_cast<std::int64_t>(b));
}

/// The scale and whether the height gave it.
struct Scale
{
    double value{0.0};
    bool   heightLimited{false};
};

/// The figure's scale for a subject @p width by @p height metres in PW by PH; 0 for a subject
/// without a width.
[[nodiscard]] Scale scaleOf(int pageImageableWidth, int pageImageableHeight, double width,
                            double height) noexcept
{
    if (!(width > 0) || !std::isfinite(width))
    {
        return {};
    }
    Scale scale{.value = (pageImageableWidth * kWidthFactor) / width, .heightLimited = false};
    if (height > 0)
    {
        const double heightScale =
            pageImageableHeight / (DesignReportFigure::kFudgeFactor * height);
        if (heightScale < scale.value)
        {
            scale = {.value = heightScale, .heightLimited = true};
        }
    }
    return scale;
}

}  // namespace

DesignReportFigure DesignReportFigure::create(const PageSize& pageSize, double rotation,
                                              const Rectangle2D& subjectBounds, Point2D cgCaret,
                                              Point2D cpCaret)
{
    using Detail::javaIntAdd;
    using Detail::javaIntSubtract;
    using MathUtil::javaIntCast;

    DesignReportFigure figure;
    figure.m_pageSize      = pageSize;
    figure.m_rotation      = rotation;
    figure.m_subjectBounds = subjectBounds;
    figure.m_cgCaretMetres = cgCaret;
    figure.m_cpCaretMetres = cpCaret;

    // (int) pageSize.getWidth() - (int) pageSize.getBorderWidth() * 2 and
    // (int) pageSize.getHeight() / 2 - (int) pageSize.getBorderWidthTop(), the border widths -1.
    const int pageWidth  = javaIntAdd(javaIntCast(static_cast<double>(pageSize.width)), 2);
    const int pageHeight = javaIntAdd(javaIntCast(static_cast<double>(pageSize.height)) / 2, 1);
    figure.m_pageImageableWidth  = pageWidth;
    figure.m_pageImageableHeight = pageHeight;

    const double width     = subjectBounds.width;
    const double height    = subjectBounds.height;
    const Scale  scale     = scaleOf(pageWidth, pageHeight, width, height);
    figure.m_scale         = scale.value;
    figure.m_heightLimited = scale.heightLimited;

    // The figure's height on the page. Where the height gave the scale it is PH but for the
    // rounding of Java's expression, which would give PH or PH - 1.
    const double figureHeightInPoints = toPoints(PrintUnit::METERS, height);
    figure.m_figureHeightPoints = scale.heightLimited
                                      ? pageHeight
                                      : javaIntCast(figureHeightInPoints * kFudgeFactor *
                                                    (scale.value / toPoints(PrintUnit::METERS, 1)));

    // RocketFigure.updateCanvasOrigin() of the side view, the figure PW by PH pixels.
    const int subjectWidth  = javaIntCast(width * scale.value);
    const int subjectHeight = javaIntCast(height * scale.value);
    const int midX          = std::max(pageWidth, subjectWidth) / 2;
    figure.m_originX        = javaIntSubtract(javaIntSubtract(midX, subjectWidth / 2),
                                              javaIntCast(subjectBounds.x * scale.value));
    figure.m_originY = std::max(pageHeight, javaIntAdd(subjectHeight, 2 * kBorderHeight)) / 2;

    // paintRocketDiagram(): if the y dimension is negative, then it will potentially be drawn
    // off the top of the page; move the origin to allow for this. (A height in metres.)
    const double halfFigureHeight = kFudgeFactor * height / 2;
    figure.m_translationY         = kTranslationY;
    if (subjectBounds.y < 0.0)
    {
        figure.m_translationY = javaIntAdd(kTranslationY, javaIntCast(halfFigureHeight));
    }

    // Where the text starts: OpenRocket's line, or the one below the figure's bottom.
    const int twicePageHeight = javaIntMultiply(pageHeight, 2);
    figure.m_figureBottom =
        figure.m_translationY + (kFudgeFactor * (figure.m_originY + (scale.value * height / 2)));
    figure.m_firstLine =
        javaIntAdd(javaIntAdd(kBandOffset, figure.m_figureHeightPoints), kFirstLineBelow);
    figure.m_diagramHeight =
        javaIntSubtract(javaIntSubtract(twicePageHeight, kBandOffset), figure.m_figureHeightPoints);
    if (figure.m_firstLine < figure.m_figureBottom)
    {
        figure.m_diagramHeight = javaIntAdd(
            javaIntSubtract(
                javaIntSubtract(twicePageHeight, javaIntCast(std::ceil(figure.m_figureBottom))),
                kBelowFigure),
            kFirstLineBelow);
    }

    // translate(20, y) under the Graphics2D's origin, scale(0.4), translate(the origin) and
    // scale(scale, -scale), the figure's projection (AbstractScaleFigure.updateTransform()).
    const double graphicsOffsetY =
        static_cast<double>(pageSize.height) - static_cast<double>(twicePageHeight);
    figure.m_transform = {
        .scaleX     = kFudgeFactor * scale.value,
        .scaleY     = -kFudgeFactor * scale.value,
        .translateX = kTranslationX + (kFudgeFactor * figure.m_originX),
        .translateY = graphicsOffsetY + figure.m_translationY + (kFudgeFactor * figure.m_originY),
    };
    const Transform& transform = figure.m_transform;
    figure.m_bounds            = {
        .x      = transform.translateX + (transform.scaleX * subjectBounds.x),
        .y      = transform.translateY + (transform.scaleY * (subjectBounds.y + height)),
        .width  = transform.scaleX * width,
        .height = -transform.scaleY * height,
    };
    figure.m_drawn = figure.m_bounds.width > 0 && figure.m_bounds.height > 0 &&
                     std::isfinite(figure.m_bounds.width) && std::isfinite(figure.m_bounds.height);
    return figure;
}

DesignReportFigure DesignReportFigure::create(const PageSize&            pageSize,
                                              const FlightConfiguration& configuration,
                                              double rotation, const DesignReportPhysics& physics)
{
    // The bounds alone are read: whether the pod sets' and boosters' markers show changes none.
    const RocketFigureGeometry geometry =
        RocketFigureGeometry::build(configuration, FigureView::SIDE, rotation, {}, false);
    return create(pageSize, rotation, geometry.subjectBounds(), physics.cgCaret, physics.cpCaret);
}

float DesignReportFigure::lineBaseline(int index) const noexcept
{
    // canvas.moveText(x, diagramHeight), moveTextWithLeading(0, -16) and a newline per line, in
    // iText's floats from the page's bottom.
    const float fromBottom = static_cast<float>(m_diagramHeight) -
                             (kLineLeading * static_cast<float>(Detail::javaIntAdd(index, 1)));
    return m_pageSize.height - fromBottom;
}

}  // namespace QtRocket
