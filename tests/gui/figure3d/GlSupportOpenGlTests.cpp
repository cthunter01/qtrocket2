// The gl suites of GlSupport and DesktopView3DBackend (gui.opengl): the real probe, run here
// although the gl suites run on the offscreen platform under Xvfb (where the application never
// probes: the platform gate is bypassed through the backend's injected platform name), finds what
// the fixture's context is, builds OpenRocket's main program and gives the fixture's context back;
// its verdict follows the profile (the offscreen platform's GLX gives a compatibility profile
// whatever is asked, xcb, cocoa and windows the core profile) and, on macOS 26 and newer, the
// renderer (Qt refuses Apple's software renderer in windows); the backend probes once.

#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QString>

#include <gtest/gtest.h>

#include "OpenGlTestSupport.h"
#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"
#include "QtRocket/gui/figure3d/GlProbeReport.h"
#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/preferences/InMemoryPreferences.h"

namespace QtRocket::Gui::Test
{

namespace
{

using GlSupportOpenGl            = OpenGlTest;
using DesktopView3DBackendOpenGl = OpenGlTest;

/// Whether the fixture's context has the core profile.
[[nodiscard]] bool isCoreProfile(const OpenGlContextInfo& info)
{
    return (info.profileMask & GL_CONTEXT_CORE_PROFILE_BIT) != 0;
}

/// The real probe, counting its calls.
struct CountingRealProbe
{
    int* calls;

    [[nodiscard]] View3DAvailability operator()() const
    {
        ++*calls;
        return GlSupport::probeAvailability();
    }
};

/// Expects @p availability to be the verdict on a context like the fixture's (@p info): available
/// with the core profile, unless Qt refuses its renderer in windows, else unavailable for the
/// compatibility profile.
void expectVerdictOfTheProfile(const View3DAvailability& availability,
                               const OpenGlContextInfo&  info)
{
    const bool refused = GlSupport::qtRefusesWidgetsHere(QString::fromStdString(info.renderer));
    EXPECT_EQ(availability.available, isCoreProfile(info) && !refused)
        << availability.reason.toStdString() << " (" << info.version << ")";
    EXPECT_EQ(availability.renderer.toStdString(), info.renderer);
    EXPECT_EQ(availability.version.toStdString(), info.version);
    if (!isCoreProfile(info))
    {
        EXPECT_TRUE(availability.reason.startsWith(QStringLiteral("a compatibility profile")))
            << availability.reason.toStdString();
    }
}

TEST_F(GlSupportOpenGl, ProbesTheContextAndBuildsTheMainProgram)
{
    const GlProbeReport report = GlSupport::probe();
    EXPECT_TRUE(report.contextFailure.isEmpty()) << report.contextFailure.toStdString();
    // Silent: Qt warned of nothing while the probe ran.
    EXPECT_TRUE(report.qtMessages.isEmpty()) << report.qtMessages.toStdString();
    EXPECT_FALSE(report.openGlEs);
    EXPECT_TRUE(report.coreFunctions);
    EXPECT_EQ(report.renderer.toStdString(), contextInfo().renderer);
    EXPECT_EQ(report.version.toStdString(), contextInfo().version);
    EXPECT_EQ(report.majorVersion, contextInfo().majorVersion);
    EXPECT_EQ(report.minorVersion, contextInfo().minorVersion);
    EXPECT_EQ(report.profileMask, contextInfo().profileMask);
    // The largest texture (OpenGL 3.2 promises 1024 at least), which the 3D view's texture lookup
    // takes: the same driver as the fixture's context.
    EXPECT_GE(report.maxTextureSize, 1024);
    EXPECT_EQ(report.maxTextureSize, integerState(GL_MAX_TEXTURE_SIZE));
    EXPECT_TRUE(report.memoryProfile.has_value());
    // OpenRocket's main program builds with this driver (G10: macOS CI's experiment).
    EXPECT_TRUE(report.mainProgramBuilt) << report.mainProgramError.toStdString();
    EXPECT_TRUE(report.mainProgramError.isEmpty());
    // The fixture's context is current again.
    EXPECT_EQ(QOpenGLContext::currentContext(), &context());
    expectNoError("after the probe");
}

TEST_F(GlSupportOpenGl, TheVerdictFollowsTheProfile)
{
    expectVerdictOfTheProfile(GlSupport::probeAvailability(), contextInfo());
    EXPECT_EQ(QOpenGLContext::currentContext(), &context());
}

TEST_F(DesktopView3DBackendOpenGl, ProbesTheRealOpenGlOnce)
{
    // The platform gate bypassed: a platform name that is neither offscreen nor minimal.
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      backend(preferences, QStringLiteral("a gl suite's"),
                                      CountingRealProbe{.calls = &calls});
    // What a window asks when it is made makes no context.
    EXPECT_TRUE(backend.viewsOffered());
    EXPECT_EQ(calls, 0);
    const View3DAvailability first = backend.availability();
    expectVerdictOfTheProfile(first, contextInfo());
    EXPECT_EQ(backend.availability(), first);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(QOpenGLContext::currentContext(), &context());
    expectNoError("after the backend probed");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
