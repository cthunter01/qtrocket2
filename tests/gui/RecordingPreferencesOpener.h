#pragma once

#include <vector>

#include "QtRocket/gui/util/PreferencesOpener.h"
#include "QtRocket/gui/util/PreferencesTab.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// The PreferencesOpener of the tests (TestGuiServices): it opens no dialog and records every
/// request, in order.
class RecordingPreferencesOpener final : public PreferencesOpener
{
public:
    /// One request: the document, only to compare, and the tab.
    struct Request
    {
        const OpenRocketDocument* document = nullptr;
        PreferencesTab            tab      = PreferencesTab::GENERAL;

        [[nodiscard]] bool operator==(const Request& other) const = default;
    };

    RecordingPreferencesOpener()                                             = default;
    ~RecordingPreferencesOpener() override                                   = default;
    RecordingPreferencesOpener(const RecordingPreferencesOpener&)            = delete;
    RecordingPreferencesOpener& operator=(const RecordingPreferencesOpener&) = delete;
    RecordingPreferencesOpener(RecordingPreferencesOpener&&)                 = delete;
    RecordingPreferencesOpener& operator=(RecordingPreferencesOpener&&)      = delete;

    /// Every request so far, in order.
    [[nodiscard]] const std::vector<Request>& requests() const noexcept { return m_requests; }

    void showPreferences(const OpenRocketDocument& document, PreferencesTab tab) override;

private:
    std::vector<Request> m_requests;
};

}  // namespace QtRocket::Gui::Test
