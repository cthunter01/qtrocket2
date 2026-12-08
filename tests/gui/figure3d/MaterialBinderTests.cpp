#include "QtRocket/gui/figure3d/MaterialBinder.h"

#include <QOpenGLFunctions_3_2_Core>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/TextureWrap.h"

// The binder's mapping of the core's wrap onto OpenGL's (OpenRocket bug 115: every edge mode its
// own wrap). The binds themselves, with a context: MaterialBinderOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using MaterialBinderTest = Test::GuiTest;

TEST_F(MaterialBinderTest, WrapsEachEdgeModeAsItsOwnOpenGlMode)
{
    EXPECT_EQ(MaterialBinder::textureWrapMode(TextureWrap::REPEAT), GL_REPEAT);
    EXPECT_EQ(MaterialBinder::textureWrapMode(TextureWrap::MIRRORED_REPEAT), GL_MIRRORED_REPEAT);
    EXPECT_EQ(MaterialBinder::textureWrapMode(TextureWrap::CLAMP_TO_EDGE), GL_CLAMP_TO_EDGE);
    EXPECT_EQ(MaterialBinder::textureWrapMode(TextureWrap::CLAMP_TO_BORDER), GL_CLAMP_TO_BORDER);
}

}  // namespace

}  // namespace QtRocket::Gui
