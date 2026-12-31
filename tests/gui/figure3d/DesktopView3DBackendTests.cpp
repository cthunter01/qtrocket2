#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"

#include <memory>
#include <optional>

#include <QGuiApplication>
#include <QObject>
#include <QSize>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/figure3d/GlProbeReport.h"
#include "QtRocket/gui/figure3d/GlSupport.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"

// The application's 3D backend's decisions with an injected platform and probe, so that no
// OpenGL context is made (O-M6-6, O-M6-22): the views offered by the preference, read at every
// question and never probing; OpenGL's availability by the platform first, then the probe once;
// the largest texture of its surfaces from the probe's report; no surface before the probe found
// OpenGL available. The real probe: GlSupportOpenGlTests.cpp; the surface the backend makes (a
// QOpenGLWidget, which no test outside a gl suite makes): GlSceneWidgetOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using DesktopView3DBackendTest = Test::GuiTest;

/// A probe that counts its calls and answers @p answer.
struct CountingProbe
{
    int*               calls;
    View3DAvailability answer;

    [[nodiscard]] View3DAvailability operator()() const
    {
        ++*calls;
        return answer;
    }
};

/// What a probe finds on a capable machine.
[[nodiscard]] View3DAvailability capable()
{
    return {.available = true,
            .renderer  = QStringLiteral("llvmpipe (LLVM 22.1.8, 256 bits)"),
            .version   = QStringLiteral("4.5 (Core Profile) Mesa 26.2.4"),
            .reason    = {}};
}

/// What GlSupport::probe() reports of a capable machine with @p maxTextureSize: a context of
/// OpenGL 4.5 with the core profile that built the main program.
[[nodiscard]] GlProbeReport capableReport(int maxTextureSize)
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
    report.maxTextureSize   = maxTextureSize;
    report.mainProgramBuilt = true;
    return report;
}

/// A probe of whole reports that counts its calls and answers @p report.
struct CountingReportProbe
{
    int*          calls;
    GlProbeReport report;

    [[nodiscard]] GlProbeReport operator()() const
    {
        ++*calls;
        return report;
    }
};

/// A host for the backend's factory, which is never given a surface here.
class UnusedSurfaceHost final : public View3DSurfaceHost
{
public:
    UnusedSurfaceHost() : m_document(OpenRocketDocumentFactory::createNewRocket()) { }

    [[nodiscard]] std::optional<View3DFrame> frame(const View3DSurface& /*surface*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] const OpenRocketDocument& document() const noexcept override
    {
        return *m_document;
    }
    void surfaceResized(const View3DSurface& /*surface*/, QSize /*windowSize*/,
                        QSize /*framebufferSize*/) override
    {
    }
    void surfaceFailed(const View3DSurface& /*surface*/, const QString& /*reason*/) override { }

private:
    std::unique_ptr<OpenRocketDocument> m_document;
};

