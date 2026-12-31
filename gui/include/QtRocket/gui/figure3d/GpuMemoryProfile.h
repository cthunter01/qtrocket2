#pragma once

#include <array>
#include <optional>
#include <string_view>

#include <QOpenGLFunctions_3_2_Core>
#include <QString>

#include "QtRocket/gui/figure3d/GlFunctions.h"

namespace QtRocket::Gui
{

/// Whether the render chain should trade quality for memory on this GPU (OpenRocket's
/// GpuMemoryProfile, GpuMemoryProfile.java): constrained on a GPU that shares the system's memory
/// (an integrated one, or a software renderer), where the renderer asks for at most 2 samples of
/// multisampling in the scene (sceneSampleCount(); RealisticRenderer's
/// CONSTRAINED_SCENE_MSAA_SAMPLES, else 4) and a shadow map of at most 2048 pixels
/// (maxShadowMapSize(); ShadowPass' CONSTRAINED_MAX_SHADOW_MAP_SIZE, else 4096).
///
/// The rule (resolve(), GpuMemoryProfile.resolve(), in its order): the dedicated memory
/// GL_NVX_gpu_memory_info reports, when it reports some, below 1024 MB; else the free memory
/// GL_ATI_meminfo reports, when it reports some, below 384 MB; else the renderer's name, in lower
/// case, containing one of kIntegratedRendererMarkers ("llvmpipe" and "microsoft basic render"
/// among them, "apple software renderer" not: CI's three platforms take different paths). Mesa's
/// llvmpipe (26.2.4) advertises GL_NVX_gpu_memory_info and reports a dedicated memory that changes
/// from run to run, sometimes below 1024 MB, so that it is constrained or not by chance (in
/// OpenRocket too): nothing may rely on llvmpipe's profile. detect() reads a context's strings and
/// memory; a test makes the profile it wants with the constructor (injected, O-M6-19).
///
/// Not ported (O-M6-18): the system property openrocket.figure3d.forceConstrainedGpu and the
/// process-wide last detected profile (the 3D backend keeps the probe's, DesktopView3DBackend).
///
/// A value.
class GpuMemoryProfile
{
public:
    /// The dedicated memory (in MB) below which NVX's report makes a GPU constrained
    /// (CONSTRAINED_TOTAL_MEGABYTES).
    static constexpr int kConstrainedTotalMegabytes = 1024;
    /// The free memory (in MB) below which ATI's report makes a GPU constrained
    /// (CONSTRAINED_FREE_MEGABYTES).
    static constexpr int kConstrainedFreeMegabytes = 384;
    /// The renderer names' markers of GPUs that share the system's memory
    /// (INTEGRATED_RENDERER_MARKERS), in the order they are tried.
    static constexpr std::array<std::string_view, 10> kIntegratedRendererMarkers{
        "intel",       "iris",     "uhd graphics", "hd graphics", "radeon(tm) graphics",
        "radeon vega", "llvmpipe", "softpipe",     "swiftshader", "microsoft basic render",
    };
    /// The scene's multisampling at most (RealisticRenderer's DEFAULT_SCENE_MSAA_SAMPLES and
    /// CONSTRAINED_SCENE_MSAA_SAMPLES).
    static constexpr int kDefaultSceneSamples     = 4;
    static constexpr int kConstrainedSceneSamples = 2;
    /// The shadow map's size at most (ShadowPass' MAX_SHADOW_MAP_SIZE and
    /// CONSTRAINED_MAX_SHADOW_MAP_SIZE).
    static constexpr int kMaxShadowMapSize            = 4096;
    static constexpr int kConstrainedMaxShadowMapSize = 2048;
    /// GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX (in KB) and VBO_FREE_MEMORY_ATI (four values in KB,
    /// the first the whole free pool).
    static constexpr GLenum kDedicatedVideoMemoryNvx = 0x9047;
    static constexpr GLenum kVboFreeMemoryAti        = 0x87FB;

    /// A profile, @p constrained or not, decided as @p description says ("renderer matched
    /// 'llvmpipe'"), of the GPU @p vendor, @p renderer and @p glVersion (GL_VENDOR, GL_RENDERER,
    /// GL_VERSION): a test's injected one, or resolve()'s.
    GpuMemoryProfile(bool constrained, QString description, QString vendor, QString renderer,
                     QString glVersion);

    /// The profile of the GPU @p vendor, @p renderer and @p glVersion, which reports
    /// @p nvxDedicatedKilobytes through GL_NVX_gpu_memory_info and @p atiFreeKilobytes (the first
    /// value) through GL_ATI_meminfo (nullopt: the extension is absent), by the rule of the class
    /// comment. A pure function.
    [[nodiscard]] static GpuMemoryProfile resolve(const QString& vendor, const QString& renderer,
                                                  const QString&     glVersion,
                                                  std::optional<int> nvxDedicatedKilobytes,
                                                  std::optional<int> atiFreeKilobytes);

    /// The profile of @p gl's context, which is current (GpuMemoryProfile.detect()): its strings
    /// ("unknown" for one it does not give) and the memory its extensions report; an error flag
    /// a query left is cleared.
    [[nodiscard]] static GpuMemoryProfile detect(const GlFunctions& gl);

    /// Whether the render chain should use less memory.
    [[nodiscard]] bool isConstrained() const noexcept { return m_constrained; }
    /// How it was decided, for diagnostics ("NVX reports 8192 MB dedicated", "ATI_meminfo reports
    /// 300 MB free", "renderer matched 'llvmpipe'", "assumed capable").
    [[nodiscard]] const QString& description() const noexcept { return m_description; }
    [[nodiscard]] const QString& vendor() const noexcept { return m_vendor; }
    [[nodiscard]] const QString& renderer() const noexcept { return m_renderer; }
    [[nodiscard]] const QString& openGlVersion() const noexcept { return m_glVersion; }

    /// The profile in one line for the bug report, as OpenRocket's describeForBugReport() of the
    /// last detected one: "<vendor> / <renderer> / OpenGL <version> / memory profile: constrained
    /// (<description>)", "full" for a profile that is not constrained.
    [[nodiscard]] QString describeForBugReport() const;

    /// The scene's samples for the @p requested ones of the quality settings: at most 2 when
    /// constrained, else at most 4 (RealisticRenderer.getRequestedSceneSampleCount() without its
    /// system property openrocket.figure3d.msaaSamples, O-M6-18).
    [[nodiscard]] int sceneSampleCount(int requested) const noexcept;
    /// The shadow map's size at most: 2048 when constrained, else 4096.
    [[nodiscard]] int maxShadowMapSize() const noexcept;

    friend bool operator==(const GpuMemoryProfile&, const GpuMemoryProfile&) = default;

private:
    bool    m_constrained;
    QString m_description;
    QString m_vendor;
    QString m_renderer;
    QString m_glVersion;
};

}  // namespace QtRocket::Gui
