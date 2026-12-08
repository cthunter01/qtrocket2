#include "QtRocket/gui/figure3d/GeometryPass.h"

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/FrameDrawPass.h"
#include "QtRocket/gui/figure3d/TransparencyOutputMode.h"

// The main program's output mode of each of a frame plan's draws (FrameDrawPass, the core's names
// of GeometryPass's modes). The pass's draws, with a context: GeometryPassOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using GeometryPassTest = Test::GuiTest;

TEST_F(GeometryPassTest, DrawsEachPassInItsOutputMode)
{
    using Mode = TransparencyOutputMode;
    EXPECT_EQ(GeometryPass::outputModeOf(FrameDrawPass::OPAQUE, Mode::ACCUMULATION),
              Mode::SCENE_COLOR);
    EXPECT_EQ(GeometryPass::outputModeOf(FrameDrawPass::OPAQUE_TEXELS, Mode::REVEALAGE),
              Mode::OPAQUE_TEXTURE_FRAGMENTS);
    EXPECT_EQ(GeometryPass::outputModeOf(FrameDrawPass::TRANSPARENT, Mode::ACCUMULATION),
              Mode::ACCUMULATION);
    EXPECT_EQ(GeometryPass::outputModeOf(FrameDrawPass::TRANSPARENT, Mode::REVEALAGE),
              Mode::REVEALAGE);
}

}  // namespace

}  // namespace QtRocket::Gui
