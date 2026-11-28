#include "RecordingThemeController.h"

namespace QtRocket::Gui::Test
{

void RecordingThemeController::applyTheme(Theme theme)
{
    m_applied.push_back(theme);
    m_current = theme;
}

}  // namespace QtRocket::Gui::Test
