// The gl suite of GpuMemoryProfile (gui.opengl): detect() reads the context's strings and the
// memory its extensions report, and decides. Which way it decides is not pinned: Mesa's llvmpipe
// (26.2.4) advertises GL_NVX_gpu_memory_info and reports a dedicated memory that changes from run
// to run (252794, 703994 and 869473 MB in three runs here, and once below 1024 MB), which
// OpenRocket's rule weighs before the renderer's name: llvmpipe is constrained or not by chance,
// in OpenRocket too. The renderer takes the profile it is given (injected, O-M6-19).

#include <QString>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GpuMemoryProfileOpenGl = OpenGlTest;

TEST_F(GpuMemoryProfileOpenGl, ReadsTheContextsStringsAndDecides)
{
    const GpuMemoryProfile profile = GpuMemoryProfile::detect(currentGlFunctions());
    EXPECT_EQ(profile.renderer().toStdString(), contextInfo().renderer);
    EXPECT_EQ(profile.vendor().toStdString(), contextInfo().vendor);
    EXPECT_EQ(profile.openGlVersion().toStdString(), contextInfo().version);
    EXPECT_FALSE(profile.description().isEmpty());
    RecordProperty("gl_memory_profile", profile.description().toStdString());
    // A query of a memory extension left no error.
    expectNoError("after the memory profile was read");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
