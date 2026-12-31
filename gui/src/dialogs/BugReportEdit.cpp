#include "QtRocket/gui/dialogs/BugReportEdit.h"

#include <algorithm>

#include <QChar>
#include <QList>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/PersonalPaths.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether @p url is the address of a web page, which names nothing of this computer.
[[nodiscard]] bool isOfTheWeb(const QUrl& url)
{
    return url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("http");
}

/// The name of the file or folder at @p url, without where it is. The home directory's own name is
/// the user's: it is "~".
[[nodiscard]] QString nameOf(const QUrl& url, const PersonalPaths& paths)
{
    return BugReportText::sourceFileName(
        paths.replaceIn(url.adjusted(QUrl::StripTrailingSlash).path()));
}

}  // namespace

BugReportEdit::BugReportEdit(QWidget* parent) : QPlainTextEdit(parent) { }

BugReportEdit::~BugReportEdit() = default;

QSize BugReportEdit::sizeHint() const
{
    return {kPreferredWidth, kPreferredHeight};
}

void BugReportEdit::insertFromMimeData(const QMimeData* source)
{
    const QList<QUrl> urls = source->urls();
    if (std::ranges::all_of(urls, &isOfTheWeb))
    {
        QPlainTextEdit::insertFromMimeData(source);
        return;
    }
    const PersonalPaths paths = PersonalPaths::ofThisComputer();
    QStringList         names;
    for (const QUrl& url : urls)
    {
        names.append(isOfTheWeb(url) ? url.toDisplayString() : nameOf(url, paths));
    }
    QMimeData text;
    text.setText(names.join(QChar(u'\n')));
    QPlainTextEdit::insertFromMimeData(&text);
}

}  // namespace QtRocket::Gui
