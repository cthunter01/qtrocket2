#include "UrlHandlerBackstop.h"

#include <print>
#include <string>

#include <QDesktopServices>
#include <QObject>
#include <QString>
#include <QUrl>

#include <gtest/gtest.h>

#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui::Test
{

UrlHandlerBackstop::UrlHandlerBackstop()
{
    for (const char* const scheme : kSchemes)
    {
        QDesktopServices::setUrlHandler(QString::fromLatin1(scheme), this, "handleUrl");
    }
}

UrlHandlerBackstop::~UrlHandlerBackstop()
{
    for (const char* const scheme : kSchemes)
    {
        QDesktopServices::unsetUrlHandler(QString::fromLatin1(scheme));
    }
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static): Qt invokes it by its name
void UrlHandlerBackstop::handleUrl(const QUrl& url) const
{
    const std::string text = QtStrings::toUtf8(url.toString());
    if (::testing::UnitTest::GetInstance()->current_test_info() != nullptr)
    {
        ADD_FAILURE() << "the test opened " << text
                      << " through QDesktopServices::openUrl(), which would start a program of the "
                         "desktop (open links through util/ExternalLauncher)";
    }
    else
    {
        std::println(stderr, "QtRocket_gui_tests: a link was opened outside a test: {}", text);
    }
}

}  // namespace QtRocket::Gui::Test
