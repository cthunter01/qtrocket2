#include "QtRocket/gui/figure/DesignViewZoomModel.h"

#include <QObject>

#include "QtRocket/gui/figure/ScrollAreaZoomModel.h"
#include "QtRocket/gui/figure/ZoomModel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

DesignViewZoomModel::DesignViewZoomModel(ScaleScrollArea* area, QObject* parent)
  : ZoomModel(parent),
    m_twoD(makeChild<ScrollAreaZoomModel>(this, area, ScrollAreaZoomModel::Kind::RELATIVE_TO_FIT))
{
    // addChangeListener(): figure.addChangeListener(listener).
    connect(m_twoD, &ZoomModel::changed, this, &ZoomModel::changed);
}

void DesignViewZoomModel::setView3D(View3D* view)
{
    QTROCKET_ASSERT(view != nullptr);
    QTROCKET_ASSERT(m_view3D.isNull());
    m_view3D = view;
    // addChangeListener(): figure3d.addChangeListener(listener).
    connect(view, &View3D::zoomChanged, this, &ZoomModel::changed);
}

void DesignViewZoomModel::setShows3D(bool shows3D)
{
    if (m_shows3D == shows3D)
    {
        return;
    }
    m_shows3D = shows3D;
    // go3D() and go2D(): scaleSelector.update().
    Q_EMIT changed();
}

double DesignViewZoomModel::scale()
{
    if (m_shows3D)
    {
        const View3D* const view = m_view3D.data();
        return view != nullptr ? view->zoomScale() : 1.0;
    }
    return m_twoD->scale();
}

bool DesignViewZoomModel::isFit() const
{
    if (m_shows3D)
    {
        const View3D* const view = m_view3D.data();
        return view == nullptr || view->isZoomFitting();
    }
    return m_twoD->isFit();
}

void DesignViewZoomModel::setScale(double scale)
{
    if (m_shows3D)
    {
        if (View3D* const view = m_view3D.data(); view != nullptr)
        {
            view->setZoomScale(scale);
        }
        return;
    }
    m_twoD->setScale(scale);
}

void DesignViewZoomModel::setFit()
{
    if (m_shows3D)
    {
        if (View3D* const view = m_view3D.data(); view != nullptr)
        {
            view->zoomToFit();
        }
        return;
    }
    m_twoD->setFit();
}

}  // namespace QtRocket::Gui
