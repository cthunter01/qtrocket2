#include "HeadlessView3DBackend.h"

#include <QString>

#include "QtRocket/gui/util/View3DAvailability.h"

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

}  // namespace QtRocket::Gui::Test
