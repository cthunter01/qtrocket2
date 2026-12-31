#pragma once

// The fixture of the gl suites (Milestone 6, plan section 13.6, O-M6-14): the only GUI tests that
// make an OpenGL context. A gl suite is named <Class>OpenGl, through an alias of OpenGlTest
// (using ShaderProgramOpenGl = OpenGlTest;), in a file whose name contains OpenGl; no other suite
// or file name does (CLAUDE.md, lint.layers). The ctest gui.opengl (tests/gui/CMakeLists.txt) runs
// them all in one process, with QTROCKET_TEST_OPENGL set (GuiTestMain.cpp keeps the display then):
// on Linux under xvfb-run on the offscreen platform (its GLX: a compatibility profile, whatever is
// asked) or, in the ci-gcc and ci-clang presets, on xcb (a real core profile); on macOS on cocoa
// with Apple's software renderer (QTROCKET_TEST_SOFTWARE_OPENGL); on Windows on the windows
// platform with Qt's software OpenGL (QT_OPENGL=software, opengl32sw.dll).

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QSize>

#include "GuiTestSupport.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"

namespace QtRocket::Gui::Test
{

/// What OpenGlTest found out about its context (recorded with RecordProperty() and printed once a
/// process: the test log shows it).
struct OpenGlContextInfo
{
    /// GL_VENDOR, GL_RENDERER and GL_VERSION.
    std::string vendor;
    std::string renderer;
    std::string version;
    /// GL_MAJOR_VERSION and GL_MINOR_VERSION.
    int majorVersion = 0;
    int minorVersion = 0;
    /// GL_CONTEXT_PROFILE_MASK: GL_CONTEXT_CORE_PROFILE_BIT (1) or
    /// GL_CONTEXT_COMPATIBILITY_PROFILE_BIT (2).
    int profileMask = 0;
};

/// The fixture of every gl suite (see the top of the file), on GuiTest (whose checks of what a
/// test leaves behind it keeps). SetUp() makes an offscreen surface and a context of the default
/// format (util/DefaultSurfaceFormat: OpenGL 3.2, core profile) and makes the context current; a
/// test draws into framebuffer objects of its own (no window is shown on any platform) through
/// functions(), the context's QOpenGLFunctions_3_2_Core, never a free glXxx() (lint.layers).
///
/// The context must be OpenGL 3.2 or newer, with the core profile, except on the offscreen
/// platform: there Qt's GLX gives a compatibility profile whatever is asked (and reports the
/// format asked for: the profile is read from GL_CONTEXT_PROFILE_MASK), which the asan and tsan
/// presets use as it is the clean one under the sanitizers. Without such a context the test is
/// skipped, with the reason (macOS and Windows CI run the gl suites as an experiment, U-M6-5), and
/// fails instead where QTROCKET_REQUIRE_OPENGL is set (Linux CI). Qt's warnings while the context
/// is made go into that reason; after a context that works they fail the test, as any warning
/// does.
///
/// What a test may check of a frame (U-M6-4: the gl suites alone): FrameCoverage.h, over
/// readFramebuffer(). TearDown() releases the context and the surface; a test releases its own
/// OpenGL objects while the context is current (in its body).
class OpenGlTest : public GuiTest
{
protected:
    void SetUp() override;
    void TearDown() override;

    /// The context, current during the test (a test that makes it not current, as for a check
    /// of what needs it current, makes it current again on surface() before it ends).
    [[nodiscard]] QOpenGLContext& context() const;
    /// The offscreen surface the context is current on.
    [[nodiscard]] QOffscreenSurface& surface() const;
    /// The context's OpenGL 3.2 core functions (QOpenGLVersionFunctionsFactory).
    [[nodiscard]] QOpenGLFunctions_3_2_Core& functions() const;
    /// The context's functions as the GUI area figure3d takes them (GlFunctions::current(): the
    /// context is current during the test).
    [[nodiscard]] GlFunctions currentGlFunctions() const;
    /// What SetUp() found out about the context.
    [[nodiscard]] const OpenGlContextInfo& contextInfo() const noexcept { return m_info; }

    /// Every error glGetError() reports now, in order, until it reports none (at most 64: a lost
    /// context may report one for ever): the queue is empty afterwards.
    [[nodiscard]] std::vector<GLenum> takeErrors() const;
    /// A test failure naming @p where and the errors, when glGetError() reports any now (the
    /// queue is empty afterwards).
    void expectNoError(std::string_view where) const;

    /// One integer of OpenGL's state (glGetIntegerv(@p name): GL_DRAW_FRAMEBUFFER_BINDING, ...).
    [[nodiscard]] GLint integerState(GLenum name) const;
    /// The internal format of the level 0 of the 2D texture @p texture (GL_SRGB8_ALPHA8, ...); the
    /// active unit's binding is restored.
    [[nodiscard]] GLint textureInternalFormat(GLuint texture) const;

    /// The pixels of the colour attachment 0 of the framebuffer object @p framebuffer, which is
    /// @p size large, as an image of the format RGBA8888 with OpenGL's bottom row last (origin top
    /// left, as QImage's); the binding of the read framebuffer is restored. Only for
    /// FrameCoverage (U-M6-4).
    [[nodiscard]] QImage readFramebuffer(GLuint framebuffer, QSize size) const;

    /// Why no QOpenGLWidget can draw with the context's renderer, although the context works
    /// (GlSupport::qtRefusesWidgets(): Apple's software renderer on macOS 26 and newer, as on
    /// GitHub's machines), or nothing: a suite that shows a 3D view asks before it makes a widget,
    /// which would warn, and skips.
    [[nodiscard]] std::optional<std::string> widgetsRefused() const;

private:
    /// Makes the surface and the context and makes it current, then checkContext(): the reason
    /// why there is no context for the gl suites, or nothing.
    [[nodiscard]] std::optional<std::string> makeContextCurrent();
    /// Takes the current context's functions and fills m_info: the reason why the context is not
    /// one for the gl suites (not OpenGL 3.2 or newer, not the core profile but on the offscreen
    /// platform), or nothing.
    [[nodiscard]] std::optional<std::string> checkContext();
    /// Records m_info (RecordProperty(), and the test log once a process).
    void recordContext() const;
    /// Releases the context and the surface.
    void releaseContext();

    std::unique_ptr<QOffscreenSurface> m_surface;
    std::unique_ptr<QOpenGLContext>    m_context;
    /// The context's (it owns them).
    QOpenGLFunctions_3_2_Core* m_functions = nullptr;
    OpenGlContextInfo          m_info;
};

}  // namespace QtRocket::Gui::Test
