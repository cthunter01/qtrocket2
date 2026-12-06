#include "QtRocket/gui/util/DefaultSurfaceFormat.h"

#include <QSurfaceFormat>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// The default format of QtRocket's OpenGL surfaces and contexts. No OpenGL here: whether a
// context of this format can be made is the gl suites' (gui.opengl, figure3d/
// OpenGlEnvironmentTests.cpp).

namespace QtRocket::Gui
{

namespace
{

using DefaultSurfaceFormatTest = Test::GuiTest;

// Port of GLScenePanelConfigurationTest.requestsTheHighestDesktopContextAtOrAboveOpenGL31, adapted
// to U-M6-6: OpenRocket asks for desktop OpenGL (assertEquals(GLData.API.GL, data.api)) of version
// 3.1 or newer (majorVersion 3, minorVersion 1, VersionPolicy.AT_LEAST) without a profile
// (assertNull(data.profile)); QtRocket asks for desktop OpenGL 3.2 with the core profile, of which
// Qt gives the newest version the driver has, as AT_LEAST does. Its sizes and samples are
// QtRocket's (O-M6-5; no samples, as OpenRocket's getRequestedSampleCount()).
TEST_F(DefaultSurfaceFormatTest, RequestsDesktopVersionThreePointTwoWithTheCoreProfile)
{
    const QSurfaceFormat format = DefaultSurfaceFormat::format();
    EXPECT_EQ(format.renderableType(), QSurfaceFormat::OpenGL);
    EXPECT_EQ(format.majorVersion(), 3);
    EXPECT_EQ(format.minorVersion(), 2);
    EXPECT_EQ(format.profile(), QSurfaceFormat::CoreProfile);
    EXPECT_EQ(format.depthBufferSize(), 24);
    EXPECT_EQ(format.stencilBufferSize(), 8);
    EXPECT_EQ(format.samples(), 0);
}

TEST_F(DefaultSurfaceFormatTest, AsksForNothingElse)
{
    // As Qt's own default but for the values above: no debug or robust context, no deprecated
    // functions, Qt's swap behaviour, interval and colour space, no alpha buffer.
    QSurfaceFormat expected;
    expected.setRenderableType(QSurfaceFormat::OpenGL);
    expected.setVersion(3, 2);
    expected.setProfile(QSurfaceFormat::CoreProfile);
    expected.setDepthBufferSize(24);
    expected.setStencilBufferSize(8);
    expected.setSamples(0);
    EXPECT_TRUE(DefaultSurfaceFormat::format() == expected);
    EXPECT_FALSE(DefaultSurfaceFormat::format().testOption(QSurfaceFormat::DebugContext));
    EXPECT_FALSE(DefaultSurfaceFormat::format().testOption(QSurfaceFormat::ResetNotification));
}

TEST_F(DefaultSurfaceFormatTest, IsTheDefaultOfTheProcess)
{
    // GuiTestMain.cpp applies it before the QApplication, as gui/main.cpp does.
    EXPECT_TRUE(QSurfaceFormat::defaultFormat() == DefaultSurfaceFormat::format());
    // Applying it again changes nothing.
    DefaultSurfaceFormat::apply();
    EXPECT_TRUE(QSurfaceFormat::defaultFormat() == DefaultSurfaceFormat::format());
}

}  // namespace

}  // namespace QtRocket::Gui
