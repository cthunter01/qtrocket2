#include "QtRocket/gui/util/View3DBackend.h"

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"

// The 3D backend's rules for the services, whose backend may be none, and the preference that
// offers the views.

namespace QtRocket::Gui
{

namespace
{

using View3DBackendTest = Test::GuiTest;

TEST_F(View3DBackendTest, NoBackendMeansNo3DView)
{
    EXPECT_FALSE(View3DBackend::viewsOfferedBy(nullptr));
    const View3DAvailability availability = View3DBackend::availabilityOf(nullptr);
    EXPECT_FALSE(availability.available);
    EXPECT_TRUE(availability.renderer.isEmpty());
    EXPECT_TRUE(availability.version.isEmpty());
    EXPECT_TRUE(availability.reason.isEmpty());
}

TEST_F(View3DBackendTest, ABackendIsAskedEveryTime)
{
    // Never kept here: the application's backend reads the preference at every question.
    InMemoryPreferences              preferences;
    Gui::Test::HeadlessView3DBackend backend(preferences);
    EXPECT_TRUE(View3DBackend::viewsOfferedBy(&backend));
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_FALSE(View3DBackend::viewsOfferedBy(&backend));
    EXPECT_EQ(backend.viewsOfferedCalls(), 2);
    EXPECT_TRUE(View3DBackend::availabilityOf(&backend).available);
    backend.setUnavailable(QStringLiteral("no OpenGL 3.2"));
    EXPECT_EQ(View3DBackend::availabilityOf(&backend).reason, QStringLiteral("no OpenGL 3.2"));
    EXPECT_EQ(backend.availabilityCalls(), 2);
}

TEST_F(View3DBackendTest, ThePreferenceEnablesTheViewsUnlessItIsOff)
{
    // RocketFigure3d.is3dEnabled(): "OpenGLIsEnabled", true when it is not set.
    InMemoryPreferences preferences;
    EXPECT_TRUE(View3DBackend::enabledInPreferences(preferences));
    preferences.putBoolean(PreferenceKeys::kOpenglEnabled, false);
    EXPECT_FALSE(View3DBackend::enabledInPreferences(preferences));
    preferences.put(PreferenceKeys::kOpenglEnabled, "true");
    EXPECT_TRUE(View3DBackend::enabledInPreferences(preferences));
    EXPECT_EQ(PreferenceKeys::kOpenglEnabled, "OpenGLIsEnabled");
}

TEST_F(View3DBackendTest, DescribesTheGraphicsInOneLine)
{
    EXPECT_EQ(View3DBackend::describeGraphics({.available = true,
                                               .renderer  = QStringLiteral("llvmpipe"),
                                               .version   = QStringLiteral("4.5 Mesa 26.2.4"),
                                               .reason    = {}}),
              QStringLiteral("llvmpipe / OpenGL 4.5 Mesa 26.2.4"));
    // A reason may hold the driver's log.
    EXPECT_EQ(View3DBackend::describeGraphics(
                  {.available = false,
                   .renderer  = QStringLiteral("llvmpipe"),
                   .version   = QStringLiteral("4.5"),
                   .reason    = QStringLiteral("the main shader program does not build:\n0:1: "
                                               "error\n")}),
              QStringLiteral("not available: the main shader program does not build: 0:1: error"));
}

TEST_F(View3DBackendTest, TheDescriptionOfTheGraphicsAsksForNo3DView)
{
    EXPECT_EQ(View3DBackend::graphicsDescriptionOf(nullptr), QStringLiteral("no 3D view"));
    const InMemoryPreferences        preferences;
    Gui::Test::HeadlessView3DBackend backend(preferences);
    EXPECT_EQ(View3DBackend::graphicsDescriptionOf(&backend),
              QStringLiteral("not initialized (no 3D view opened this session)"));
    EXPECT_EQ(backend.availabilityCalls(), 0);
    backend.setUnavailable(QStringLiteral("no OpenGL 3.2"));
    static_cast<void>(backend.availability());
    EXPECT_EQ(View3DBackend::graphicsDescriptionOf(&backend),
              QStringLiteral("not available: no OpenGL 3.2"));
    EXPECT_EQ(backend.availabilityCalls(), 1);
}

TEST_F(View3DBackendTest, AvailabilitiesCompareFieldByField)
{
    const View3DAvailability available{.available = true,
                                       .renderer  = QStringLiteral("llvmpipe"),
                                       .version   = QStringLiteral("4.5 (Core Profile) Mesa"),
                                       .reason    = {}};
    View3DAvailability       other = available;
    EXPECT_EQ(other, available);
    other.version = QStringLiteral("3.3 (Core Profile) Mesa");
    EXPECT_NE(other, available);
    EXPECT_NE(View3DAvailability{}, available);
}

}  // namespace

}  // namespace QtRocket::Gui
