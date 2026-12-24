#pragma once

#include <vector>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

class FinSet;

/// The fin template (OpenRocket's Swing gui/print/PrintableFinSet): one fin's outline at 1:1 with
/// its root, and its tab when it has one, filled in the template fill colour and outlined in the
/// template border colour of the print settings (the only template that uses them). The fin's
/// height runs down the page (the fin seen from the side, mirrored: cut out and turned over).
///
/// The outlines are FinSet::getFinPointsWithRoot() and getTabPointsWithRoot() in points as
/// floats ((float) toPoints(x), (float) toPoints(y)) in two float paths of the non-zero rule, the
/// fin's closed and the tab's closed when it has points. Java tracks the int extremes with (int)
/// Math.min(float, int) and (int) Math.max(float, int): the int converted to a float, compared, the
/// result truncated. The size is (maxX - minX + 1, maxY - minY + 1); a tab through the wall gives
/// a negative minY, and the drawing moves down by it.
///
/// Java's TemplateProperties hands the colours over through Swing's UIManager (process-wide,
/// set from the print settings before each print); here the part is given them
/// (PrintSettings::getTemplateFillColor() and getTemplateBorderColor(), whose defaults are
/// PrintSettings::kDefaultTemplateFillColor and kDefaultTemplateBorderColor). The part is made
/// from the fin set's values at construction and keeps no pointer to it.
class PrintableFinSet : public AbstractPrintable
{
public:
    /// The template of @p finSet, filled in @p fillColor and outlined in @p lineColor
    /// (TemplateProperties.getFillColor() and getLineColor()).
    PrintableFinSet(const FinSet& finSet, const Color& fillColor, const Color& lineColor);

    /// The int minimum x and y of the points (Java's minX and minY).
    [[nodiscard]] int getMinX() const noexcept { return m_minX; }
    [[nodiscard]] int getMinY() const noexcept { return m_minY; }

    /// The fin's outline in points (Java's finPolygon) and the tab's (finTabPolygon, empty
    /// without a tab), in the fin's frame.
    [[nodiscard]] const FigurePath& getFinPolygon() const noexcept { return m_finPolygon; }
    [[nodiscard]] const FigurePath& getFinTabPolygon() const noexcept { return m_finTabPolygon; }

protected:
    /// The translation Java's draw() makes itself (its translate() override does nothing): the
    /// print offset plus |minX| when minX is below it, else 0, and the same for y, in Java's int
    /// arithmetic.
    [[nodiscard]] Point2D translation() const noexcept override;

    /// draw(Graphics2D) without its translation: the fin and the tab filled in the fill colour,
    /// then both outlined with the thin stroke in the line colour (an empty tab path draws
    /// nothing, as Java's).
    [[nodiscard]] std::vector<PrintItem> draw() const override;

private:
    FigurePath m_finPolygon;
    FigurePath m_finTabPolygon;
    int        m_minX{0};
    int        m_minY{0};
    Color      m_fillColor;
    Color      m_lineColor;
};

}  // namespace QtRocket
