#include "RecordingExternalLauncher.h"

#include <vector>

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

namespace QtRocket::Gui::Test
{

std::vector<QUrl> RecordingExternalLauncher::openedUrls() const
{
    std::vector<QUrl> urls;
    for (const Launch& launch : m_launches)
    {
        if (launch.kind == Launch::Kind::URL)
        {
            urls.push_back(launch.url);
        }
    }
    return urls;
}

bool RecordingExternalLauncher::openUrl(const QUrl& url)
{
    m_launches.push_back({.kind = Launch::Kind::URL, .url = url, .program = {}, .arguments = {}});
    return m_succeeds;
}

bool RecordingExternalLauncher::startDetached(const QString& program, const QStringList& arguments)
{
    m_launches.push_back(
        {.kind = Launch::Kind::PROGRAM, .url = {}, .program = program, .arguments = arguments});
    return m_succeeds;
}

}  // namespace QtRocket::Gui::Test
