#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/rocket/ComponentKind.h"

namespace QtRocket
{

class ReportTable;

/// A picture of a report, which the GUI paints: a FIGURE, a CHART or an ICON of a width and a
/// height in points, and which one (PrintItem::box()'s reference; an ICON's is its component's
/// kind, forIcon()).
struct ReportBox
{
    PrintItem::Kind kind{PrintItem::Kind::FIGURE};
    float           width{0.0F};
    float           height{0.0F};
    int             reference{0};

    /// The ICON of a component of @p component's kind, @p width by @p height.
    [[nodiscard]] static ReportBox forIcon(ComponentKind component, float width,
                                           float height) noexcept;
};

/// A cell of a report's table (an iText PdfPCell): paragraphs, another table or a picture, the
/// room around them and the borders.
///
/// The height of a cell is its paddings and what it holds (the paragraphs' lines, each its
/// leading high; the nested table's rows; the picture), or fixedHeight; a row is as high as its
/// highest cell. The first baseline is the top padding and the first leading below the cell's
/// top.
struct ReportCell
{
    /// Where a cell's content stands in a row higher than it.
    enum class VerticalAlignment
    {
        TOP,
        /// Lowered by half of what the row is higher than the cell's own height.
        MIDDLE,
    };

    /// The padding of a PdfPCell on each side.
    static constexpr float kDefaultPadding = 2.0F;

    /// The width of a PdfPCell's border.
    static constexpr float kDefaultBorderWidth = 0.5F;

    /// The paragraphs, one below the other (each broken as ReportLineBreaking::CELL breaks it,
    /// for the cell's width less the side paddings; their spacings count for nothing here).
    std::vector<ReportParagraph> paragraphs;
    /// A table in the cell instead: as wide as the cell less its side paddings, every complete
    /// row of it (header rows mean nothing here), the last one drawn down to the cell's bottom
    /// padding (iText stretches the last row of a table in a cell).
    std::shared_ptr<const ReportTable> table;
    /// A picture in the cell instead.
    std::optional<ReportBox> box;

    float paddingLeft{kDefaultPadding};
    float paddingRight{kDefaultPadding};
    float paddingTop{kDefaultPadding};
    float paddingBottom{kDefaultPadding};

    /// The sides that have a border: a line of borderWidth along the cell's edge, as long as
    /// the edge. All four make one closed outline.
    bool  borderTop{false};
    bool  borderBottom{false};
    bool  borderLeft{false};
    bool  borderRight{false};
    float borderWidth{kDefaultBorderWidth};
    /// True for a cell whose borders iText draws inside its edges, each line half its width in
    /// from the edge and one by one: a cell that was given a width for one side
    /// (PdfPCell.setBorderWidthTop(), which makes its borders "variable"), as the two cells of
    /// DesignReport's flight data and motor tables.
    bool insetBorders{false};

    /// How many columns the cell takes (no more than its row has left).
    int colspan{1};

    /// Where a picture stands between the side paddings. (A paragraph has its own alignment.)
    ReportAlignment   horizontalAlignment{ReportAlignment::LEFT};
    VerticalAlignment verticalAlignment{VerticalAlignment::TOP};

    /// The cell's height, whatever it holds, when above 0.
    float fixedHeight{0.0F};

    /// ITextHelper.createCell(text, ...): the default paddings and one paragraph of @p text in
    /// @p style with new Paragraph(text, font)'s leading (ReportParagraph::ofText()).
    [[nodiscard]] static ReportCell ofText(std::string text, const ReportTextStyle& style);

    /// new PdfPCell(new Phrase(text, font)) with setPadding(padding), the cells of
    /// MonteCarloReport: one paragraph of @p text in @p style whose leading is the font's size.
    [[nodiscard]] static ReportCell ofPhrase(std::string text, const ReportTextStyle& style,
                                             float padding);

    /// A cell that holds @p paragraph, with the default paddings.
    [[nodiscard]] static ReportCell ofParagraph(ReportParagraph paragraph);

    /// new PdfPCell(table): @p nested without paddings.
    [[nodiscard]] static ReportCell ofTable(ReportTable nested);

    /// new PdfPCell(image): @p picture without paddings.
    [[nodiscard]] static ReportCell ofBox(const ReportBox& picture);

    /// Sets the four paddings to @p padding (PdfPCell.setPadding()).
    void setPadding(float padding) noexcept;

