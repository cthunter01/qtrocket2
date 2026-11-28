#include "QtRocket/gui/util/ColorSchemeRequest.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// The colour scheme QtRocket asks the platform for, which Qt does not tell back: the theme seam's
// own test (it asks and withdraws; the fixture fails a test that leaves a request behind).

namespace QtRocket::Gui
{

namespace
{

using ColorSchemeRequestTest = Test::GuiTest;

TEST_F(ColorSchemeRequestTest, RemembersTheSchemeAskedForUntilItIsWithdrawn)
{
    EXPECT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Unknown);
    const Qt::ColorScheme platform = QGuiApplication::styleHints()->colorScheme();
    ColorSchemeRequest::request(Qt::ColorScheme::Dark);
    EXPECT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Dark);
    // The offscreen platform ignores the request, and Qt does not tell it back.
    EXPECT_EQ(QGuiApplication::styleHints()->colorScheme(), platform);
    ColorSchemeRequest::request(Qt::ColorScheme::Unknown);
    EXPECT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Unknown);
}

}  // namespace

}  // namespace QtRocket::Gui
