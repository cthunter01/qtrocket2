#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionDelegate.h"

#include <optional>

#include <QAbstractItemDelegate>
#include <QAbstractItemModel>
#include <QComboBox>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket::Gui
{

namespace
{

/// The parameter of @p index's row; nullopt when the model gives none.
[[nodiscard]] std::optional<MonteCarloParameter> parameterOf(const QModelIndex& index)
{
    bool      isInt = false;
    const int value = index.data(LandingDispersionParameterModel::kParameterRole).toInt(&isInt);
    if (!isInt)
    {
        return std::nullopt;
    }
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (static_cast<int>(parameter) == value)
        {
            return parameter;
        }
    }
    return std::nullopt;
}

/// The distribution of @p index (its Qt::EditRole); nullopt when it holds none.
[[nodiscard]] std::optional<MonteCarloDistribution> distributionOf(const QModelIndex& index)
{
    bool      isInt = false;
    const int value = index.data(Qt::EditRole).toInt(&isInt);
    if (!isInt)
    {
        return std::nullopt;
    }
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        if (static_cast<int>(distribution) == value)
        {
            return distribution;
        }
    }
    return std::nullopt;
}

}  // namespace

MonteCarloDistributionDelegate::MonteCarloDistributionDelegate(QObject* parent)
  : QStyledItemDelegate(parent)
{
}

MonteCarloDistributionDelegate::~MonteCarloDistributionDelegate() = default;

QWidget* MonteCarloDistributionDelegate::createEditor(QWidget* parent,
                                                      const QStyleOptionViewItem& /*option*/,
                                                      const QModelIndex& index) const
{
    auto* editor = makeChild<MonteCarloDistributionComboBox>(parent);
    editor->setObjectName(QStringLiteral("distributionEditor"));
    // Recorded before the cell's value is selected (getTableCellEditorComponent()).
    editor->setParameter(parameterOf(index));
    // The combo box's action stops the editing (DefaultCellEditor).
    connect(editor, &QComboBox::activated, this,
            &MonteCarloDistributionDelegate::commitAndCloseEditor);
    return editor;
}

void MonteCarloDistributionDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    auto* const combo = qobject_cast<MonteCarloDistributionComboBox*>(editor);
    if (combo == nullptr)
    {
        QStyledItemDelegate::setEditorData(editor, index);
        return;
    }
    if (const std::optional<MonteCarloDistribution> distribution = distributionOf(index);
        distribution.has_value())
    {
        static_cast<void>(combo->setSelectedDistribution(*distribution));
    }
}

void MonteCarloDistributionDelegate::setModelData(QWidget* editor, QAbstractItemModel* model,
                                                  const QModelIndex& index) const
{
    const auto* const combo = qobject_cast<const MonteCarloDistributionComboBox*>(editor);
    if (combo == nullptr)
    {
        QStyledItemDelegate::setModelData(editor, model, index);
        return;
    }
    // Guarded here, where it may throw (a BugError: no distribution selected, a row the model does
    // not have): Qt's view calls it from its editors' key and mouse handlers.
    static_cast<void>(Guard::run(
        [combo, model, &index] {
            static_cast<void>(model->setData(index, static_cast<int>(combo->selectedDistribution()),
                                             Qt::EditRole));
        },
        QStringLiteral("Distribution")));
}

void MonteCarloDistributionDelegate::commitAndCloseEditor()
{
    const QPointer<QWidget> editor(qobject_cast<QWidget*>(sender()));
    if (editor.isNull())
    {
        return;
    }
    // In the combo box's mouse or key handler: guarded (Guard), as every connection into code that
    // may throw.
    static_cast<void>(Guard::run(
        [this, &editor] {
            Q_EMIT commitData(editor.data());
            if (!editor.isNull())
            {
                Q_EMIT closeEditor(editor.data(), QAbstractItemDelegate::NoHint);
            }
        },
        QStringLiteral("Distribution")));
}

}  // namespace QtRocket::Gui