    /// Sets which sides have a border.
    void setBorders(bool top, bool bottom, bool left, bool right) noexcept;
};

/// A row of a table measured for a width: every cell's lines, nested rows or picture, ready to be
/// placed. ReportTable::layOut() makes the rows, ReportFlow places them and splits one that is
/// higher than the page has room for.
class ReportTableRow
{
public:
    ReportTableRow();
    ~ReportTableRow();
    ReportTableRow(const ReportTableRow& other);
    ReportTableRow& operator=(const ReportTableRow& other);
    ReportTableRow(ReportTableRow&& other) noexcept;
    ReportTableRow& operator=(ReportTableRow&& other) noexcept;

    /// The height of the row: that of its highest cell.
    [[nodiscard]] float height() const noexcept;

    /// Appends what the row draws to @p items, its top left corner at (@p left, @p top) and
    /// @p height high: the texts, the pictures and the borders, which follow the height given
    /// (a row is drawn higher than height() as the first part of a split row and as the last
    /// row of a nested table).
    void appendItems(float left, float top, float height, std::vector<PrintItem>& items) const;

    /// True when iText starts the row in a room of @p available points rather than leave it to
    /// the next page: a cell's first line ends above the room's foot (not exactly at it, where
    /// split() still takes it), a cell's picture fits, or a cell that holds a table has any room,
    /// whether a row of that table fits or not.
    [[nodiscard]] bool startsWithin(float available) const noexcept;

    /// The row in two parts, the first for a room of @p available points: of every cell the
    /// lines, the nested rows or the picture that fit there between its paddings, and the rest in
    /// the second part, whose cells keep their paddings. A nested row goes into a part whole;
    /// only where a second part is split again and even its first nested row does not fit is that
    /// one split in the same way. (So a cell whose first nested row does not fit leaves the
    /// first part empty and splits the row in the second, as iText does.) Nothing when no cell
    /// has anything that fits or would go on otherwise in the second part.
    [[nodiscard]] std::optional<std::pair<ReportTableRow, ReportTableRow>> split(
        float available) const;

private:
    friend class ReportTable;
    struct Cell;

    std::vector<Cell> m_cells;
};

/// A table of a printed report (an iText PdfPTable as wide as the page between its margins, or
/// as the cell it is nested in): columns of relative widths, filled cell by cell from the left,
/// row after row. ReportFlow puts it on pages.
class ReportTable
{
public:
    /// A table of the columns @p relativeWidths (PdfPTable.setWidths(); BugError for none or
    /// for a width that is not above 0): a column is as wide as the table times its part of the
    /// widths' sum.
    explicit ReportTable(std::vector<float> relativeWidths);

    /// A table of @p columns columns of one width (new PdfPTable(columns)).
    [[nodiscard]] static ReportTable ofColumns(int columns);

    /// Adds @p cell to the row that is being filled, or starts the next one (PdfPTable.
    /// addCell()). A colspan beyond the row's end is cut to it.
    void addCell(ReportCell cell);

    [[nodiscard]] int columnCount() const noexcept
    {
        return static_cast<int>(m_relativeWidths.size());
    }
    [[nodiscard]] const std::vector<float>& relativeWidths() const noexcept
    {
        return m_relativeWidths;
    }

    /// The cells by row. The last row may lack cells: iText drops such a row, and so do
    /// completeRowCount() and layOut().
    [[nodiscard]] const std::vector<std::vector<ReportCell>>& rows() const noexcept
    {
        return m_rows;
    }

    /// How many rows are complete.
    [[nodiscard]] std::size_t completeRowCount() const noexcept;

    /// Room above and below the table on the page (ReportFlow says when it is left out).
    [[nodiscard]] float spacingBefore() const noexcept { return m_spacingBefore; }
    void                setSpacingBefore(float spacing) noexcept { m_spacingBefore = spacing; }
    [[nodiscard]] float spacingAfter() const noexcept { return m_spacingAfter; }
    void                setSpacingAfter(float spacing) noexcept { m_spacingAfter = spacing; }

    /// How many of the first rows are drawn again at the top of every page the table goes on
    /// to (PdfPTable.setHeaderRows()).
    [[nodiscard]] int headerRows() const noexcept { return m_headerRows; }
    void              setHeaderRows(int rows) noexcept { m_headerRows = rows; }

    /// True when the table has a complete row that is no header row. iText prints nothing of
    /// another table, and leaves no room for it.
    [[nodiscard]] bool isPrinted() const noexcept;

    /// The complete rows, measured for a table @p width wide by @p measurer.
    [[nodiscard]] std::vector<ReportTableRow> layOut(float                     width,
                                                     const ReportTextMeasurer& measurer) const;

private:
    std::vector<float>                   m_relativeWidths;
    std::vector<std::vector<ReportCell>> m_rows;
    /// The columns the last row has taken.
    int   m_filled{0};
    float m_spacingBefore{0.0F};
    float m_spacingAfter{0.0F};
    int   m_headerRows{0};
};

}  // namespace QtRocket
