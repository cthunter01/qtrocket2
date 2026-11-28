#include "QtRocket/gui/app/ApplicationTheme.h"

#include <optional>

#include <QApplication>
#include <QCoreApplication>
#include <QFont>
#include <QGuiApplication>
#include <QObject>
#include <QPalette>
#include <QScopedValueRollback>
#include <QString>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <Qt>

#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/ColorSchemeRequest.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/ThemePalettes.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The colour scheme of an explicit @p theme (LIGHT or DARK); Unknown for AUTO.
[[nodiscard]] Qt::ColorScheme colorSchemeOf(ThemeController::Theme theme) noexcept
{
    switch (theme)
    {
        case ThemeController::Theme::LIGHT:
            return Qt::ColorScheme::Light;
        case ThemeController::Theme::DARK:
            return Qt::ColorScheme::Dark;
        case ThemeController::Theme::AUTO:
            break;
    }
    return Qt::ColorScheme::Unknown;
}

/// ThemeColors' theme of an explicit @p theme (LIGHT or DARK).
[[nodiscard]] ThemeColors::Theme colorsOf(ThemeController::Theme theme) noexcept
{
    return theme == ThemeController::Theme::DARK ? ThemeColors::Theme::DARK
                                                 : ThemeColors::Theme::LIGHT;
}

}  // namespace

ApplicationTheme::ApplicationTheme(QObject* parent)
  : QObject(parent),
    m_startStyle(QApplication::style()),
    m_startPalette(QGuiApplication::palette()),
    m_startPaletteExplicit(QCoreApplication::testAttribute(Qt::AA_SetPalette)),
    m_startFont(QGuiApplication::font())
{
    const QStyle* const style = m_startStyle.data();
    QTROCKET_ASSERT(style != nullptr);
    m_startStyleName = style->name();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
            guarded([this] { platformColorSchemeChanged(); }, QStringLiteral("Theme")));
}

ApplicationTheme::~ApplicationTheme()
{
    // The start's look for whatever comes after the session: the next test, or nothing.
    Guard::run(
        [this] {
            const QScopedValueRollback applying(m_applying, true);
            m_theme = Theme::AUTO;
            applyCurrentTheme();
            applyFontSize(std::nullopt);
        },
        QStringLiteral("Theme"));
}

void ApplicationTheme::applyTheme(Theme theme)
{
    if (theme == m_theme)
    {
        return;
    }
    m_theme = theme;
    applyCurrentTheme();
}

void ApplicationTheme::applyStoredPreferences(const Preferences& preferences)
{
    applyTheme(UiPreferences::theme(preferences));
    const std::optional<int> size = UiPreferences::storedFontSize(preferences);
    applyFontSize(size.has_value() ? std::optional(UiPreferences::appliedFontSize(*size))
                                   : std::nullopt);
}

void ApplicationTheme::applyFontSize(std::optional<int> pointSize)
{
    if (pointSize == m_fontSize)
    {
        return;
    }
    if (!pointSize.has_value())
    {
        QApplication::setFont(m_startFont);
        m_fontSize.reset();
        return;
    }
    QTROCKET_ASSERT(*pointSize > 0);
    QFont font = m_startFont;
    font.setPointSize(*pointSize);
    QApplication::setFont(font);
    m_fontSize = pointSize;
}

void ApplicationTheme::platformColorSchemeChanged()
{
    if (m_applying || m_theme == Theme::AUTO)
    {
        return;
    }
    const bool follows = QGuiApplication::styleHints()->colorScheme() == colorSchemeOf(m_theme);
    if ((m_look == Look::PLATFORM && !follows) || (m_look == Look::FALLBACK && follows))
    {
        applyCurrentTheme();
    }
}

void ApplicationTheme::applyCurrentTheme()
{
    const QScopedValueRollback applying(m_applying, true);
    const Qt::ColorScheme      scheme = colorSchemeOf(m_theme);
    requestColorScheme(scheme);
    if (m_theme == Theme::AUTO)
    {
        restoreStartLook();
        m_look = Look::START;
        return;
    }
    // The platform's look, when the platform took the request and its palette is the theme's.
    if (QGuiApplication::styleHints()->colorScheme() == scheme)
    {
        restoreStartLook();
        if (ThemeColors::currentTheme() == colorsOf(m_theme))
        {
            m_look = Look::PLATFORM;
            return;
        }
    }
    showFallback(m_theme);
    m_look = Look::FALLBACK;
}

void ApplicationTheme::requestColorScheme(Qt::ColorScheme scheme)
{
    if (ColorSchemeRequest::requested() != scheme)
    {
        ColorSchemeRequest::request(scheme);
    }
}

void ApplicationTheme::restoreStartLook()
{
    QStyle* const start = m_startStyle.data();
    if (!m_fallbackStyle.isNull() && QApplication::style() == m_fallbackStyle.data())
    {
        // QApplication::setStyle() takes the start's style back as its own and deletes the
        // fallback's, its child.
        if (start != nullptr)
        {
            QApplication::setStyle(start);
        }
        else
        {
            QApplication::setStyle(m_startStyleName);
        }
    }
    else if (start != nullptr && start->parent() == this)
    {
        // Someone else replaced the fallback's style: the start's goes back to the application,
        // which deletes it at its end.
        start->setParent(QCoreApplication::instance());
    }
    m_fallbackStyle.clear();
    if (m_paletteReplaced)
    {
        QApplication::setPalette(m_startPaletteExplicit ? m_startPalette : QPalette());
        m_paletteReplaced = false;
    }
}

void ApplicationTheme::showFallback(Theme theme)
{
    if (m_fallbackStyle.isNull() || QApplication::style() != m_fallbackStyle.data())
    {
        if (QStyle* const fusion = QStyleFactory::create(QStringLiteral("Fusion"));
            fusion != nullptr)
        {
            // QApplication::setStyle() deletes the style it replaces while the application is its
            // parent: the start's is kept for AUTO.
            if (QStyle* const current = QApplication::style();
                current == m_startStyle.data() && current->parent() == QCoreApplication::instance())
            {
                current->setParent(this);
            }
            m_fallbackStyle = fusion;
            QApplication::setStyle(fusion);
        }
    }
    QApplication::setPalette(ThemePalettes::forTheme(colorsOf(theme)));
    m_paletteReplaced = true;
}

}  // namespace QtRocket::Gui
