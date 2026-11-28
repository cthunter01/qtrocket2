#include "RecordingPreferencesOpener.h"

#include "QtRocket/gui/util/PreferencesTab.h"

namespace QtRocket::Gui::Test
{

void RecordingPreferencesOpener::showPreferences(const OpenRocketDocument& document,
                                                 PreferencesTab            tab)
{
    m_requests.push_back({.document = &document, .tab = tab});
}

}  // namespace QtRocket::Gui::Test
