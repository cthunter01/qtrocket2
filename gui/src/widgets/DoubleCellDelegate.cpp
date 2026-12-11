#include "QtRocket/gui/widgets/DoubleCellDelegate.h"

#include <memory>
#include <utility>

#include <QAbstractItemDelegate>
#include <QAbstractItemModel>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"

namespace QtRocket::Gui
{

DoubleCellDelegate::DoubleCellDelegate(BindingProvider provider, Opened opened, QString context,
                                       QObject* parent)
  : QStyledItemDelegate(parent),
    m_provider(std::move(provider)),
    m_opened(std::move(opened)),
    m_context(std::move(context))
{
}

DoubleCellDelegate::DoubleCellDelegate(QObject* parent)
  : DoubleCellDelegate(BindingProvider(), Opened(), QString(), parent)
{
}

DoubleCellDelegate::~DoubleCellDelegate() = default;

QWidget* DoubleCellDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                                          const QModelIndex& index) const
{
    QWidget* editor = nullptr;
    if (m_provider)
    {
        Guard::run(
            [&] {
                std::shared_ptr<DoubleBinding> binding = m_provider(index);
                if (binding != nullptr)
                {
                    auto* const spin = makeChild<UnitSpinBox>(parent, std::move(binding));
                    spin->setObjectName(QStringLiteral("cellEditor"));
                    spin->setFrame(false);
                    editor = spin;
                }
            },
            m_context);
    }
    else
    {
        editor = QStyledItemDelegate::createEditor(parent, option, index);
    }
    if (editor != nullptr && m_opened)
    {
        Guard::run([&] { m_opened(*editor, index); }, m_context);
    }
    return editor;
}

void DoubleCellDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    if (qobject_cast<const UnitSpinBox*>(editor) != nullptr)
    {
        // The editor shows its binding, which follows the source (Java's spinner its DoubleModel).
        return;
    }
    if (const auto* const edit = qobject_cast<const QLineEdit*>(editor);
        edit != nullptr && edit->isModified())
    {
        return;  // Java's JTable never sets an open editor's value again
    }
    QStyledItemDelegate::setEditorData(editor, index);
}

void DoubleCellDelegate::setModelData(QWidget* editor, QAbstractItemModel* model,
                                      const QModelIndex& index) const
{
    if (auto* const spin = qobject_cast<UnitSpinBox*>(editor); spin != nullptr)
    {
        Guard::run([spin] { spin->commitEdit(); }, m_context);
        return;
    }
    QStyledItemDelegate::setModelData(editor, model, index);
}

bool DoubleCellDelegate::eventFilter(QObject* object, QEvent* event)
{
    auto* const       spin = qobject_cast<UnitSpinBox*>(object);
    const auto* const key  = dynamic_cast<const QKeyEvent*>(event);
    if (spin != nullptr && event->type() == QEvent::KeyPress && key != nullptr &&
        key->key() == Qt::Key_Escape)
    {
        spin->setBinding(spin->binding());
        Q_EMIT closeEditor(spin, QAbstractItemDelegate::RevertModelCache);
        return true;
    }
    return QStyledItemDelegate::eventFilter(object, event);
}

}  // namespace QtRocket::Gui
