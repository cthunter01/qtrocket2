#include "QtRocket/gui/util/View3DBackend.h"

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "QtRocket/gui/util/View3DAvailability.h"

// The 3D backend's rule for the services, whose backend may be none.

namespace QtRocket::Gui
{

namespace
{

using View3DBackendTest = Test::GuiTest;

TEST_F(View3DBackendTest, NoBackendMeansNo3DView)
{
    const View3DAvailability availability = View3DBackend::availabilityOf(nullptr);
    EXPECT_FALSE(availability.available);
    EXPECT_TRUE(availability.renderer.isEmpty());
    EXPECT_TRUE(availability.version.isEmpty());
    EXPECT_TRUE(availability.reason.isEmpty());
}

TEST_F(View3DBackendTest, ABackendIsAskedEveryTime)
{
    // Never kept: the application's backend reads the preference at every question.
    Gui::Test::HeadlessView3DBackend backend;
    EXPECT_TRUE(View3DBackend::availabilityOf(&backend).available);
    backend.setUnavailable(QStringLiteral("3D graphics are turned off"));
    EXPECT_EQ(View3DBackend::availabilityOf(&backend).reason,
              QStringLiteral("3D graphics are turned off"));
    EXPECT_EQ(backend.availabilityCalls(), 2);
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
