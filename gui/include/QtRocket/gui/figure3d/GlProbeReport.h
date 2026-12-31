#pragma once

#include <optional>

#include <QString>

#include "QtRocket/gui/figure3d/GpuMemoryProfile.h"

namespace QtRocket::Gui
{

/// What GlSupport::probe() found out about the OpenGL a 3D view would get: whether a context of
/// the default format (util/DefaultSurfaceFormat) could be made current on an offscreen surface,
/// what it is, and whether OpenRocket's main shader program builds in it. GlSupport::availability()
/// decides from it.
struct GlProbeReport
{
    /// The Qt platform it was made on (QGuiApplication::platformName()).
    QString platformName;
    /// Why no context could be made current, empty when one was (then the fields below are set).
    QString contextFailure;
    /// The warnings Qt logged while the probe ran, held back (QtMessageHold) and joined by "; ",
    /// empty when there were none: on a platform whose OpenGL fails they say why (GlSupport::
    /// availability() adds them to the reason of a context that could not be made).
    QString qtMessages;
    /// Whether the context is OpenGL ES.
    bool openGlEs = false;
    /// Whether the context has OpenGL 3.2 core functions (GlFunctions::current()): only then are
    /// the strings, the profile, the memory and the main program read (QtRocket calls OpenGL only
    /// through them), and the versions are the context's own.
    bool coreFunctions = false;
    /// GL_VENDOR, GL_RENDERER and GL_VERSION.
    QString vendor;
    QString renderer;
    QString version;
    /// GL_MAJOR_VERSION and GL_MINOR_VERSION; without coreFunctions the version of the context's
    /// QOpenGLContext::format().
    int majorVersion = 0;
    int minorVersion = 0;
    /// GL_CONTEXT_PROFILE_MASK: GL_CONTEXT_CORE_PROFILE_BIT (1) or
    /// GL_CONTEXT_COMPATIBILITY_PROFILE_BIT (2); 0 before OpenGL 3.2. Read from the context, as
    /// an offscreen context under X11 reports the format asked for in QOpenGLContext::format(),
    /// not the one it got.
    int profileMask = 0;
    /// Whether Qt draws no OpenGL in a window with this context's renderer
    /// (GlSupport::qtRefusesWidgets()), although the context works.
    bool widgetsRefused = false;
    /// GL_MAX_TEXTURE_SIZE: the largest texture's width and height, in texels, when the context
    /// has OpenGL 3.2 core functions, else 0. The 3D view's texture lookup takes it
    /// (DecalTextureLookup: an image larger is not drawn, as OpenRocket's Texture checks it).
    int maxTextureSize = 0;
    /// The GPU's memory profile (GpuMemoryProfile::detect()), when the context has OpenGL 3.2
    /// core functions.
    std::optional<GpuMemoryProfile> memoryProfile;
    /// Whether the main program (vertex.glsl and fragment.glsl, with every uniform of
    /// MainShaderUniforms) was built: tried only in a context with OpenGL 3.2 core functions.
    bool mainProgramBuilt = false;
    /// Why the main program was not built (ShaderProgram's or MainShaderUniforms' error, with the
    /// driver's log), empty when it was or was not tried.
    QString mainProgramError;
};

}  // namespace QtRocket::Gui
