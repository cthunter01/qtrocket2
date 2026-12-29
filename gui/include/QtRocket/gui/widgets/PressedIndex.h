#pragma once

// What the views share that make the index under the mouse the current one themselves: at a press
// (the print dialogs' and the decal selection's) or while the mouse passes (GroupedSearchPopup).

#include <QAbstractItemView>
#include <QModelIndex>
#include <QScopeGuard>

namespace QtRocket::Gui
{

/// Makes @p pressed, the index of @p view under the mouse, its current one, without scrolling a row
/// that shows in part into view (setCurrentIndex() alone does): the view looks up the index under
/// the mouse again, at the press, at the release and after a scroll, and would find another row's.
/// Qt's own press suspends the scrolling in the same way.
inline void makePressedIndexCurrent(QAbstractItemView& view, const QModelIndex& pressed)
{
    const bool autoScroll = view.hasAutoScroll();
    view.setAutoScroll(false);
    const auto restore = qScopeGuard([&view, autoScroll] { view.setAutoScroll(autoScroll); });
    view.setCurrentIndex(pressed);
}

}  // namespace QtRocket::Gui
