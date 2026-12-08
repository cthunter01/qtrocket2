#pragma once

#include <memory>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/MainShaderUniforms.h"
#include "QtRocket/gui/figure3d/PostProcessTarget.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class GlMeshCache;
class TextureStateManager;

/// The outline of the selected objects (OpenRocket's OutlinePass, rendering/passes/
/// OutlinePass.java), a screen-space post-processing pass: the only feedback of a selection in the
/// shaded 3D view (fragment.glsl: "Selection feedback for shaded geometry is handled by
/// OutlinePass"). It always runs in the frame's chain (RealisticRenderer.java:507-513) unless the
/// frame reduces its effects during an interaction (:320-322: the plan's OUTLINE pass does not run
/// then), and draws into an output target of its own (PostProcessTarget "Outline output"):
/// 1. the input texture (the scene's frame) copied into the output, the depth test off
///    (FullscreenQuad::drawTexture()), so that a frame with and without a selection follows the
///    same path;
/// 2. with a selection (the plan's OUTLINE draws: the selected objects, SceneSelection::
///    isSelected(), in the scene's order): the mask framebuffer (a GL_SRGB8_ALPHA8 texture and a
///    GL_DEPTH_COMPONENT24 renderbuffer of its own, no multisampling) cleared to (0, 0, 0, 0) with
///    its depth, the selected objects drawn into it white by the main program (forceWhite 1, the
///    projection, view and model matrices set, nothing else: fragment.glsl writes white before it
///    reads any material uniform, hideInnerSurfaces included), depth tested against each other
///    only (the outline shows through what occludes them), then forceWhite 0;
/// 3. the outline over the output: the program of post/outline_vertex.glsl and
///    post/outline_fragment.glsl over the full-screen quad (the mask on unit 0, the colour, the
///    width and the frame's size), blended (glBlendFuncSeparate(GL_SRC_ALPHA,
///    GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA)) with the depth test off: every pixel
///    outside the mask whose (2 x 5 + 1)^2 - 1 = 120 neighbours average above 0.01 of the mask
///    takes the outline colour; then blending off and the depth test on;
/// 4. the default framebuffer bound and the depth test on.
///
/// The width is kSelectionOutlineWidth framebuffer pixels (OutlinePass.SELECTION_OUTLINE_WIDTH,
/// not scaled by the display scale, which reaches only the carets: RealisticRenderer.java:461-463);
/// the colour is the renderer's (RealisticRenderer's selectionColor, srgbToLinear(1, 0.2, 0.1, 1):
/// Java's fixed colour, where plan section 13.3 said the window's highlight colour). A draw's
/// culling and depth test are the plan's (the frame's culling, the depth test on, as Java leaves
/// them).
///
/// The textures it binds through the renderer's TextureStateManager (the input on
/// FullscreenQuad::kTextureUnit, the mask on unit 0); the mask's texture, made with unit 0 active
/// (the shadow map's binding on unit 2 stays), is bound behind the manager, which is reset then;
/// a deleted texture is evicted from it.
///
/// Deviations from OpenRocket: a mask framebuffer that is not complete is an error of create() or
/// resize() ("Mask framebuffer is not complete (status 0x....)"; Java: IllegalStateException), and
/// a mesh's upload that fails an error of render(), which then sets forceWhite back to 0 and leaves
/// the default framebuffer bound and the depth test on (Java's GLException ends the frame); the
/// meshes are the renderer's (GlMeshCache: the geometry pass draws the same ones; Java's objects
/// own their renderables); the plan's objects are checked against the objects given (a BugError
/// otherwise, as GeometryPass does); not ported: GpuResourceTracker (O-M6-18).
///
/// Made with its context current and released with it current (GlFunctions); the main program, its
/// uniforms, the full-screen quad and the texture manager must outlive it. Neither copied nor
/// moved. For the GUI thread only.
class OutlinePass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// SELECTION_OUTLINE_WIDTH: the outline's width in framebuffer pixels (the filter's radius).
    static constexpr float kSelectionOutlineWidth = 5.0F;
    /// The texture unit of the mask in the outline program.
    static constexpr int kMaskTextureUnit = 0;

    /// The outline program's uniforms' locations, which it must all have.
    struct Uniforms
    {
        GLint selectionTexture{-1};
        GLint outlineColor{-1};
        GLint outlineWidth{-1};
        GLint screenSize{-1};
    };

    /// What it draws with: the renderer's main program and its uniforms, the full-screen quad and
    /// the texture manager.
    struct Resources
    {
        const ShaderProgram*      mainProgram{nullptr};
        const MainShaderUniforms* mainUniforms{nullptr};
        const FullscreenQuad*     quad{nullptr};
        TextureStateManager*      textures{nullptr};
    };

    /// The pass of @p width x @p height pixels in @p gl's context, which is current (OutlinePass's
    /// constructor), drawing with @p resources (none null) in @p selectionColor (linear, with its
    /// alpha): the errors of the outline program and its required uniforms, of the output target
    /// and of the mask framebuffer; nothing is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<OutlinePass>> create(const GlFunctions& gl,
                                                                     const Resources&   resources,
                                                                     const Vector4f& selectionColor,
                                                                     int width, int height);

    /// Only for create(): no mask yet (create() makes it).
    OutlinePass(Token /*token*/, GlFunctions gl, const Resources& resources,
                const Vector4f& selectionColor, std::unique_ptr<ShaderProgram> outlineProgram,
                const Uniforms& uniforms, std::unique_ptr<PostProcessTarget> output);
    ~OutlinePass();

    OutlinePass(const OutlinePass&)            = delete;
    OutlinePass& operator=(const OutlinePass&) = delete;
    OutlinePass(OutlinePass&&)                 = delete;
    OutlinePass& operator=(OutlinePass&&)      = delete;

    /// OutlinePass.render(): the input texture @p inputTexture with the outline of the plan's
    /// OUTLINE draws of @p objects (the objects @p plan was made from, in its order; their meshes
    /// from @p meshes) seen through @p viewMatrix and @p projectionMatrix (the camera's), into the
    /// output target (the class comment): the error of a mesh's upload.
    /// @throws BugError when @p objects are not @p plan's.
    [[nodiscard]] Result<void> render(GLuint inputTexture, const FramePlan& plan,
                                      std::span<const SceneObject> objects, GlMeshCache& meshes,
                                      const Matrix4f& viewMatrix, const Matrix4f& projectionMatrix);

    /// OutlinePass.resize(): the output target and the mask made again at @p width x @p height
    /// pixels: the errors of their making. The context must be current.
    [[nodiscard]] Result<void> resize(int width, int height);

    /// getOutputTexture(): the output target's colour texture, the frame with its outline.
    [[nodiscard]] GLuint outputTexture() const noexcept { return m_output->colorTexture(); }
    /// Whether the last render() drew an outline (Java's hasSelection).
    [[nodiscard]] bool hasSelection() const noexcept { return m_hasSelection; }
    /// The output target.
    [[nodiscard]] const PostProcessTarget& output() const noexcept { return *m_output; }
    /// The mask framebuffer, its colour texture and its depth renderbuffer (0 once released).
    [[nodiscard]] GLuint maskFramebuffer() const noexcept { return m_maskFramebuffer; }
    [[nodiscard]] GLuint maskTexture() const noexcept { return m_maskTexture; }
    [[nodiscard]] GLuint maskDepthRenderbuffer() const noexcept { return m_maskDepthRenderbuffer; }
    [[nodiscard]] int    width() const noexcept { return m_width; }
    [[nodiscard]] int    height() const noexcept { return m_height; }
    /// The outline colour (linear, with its alpha).
    [[nodiscard]] const Vector4f& selectionColor() const noexcept { return m_selectionColor; }
    /// The outline program and its uniforms' locations.
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }
    [[nodiscard]] const Uniforms&      uniforms() const noexcept { return m_uniforms; }

    /// OutlinePass.cleanup(): deletes the program, the output target and the mask now; the context
    /// must be current when they are not deleted yet (a second call does nothing).
    void release();

