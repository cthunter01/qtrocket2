#include "QtRocket/figure3d/DisplaySettings.h"

#include <cstdint>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/RenderMode.h"

namespace QtRocket
{
namespace
{

TEST(DisplaySettings, DefaultsToFinishedWithTheInsideDrawn)
{
    const DisplaySettings settings;
    EXPECT_EQ(RenderMode::FINISHED, settings.getMode());
    EXPECT_TRUE(settings.isRenderInternalSurfaces());
}

TEST(DisplaySettings, ResetRestoresBothDefaults)
{
    DisplaySettings settings;
    settings.setMode(RenderMode::XRAY);
    settings.setRenderInternalSurfaces(false);
    EXPECT_EQ(RenderMode::XRAY, settings.getMode());
    EXPECT_FALSE(settings.isRenderInternalSurfaces());
    settings.resetToDefaults();
    EXPECT_EQ(RenderMode::FINISHED, settings.getMode());
    EXPECT_TRUE(settings.isRenderInternalSurfaces());
}

TEST(RenderMode, OrdinalsAreJavas)
{
    EXPECT_EQ(0U, static_cast<std::uint8_t>(RenderMode::FINISHED));
    EXPECT_EQ(1U, static_cast<std::uint8_t>(RenderMode::UNFINISHED));
    EXPECT_EQ(2U, static_cast<std::uint8_t>(RenderMode::XRAY));
}

}  // namespace
}  // namespace QtRocket
