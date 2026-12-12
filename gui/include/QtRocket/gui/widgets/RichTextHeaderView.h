#pragma once

#include <QFont>
#include <QHeaderView>
#include <QObject>
#include <QSize>
#include <QString>
#include <Qt>

class QPainter;
class QRect;
class QTextDocument;
class QWidget;

namespace QtRocket::Gui
{

/// A table header whose sections show an HTML text as Swing's table header shows it (decision
/// O-M7-18): a section whose text (the model's Qt::DisplayRole header data) starts with "<html>",
/// ignoring case, is drawn as rich text, the subscripts of OpenRocket's component analysis
/// headers ("<html>Pressure C<sub>D</sub>", "<html>C<sub>N<sub>&alpha;</sub></sub>") as
/// subscripts; any other text is drawn by QHeaderView itself. Swing's JLabel renders such a text
/// as HTML (BasicHTML), where QHeaderView would draw its tags.
///
/// A rich-text section is the style's header section without its label, then the text laid out
/// by a QTextDocument in the header's font and its section text colour (the palette's
/// ButtonText), centred in the style's label rectangle as the style centres a label (the
/// section's text alignment); its size is the style's size of the section for the text without
/// its tags, widened and heightened to the laid-out text's, both measured as QHeaderView measures
/// a section (the model's Qt::FontRole or the header's font, in bold; the sort indicator's room
/// while indicators are shown), so that a rich section is as wide as a plain one of its text
/// without the tags (in a font whose bold is much wider, measuring in the regular weight made it
/// narrower than that). Everything else is QHeaderView's:
/// the clicks, the moves and resizes, the tool tips (the model's Qt::ToolTipRole header data).
///
/// Deviation from Swing: the text is laid out by Qt's HTML subset (QTextDocument), whose
/// subscript is a smaller font lowered by Qt's rule, where Swing's HTML renderer shrinks and
/// lowers it by its own.
class RichTextHeaderView final : public QHeaderView
{
    Q_OBJECT

public:
    /// A header of @p orientation.
    explicit RichTextHeaderView(Qt::Orientation orientation, QWidget* parent = nullptr);
    ~RichTextHeaderView() override;
    RichTextHeaderView(const RichTextHeaderView&)            = delete;
    RichTextHeaderView& operator=(const RichTextHeaderView&) = delete;
    RichTextHeaderView(RichTextHeaderView&&)                 = delete;
    RichTextHeaderView& operator=(RichTextHeaderView&&)      = delete;

    /// Whether @p text is drawn as rich text: whether it starts with "<html>", ignoring case (as
    /// Swing tells an HTML text).
    [[nodiscard]] static bool isRichText(const QString& text);

    /// The text @p text shows, without its tags: the rich text's plain text, a plain text as it
    /// is ("<html>Pressure C<sub>D</sub>" shows "Pressure CD").
    [[nodiscard]] static QString shownText(const QString& text);

protected:
    void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override;
    [[nodiscard]] QSize sectionSizeFromContents(int logicalIndex) const override;

private:
    /// The model's text of the section @p logicalIndex (empty without a model).
    [[nodiscard]] QString sectionText(int logicalIndex) const;
    /// Lays @p text out in @p document in @p font, without margins.
    static void layOut(QTextDocument& document, const QString& text, const QFont& font);
};

}  // namespace QtRocket::Gui
