#include "QtRocket/gui/app/WindowPreferencesOpener.h"

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/PreferencesTab.h"

namespace QtRocket::Gui
{

WindowPreferencesOpener::WindowPreferencesOpener(WindowManager& windows) noexcept
  : m_windows(&windows)
{
}

void WindowPreferencesOpener::showPreferences(const OpenRocketDocument& document,
                                              PreferencesTab            tab)
{
    // Java: PreferencesDialog.showPreferences(BasicFrame.findFrame(rocket), tab), nothing without
    // a frame.
    MainWindow* const window = m_windows->findWindow(document.getRocket());
    if (window == nullptr)
    {
        return;
    }
    static_cast<void>(m_windows->showPreferences(*window, tab));
}

}  // namespace QtRocket::Gui
