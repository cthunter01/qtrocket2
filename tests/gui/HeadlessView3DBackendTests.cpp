#include "HeadlessView3DBackend.h"

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"

// The tests' 3D backend: it answers what the test set and counts the questions, without OpenGL.

namespace QtRocket::Gui::Test
{

namespace
{

using HeadlessView3DBackendTest = GuiTest;

TEST_F(HeadlessView3DBackendTest, IsAvailableWithTheHeadlessRendererAtFirst)
{
    HeadlessView3DBackend backend;
    EXPECT_EQ(backend.availabilityCalls(), 0);
    const View3DAvailability availability = backend.availability();
    EXPECT_TRUE(availability.available);
    EXPECT_EQ(availability.renderer, QStringLiteral("headless"));
    EXPECT_TRUE(availability.version.isEmpty());
    EXPECT_TRUE(availability.reason.isEmpty());
    EXPECT_EQ(backend.availabilityCalls(), 1);
}

TEST_F(HeadlessView3DBackendTest, AnswersWhatTheTestSetAndCountsEveryQuestion)
{
    HeadlessView3DBackend backend;
    backend.setUnavailable(QStringLiteral("no OpenGL 3.2 core context"));
    const View3DAvailability unavailable{.available = false,
                                         .renderer  = {},
                                         .version   = {},
                                         .reason    = QStringLiteral("no OpenGL 3.2 core context")};
    EXPECT_EQ(backend.availability(), unavailable);
    // Asked through the services' rule for a backend that may be none.
    EXPECT_EQ(View3DBackend::availabilityOf(&backend), unavailable);
    EXPECT_EQ(backend.availabilityCalls(), 2);

    const View3DAvailability available{.available = true,
                                       .renderer  = QStringLiteral("a renderer"),
                                       .version   = QStringLiteral("4.6 (Core Profile)"),
                                       .reason    = {}};
    backend.setAvailability(available);
    EXPECT_EQ(backend.availability(), available);
    EXPECT_EQ(backend.availabilityCalls(), 3);
}

}  // namespace

}  // namespace QtRocket::Gui::Test
