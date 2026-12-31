#include "QtRocket/gui/figure3d/GlSupport.h"

#include <algorithm>
#include <expected>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QOperatingSystemVersion>
#include <QString>
#include <QSurface>
#include <QSurfaceFormat>
#include <QSysInfo>

#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlProbeReport.h"
#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/QtMessageHold.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The OpenGL string @p name of @p gl's context, empty for none.
[[nodiscard]] QString openGlText(const GlFunctions& gl, GLenum name)
{
    const void* const text = gl->glGetString(name);
    return text != nullptr ? QString::fromUtf8(static_cast<const char*>(text)) : QString();
}

/// @p messages joined by "; ".
[[nodiscard]] QString joined(const std::vector<QString>& messages)
{
    QString text;
    for (const QString& message : messages)
    {
        if (!text.isEmpty())
        {
            text += QStringLiteral("; ");
        }
        text += message;
    }
    return text;
}

/// What the 3D view needs, at the end of each reason.
[[nodiscard]] QString needs()
{
    return QStringLiteral("the 3D view needs desktop OpenGL 3.2 with the core profile");
}

/// The profile of the mask @p mask, in words.
[[nodiscard]] QString profileName(int mask)
{
    if ((mask & GL_CONTEXT_CORE_PROFILE_BIT) != 0)
    {
        return QStringLiteral("core");
    }
    if ((mask & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT) != 0)
    {
        return QStringLiteral("compatibility");
    }
    return QStringLiteral("no");
}

/// Builds the main program in @p gl's context: an error that says why it cannot be.
[[nodiscard]] Result<void> buildMainProgram(const GlFunctions& gl)
{
    const Result<std::unique_ptr<ShaderProgram>> program = ShaderProgram::create(
        gl, ShaderProgram::kMainVertexShader, ShaderProgram::kMainFragmentShader);
    if (!program.has_value())
    {
        return std::unexpected(program.error());
    }
    if (const Result<MainShaderUniforms> uniforms = MainShaderUniforms::resolve(**program);
        !uniforms.has_value())
    {
        return std::unexpected(uniforms.error());
    }
    return {};
}

/// Reads what the current context @p context is into @p report, and builds the main program in
/// it, when it has OpenGL 3.2 core functions.
void examineContext(const QOpenGLContext& context, GlProbeReport& report)
{
    report.openGlEs                 = context.isOpenGLES();
    const QSurfaceFormat format     = context.format();
    report.majorVersion             = format.majorVersion();
    report.minorVersion             = format.minorVersion();
    const Result<GlFunctions> found = GlFunctions::current();
    if (report.openGlEs || !found.has_value())
    {
        return;
    }
    const GlFunctions& gl = *found;
    report.coreFunctions  = true;
    report.vendor         = openGlText(gl, GL_VENDOR);
    report.renderer       = openGlText(gl, GL_RENDERER);
    report.version        = openGlText(gl, GL_VERSION);
    report.widgetsRefused = GlSupport::qtRefusesWidgetsHere(report.renderer);
    gl->glGetIntegerv(GL_MAJOR_VERSION, &report.majorVersion);
    gl->glGetIntegerv(GL_MINOR_VERSION, &report.minorVersion);
    gl->glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &report.profileMask);
    gl->glGetIntegerv(GL_MAX_TEXTURE_SIZE, &report.maxTextureSize);
    static_cast<void>(GlErrors::drainErrors(gl));
    report.memoryProfile = GpuMemoryProfile::detect(gl);
    if (const Result<void> built = buildMainProgram(gl); built.has_value())
    {
        report.mainProgramBuilt = true;
    }
    else
    {
        report.mainProgramError = QtStrings::fromUtf8(built.error().message);
    }
    static_cast<void>(GlErrors::drainErrors(gl));
}

}  // namespace

bool GlSupport::mayProbeOn(const QString& platformName)
{
    return std::ranges::none_of(kPlatformsWithoutProbe, [&platformName](std::string_view name) {
        return platformName == QtStrings::fromUtf8(name);
    });
}

