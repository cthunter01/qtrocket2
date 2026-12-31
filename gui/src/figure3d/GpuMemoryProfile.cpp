#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>

#include <QByteArray>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QString>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// KB in a MB, as the extensions report kilobytes.
constexpr int kKilobytesPerMegabyte = 1024;

/// The OpenGL string @p name of @p gl's context, "unknown" when it gives none or a blank one
/// (GpuMemoryProfile.describeGlString()).
[[nodiscard]] QString describeGlString(const GlFunctions& gl, GLenum name)
{
    const void* const text = gl->glGetString(name);
    const QString     value =
        text != nullptr ? QString::fromUtf8(static_cast<const char*>(text)) : QString();
    return value.trimmed().isEmpty() ? QStringLiteral("unknown") : value;
}

}  // namespace

GpuMemoryProfile::GpuMemoryProfile(bool constrained, QString description, QString vendor,
                                   QString renderer, QString glVersion)
  : m_constrained(constrained),
    m_description(std::move(description)),
    m_vendor(std::move(vendor)),
    m_renderer(std::move(renderer)),
    m_glVersion(std::move(glVersion))
{
}

GpuMemoryProfile GpuMemoryProfile::resolve(const QString& vendor, const QString& renderer,
                                           const QString&     glVersion,
                                           std::optional<int> nvxDedicatedKilobytes,
                                           std::optional<int> atiFreeKilobytes)
{
    // Both extensions report kilobytes, but not the same quantity: NVX the whole dedicated pool,
    // ATI_meminfo the free one. They have thresholds of their own.
    if (nvxDedicatedKilobytes.has_value())
    {
        const int totalMegabytes = *nvxDedicatedKilobytes / kKilobytesPerMegabyte;
        if (totalMegabytes > 0)
        {
            return {totalMegabytes < kConstrainedTotalMegabytes,
                    QStringLiteral("NVX reports %1 MB dedicated").arg(totalMegabytes), vendor,
                    renderer, glVersion};
        }
    }
    if (atiFreeKilobytes.has_value())
    {
        const int freeMegabytes = *atiFreeKilobytes / kKilobytesPerMegabyte;
        if (freeMegabytes > 0)
        {
            return {freeMegabytes < kConstrainedFreeMegabytes,
                    QStringLiteral("ATI_meminfo reports %1 MB free").arg(freeMegabytes), vendor,
                    renderer, glVersion};
        }
    }
    const QString normalized = renderer.toLower();
    for (const std::string_view marker : kIntegratedRendererMarkers)
    {
        const QString text = QtStrings::fromUtf8(marker);
        if (normalized.contains(text))
        {
            return {true, QStringLiteral("renderer matched '%1'").arg(text), vendor, renderer,
                    glVersion};
        }
    }
    return {false, QStringLiteral("assumed capable"), vendor, renderer, glVersion};
}

GpuMemoryProfile GpuMemoryProfile::detect(const GlFunctions& gl)
{
    const QOpenGLContext* const context = gl.context();
    QTROCKET_ASSERT(context != nullptr && gl.isCurrent());
    const QString      vendor    = describeGlString(gl, GL_VENDOR);
    const QString      renderer  = describeGlString(gl, GL_RENDERER);
    const QString      glVersion = describeGlString(gl, GL_VERSION);
    std::optional<int> nvxDedicatedKilobytes;
    std::optional<int> atiFreeKilobytes;
    if (context->hasExtension(QByteArrayLiteral("GL_NVX_gpu_memory_info")))
    {
        GLint kilobytes = 0;
        gl->glGetIntegerv(kDedicatedVideoMemoryNvx, &kilobytes);
        nvxDedicatedKilobytes = kilobytes;
    }
    if (context->hasExtension(QByteArrayLiteral("GL_ATI_meminfo")))
    {
        std::array<GLint, 4> values{};
        gl->glGetIntegerv(kVboFreeMemoryAti, values.data());
        atiFreeKilobytes = values[0];
    }
    // A driver that advertises an extension and then rejects its query would leave an error for
    // the renderer's own GlErrors::check() to trip over.
    static_cast<void>(gl->glGetError());
    return resolve(vendor, renderer, glVersion, nvxDedicatedKilobytes, atiFreeKilobytes);
}

QString GpuMemoryProfile::describeForBugReport() const
{
    return QStringLiteral("%1 / %2 / OpenGL %3 / memory profile: %4 (%5)")
        .arg(m_vendor, m_renderer, m_glVersion,
             m_constrained ? QStringLiteral("constrained") : QStringLiteral("full"), m_description)
        .simplified();
}

int GpuMemoryProfile::sceneSampleCount(int requested) const noexcept
{
    return std::min(requested, m_constrained ? kConstrainedSceneSamples : kDefaultSceneSamples);
}

int GpuMemoryProfile::maxShadowMapSize() const noexcept
{
    return m_constrained ? kConstrainedMaxShadowMapSize : kMaxShadowMapSize;
}

}  // namespace QtRocket::Gui
