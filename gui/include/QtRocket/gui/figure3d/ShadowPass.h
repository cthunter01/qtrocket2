#pragma once

#include <cstddef>
#include <memory>
#include <span>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Light.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/ShadowPassState.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/SceneLighting.h"
#include "QtRocket/gui/figure3d/ShaderProgram.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class GlMeshCache;
class TextureStateManager;

/// The shadow map's pre-pass (OpenRocket's ShadowPass, rendering/passes/ShadowPass.java): the
/// depth of the shadow casters as the design view's directional light sees them, drawn into a
/// depth texture of its own before the scene, which the main program then samples (fragment.glsl's
/// calculateShadow(): SceneLighting binds the map on unit 2 with the matrix into the light's clip
/// space). What the map is (its size, the light, the matrix, whether it must be drawn again) is
/// the core's ShadowPassState (its class comment); this class holds the OpenGL half:
/// - the map (initializeFramebuffer(), ShadowPass.java:470-503): a framebuffer whose depth
///   attachment is a GL_DEPTH_COMPONENT24 texture of the state's size (linear filters, clamped to
///   a white border (1, 1, 1, 1), compared GL_LEQUAL against the reference:
///   GL_COMPARE_REF_TO_TEXTURE, the shader's sampler2DShadow), no colour buffer (glDrawBuffer and
///   glReadBuffer GL_NONE), made at creation and again whenever the map's size changes (resize(),
///   setQuality()), after which the map is dirty. The texture is made on unit 0, so that unit 2 is
///   not rebound behind the renderer's TextureStateManager, which forgets what it knew then
///   (reset()); a deleted texture is evicted from it. Deleting the previous map unbinds it from
///   unit 2 (OpenGL reverts a deleted texture's bindings to 0), which holds 0 until
///   SceneLighting::bindFrameUniforms() binds the new map at the next frame (only the depth
///   program, which samples nothing, draws before that);
/// - render() (ShadowPass.render(), :155-226): the state's decision (ShadowPassState::prepare());
///   for a DRAW, the culling state and the viewport kept, the viewport the map's, the map bound
///   and its depth cleared, culling on (back faces), the polygon offset (2, 4) on, the depth
///   program of shadow_vertex.glsl and shadow_fragment.glsl current with lightSpaceMatrix, each
///   caster of the plan's SHADOWS pass drawn with its model matrix (the renderer's GlMeshCache:
///   the geometry pass draws the same meshes), then the polygon offset off, the culling given back,
///   the default framebuffer bound, the viewport given back, and the state told the map was drawn
///   (ShadowPassState::markDrawn()); the depth program stays current (as in Java: the lighting
///   makes the main program current next).
/// The renderer sets setQuality() and setEnabled() at every frame, before render(): the quality's,
/// and the quality's shadows unless the frame reduces its effects during an interaction
/// (FramePlan's SHADOWS pass runs: RealisticRenderer.java:203-206; Java's configuration listener,
/// onScenePropertiesChanged(), sets the quality: QtRocket's renderer reads the configuration at
/// every frame). The map is always there (Java makes its ShadowPass with the renderer, shadows on
/// or off), so that unit 2 always holds a depth texture for the shader's sampler2DShadow
/// (mapTexture()): with no shadow the lighting says so (shadowsEnabled 0: ShadowPassState::
/// shadowMap() is none).
///
/// The largest map is the GPU memory profile's (GpuMemoryProfile::maxShadowMapSize(): 4096, 2048
/// on a GPU that shares the system's memory; O-M6-19), and further at most the context's
/// GL_MAX_TEXTURE_SIZE (a deviation: OpenRocket asks for the profile's size whatever the driver
/// allows, which OpenGL 3.2's least GL_MAX_TEXTURE_SIZE of 1024 would refuse).
///
/// Deviations from OpenRocket: a map framebuffer that is not complete is an error of create(),
/// resize() or setQuality() ("Failed to create shadow map framebuffer (status 0x....)"; Java:
/// IllegalStateException), after which the pass has no map (a frame's render() then fails with the
/// same error) and a mesh's upload that fails an error of render(), which then restores the state
/// it changed (Java's GLException ends the frame); the casters are the plan's (FramePlan's SHADOWS
/// draws); every "unbind" binds GlFunctions::defaultFramebuffer() where OpenRocket binds 0; not
/// ported: GpuResourceTracker (O-M6-18).
///
/// Made with its context current and released with it current (GlFunctions); the texture manager
/// given to create() must outlive it. Neither copied nor moved. For the GUI thread only.
class ShadowPass
{
    /// Lets only create() make one (std::make_unique needs a public constructor).
    struct Token
    {
        explicit Token() = default;
    };

public:
    /// The depth program's uniforms' locations, which it must all have.
    struct Uniforms
    {
        GLint lightSpaceMatrix{-1};
        GLint model{-1};
    };

