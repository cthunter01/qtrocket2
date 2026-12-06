#include "QtRocket/gui/figure3d/DesktopView3DBackend.h"

#include <QGuiApplication>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"

// The application's 3D backend's decisions with an injected platform and probe, so that no
// OpenGL context is made (O-M6-6, O-M6-22): the views offered by the preference, read at every
// question and never probing; OpenGL's availability by the platform first, then the probe once.
// The real probe: GlSupportOpenGlTests.cpp.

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

}  // namespace

}  // namespace QtRocket::Gui
