#pragma once

// The UI page of the preferences dialog (UIPreferencesPanel) in a window of its own, as the tests
// of the page and of its pins make it.

#include <memory>

#include <QWidget>

#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "RecordingThemeController.h"

namespace QtRocket::Gui::Test
{

/// The UI page over a store of its own (preferences(), filled by the test before page() is made),
/// applying its themes through a RecordingThemeController (themeController(); or through none),
/// its bindings kept by a scope released before the page goes, as the preferences dialog's.
class UiPreferencesPage
{
public:
    UiPreferencesPage() = default;
    ~UiPreferencesPage()
    {
        m_scope.release();
        m_page.reset();
    }
    UiPreferencesPage(const UiPreferencesPage&)            = delete;
    UiPreferencesPage& operator=(const UiPreferencesPage&) = delete;
    UiPreferencesPage(UiPreferencesPage&&)                 = delete;
    UiPreferencesPage& operator=(UiPreferencesPage&&)      = delete;

    /// The store, which the page reads when it is made.
    [[nodiscard]] InMemoryPreferences&      preferences() noexcept { return m_preferences; }
    [[nodiscard]] RecordingThemeController& themeController() noexcept { return m_themeController; }
    [[nodiscard]] BindingScope&             scope() noexcept { return m_scope; }

    /// Makes the page with the default font size @p defaultFontSize, applying its themes through
    /// themeController() (@p withThemeController) or through none; once.
    UIPreferencesPanel& make(int defaultFontSize, bool withThemeController = true)
    {
        m_page = std::make_unique<UIPreferencesPanel>(
            m_preferences, withThemeController ? &m_themeController : nullptr, m_scope,
            defaultFontSize, &m_root);
        return *m_page;
    }
    /// The page make() made.
    [[nodiscard]] UIPreferencesPanel& page() const noexcept { return *m_page; }

private:
    InMemoryPreferences                 m_preferences;
    RecordingThemeController            m_themeController;
    QWidget                             m_root;
    BindingScope                        m_scope{m_root, nullptr};
    std::unique_ptr<UIPreferencesPanel> m_page;
};

}  // namespace QtRocket::Gui::Test
