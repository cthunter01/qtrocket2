#pragma once

#include <vector>

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

#include "QtRocket/gui/util/ExternalLauncher.h"

namespace QtRocket::Gui::Test
{

/// The ExternalLauncher of the tests (TestGuiServices): it starts nothing, records every link and
/// program it is asked to open or start, in order, and answers as the test says (success, unless
/// setSucceeds(false)).
class RecordingExternalLauncher final : public ExternalLauncher
{
public:
    /// One request, as it was made.
    struct Launch
    {
        enum class Kind
        {
            /// openUrl(): url.
            URL,
            /// startDetached(): program and arguments.
            PROGRAM,
        };

        Kind        kind = Kind::URL;
        QUrl        url;
        QString     program;
        QStringList arguments;
    };

    RecordingExternalLauncher()                                            = default;
    ~RecordingExternalLauncher() override                                  = default;
    RecordingExternalLauncher(const RecordingExternalLauncher&)            = delete;
    RecordingExternalLauncher& operator=(const RecordingExternalLauncher&) = delete;
    RecordingExternalLauncher(RecordingExternalLauncher&&)                 = delete;
    RecordingExternalLauncher& operator=(RecordingExternalLauncher&&)      = delete;

    /// Whether the next requests answer that they started their program (true at first).
    void setSucceeds(bool succeeds) noexcept { m_succeeds = succeeds; }

    /// Every request so far, in order.
    [[nodiscard]] const std::vector<Launch>& launches() const noexcept { return m_launches; }
    /// The links of the openUrl() requests so far, in order.
    [[nodiscard]] std::vector<QUrl> openedUrls() const;

    /// Records @p url and answers as setSucceeds() said.
    [[nodiscard]] bool openUrl(const QUrl& url) override;
    /// Records @p program and @p arguments and answers as setSucceeds() said.
    [[nodiscard]] bool startDetached(const QString& program, const QStringList& arguments) override;

private:
    std::vector<Launch> m_launches;
    bool                m_succeeds = true;
};

}  // namespace QtRocket::Gui::Test
