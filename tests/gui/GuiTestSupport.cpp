#include "GuiTestSupport.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>
#include <QMimeData>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QStyle>
#include <QStyleHints>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/util/ColorSchemeRequest.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The class of @p widget, with its object name and its window title when it has them.
std::string describeWidget(const QWidget& widget)
{
    std::string text = widget.metaObject()->className();
    if (!widget.objectName().isEmpty())
    {
        text += " '" + widget.objectName().toStdString() + "'";
    }
    if (!widget.windowTitle().isEmpty())
    {
        text += " titled '" + widget.windowTitle().toStdString() + "'";
    }
    return text;
}

/// The name of @p scheme ("Dark").
[[nodiscard]] const char* colorSchemeName(Qt::ColorScheme scheme)
{
    switch (scheme)
    {
        case Qt::ColorScheme::Unknown:
            return "Unknown";
        case Qt::ColorScheme::Light:
            return "Light";
        case Qt::ColorScheme::Dark:
            return "Dark";
    }
    return "another";
}

}  // namespace

RocketComponent& componentNamed(Rocket& rocket, std::string_view name)
{
    for (RocketComponent& component : rocket.subtree())
    {
        if (component.getName() == name)
        {
            return component;
        }
    }
    ADD_FAILURE() << "no component named " << name;
    return rocket;
}

RocketComponent& componentNamed(OpenRocketDocument& document, std::string_view name)
{
    return componentNamed(document.getRocket(), name);
}

void GuiTest::SetUp()
{
    // A test without the fixture may have left some.
    Guard::forgetRecentFailures();
    for (std::size_t index = 0; index < kAllUnitGroupIds.size(); ++index)
    {
        m_defaultUnits.at(index) = unitGroup(kAllUnitGroupIds.at(index)).getDefaultUnitIndex();
    }
    std::error_code error;
    m_currentDirectory     = std::filesystem::current_path(error);
    m_style                = QApplication::style();
    m_styleName            = m_style->name();
    m_palette              = QGuiApplication::palette();
    m_font                 = QGuiApplication::font();
    m_colorScheme          = QGuiApplication::styleHints()->colorScheme();
    m_requestedColorScheme = ColorSchemeRequest::requested();
}

void GuiTest::TearDown()
{
    Guard::forgetRecentFailures();
    // A widget given to deleteLater() stays a top-level widget until the event loop deletes it.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const auto leftOver = QApplication::topLevelWidgets();
    for (const QWidget* widget : leftOver)
    {
        ADD_FAILURE() << "the test left a top-level widget behind: " << describeWidget(*widget);
    }

    QClipboard*      clipboard = QGuiApplication::clipboard();
    const QMimeData* data      = clipboard->mimeData();
    if (data != nullptr && !data->formats().isEmpty())
    {
        ADD_FAILURE() << "the test left data on the clipboard: "
                      << data->formats().join(QStringLiteral(", ")).toStdString();
        clipboard->clear();
    }

    // The application's clipboard of components and simulations is process-wide too (a test
    // makes its own).
    if (OpenRocketClipboard& application = OpenRocketClipboard::instance(); !application.isEmpty())
    {
        ADD_FAILURE() << "the test left components or simulations on the application's clipboard "
                         "(OpenRocketClipboard::instance())";
        application.clear();
    }

    // The fixture's DefaultUnitsGuard puts the defaults back afterwards.
    for (std::size_t index = 0; index < kAllUnitGroupIds.size(); ++index)
    {
        EXPECT_EQ(unitGroup(kAllUnitGroupIds.at(index)).getDefaultUnitIndex(),
                  m_defaultUnits.at(index))
            << "the test changed the default unit of " << unitGroupName(kAllUnitGroupIds.at(index));
    }

    std::error_code             error;
    const std::filesystem::path current = std::filesystem::current_path(error);
    if (current != m_currentDirectory)
    {
        ADD_FAILURE() << "the test changed the current directory to " << pathToUtf8(current);
        std::filesystem::current_path(m_currentDirectory, error);
    }

    checkTheme();
}

void GuiTest::checkTheme()
{
    // The colour scheme first, which may change the palette, and the style before the palette,
    // which its standard palette replaces.
    if (ColorSchemeRequest::requested() != m_requestedColorScheme)
    {
        ADD_FAILURE() << "the test left a colour-scheme request behind: "
                      << colorSchemeName(ColorSchemeRequest::requested());
        ColorSchemeRequest::request(m_requestedColorScheme);
    }
    if (QGuiApplication::styleHints()->colorScheme() != m_colorScheme)
    {
        ADD_FAILURE() << "the test changed the platform's colour scheme to "
                      << colorSchemeName(QGuiApplication::styleHints()->colorScheme());
        QGuiApplication::styleHints()->unsetColorScheme();
    }
    if (m_style.isNull() || m_style.data() != QApplication::style())
    {
        ADD_FAILURE() << "the test changed the application's widget style to "
                      << QApplication::style()->name().toStdString();
        QApplication::setStyle(m_styleName);
        m_style = QApplication::style();
    }
    if (QGuiApplication::palette() != m_palette)
    {
        ADD_FAILURE() << "the test changed the application's palette";
        QApplication::setPalette(m_palette);
    }
    if (QGuiApplication::font() != m_font)
    {
        ADD_FAILURE() << "the test changed the application's font to "
                      << QGuiApplication::font().toString().toStdString();
        QApplication::setFont(m_font);
    }
}

}  // namespace QtRocket::Gui::Test