private:
    /// createMaskFramebuffer(): the mask of the pass's size, bound to nothing afterwards (the
    /// default framebuffer bound); deletes what it made when it is not complete.
    [[nodiscard]] Result<void> createMaskFramebuffer();
    /// cleanupMaskFramebuffer().
    void deleteMaskFramebuffer();
    /// The selected objects drawn white into the mask: the error of a mesh's upload.
    [[nodiscard]] Result<void> drawMask(const FramePlan& plan, std::span<const SceneObject> objects,
                                        GlMeshCache& meshes, const Matrix4f& viewMatrix,
                                        const Matrix4f& projectionMatrix);
    /// renderOutlinePostProcess().
    void renderOutlinePostProcess();

    GlFunctions                        m_gl;
    Resources                          m_resources;
    Vector4f                           m_selectionColor;
    std::unique_ptr<ShaderProgram>     m_program;
    Uniforms                           m_uniforms;
    std::unique_ptr<PostProcessTarget> m_output;
    GLuint                             m_maskFramebuffer       = 0;
    GLuint                             m_maskTexture           = 0;
    GLuint                             m_maskDepthRenderbuffer = 0;
    int                                m_width                 = 0;
    int                                m_height                = 0;
    bool                               m_hasSelection          = false;
};

}  // namespace QtRocket::Gui
