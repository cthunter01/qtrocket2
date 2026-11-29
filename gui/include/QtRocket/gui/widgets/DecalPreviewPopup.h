#pragma once

#include <QFrame>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include "QtRocket/gui/widgets/DecalListModel.h"

class QLabel;
class QPoint;
class QWidget;

namespace QtRocket::Gui
{

/// The hover preview of the texture combo box (OpenRocket's DecalPreviewPopup, swing
/// gui/components/DecalPreviewPopup.java): a frame of the tool tip's colours (the palette's
/// ToolTipBase and ToolTipText, so that it follows a change of the palette; Java: the look and
/// feel's ToolTip.background and ToolTip.foreground) with a line border and 8 px inside it, which
/// shows an item's DecalListModel::PreviewData:
/// - at the top the title (titleLabel), bold: the image's name;
/// - on the left the picture (imageLabel, at least kImageSize x kImageSize, the picture centred in
///   it), or "Preview not available" (DecalModel.preview.imageUnavailable) when there is none;
/// - beside it "Used by" (usageLabel, DecalModel.preview.usedBy) above the uses (usageArea, plain
///   text wrapped at word boundaries, at least 6 lines high: Java's JTextArea of 6 rows), each line
///   "- " and a use, or "Not used by any components" (DecalModel.preview.none);
/// - for a placeholder ("<none>") the title alone.
/// Java's BorderLayout(8, 8) and the usage panel's BorderLayout(4, 4) give the gaps.
///
/// The objectNames are Java's field names: previewPopup (TextureComboBox's), titleLabel,
/// imageWrapper, imageLabel, usageLabel and usageArea.
///
/// It is a window of its own (Qt::ToolTip: no frame, no focus, never activated; Java: a Popup of
/// the shared PopupFactory) owned by its parent widget, shown at a position on the screen by
/// showAt() and hidden by hidePopup(). A test that shows it hides it again.
class DecalPreviewPopup final : public QFrame
{
    Q_OBJECT

public:
    /// The least width and height of the picture's label (Java: IMAGE_DIMENSION).
    static constexpr int kImageSize = 150;

    /// A hidden popup owned by @p parent (a window of its own all the same).
    /// @throws BugError when @p parent is null
    explicit DecalPreviewPopup(QWidget* parent);
    ~DecalPreviewPopup() override;
    DecalPreviewPopup(const DecalPreviewPopup&)            = delete;
    DecalPreviewPopup& operator=(const DecalPreviewPopup&) = delete;
    DecalPreviewPopup(DecalPreviewPopup&&)                 = delete;
    DecalPreviewPopup& operator=(DecalPreviewPopup&&)      = delete;

    /// Shows @p preview with the popup's top left corner at @p globalPosition (Java: show(), which
    /// hides the popup first and shows a new one there; a shown popup is moved).
    void showAt(const QPoint& globalPosition, const DecalListModel::PreviewData& preview);

    /// Hides the popup (Java: hidePopup()); nothing happens when it is hidden.
    void hidePopup();

    /// Shows @p preview in the labels without showing the popup (Java: updateContent()).
    void setContent(const DecalListModel::PreviewData& preview);

    [[nodiscard]] const QLabel&  titleLabel() const noexcept { return *m_titleLabel; }
    [[nodiscard]] const QLabel&  imageLabel() const noexcept { return *m_imageLabel; }
    [[nodiscard]] const QWidget& imageWrapper() const noexcept { return *m_imageWrapper; }
    [[nodiscard]] const QLabel&  usageLabel() const noexcept { return *m_usageLabel; }
    [[nodiscard]] const QLabel&  usageArea() const noexcept { return *m_usageArea; }

    /// The text of the uses (Java: formatUsageLines()): "- " and each use, one per line.
    [[nodiscard]] static QString usageText(const QStringList& usage);

private:
    QLabel*  m_titleLabel;
    QWidget* m_imageWrapper;
    QLabel*  m_imageLabel;
    QWidget* m_usagePanel;
    QLabel*  m_usageLabel;
    QLabel*  m_usageArea;
};

}  // namespace QtRocket::Gui