    /// The pass of @p gl's context, which is current (ShadowPass(width, height,
    /// memoryConstrained)), for frames of @p width x @p height pixels, its map at most
    /// @p maxShadowMapSize pixels (GpuMemoryProfile::maxShadowMapSize()) and the context's
    /// GL_MAX_TEXTURE_SIZE large, its deleted textures evicted from @p textures, which it also
    /// tells when it binds a texture behind it: the errors of the program, its required uniforms
    /// and the map; nothing is left in OpenGL then.
    [[nodiscard]] static Result<std::unique_ptr<ShadowPass>> create(const GlFunctions&   gl,
                                                                    TextureStateManager& textures,
                                                                    int width, int height,
                                                                    int maxShadowMapSize);

    /// Only for create().
    ShadowPass(Token /*token*/, GlFunctions gl, TextureStateManager& textures,
               std::unique_ptr<ShaderProgram> program, const Uniforms& uniforms,
               ShadowPassState state);
    ~ShadowPass();

    ShadowPass(const ShadowPass&)            = delete;
    ShadowPass& operator=(const ShadowPass&) = delete;
    ShadowPass(ShadowPass&&)                 = delete;
    ShadowPass& operator=(ShadowPass&&)      = delete;

    /// setQuality(): the state's (ShadowPassState::setQuality()); the map made again when its size
    /// changed: the errors of its making. Its context must be current.
    [[nodiscard]] Result<void> setQuality(RenderQuality quality);
    /// setEnabled(): the state's (ShadowPassState::setEnabled()).
    void setEnabled(bool enabled) noexcept;
    /// resize(): the state's (ShadowPassState::resize()); the map made again when its size
    /// changed: the errors of its making. Its context must be current.
    [[nodiscard]] Result<void> resize(int width, int height);

    /// render(): the casters of @p plan (of @p objects) lit by @p lights drawn into the map when
    /// the state says so (the class comment), their meshes from @p meshes: the error of a mesh's
    /// upload, or of a map that could not be made. Its context must be current.
    /// @throws BugError when @p plan is not of @p objects, or after release().
    [[nodiscard]] Result<void> render(const FramePlan& plan, std::span<const SceneObject> objects,
                                      std::span<const Light> lights, GlMeshCache& meshes);

    /// What SceneLighting binds of the map: its depth texture (getDepthMapTexture(), 0 without a
    /// map) and the matrix into the light's clip space (getLightSpaceMatrix(), the identity without
    /// a shadow).
    [[nodiscard]] SceneLighting::ShadowMapTexture mapTexture() const noexcept;

    /// The state: the map's size, whether there is a shadow (hasShadowMap()), its light and
    /// matrix, ShadowPassState::shadowMap() for the lighting's uniforms.
    [[nodiscard]] const ShadowPassState& state() const noexcept { return m_state; }
    /// The map's framebuffer and depth texture (0 once released, or when they could not be made).
    [[nodiscard]] GLuint framebuffer() const noexcept { return m_framebuffer; }
    [[nodiscard]] GLuint depthTexture() const noexcept { return m_depthTexture; }
    /// How many times render() drew the casters into the map (for the tests: a frame that drew it,
    /// one that kept it).
    [[nodiscard]] std::size_t mapsDrawn() const noexcept { return m_mapsDrawn; }
    /// How many times the map was made (at creation, and when its size changed).
    [[nodiscard]] std::size_t mapsMade() const noexcept { return m_mapsMade; }
    /// The depth program and its uniforms' locations.
    [[nodiscard]] const ShaderProgram& program() const noexcept { return *m_program; }
    [[nodiscard]] const Uniforms&      uniforms() const noexcept { return m_uniforms; }

    /// cleanup(): deletes the program and the map now; the context must be current when they are
    /// not deleted yet (a second call does nothing). It renders no more afterwards.
    void release();

private:
    /// initializeFramebuffer(): the map at the state's size, the old one deleted first; the map
    /// marked dirty. Its error leaves no map.
    [[nodiscard]] Result<void> initializeFramebuffer();
    /// Deletes the map's framebuffer and texture (the texture evicted from the manager).
    void deleteMap();
    /// The casters of @p plan drawn into the bound map with the depth program: the error of a
    /// mesh's upload.
    [[nodiscard]] Result<void> drawCasters(const FramePlan&             plan,
                                           std::span<const SceneObject> objects,
                                           GlMeshCache&                 meshes) const;

    GlFunctions                    m_gl;
    TextureStateManager*           m_textures;
    std::unique_ptr<ShaderProgram> m_program;
    Uniforms                       m_uniforms;
    ShadowPassState                m_state;
    GLuint                         m_framebuffer  = 0;
    GLuint                         m_depthTexture = 0;
    std::size_t                    m_mapsDrawn    = 0;
    std::size_t                    m_mapsMade     = 0;
    bool                           m_released     = false;
};

}  // namespace QtRocket::Gui
