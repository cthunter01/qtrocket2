#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"

#include <optional>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// GpuMemoryProfile's rule, a pure function of the strings and the memory a context reports
// (GpuMemoryProfile.resolve(): NVX's dedicated memory, then ATI's free memory, then the
// renderer's markers), and the limits a constrained GPU gets. Its reading of a real context:
// GpuMemoryProfileOpenGlTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using GpuMemoryProfileTest = Test::GuiTest;

/// The profile of the renderer @p renderer, which reports no memory.
[[nodiscard]] GpuMemoryProfile ofRenderer(const char* renderer)
{
    return GpuMemoryProfile::resolve(QStringLiteral("vendor"), QString::fromUtf8(renderer),
                                     QStringLiteral("4.6"), std::nullopt, std::nullopt);
}

/// The profile of a discrete renderer reporting @p nvxKilobytes and @p atiKilobytes.
[[nodiscard]] GpuMemoryProfile ofMemory(std::optional<int> nvxKilobytes,
                                        std::optional<int> atiKilobytes)
{
    return GpuMemoryProfile::resolve(QStringLiteral("vendor"), QStringLiteral("A discrete GPU"),
                                     QStringLiteral("4.6"), nvxKilobytes, atiKilobytes);
}

TEST_F(GpuMemoryProfileTest, SoftwareRenderersOfLinuxAndWindowsAreConstrained)
{
    // Mesa's llvmpipe (Linux CI, Qt's opengl32sw on Windows CI) and Windows' own software device,
    // by their names, when no extension reports memory (Mesa 26's llvmpipe reports some through
    // GL_NVX_gpu_memory_info, which decides first: GpuMemoryProfileOpenGlTests.cpp).
    const GpuMemoryProfile llvmpipe = ofRenderer("llvmpipe (LLVM 22.1.8, 256 bits)");
    EXPECT_TRUE(llvmpipe.isConstrained());
    EXPECT_EQ(llvmpipe.description(), QStringLiteral("renderer matched 'llvmpipe'"));
    const GpuMemoryProfile basic = ofRenderer("Microsoft Basic Render Driver");
    EXPECT_TRUE(basic.isConstrained());
    EXPECT_EQ(basic.description(), QStringLiteral("renderer matched 'microsoft basic render'"));
}

TEST_F(GpuMemoryProfileTest, ApplesSoftwareRendererIsNotConstrained)
{
    // No marker matches it (GpuMemoryProfile.java:35-46): macOS CI takes the full path.
    const GpuMemoryProfile apple = ofRenderer("Apple Software Renderer");
    EXPECT_FALSE(apple.isConstrained());
    EXPECT_EQ(apple.description(), QStringLiteral("assumed capable"));
}

TEST_F(GpuMemoryProfileTest, ADiscreteGpuIsNotConstrainedAndAnIntegratedOneIs)
{
    EXPECT_FALSE(ofRenderer("NVIDIA GeForce RTX 4070/PCIe/SSE2").isConstrained());
    EXPECT_FALSE(
        ofRenderer("AMD Radeon RX 7900 XTX (radeonsi, navi31, LLVM 20.1.0)").isConstrained());
    // The markers in their order: "intel" before "uhd graphics".
    const GpuMemoryProfile intel = ofRenderer("Mesa Intel(R) UHD Graphics 630 (CFL GT2)");
    EXPECT_TRUE(intel.isConstrained());
    EXPECT_EQ(intel.description(), QStringLiteral("renderer matched 'intel'"));
    EXPECT_TRUE(ofRenderer("AMD Radeon(TM) Graphics (radeonsi, renoir)").isConstrained());
}

TEST_F(GpuMemoryProfileTest, NvxDedicatedMemoryDecidesFirst)
{
    const GpuMemoryProfile large = ofMemory(8192 * 1024, std::nullopt);
    EXPECT_FALSE(large.isConstrained());
    EXPECT_EQ(large.description(), QStringLiteral("NVX reports 8192 MB dedicated"));
    EXPECT_TRUE(ofMemory(512 * 1024, std::nullopt).isConstrained());
    // 1024 MB is enough; 1023 MB is not.
    EXPECT_FALSE(ofMemory(1024 * 1024, std::nullopt).isConstrained());
    EXPECT_TRUE(ofMemory((1024 * 1024) - 1, std::nullopt).isConstrained());
    // NVX's answer wins over ATI's and over the renderer's name.
    EXPECT_FALSE(ofMemory(4096 * 1024, 100 * 1024).isConstrained());
    EXPECT_FALSE(GpuMemoryProfile::resolve(QStringLiteral("NVIDIA"), QStringLiteral("llvmpipe"),
                                           QStringLiteral("4.6"), 2048 * 1024, std::nullopt)
                     .isConstrained());
}