TEST_F(DesktopView3DBackendTest, TheOffscreenAndTheMinimalPlatformNeverProbe)
{
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      offscreen(preferences, QStringLiteral("offscreen"),
                                        CountingProbe{.calls = &calls, .answer = capable()});
    const View3DAvailability  availability = offscreen.availability();
    EXPECT_FALSE(availability.available);
    EXPECT_TRUE(availability.renderer.isEmpty());
    EXPECT_EQ(availability.reason,
              QStringLiteral("no 3D view on the Qt platform \"offscreen\", which shows no OpenGL "
                             "widget"));
    DesktopView3DBackend minimal(preferences, QStringLiteral("minimal"),
                                 CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_EQ(minimal.availability().reason,
              DesktopView3DBackend::platformReason(QStringLiteral("minimal")));
    EXPECT_EQ(calls, 0);
}

TEST_F(DesktopView3DBackendTest, TheApplicationsBackendNeverProbesOnTheTestsPlatform)
{
    // The tests run offscreen: the production backend answers without a context (one would warn
    // here, which fails the test).
    ASSERT_EQ(QGuiApplication::platformName(), QStringLiteral("offscreen"));
    const InMemoryPreferences preferences;
    DesktopView3DBackend      backend(preferences);
    EXPECT_EQ(View3DBackend::availabilityOf(&backend).reason,
              DesktopView3DBackend::platformReason(QStringLiteral("offscreen")));
}

TEST_F(DesktopView3DBackendTest, NothingIsProbedWhenTheBackendIsMadeOrAWindowAsksForTheViews)
{
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      backend(preferences, QStringLiteral("xcb"),
                                      CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_EQ(calls, 0);
    // What a window asks when it is made.
    EXPECT_TRUE(backend.viewsOffered());
    EXPECT_EQ(calls, 0);
}

TEST_F(DesktopView3DBackendTest, ProbesOnceAtTheFirstQuestionAndKeepsTheAnswer)
{
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      backend(preferences, QStringLiteral("xcb"),
                                      CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_EQ(backend.availability(), capable());
    EXPECT_EQ(backend.availability(), capable());
    EXPECT_EQ(calls, 1);
}

TEST_F(DesktopView3DBackendTest, AFailedProbeIsKeptToo)
{
    const InMemoryPreferences preferences;
    int                       calls = 0;
    const View3DAvailability  failed{.available = false,
                                     .renderer  = QStringLiteral("GDI Generic"),
                                     .version   = QStringLiteral("1.1.0"),
                                     .reason    = QStringLiteral("OpenGL 1.1 ...")};
    DesktopView3DBackend      backend(preferences, QStringLiteral("windows"),
                                      CountingProbe{.calls = &calls, .answer = failed});
    EXPECT_EQ(backend.availability(), failed);
    EXPECT_EQ(backend.availability(), failed);
    EXPECT_EQ(calls, 1);
}

TEST_F(DesktopView3DBackendTest, TheViewsAreOfferedByThePreferenceReadAtEveryQuestion)
{
    // On, then off, then on: never kept (OpenRocket reads it per window), and never a probe, on
    // any platform.
    InMemoryPreferences  preferences;
    int                  calls = 0;
    DesktopView3DBackend backend(preferences, QStringLiteral("windows"),
                                 CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_TRUE(backend.viewsOffered());
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_FALSE(backend.viewsOffered());
    EXPECT_FALSE(View3DBackend::viewsOfferedBy(&backend));
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, true);
    EXPECT_TRUE(backend.viewsOffered());
    EXPECT_EQ(calls, 0);
}

TEST_F(DesktopView3DBackendTest, TheOffscreenPlatformOffersTheViewsAndSaysWhyItCannotShowThem)
{
    // The platform hides no view, as no OpenGL failure does in OpenRocket: the switch to 3D shows
    // the failure panel with the reason.
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      backend(preferences, QStringLiteral("offscreen"),
                                      CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_TRUE(backend.viewsOffered());
    EXPECT_EQ(backend.availability().reason,
              DesktopView3DBackend::platformReason(QStringLiteral("offscreen")));
    EXPECT_EQ(calls, 0);
}

TEST_F(DesktopView3DBackendTest, ThePreferenceBetweenTheQuestionsNeverProbesAgain)
{
    // The preference turned off then on, and on then off, between the questions: the views follow
    // it at once, the probe runs once, at the first switch to 3D, and its answer is kept (a window
    // made while the preference was on still draws its 3D view after it was turned off, as
    // OpenRocket's does).
    InMemoryPreferences preferences;
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, false);
    int                  calls = 0;
    DesktopView3DBackend backend(preferences, QStringLiteral("cocoa"),
                                 CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_FALSE(backend.viewsOffered());
    EXPECT_EQ(calls, 0);
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, true);
    EXPECT_TRUE(backend.viewsOffered());
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(backend.availability(), capable());
    EXPECT_EQ(calls, 1);
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_FALSE(backend.viewsOffered());
    EXPECT_EQ(backend.availability(), capable());
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, true);
    EXPECT_TRUE(backend.viewsOffered());
    EXPECT_EQ(backend.availability(), capable());
    EXPECT_EQ(calls, 1);
}

TEST_F(DesktopView3DBackendTest, TheSurfacesTexturesTakeTheLargestTextureTheProbeRead)
{
    // The application's probe reports GL_MAX_TEXTURE_SIZE with the rest: the surfaces' texture
    // lookups take it, once the probe ran (OpenGL 3.2's least before).
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      backend(preferences, QStringLiteral("xcb"),
                                      DesktopView3DBackend::ReportProbe(CountingReportProbe{
                                          .calls = &calls, .report = capableReport(16384)}));
    EXPECT_EQ(backend.maxTextureSize(), DesktopView3DBackend::kFallbackMaxTextureSize);
    EXPECT_EQ(DesktopView3DBackend::kFallbackMaxTextureSize, 1024);
    const View3DAvailability availability = backend.availability();
    EXPECT_EQ(availability, GlSupport::availability(capableReport(16384)));
    EXPECT_TRUE(availability.available);
    EXPECT_EQ(backend.maxTextureSize(), 16384);
    EXPECT_EQ(backend.availability(), availability);
    EXPECT_EQ(calls, 1);
}

TEST_F(DesktopView3DBackendTest, WithoutATextureSizeFromTheProbeTheSurfacesTakeTheLeastAllowed)
{
    // A probe of the availability alone (a test's), and a report without the size (a context
    // without OpenGL 3.2's core functions reads none).
    const InMemoryPreferences preferences;
    int                       calls = 0;
    DesktopView3DBackend      availabilityOnly(preferences, QStringLiteral("xcb"),
                                               CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_TRUE(availabilityOnly.availability().available);
    EXPECT_EQ(availabilityOnly.maxTextureSize(), DesktopView3DBackend::kFallbackMaxTextureSize);
    DesktopView3DBackend withoutSize(preferences, QStringLiteral("xcb"),
                                     DesktopView3DBackend::ReportProbe(CountingReportProbe{
                                         .calls = &calls, .report = capableReport(0)}));
    EXPECT_TRUE(withoutSize.availability().available);
    EXPECT_EQ(withoutSize.maxTextureSize(), DesktopView3DBackend::kFallbackMaxTextureSize);
    EXPECT_EQ(calls, 2);
}

TEST_F(DesktopView3DBackendTest, DescribesTheGraphicsWithoutEverProbing)
{
    const InMemoryPreferences preferences;
    int                       calls  = 0;
    GlProbeReport             report = capableReport(16384);
    report.memoryProfile = GpuMemoryProfile::resolve(report.vendor, report.renderer, report.version,
                                                     std::nullopt, std::nullopt);
    DesktopView3DBackend backend(
        preferences, QStringLiteral("xcb"),
        DesktopView3DBackend::ReportProbe(CountingReportProbe{.calls = &calls, .report = report}));
    EXPECT_EQ(backend.graphicsDescription(), View3DBackend::graphicsNotInitialized());
    EXPECT_EQ(backend.graphicsDescription(), View3DBackend::graphicsNotInitialized());
    EXPECT_EQ(calls, 0);
    static_cast<void>(backend.availability());
    EXPECT_EQ(backend.graphicsDescription(),
              QStringLiteral("Mesa / llvmpipe (LLVM 22.1.8, 256 bits) / OpenGL 4.5 (Core Profile) "
                             "Mesa 26.2.4 / memory profile: constrained (renderer matched "
                             "'llvmpipe')"));
    EXPECT_EQ(calls, 1);
}

TEST_F(DesktopView3DBackendTest, TheDescriptionSaysWhyThereIsNo3DView)
{
    const InMemoryPreferences preferences;
    int                       calls = 0;
    GlProbeReport             report;
    report.contextFailure = QStringLiteral("no context");
    report.memoryProfile  = GpuMemoryProfile(false, {}, {}, {}, {});
    DesktopView3DBackend failed(
        preferences, QStringLiteral("xcb"),
        DesktopView3DBackend::ReportProbe(CountingReportProbe{.calls = &calls, .report = report}));
    static_cast<void>(failed.availability());
    EXPECT_EQ(failed.graphicsDescription(), QStringLiteral("not available: no context"));
    EXPECT_EQ(calls, 1);
    // The platform alone says so, before anybody asks for a 3D view.
    const DesktopView3DBackend offscreen(preferences, QStringLiteral("offscreen"),
                                         CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_EQ(offscreen.graphicsDescription(),
              QStringLiteral("not available: ") +
                  DesktopView3DBackend::platformReason(QStringLiteral("offscreen")));
    EXPECT_EQ(calls, 1);
}

TEST_F(DesktopView3DBackendTest, MakesNoSurfaceBeforeItsProbeSaidAvailable)
{
    // A window asks for a surface only after availability() said available; before, or when it
    // said unavailable (on any platform), the backend makes none, so that no QOpenGLWidget is made
    // where Qt cannot show one.
    const InMemoryPreferences preferences;
    UnusedSurfaceHost         host;
    QWidget                   parent;
    int                       calls = 0;
    DesktopView3DBackend      notAsked(preferences, QStringLiteral("xcb"),
                                       CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_EQ(notAsked.makeSurface(parent, host), nullptr);
    EXPECT_EQ(calls, 0);

    DesktopView3DBackend unavailable(
        preferences, QStringLiteral("xcb"),
        CountingProbe{.calls  = &calls,
                      .answer = {.available = false,
                                 .renderer  = QStringLiteral("GDI Generic"),
                                 .version   = QStringLiteral("1.1.0"),
                                 .reason    = QStringLiteral("OpenGL 1.1 ...")}});
    EXPECT_FALSE(unavailable.availability().available);
    EXPECT_EQ(unavailable.makeSurface(parent, host), nullptr);

    DesktopView3DBackend offscreen(preferences, QStringLiteral("offscreen"),
                                   CountingProbe{.calls = &calls, .answer = capable()});
    EXPECT_FALSE(offscreen.availability().available);
    EXPECT_EQ(offscreen.makeSurface(parent, host), nullptr);
    EXPECT_EQ(calls, 1);
    EXPECT_TRUE(parent.children().isEmpty());
}

}  // namespace

}  // namespace QtRocket::Gui
