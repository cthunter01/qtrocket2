// A table header that draws its HTML texts as rich text (decision O-M7-18: the component analysis
// tables' headers, "<html>Pressure C<sub>D</sub>", which Swing's header renders as HTML). No
// pixels: what is painted (RecordingPaintDevice's texts) and the sizes.

#include "QtRocket/gui/widgets/RichTextHeaderView.h"

#include <algorithm>

#include <QCoreApplication>
#include <QHeaderView>
#include <QPoint>
#include <QRegion>
#include <QStandardItemModel>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui
{

namespace
{

using RichTextHeaderViewTest = Test::GuiTest;

/// An empty table model with the columns @p names.
class HeaderModel
{
public:
    explicit HeaderModel(const QStringList& names) : m_model(0, static_cast<int>(names.size()))
    {
        m_model.setHorizontalHeaderLabels(names);
    }

    [[nodiscard]] QStandardItemModel* get() noexcept { return &m_model; }

private:
    QStandardItemModel m_model;
};

/// The texts @p header paints in its viewport, each run of a text joined (RecordingPaintDevice),
/// shown (offscreen) so that its viewport has its size.
[[nodiscard]] QStringList paintedTexts(QHeaderView& header)
{
    header.show();
    QCoreApplication::processEvents();
    Gui::Test::RecordingPaintDevice device(header.size());
    header.render(&device, QPoint(), QRegion(), QWidget::DrawChildren);
    QStringList texts;
    for (const Gui::Test::RecordedPaint& record : Gui::Test::joinTextRuns(device.records()))
    {
        if (record.kind == Gui::Test::RecordedPaint::Kind::TEXT)
        {
            texts.append(record.text);
        }
    }
    return texts;
}

/// Whether one of @p texts holds a tag's '<' or '>'.
[[nodiscard]] bool holdsATag(const QStringList& texts)
{
    return std::ranges::any_of(
        texts, [](const QString& text) { return text.contains(u'<') || text.contains(u'>'); });
}

/// The width QHeaderView itself gives a section of @p text.
[[nodiscard]] int plainSectionWidth(const QString& text)
{
    HeaderModel model(QStringList{text});
    QHeaderView header(Qt::Horizontal);
    header.setModel(model.get());
    return header.sectionSizeHint(0);
}

TEST_F(RichTextHeaderViewTest, AnHtmlTextStartsWithItsTag)
{
    // Swing's BasicHTML.isHTMLString(): "<html>" at the start, ignoring case.
    EXPECT_TRUE(RichTextHeaderView::isRichText(QStringLiteral("<html>Pressure C<sub>D</sub>")));
    EXPECT_TRUE(RichTextHeaderView::isRichText(QStringLiteral("<HTML>Total C<sub>l</sub>")));
    EXPECT_FALSE(RichTextHeaderView::isRichText(QStringLiteral(" <html>Total")));
    EXPECT_FALSE(RichTextHeaderView::isRichText(QStringLiteral("Roll forcing coefficient")));
    EXPECT_FALSE(RichTextHeaderView::isRichText(QString()));

    EXPECT_EQ(RichTextHeaderView::shownText(QStringLiteral("<html>Pressure C<sub>D</sub>")),
              QStringLiteral("Pressure CD"));
    EXPECT_EQ(RichTextHeaderView::shownText(QStringLiteral("<html>C<sub>N<sub>\u03B1</sub></sub>")),
              QStringLiteral("CN\u03B1"));
    EXPECT_EQ(RichTextHeaderView::shownText(QStringLiteral("Aggregate Mass (g)")),
              QStringLiteral("Aggregate Mass (g)"));
}

TEST_F(RichTextHeaderViewTest, ARichSectionDrawsItsTextWithoutTheTags)
{
    HeaderModel model(
        QStringList{QStringLiteral("Component"), QStringLiteral("<html>Pressure C<sub>D</sub>")});
    RichTextHeaderView header(Qt::Horizontal);
    header.setModel(model.get());
    constexpr int kSectionWidth = 150;
    header.resizeSection(0, kSectionWidth);
    header.resizeSection(1, kSectionWidth);
    header.resize(2 * kSectionWidth, header.sizeHint().height());

    const QStringList texts = paintedTexts(header);
    EXPECT_TRUE(texts.contains(QStringLiteral("Component"))) << texts.join(u'|').toStdString();
    // The rich text in two runs, the subscript in a smaller font of its own.
    EXPECT_TRUE(texts.contains(QStringLiteral("Pressure C"))) << texts.join(u'|').toStdString();
    EXPECT_TRUE(texts.contains(QStringLiteral("D"))) << texts.join(u'|').toStdString();
    EXPECT_FALSE(holdsATag(texts)) << texts.join(u'|').toStdString();

    // A plain header draws the tags.
    QHeaderView plain(Qt::Horizontal);
    plain.setModel(model.get());
    plain.resizeSection(0, kSectionWidth);
    plain.resizeSection(1, kSectionWidth);
    plain.resize(2 * kSectionWidth, plain.sizeHint().height());
    EXPECT_TRUE(holdsATag(paintedTexts(plain)));
}

TEST_F(RichTextHeaderViewTest, ARichSectionIsAsWideAsItsLaidOutText)
{
    const QString      html = QStringLiteral("<html>Pressure C<sub>D</sub>");
    HeaderModel        model(QStringList{html, QStringLiteral("Component")});
    RichTextHeaderView header(Qt::Horizontal);
    header.setModel(model.get());

    // Wider than the text without the subscript, at most as wide as the whole text in the
    // header's font, far narrower than the tags.
    EXPECT_GT(header.sectionSizeHint(0), plainSectionWidth(QStringLiteral("Pressure C")));
    EXPECT_LE(header.sectionSizeHint(0), plainSectionWidth(QStringLiteral("Pressure CD")));
    EXPECT_LT(header.sectionSizeHint(0), plainSectionWidth(html));
    // A plain text's section is QHeaderView's.
    EXPECT_EQ(header.sectionSizeHint(1), plainSectionWidth(QStringLiteral("Component")));

    // The subscript makes the header no lower than a plain one.
    HeaderModel plainModel(QStringList{QStringLiteral("Pressure CD"), QStringLiteral("Component")});
    QHeaderView plain(Qt::Horizontal);
    plain.setModel(plainModel.get());
    EXPECT_GE(header.sizeHint().height(), plain.sizeHint().height());
}

}  // namespace

}  // namespace QtRocket::Gui
