#pragma once

// The UI page of the preferences dialog (UIPreferencesPanel) in a window of its own, as the tests
// of the page and of its pins make it.

#include <QWidget>

#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "RecordingThemeController.h"

namespace QtRocket::Gui::Test
{

/// The UI page over a store of its own (preferences(), filled by the test before page() is made),
/// applying its themes through a RecordingThemeController (themeController(); or through none),
/// its bindings kept by a scope released before the page goes, as the preferences dialog's. The
/// page is a child of a root widget, which deletes it after the scope's release.
class UiPreferencesPage
{
public:
    UiPreferencesPage() = default;
    ~UiPreferencesPage() { m_scope.release(); }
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
        m_page = makeChild<UIPreferencesPanel>(&m_root, m_preferences,
                                               withThemeController ? &m_themeController : nullptr,
                                               m_scope, defaultFontSize);
        return *m_page;
    }
    /// The page make() made.
    [[nodiscard]] UIPreferencesPanel& page() const noexcept { return *m_page; }

private:
    InMemoryPreferences      m_preferences;
    RecordingThemeController m_themeController;
    QWidget                  m_root;
    BindingScope             m_scope{m_root, nullptr};
    /// Owned by m_root.
    UIPreferencesPanel* m_page{nullptr};
};

}  // namespace QtRocket::Gui::Test