GlProbeReport GlSupport::probe()
{
    GlProbeReport report;
    report.platformName = QGuiApplication::platformName();
    // The context current before (a 3D view's, when another window asks), current again after.
    QOpenGLContext* const previousContext = QOpenGLContext::currentContext();
    QSurface* const       previousSurface =
        previousContext != nullptr ? previousContext->surface() : nullptr;
    {
        // Silent on every platform: Qt's warnings of a platform without OpenGL go into the report.
        QtMessageHold     hold;
        QOffscreenSurface surface;
        surface.create();
        QOpenGLContext context;
        if (!surface.isValid())
        {
            report.contextFailure = QStringLiteral("no offscreen surface on the Qt platform \"%1\"")
                                        .arg(report.platformName);
        }
        else if (!context.create())
        {
            report.contextFailure =
                QStringLiteral("no OpenGL context could be made on the Qt platform \"%1\"")
                    .arg(report.platformName);
        }
        else if (!context.makeCurrent(&surface))
        {
            report.contextFailure =
                QStringLiteral(
                    "the OpenGL context could not be made current on the Qt platform "
                    "\"%1\"")
                    .arg(report.platformName);
        }
        else
        {
            examineContext(context, report);
            context.doneCurrent();
        }
        report.qtMessages = joined(hold.release());
    }
    if (previousContext != nullptr && previousSurface != nullptr)
    {
        static_cast<void>(previousContext->makeCurrent(previousSurface));
    }
    return report;
}

bool GlSupport::qtRefusesWidgets(const QString& renderer, const QOperatingSystemVersion& system,
                                 bool appleSilicon)
{
    constexpr int kFirstRefusedMacOs = 26;
    return appleSilicon && system.type() == QOperatingSystemVersion::MacOS &&
           system.majorVersion() >= kFirstRefusedMacOs &&
           renderer.contains(QStringLiteral("Apple Software Renderer"));
}

bool GlSupport::qtRefusesWidgetsHere(const QString& renderer)
{
    // The processor the program was built for, as Qt asks: each half of a universal program its
    // own.
    return qtRefusesWidgets(renderer, QOperatingSystemVersion::current(),
                            QSysInfo::buildCpuArchitecture() == QStringLiteral("arm64"));
}

View3DAvailability GlSupport::availability(const GlProbeReport& report)
{
    if (!report.contextFailure.isEmpty())
    {
        return {
            .available = false,
            .renderer  = {},
            .version   = {},
            .reason =
                report.qtMessages.isEmpty()
                    ? report.contextFailure
                    : QStringLiteral("%1 (Qt: %2)").arg(report.contextFailure, report.qtMessages)};
    }
    const auto unavailable = [&report](QString reason) {
        return View3DAvailability{.available = false,
                                  .renderer  = report.renderer,
                                  .version   = report.version,
                                  .reason    = std::move(reason)};
    };
    if (report.openGlEs)
    {
        return unavailable(QStringLiteral("an OpenGL ES context: %1").arg(needs()));
    }
    if (!report.coreFunctions)
    {
        return unavailable(QStringLiteral("OpenGL %1.%2 has no OpenGL 3.2 core functions: %3")
                               .arg(report.majorVersion)
                               .arg(report.minorVersion)
                               .arg(needs()));
    }
    if (std::pair(report.majorVersion, report.minorVersion) < std::pair(3, 2))
    {
        return unavailable(QStringLiteral("OpenGL %1.%2 (%3): %4")
                               .arg(report.majorVersion)
                               .arg(report.minorVersion)
                               .arg(report.version, needs()));
    }
    if ((report.profileMask & GL_CONTEXT_CORE_PROFILE_BIT) == 0)
    {
        return unavailable(QStringLiteral("a %1 profile (%2): %3")
                               .arg(profileName(report.profileMask), report.version, needs()));
    }
    if (report.widgetsRefused)
    {
        return unavailable(
            QStringLiteral("macOS gives only its software OpenGL (%1), which Qt does not draw with "
                           "on macOS 26 and newer: the 3D view needs a graphics processor")
                .arg(report.renderer));
    }
    if (!report.mainProgramBuilt)
    {
        return unavailable(QStringLiteral("the main shader program does not build: %1")
                               .arg(report.mainProgramError));
    }
    return {
        .available = true, .renderer = report.renderer, .version = report.version, .reason = {}};
}

View3DAvailability GlSupport::probeAvailability()
{
    return availability(probe());
}

}  // namespace QtRocket::Gui
