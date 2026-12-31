#include "QtRocket/gui/figure3d/GlSupport.h"

#include <QOperatingSystemVersion>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/figure3d/GlProbeReport.h"
#include "QtRocket/gui/util/View3DAvailability.h"

// The probe's verdict, a pure function of what it found (GlProbeReport), and the platforms on
// which nothing probes. The real probe: GlSupportOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using GlSupportTest = Test::GuiTest;

/// What a probe finds on a machine that can show the 3D view: Mesa's OpenGL 4.5 core profile, the
/// main program built.
[[nodiscard]] GlProbeReport capableReport()
{
    GlProbeReport report;
    report.platformName     = QStringLiteral("xcb");
    report.coreFunctions    = true;
    report.vendor           = QStringLiteral("Mesa");
    report.renderer         = QStringLiteral("llvmpipe (LLVM 22.1.8, 256 bits)");
    report.version          = QStringLiteral("4.5 (Core Profile) Mesa 26.2.4");
    report.majorVersion     = 4;
    report.minorVersion     = 5;
    report.profileMask      = 1;
    report.mainProgramBuilt = true;
    return report;
}

TEST_F(GlSupportTest, NothingProbesOnTheOffscreenAndTheMinimalPlatform)
{
    EXPECT_FALSE(GlSupport::mayProbeOn(QStringLiteral("offscreen")));
    EXPECT_FALSE(GlSupport::mayProbeOn(QStringLiteral("minimal")));
    EXPECT_TRUE(GlSupport::mayProbeOn(QStringLiteral("xcb")));
    EXPECT_TRUE(GlSupport::mayProbeOn(QStringLiteral("wayland")));
    EXPECT_TRUE(GlSupport::mayProbeOn(QStringLiteral("cocoa")));
    EXPECT_TRUE(GlSupport::mayProbeOn(QStringLiteral("windows")));
}

TEST_F(GlSupportTest, ACoreProfileThatBuildsTheMainProgramShowsTheView)
{
    const View3DAvailability availability = GlSupport::availability(capableReport());
    EXPECT_TRUE(availability.available);
    EXPECT_EQ(availability.renderer, QStringLiteral("llvmpipe (LLVM 22.1.8, 256 bits)"));
    EXPECT_EQ(availability.version, QStringLiteral("4.5 (Core Profile) Mesa 26.2.4"));
    EXPECT_TRUE(availability.reason.isEmpty());
}

TEST_F(GlSupportTest, NoContextIsTheReasonWithoutARenderer)
{
    GlProbeReport report;
    report.platformName = QStringLiteral("xcb");
    report.contextFailure =
        QStringLiteral("no OpenGL context could be made on the Qt platform \"xcb\"");
    const View3DAvailability availability = GlSupport::availability(report);
    EXPECT_FALSE(availability.available);
    EXPECT_TRUE(availability.renderer.isEmpty());
    EXPECT_TRUE(availability.version.isEmpty());
    EXPECT_EQ(availability.reason, report.contextFailure);
}

TEST_F(GlSupportTest, QtsWarningsAboutAContextThatCouldNotBeMadeJoinTheReason)
{
    // What the probe held back while Windows' OpenGL failed.
    GlProbeReport report;
    report.platformName = QStringLiteral("windows");
    report.contextFailure =
        QStringLiteral("no OpenGL context could be made on the Qt platform \"windows\"");
    report.qtMessages = QStringLiteral("qt.qpa.gl: Unable to create a GL Context.");
    EXPECT_EQ(GlSupport::availability(report).reason,
              QStringLiteral("no OpenGL context could be made on the Qt platform \"windows\" (Qt: "
                             "qt.qpa.gl: Unable to create a GL Context.)"));
    // A context that was made: they stay in the report.
    GlProbeReport made = capableReport();
    made.qtMessages    = QStringLiteral("a warning");
    EXPECT_TRUE(GlSupport::availability(made).available);
}

TEST_F(GlSupportTest, AnOlderVersionIsUnavailableWithTheDriversVersion)
{
    GlProbeReport report                  = capableReport();
    report.version                        = QStringLiteral("3.1 Mesa 26.2.4");
    report.majorVersion                   = 3;
    report.minorVersion                   = 1;
    report.profileMask                    = 0;
    const View3DAvailability availability = GlSupport::availability(report);
    EXPECT_FALSE(availability.available);
    EXPECT_EQ(availability.version, QStringLiteral("3.1 Mesa 26.2.4"));
    EXPECT_EQ(availability.reason,
              QStringLiteral("OpenGL 3.1 (3.1 Mesa 26.2.4): the 3D view needs desktop OpenGL 3.2 "
                             "with the core profile"));
}