TEST_F(GpuMemoryProfileTest, AtiFreeMemoryDecidesWithoutNvx)
{
    const GpuMemoryProfile small = ofMemory(std::nullopt, 300 * 1024);
    EXPECT_TRUE(small.isConstrained());
    EXPECT_EQ(small.description(), QStringLiteral("ATI_meminfo reports 300 MB free"));
    EXPECT_FALSE(ofMemory(std::nullopt, 384 * 1024).isConstrained());
    EXPECT_FALSE(ofMemory(std::nullopt, 2048 * 1024).isConstrained());
}

TEST_F(GpuMemoryProfileTest, LessThanAMegabyteReportedFallsThrough)
{
    // A report below 1 MB (or none at all) is no report: the next rule decides.
    EXPECT_TRUE(ofMemory(1023, 300 * 1024).isConstrained());
    EXPECT_FALSE(ofMemory(0, 0).isConstrained());
    EXPECT_EQ(ofMemory(0, -5).description(), QStringLiteral("assumed capable"));
    EXPECT_TRUE(GpuMemoryProfile::resolve(QStringLiteral("Mesa"), QStringLiteral("llvmpipe"),
                                          QStringLiteral("4.6"), 0, std::nullopt)
                    .isConstrained());
}

TEST_F(GpuMemoryProfileTest, AConstrainedGpuGetsFewerSamplesAndASmallerShadowMap)
{
    const GpuMemoryProfile constrained(true, QStringLiteral("injected"), {}, {}, {});
    EXPECT_EQ(constrained.sceneSampleCount(4), 2);
    EXPECT_EQ(constrained.sceneSampleCount(2), 2);
    EXPECT_EQ(constrained.sceneSampleCount(0), 0);
    EXPECT_EQ(constrained.maxShadowMapSize(), 2048);
    const GpuMemoryProfile full(false, QStringLiteral("injected"), {}, {}, {});
    EXPECT_EQ(full.sceneSampleCount(8), 4);
    EXPECT_EQ(full.sceneSampleCount(4), 4);
    EXPECT_EQ(full.sceneSampleCount(2), 2);
    EXPECT_EQ(full.maxShadowMapSize(), 4096);
}

TEST_F(GpuMemoryProfileTest, KeepsTheContextsStrings)
{
    const GpuMemoryProfile profile = GpuMemoryProfile::resolve(
        QStringLiteral("Mesa"), QStringLiteral("llvmpipe"),
        QStringLiteral("4.5 (Core Profile) Mesa 26.2.4"), std::nullopt, std::nullopt);
    EXPECT_EQ(profile.vendor(), QStringLiteral("Mesa"));
    EXPECT_EQ(profile.renderer(), QStringLiteral("llvmpipe"));
    EXPECT_EQ(profile.openGlVersion(), QStringLiteral("4.5 (Core Profile) Mesa 26.2.4"));
}

TEST_F(GpuMemoryProfileTest, DescribesItselfForABugReportAsOpenRocket)
{
    // GpuMemoryProfile.describeForBugReport().
    const QString vendor   = QStringLiteral("NVIDIA Corporation");
    const QString renderer = QStringLiteral("NVIDIA GeForce RTX 4070/PCIe/SSE2");
    const QString version  = QStringLiteral("4.6.0 NVIDIA 595.10");
    EXPECT_EQ(GpuMemoryProfile::resolve(vendor, renderer, version, 8192 * 1024, std::nullopt)
                  .describeForBugReport(),
              QStringLiteral("NVIDIA Corporation / NVIDIA GeForce RTX 4070/PCIe/SSE2 / OpenGL "
                             "4.6.0 NVIDIA 595.10 / memory profile: full (NVX reports 8192 MB "
                             "dedicated)"));
    EXPECT_EQ(
        GpuMemoryProfile::resolve(vendor, renderer, version, 512 * 1024, std::nullopt)
            .describeForBugReport(),
        QStringLiteral("NVIDIA Corporation / NVIDIA GeForce RTX 4070/PCIe/SSE2 / OpenGL "
                       "4.6.0 NVIDIA 595.10 / memory profile: constrained (NVX reports 512 MB "
                       "dedicated)"));
}

}  // namespace

}  // namespace QtRocket::Gui
