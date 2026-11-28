#pragma once

#include <vector>

#include "QtRocket/gui/util/ThemeController.h"

namespace QtRocket::Gui::Test
{

/// The ThemeController of the tests (TestGuiServices): it changes nothing of the application (no
/// style, palette or colour scheme), records every theme it is given, in order, and answers the
/// last one as the current theme (AUTO at first).
class RecordingThemeController final : public ThemeController
{
public:
    RecordingThemeController()                                           = default;
    ~RecordingThemeController() override                                 = default;
    RecordingThemeController(const RecordingThemeController&)            = delete;
    RecordingThemeController& operator=(const RecordingThemeController&) = delete;
    RecordingThemeController(RecordingThemeController&&)                 = delete;
    RecordingThemeController& operator=(RecordingThemeController&&)      = delete;

    /// Every theme applied so far, in order.
    [[nodiscard]] const std::vector<Theme>& appliedThemes() const noexcept { return m_applied; }

    void                applyTheme(Theme theme) override;
    [[nodiscard]] Theme currentTheme() const override { return m_current; }

private:
    std::vector<Theme> m_applied;
    Theme              m_current = Theme::AUTO;
};

}  // namespace QtRocket::Gui::Test