TEST_F(GlSupportTest, AContextWithoutOpenGl32FunctionsIsUnavailable)
{
    GlProbeReport report;
    report.platformName  = QStringLiteral("windows");
    report.majorVersion  = 1;
    report.minorVersion  = 1;
    report.coreFunctions = false;
    EXPECT_EQ(GlSupport::availability(report).reason,
              QStringLiteral("OpenGL 1.1 has no OpenGL 3.2 core functions: the 3D view needs "
                             "desktop OpenGL 3.2 with the core profile"));
}

TEST_F(GlSupportTest, ACompatibilityProfileIsUnavailable)
{
    // What the offscreen platform's GLX gives, whatever is asked.
    GlProbeReport report = capableReport();
    report.version       = QStringLiteral("4.6 (Compatibility Profile) Mesa 26.2.4");
    report.majorVersion  = 4;
    report.minorVersion  = 6;
    report.profileMask   = 2;
    EXPECT_EQ(GlSupport::availability(report).reason,
              QStringLiteral("a compatibility profile (4.6 (Compatibility Profile) Mesa 26.2.4): "
                             "the 3D view needs desktop OpenGL 3.2 with the core profile"));
    report.profileMask = 0;
    EXPECT_FALSE(GlSupport::availability(report).available);
}

TEST_F(GlSupportTest, QtRefusesApplesSoftwareRendererInWindowsFromMacOs26On)
{
    const QString                 software = QStringLiteral("Apple Software Renderer");
    const QOperatingSystemVersion macOs15(QOperatingSystemVersion::MacOS, 15, 7);
    const QOperatingSystemVersion macOs26(QOperatingSystemVersion::MacOS, 26, 0);
    const QOperatingSystemVersion macOs27(QOperatingSystemVersion::MacOS, 27, 1);
    EXPECT_TRUE(GlSupport::qtRefusesWidgets(software, macOs26, true));
    EXPECT_TRUE(GlSupport::qtRefusesWidgets(software, macOs27, true));
    // A graphics processor, an older macOS, the half for Intel's processors, another system.
    EXPECT_FALSE(GlSupport::qtRefusesWidgets(QStringLiteral("Apple M1"), macOs26, true));
    EXPECT_FALSE(GlSupport::qtRefusesWidgets(software, macOs15, true));
    EXPECT_FALSE(GlSupport::qtRefusesWidgets(software, macOs26, false));
    EXPECT_FALSE(GlSupport::qtRefusesWidgets(
        software, QOperatingSystemVersion(QOperatingSystemVersion::Windows, 26, 0), true));
}

TEST_F(GlSupportTest, ARendererQtRefusesInWindowsIsUnavailable)
{
    GlProbeReport report                  = capableReport();
    report.renderer                       = QStringLiteral("Apple Software Renderer");
    report.version                        = QStringLiteral("4.1 APPLE-23.1.1");
    report.widgetsRefused                 = true;
    const View3DAvailability availability = GlSupport::availability(report);
    EXPECT_FALSE(availability.available);
    EXPECT_EQ(availability.renderer, report.renderer);
    EXPECT_EQ(
        availability.reason,
        QStringLiteral("macOS gives only its software OpenGL (Apple Software Renderer), which "
                       "Qt does not draw with on macOS 26 and newer: the 3D view needs a "
                       "graphics processor"));
}

TEST_F(GlSupportTest, OpenGlEsIsUnavailable)
{
    GlProbeReport report = capableReport();
    report.openGlEs      = true;
    EXPECT_EQ(GlSupport::availability(report).reason,
              QStringLiteral("an OpenGL ES context: the 3D view needs desktop OpenGL 3.2 with the "
                             "core profile"));
}

TEST_F(GlSupportTest, AMainProgramThatDoesNotBuildIsUnavailableWithTheDriversLog)
{
    // G10: a driver that refuses OpenRocket's main program gives the failure panel this reason.
    GlProbeReport report    = capableReport();
    report.mainProgramBuilt = false;
    report.mainProgramError = QStringLiteral(
        "Error compiling fragment shader ':/shaders/fragment.glsl' of the shader "
        "program (:/shaders/vertex.glsl, :/shaders/fragment.glsl):\nERROR: 0:7: "
        "'mediump' : syntax error");
    const View3DAvailability availability = GlSupport::availability(report);
    EXPECT_FALSE(availability.available);
    EXPECT_EQ(availability.renderer, report.renderer);
    EXPECT_EQ(availability.reason,
              QStringLiteral("the main shader program does not build: ") + report.mainProgramError);
}

}  // namespace

}  // namespace QtRocket::Gui
