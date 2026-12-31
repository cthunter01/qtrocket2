#include "HeadlessView3DBackend.h"

#include <QString>
#include <QWidget>

#include "HeadlessView3DSurface.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"

namespace QtRocket::Gui::Test
{

void HeadlessView3DBackend::setUnavailable(const QString& reason)
{
    m_availability = {.available = false, .renderer = {}, .version = {}, .reason = reason};
}

bool HeadlessView3DBackend::viewsOffered()
{
    ++m_viewsOfferedCalls;
    return enabledInPreferences(*m_preferences);
}

View3DAvailability HeadlessView3DBackend::availability()
{
    ++m_availabilityCalls;
    return m_availability;
}

QString HeadlessView3DBackend::graphicsDescription() const
{
    return m_availabilityCalls > 0 ? describeGraphics(m_availability) : graphicsNotInitialized();
}

View3DSurface* HeadlessView3DBackend::makeSurface(QWidget& parent, View3DSurfaceHost& host)
{
    ++m_makeSurfaceCalls;
    if (!m_makesSurfaces)
    {
        return nullptr;
    }
    auto* surface = makeChild<HeadlessView3DSurface>(&parent, host);
    if (m_newSurfaceFailure.has_value())
    {
        surface->failAtNextFrame(*m_newSurfaceFailure);
    }
    if (m_newSurfaceLookupFailure.has_value())
    {
        surface->breakTextureLookups(*m_newSurfaceLookupFailure);
    }
    ++m_surfacesMade;
    m_lastSurface = surface;
    return surface;
}

}  // namespace QtRocket::Gui::Test
