// The gl suite of GlSceneState (gui.opengl): the state GLScenePanel.configureGlState() sets once
// per context, before anything is made or drawn.

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlSceneStateOpenGl = OpenGlTest;

TEST_F(GlSceneStateOpenGl, TurnsOnTheDepthTestCullingAndSrgbWrites)
{
    functions().glDisable(GL_DEPTH_TEST);
    functions().glDisable(GL_CULL_FACE);
    functions().glDisable(GL_FRAMEBUFFER_SRGB);
    GlSceneState::configure(currentGlFunctions());
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    EXPECT_EQ(functions().glIsEnabled(GL_CULL_FACE), GL_TRUE);
    EXPECT_EQ(functions().glIsEnabled(GL_FRAMEBUFFER_SRGB), GL_TRUE);
    expectNoError("after the state was set");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
