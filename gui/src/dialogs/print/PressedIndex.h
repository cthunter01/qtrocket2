#pragma once

// What the views of the print dialogs share of a mouse press.

#include <QAbstractItemView>
#include <QModelIndex>
#include <QScopeGuard>

namespace QtRocket::Gui
{

/// Makes @p pressed, the index of @p view the mouse goes down on, its current one, without
/// scrolling a row that shows in part into view (setCurrentIndex() alone does): the view then looks
/// up the index under the mouse again, at the press and at the release, and would find another
/// row's. Qt's own press suspends the scrolling in the same way.
inline void makePressedIndexCurrent(QAbstractItemView& view, const QModelIndex& pressed)
{
    const bool autoScroll = view.hasAutoScroll();
    view.setAutoScroll(false);
    const auto restore = qScopeGuard([&view, autoScroll] { view.setAutoScroll(autoScroll); });
    view.setCurrentIndex(pressed);
}

}  // namespace QtRocket::Gui
