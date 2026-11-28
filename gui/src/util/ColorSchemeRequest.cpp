#include "QtRocket/gui/util/ColorSchemeRequest.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <Qt>

namespace QtRocket::Gui
{

namespace
{

/// The scheme asked for last.
[[nodiscard]] Qt::ColorScheme& requestedScheme() noexcept
{
    static Qt::ColorScheme s_requested = Qt::ColorScheme::Unknown;
    return s_requested;
}

}  // namespace

void ColorSchemeRequest::request(Qt::ColorScheme scheme)
{
    QGuiApplication::styleHints()->setColorScheme(scheme);
    requestedScheme() = scheme;
}

Qt::ColorScheme ColorSchemeRequest::requested() noexcept
{
    return requestedScheme();
}

}  // namespace QtRocket::Gui
