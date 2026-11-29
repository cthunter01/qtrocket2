#include "QtRocket/gui/widgets/TextureComboBox.h"

#include <memory>
#include <utility>

#include <QAbstractItemView>
#include <QComboBox>
#include <QEnterEvent>
#include <QEvent>
#include <QHideEvent>
#include <QModelIndex>
#include <QMouseEvent>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QWheelEvent>
#include <QWidget>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/gui/widgets/DecalPreviewPopup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The preview's distance from the right edge of the combo box or of the item (Java: + 8).
constexpr int kPreviewGap = 8;

}  // namespace

TextureComboBox::TextureComboBox(OpenRocketDocument&              document,
                                 std::shared_ptr<ObjectSelection> editing, Side side,
                                 QWidget* parent)
  : QComboBox(parent),
    m_model(makeChild<DecalListModel>(this, document, std::move(editing), side)),
    m_previewPopup(makeChild<DecalPreviewPopup>(this))
{
    setModel(m_model);
    setMaxVisibleItems(kMaximumRowCount);
    setMouseTracking(true);
    QAbstractItemView* list = view();
    list->setMouseTracking(true);
    list->viewport()->setMouseTracking(true);
    list->viewport()->installEventFilter(this);
    showSelection();
    connect(m_model, &DecalListModel::selectionChanged, this, [this] { showSelection(); });
    connect(this, &QComboBox::activated, this, [this](int index) { activatedByUser(index); });
}

TextureComboBox::~TextureComboBox() = default;

void TextureComboBox::showSelectedPreview()
{
    const int row = currentIndex();
    if (row < 0)
    {
        return;
    }
    m_previewPopup->showAt(mapToGlobal(QPoint(width() + kPreviewGap, 0)),
                           m_model->previewData(row));
}

void TextureComboBox::showRowPreview(int row)
{
    QTROCKET_ASSERT(row >= 0 && row < m_model->rowCount());
    const QAbstractItemView* list  = view();
    const QRect              shown = list->visualRect(m_model->index(row, 0));
    m_previewPopup->showAt(
        list->viewport()->mapToGlobal(QPoint(shown.x() + shown.width() + kPreviewGap, shown.y())),
        m_model->previewData(row));
}

void TextureComboBox::hidePreview()
{
    m_previewPopup->hidePopup();
}

void TextureComboBox::hidePopup()
{
    hidePreview();
    QComboBox::hidePopup();
}

void TextureComboBox::enterEvent(QEnterEvent* event)
{
    QComboBox::enterEvent(event);
    if (!isListShown())
    {
        showSelectedPreview();
    }
}

void TextureComboBox::leaveEvent(QEvent* event)
{
    QComboBox::leaveEvent(event);
    if (!isListShown())
    {
        hidePreview();
    }
}

void TextureComboBox::mouseMoveEvent(QMouseEvent* event)
{
    QComboBox::mouseMoveEvent(event);
    if (!isListShown())
    {
        showSelectedPreview();
    }
}

void TextureComboBox::hideEvent(QHideEvent* event)
{
    hidePreview();
    QComboBox::hideEvent(event);
}

void TextureComboBox::wheelEvent(QWheelEvent* event)
{
    if (!hasFocus())
    {
        event->ignore();  // on to the widgets around it: a scroll area scrolls
        return;
    }
    QComboBox::wheelEvent(event);
}

bool TextureComboBox::eventFilter(QObject* watched, QEvent* event)
{
    const QAbstractItemView* list = view();
    if (list != nullptr && watched == list->viewport())
    {
        const QEvent::Type type = event->type();
        if (type == QEvent::MouseMove)
        {
            const auto*       mouse = dynamic_cast<const QMouseEvent*>(event);
            const QModelIndex item =
                mouse != nullptr ? list->indexAt(mouse->position().toPoint()) : QModelIndex();
            if (item.isValid())
            {
                showRowPreview(item.row());
            }
            else
            {
                hidePreview();
            }
        }
        else if (type == QEvent::Leave)
        {
            hidePreview();
        }
    }
    return QComboBox::eventFilter(watched, event);
}

bool TextureComboBox::isListShown() const
{
    return view()->isVisible();
}

void TextureComboBox::activatedByUser(int index)
{
    if (index < 0 || index >= m_model->rowCount())
    {
        return;
    }
    // A listener of the choice's event may destroy the combo box (a dialog that closes). The
    // write reaches the core (the selected components, the rocket's listeners): a BugError there
    // is reported, never let out of the event handler.
    const QPointer<TextureComboBox> alive(this);
    Guard::run([this, index] { static_cast<void>(m_model->choose(index)); }, objectName());
    if (!alive.isNull())
    {
        showSelection();
    }
}

void TextureComboBox::showSelection()
{
    const int row = m_model->selectedRow();
    if (currentIndex() != row)
    {
        setCurrentIndex(row);
    }
}

}  // namespace QtRocket::Gui
