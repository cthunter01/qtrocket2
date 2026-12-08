// The gl suite of GeometryPass with the lighting, the material binder, the GPU meshes and the
// weighted blended transparency (gui.opengl): a small rocket's scene (OpenRocket's TestRockets'
// Estes Alpha III without its nose cone and fins, so that every edge of its outline is a tube's:
// a body tube, a launch lug, a motor mount with its engine block and an A8, a parachute and the
// centering rings) built by the core (RocketMeshBuilder, Scene3DOrchestrator's fit), planned
// (FramePlan) and drawn at LOW quality into a small scene target as RealisticRenderer's frame draws
// it (the frame's state, SceneLighting, GeometryPass.render(), the resolve,
// GeometryPass.renderTransparent()), in "3D Figure", "3D Unfinished" and "3D Finished", with and
// without multisampling; the meshes uploaded once and released after a rebuild; the objects on top
// (an origin axis, a light visualizer) drawn in their passes. Structural checks (no OpenGL error,
// the passes that ran, the transparency's targets), and of each frame only what U-M6-4 allows: it
// is not uniformly the background, and its drawn bounding box lies within +-2 pixels of the CPU's
// projection of every drawn vertex (FrameCoverage).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QMatrix4x4>
#include <QOpenGLFunctions_3_2_Core>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QVector3D>

#include <gtest/gtest.h>

#include "FrameCoverage.h"
#include "MainProgramTestSupport.h"
#include "OpenGlTestSupport.h"
#include "QtRocket/figure3d/AxesGenerator.h"
#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RocketMeshBuilder.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneLightingUniforms.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/SphereGenerator.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/FullscreenQuad.h"
#include "QtRocket/gui/figure3d/GeometryPass.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlMeshCache.h"
#include "QtRocket/gui/figure3d/MaterialBinder.h"
#include "QtRocket/gui/figure3d/RenderTarget.h"
#include "QtRocket/gui/figure3d/SceneLighting.h"
#include "QtRocket/gui/figure3d/TextureStateManager.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "rocket/TestRockets.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The frame: small (llvmpipe), not square.
constexpr QSize kFrameSize(160, 120);
/// The background, linear and opaque black: exact in every encoding (FrameCoverage).
constexpr QRgb kBackground = qRgba(0, 0, 0, 255);

/// GLScenePanel.configureGlState(): the depth test, culling and sRGB writes, once, before anything
/// is made or drawn (the 3D host's initializeGL() does the same).
void configureGlState(const GlFunctions& gl)
{
    gl->glEnable(GL_DEPTH_TEST);
    gl->glEnable(GL_CULL_FACE);
    gl->glEnable(GL_FRAMEBUFFER_SRGB);
}

/// The name of @p mode in a failure.
[[nodiscard]] std::string_view modeName(RenderMode mode) noexcept
{
    switch (mode)
    {
        case RenderMode::FINISHED:
            return "FINISHED";
        case RenderMode::UNFINISHED:
            return "UNFINISHED";
        case RenderMode::XRAY:
            return "XRAY";
    }
    return "?";
}

/// @p matrix as Qt's (the same values, column by column).
[[nodiscard]] QMatrix4x4 qtMatrixOf(const Matrix4f& matrix)
{
    QMatrix4x4 result;
    for (std::size_t column = 0; column < 4; ++column)
    {
        for (std::size_t row = 0; row < 4; ++row)
        {
            result(static_cast<int>(row), static_cast<int>(column)) =
                matrix.data().at((column * 4) + row);
        }
    }
    return result;
}

/// The renderer's parts of one context, made and held as RealisticRenderer (Milestone 6 run 3,
/// R3) holds them: the texture manager first (the decal cache's textures and the targets evict
/// their names from it), the design's texture lookup (the surface's in the program; here a design
/// without images: the built-in images alone), the decal textures, the unfinished materials made
/// with the lookup's check, the main program, the lighting, the binder, the meshes, the scene
/// target, the full-screen quad and the geometry pass.
class SceneRenderer
{
public:
    SceneRenderer(const GlFunctions& gl, int maxTextureSize, int samples)
      : m_gl(gl),
        m_textures(gl),
        m_lookup(maxTextureSize, DecalTextureLookup::ImageFinder{}),
        m_decalTextures(m_lookup, DecalTextureCache::openGlTextures(gl, &m_textures)),
        m_unfinishedMaterials(m_lookup.loadCheck()),
        m_main(makeMainProgram(gl)),
        m_meshes(gl)
    {
        configureGlState(gl);
        Result<std::unique_ptr<RenderTarget>> target =
            RenderTarget::create(gl, kFrameSize.width(), kFrameSize.height(), samples, &m_textures);
        Result<std::unique_ptr<FullscreenQuad>> quad = FullscreenQuad::create(gl);
        if (m_main.program == nullptr || !target.has_value() || !quad.has_value())
        {
            ADD_FAILURE() << "the renderer's parts cannot be made";
            return;
        }
        m_target   = std::move(*target);
        m_quad     = std::move(*quad);
        m_lighting = std::make_unique<SceneLighting>(*m_main.program, m_main.uniforms, m_textures);
        m_binder   = std::make_unique<MaterialBinder>(*m_main.program, m_main.uniforms, m_textures,
                                                      m_decalTextures);
        Result<std::unique_ptr<GeometryPass>> geometry =
            GeometryPass::create(gl,
                                 GeometryPass::Resources{.program  = m_main.program.get(),
                                                         .uniforms = &m_main.uniforms,
                                                         .binder   = m_binder.get(),
                                                         .meshes   = &m_meshes},
                                 *m_quad, m_textures);
        if (!geometry.has_value())
        {
            ADD_FAILURE() << geometry.error().message;
            return;
        }
        m_geometry = std::move(*geometry);
    }

    ~SceneRenderer()
    {
        // The renderer's release, with the context current.
        if (m_geometry != nullptr)
        {
            m_geometry->release();
        }
        m_meshes.release();
        m_decalTextures.release();
        m_unfinishedMaterials.clear();
    }

    SceneRenderer(const SceneRenderer&)            = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;
    SceneRenderer(SceneRenderer&&)                 = delete;
    SceneRenderer& operator=(SceneRenderer&&)      = delete;

    [[nodiscard]] bool isReady() const noexcept { return m_geometry != nullptr; }

    /// The check the scene's materials are made with (the surface's lookup's).
    [[nodiscard]] Material3DFactory::TextureLoadCheck loadCheck() { return m_lookup.loadCheck(); }
    [[nodiscard]] UnfinishedMaterialCache&            unfinishedMaterials() noexcept
    {
        return m_unfinishedMaterials;
    }
    [[nodiscard]] const RenderTarget&      target() const noexcept { return *m_target; }
    [[nodiscard]] GlMeshCache&             meshes() noexcept { return m_meshes; }
    [[nodiscard]] GeometryPass&            geometry() noexcept { return *m_geometry; }
    [[nodiscard]] TextureStateManager&     textures() noexcept { return m_textures; }
    [[nodiscard]] const DecalTextureCache& decalTextures() const noexcept
    {
        return m_decalTextures;
    }

    /// RealisticRenderer's frame up to the post-processing, of @p plan's draws of @p objects seen
    /// by
    /// @p camera, lit by @p lights as @p config says: the frame's start (the texture manager reset,
    /// the stale textures and the meshes no object draws released), its state
    /// (prepareFrameGLState()), the lighting's uniforms, the scene target cleared, the opaque
    /// geometry, the resolve, the transparency and the objects on top.
    [[nodiscard]] Result<void> render(const FramePlan& plan, std::span<const SceneObject> objects,
                                      const Camera& camera, const LightModel& lights,
                                      const RenderingConfiguration& config)
    {
        m_textures.reset();
        m_decalTextures.reclaimStaleTextures({});
        m_meshes.reclaimUnusedMeshes(objects);

        m_gl->glEnable(GL_DEPTH_TEST);
        if (plan.cullsBackFaces())
        {
            m_gl->glEnable(GL_CULL_FACE);
            m_gl->glCullFace(GL_BACK);
        }
        else
        {
            m_gl->glDisable(GL_CULL_FACE);
        }
        m_lighting->bindFrameUniforms(
            camera.getViewMatrix(), camera.getProjectionMatrix(), camera.getPosition(),
            SceneLightingUniforms::compute(lights.getLights(), config,
                                           plan.reducesInteractionEffects()),
            {});

        m_target->bind();
        m_gl->glViewport(0, 0, kFrameSize.width(), kFrameSize.height());
        const Vector4f& clear = plan.clearColor();
        m_gl->glClearColor(clear.x, clear.y, clear.z, clear.w);
        m_gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (Result<void> opaque = m_geometry->render(plan, objects); !opaque.has_value())
        {
            return opaque;
        }
        m_target->unbind();
        m_target->bindResolved();
        Result<void> transparent = m_geometry->renderTransparent(plan, objects, *m_target);
        m_target->unbindResolved();
        return transparent;
    }

private:
    GlFunctions                     m_gl;
    TextureStateManager             m_textures;
    DecalTextureLookup              m_lookup;
    DecalTextureCache               m_decalTextures;
    UnfinishedMaterialCache         m_unfinishedMaterials;
    MainProgram                     m_main;
    GlMeshCache                     m_meshes;
    std::unique_ptr<RenderTarget>   m_target;
    std::unique_ptr<FullscreenQuad> m_quad;
    std::unique_ptr<SceneLighting>  m_lighting;
    std::unique_ptr<MaterialBinder> m_binder;
    std::unique_ptr<GeometryPass>   m_geometry;
};

/// OpenRocket's TestRockets.makeEstesAlphaIII() without its nose cone and fins, the first test
/// configuration selected (its A8 is drawn). A sharp tip covers no pixel centre near its very end,
/// so its drawn edge falls short of its projection by an amount that depends on the rasteriser
/// (llvmpipe: a pixel for the whole rocket in this frame); the edges of tubes do not.
struct BluntRocket
{
    QtRocket::Test::TestEstesAlphaIII alpha;

    BluntRocket()
    {
        static_cast<void>(alpha.stage->removeChild(alpha.nose));
        static_cast<void>(alpha.body->removeChild(alpha.fins));
        alpha.nose = nullptr;
        alpha.fins = nullptr;
        alpha.rocket->setSelectedConfiguration(QtRocket::Test::testFcid(0));
    }
};

/// The rocket's scene as the 3D host holds it: the orchestrator (the camera fitted to the
/// rocket, the lights, the configuration at LOW quality) with the objects of the rocket's snapshot
/// (RocketMeshBuilder), nothing selected.
class RocketScene
{
public:
    explicit RocketScene(const Material3DFactory::TextureLoadCheck& loads)
      : m_orchestrator(*m_rocket.alpha.rocket, m_preferences, kFrameSize.width(),
                       kFrameSize.height(), kFrameSize.width(), kFrameSize.height())
    {
        m_orchestrator.getRenderingConfiguration().getQuality().setQuality(RenderQuality::LOW);
        rebuild(loads);
        m_orchestrator.focusOnRocket();
        m_orchestrator.update();
    }

    /// The objects of a new snapshot in place of the rocket's (the synchronizer's rebuild).
    void rebuild(const Material3DFactory::TextureLoadCheck& loads)
    {
        m_orchestrator.replaceRocketObjects(RocketMeshBuilder::prepareSnapshotObjects(
            RocketMeshBuilder::buildSnapshot(*m_rocket.alpha.rocket, RenderQuality::LOW), loads));
    }

    /// The plan of a frame in @p mode (the renderer's @p cache).
    [[nodiscard]] FramePlan plan(RenderMode mode, UnfinishedMaterialCache& cache)
    {
        RenderingConfiguration& config = m_orchestrator.getRenderingConfiguration();
        config.getDisplay().setMode(mode);
        const FramePlan::Frame frame{.framebufferWidth  = kFrameSize.width(),
                                     .framebufferHeight = kFrameSize.height(),
                                     .background        = Vector4f(0.0F, 0.0F, 0.0F, 1.0F),
                                     .renderBackground  = true,
                                     .interactionMode   = false};
        return FramePlan::create(m_orchestrator.getObjects(), m_selection, config, frame,
                                 m_preferences, cache);
    }

    /// One frame in @p mode drawn by @p renderer; its plan.
    [[nodiscard]] std::pair<FramePlan, Result<void>> renderFrame(SceneRenderer& renderer,
                                                                 RenderMode     mode)
    {
        FramePlan          framePlan = plan(mode, renderer.unfinishedMaterials());
        const Result<void> drawn     = renderer.render(
            framePlan, m_orchestrator.getObjects(), m_orchestrator.getCamera(),
            m_orchestrator.getLightModel(), m_orchestrator.getRenderingConfiguration());
        return {std::move(framePlan), drawn};
    }

    [[nodiscard]] Scene3DOrchestrator& orchestrator() noexcept { return m_orchestrator; }

    /// The pixels the CPU projects every drawn vertex of the scene onto (each object's mesh through
    /// its model matrix, then the camera's view and projection).
    [[nodiscard]] QRect projectedPixels() const
    {
        std::vector<QVector3D> points;
        for (const SceneObject& object : m_orchestrator.getObjects())
        {
            const std::vector<MeshVertex>& vertices = object.getMesh()->vertices();
            for (const std::uint32_t index : object.getMesh()->indices())
            {
                Vector3f world;
                object.getModelMatrix().transformPosition(vertices.at(index).position, world);
                points.emplace_back(world.x, world.y, world.z);
            }
        }
        const Camera& camera = m_orchestrator.getCamera();
        return projectedPixelBounds(
            qtMatrixOf(camera.getProjectionMatrix()) * qtMatrixOf(camera.getViewMatrix()), points,
            kFrameSize);
    }

    /// The meshes the scene's objects draw.
    [[nodiscard]] std::size_t distinctMeshes() const
    {
        std::set<const Mesh*> meshes;
        for (const SceneObject& object : m_orchestrator.getObjects())
        {
            meshes.insert(object.getMeshKey());
        }
        return meshes.size();
    }

private:
    BluntRocket         m_rocket;
    InMemoryPreferences m_preferences;
    Scene3DOrchestrator m_orchestrator;
    SceneSelection      m_selection;
};

/// The fixture: the gl suites' own, with the checks of a drawn frame.
class GeometryPassOpenGl : public OpenGlTest
{
protected:
    /// Draws @p scene in @p mode with @p renderer and checks the frame: no error, the
    /// transparency's pass run when @p transparent (and its targets made), every mesh on the GPU,
    /// then its pixels (expectPixels()). The next frame's transparency starts again.
    void expectFrame(SceneRenderer& renderer, RocketScene& scene, RenderMode mode, bool transparent)
    {
        const std::string name   = std::string(modeName(mode));
        const auto [plan, drawn] = scene.renderFrame(renderer, mode);
        ASSERT_TRUE(drawn.has_value()) << name << ": " << drawn.error().message;
        expectNoError(name);
        EXPECT_EQ(plan.runs(FramePlan::PassKind::TRANSPARENCY), transparent) << name;
        EXPECT_EQ(renderer.geometry().transparency().framebuffer() != 0, transparent) << name;
        EXPECT_EQ(renderer.meshes().size(), scene.distinctMeshes()) << name;
        expectPixels(renderer, scene, name);
        renderer.geometry().transparency().invalidateAttachments();
    }

    /// What U-M6-4 lets a gl suite check of the frame @p renderer drew of @p scene: not uniformly
    /// the background, its drawn pixels where the CPU projects the scene.
    void expectPixels(const SceneRenderer& renderer, const RocketScene& scene,
                      const std::string& name) const
    {
        const FrameCoverage coverage = frameCoverage(
            readFramebuffer(renderer.target().framebuffer(), kFrameSize), kBackground);
        EXPECT_TRUE(coverage.valid) << name;
        EXPECT_FALSE(coverage.uniform) << name;
        EXPECT_TRUE(boundsWithin(coverage.drawnBounds, scene.projectedPixels(), 2)) << name;
    }
};

TEST_F(GeometryPassOpenGl, DrawsTheSceneInEachModeWhereTheCpuProjectsIt)
{
    SceneRenderer renderer(currentGlFunctions(), integerState(GL_MAX_TEXTURE_SIZE), 0);
    ASSERT_TRUE(renderer.isReady());
    RocketScene scene(renderer.loadCheck());
    // "3D Figure": the body tube at the x-ray opacity; "3D Unfinished": at 0.2, its texture's
    // opaque texels first; "3D Finished": the design's (default) appearances, all opaque.
    expectFrame(renderer, scene, RenderMode::XRAY, true);
    EXPECT_EQ(renderer.decalTextures().size(), 0U);
    expectFrame(renderer, scene, RenderMode::UNFINISHED, true);
    // The class defaults' built-in textures, uploaded at their first bind.
    EXPECT_GT(renderer.decalTextures().size(), 0U);
    expectFrame(renderer, scene, RenderMode::FINISHED, false);
}

TEST_F(GeometryPassOpenGl, ResolvesAMultisampledSceneBeforeItsTransparency)
{
    SceneRenderer renderer(currentGlFunctions(), integerState(GL_MAX_TEXTURE_SIZE),
                           std::min(2, integerState(GL_MAX_SAMPLES)));
    ASSERT_TRUE(renderer.isReady());
    RecordProperty("gl_scene_samples", renderer.target().samples());
    RocketScene scene(renderer.loadCheck());
    expectFrame(renderer, scene, RenderMode::XRAY, true);
    expectFrame(renderer, scene, RenderMode::FINISHED, false);
}

TEST_F(GeometryPassOpenGl, UploadsEachMeshOnceAndReleasesThePreviousScenesMeshes)
{
    SceneRenderer renderer(currentGlFunctions(), integerState(GL_MAX_TEXTURE_SIZE), 0);
    ASSERT_TRUE(renderer.isReady());
    RocketScene scene(renderer.loadCheck());
    ASSERT_TRUE(scene.renderFrame(renderer, RenderMode::FINISHED).second.has_value());
    const std::size_t meshes = scene.distinctMeshes();
    EXPECT_EQ(renderer.meshes().uploadCount(), meshes);
    ASSERT_TRUE(scene.renderFrame(renderer, RenderMode::XRAY).second.has_value());
    EXPECT_EQ(renderer.meshes().uploadCount(), meshes);

    // A rebuilt scene: new meshes, the old ones released at the next frame.
    scene.rebuild(renderer.loadCheck());
    ASSERT_TRUE(scene.renderFrame(renderer, RenderMode::FINISHED).second.has_value());
    EXPECT_EQ(renderer.meshes().size(), scene.distinctMeshes());
    EXPECT_EQ(renderer.meshes().uploadCount(), meshes + scene.distinctMeshes());
    expectNoError("after the rebuilt scene's frame");
}

TEST_F(GeometryPassOpenGl, DrawsTheOriginAxesAndTheObjectsOnTopInTheirPasses)
{
    SceneRenderer renderer(currentGlFunctions(), integerState(GL_MAX_TEXTURE_SIZE), 0);
    ASSERT_TRUE(renderer.isReady());
    RocketScene scene(renderer.loadCheck());
    // Run 4's objects (group O), made by hand: an origin axis drawn in its own depth buffer, an
    // opaque light visualizer and a translucent one, all on top.
    Material3D axisMaterial(Vector3f(1.0F, 0.3F, 0.3F));
    axisMaterial.setUnlit(true);
    scene.orchestrator().addObject(SceneObject::originAxis(
        std::make_shared<const Mesh>(AxesGenerator::createArrowMesh(0.5F, 0.02F, 0.1F, 0.05F)),
        axisMaterial, true));
    Material3D sunMaterial(Vector3f(1.0F, 1.0F, 0.0F));
    sunMaterial.setUnlit(true);
    const auto sun = std::make_shared<const Mesh>(SphereGenerator::create(0.1F, 8, 4));
    scene.orchestrator().addObject(
        SceneObject::lightVisualizer(sun, Vector3f(0.0F, 0.5F, 0.0F), sunMaterial, true));
    sunMaterial.setOpacity(0.5F);
    scene.orchestrator().addObject(
        SceneObject::lightVisualizer(sun, Vector3f(0.5F, 0.5F, 0.0F), sunMaterial, false));

    const auto [plan, drawn] = scene.renderFrame(renderer, RenderMode::FINISHED);
    ASSERT_TRUE(drawn.has_value()) << drawn.error().message;
    expectNoError("after the objects on top were drawn");
    EXPECT_TRUE(plan.runs(FramePlan::PassKind::ORIGIN_AXES));
    EXPECT_EQ(plan.pass(FramePlan::PassKind::ORIGIN_AXES).draws.size(), 1U);
    EXPECT_EQ(plan.pass(FramePlan::PassKind::ON_TOP_OPAQUE).draws.size(), 1U);
    EXPECT_TRUE(plan.runs(FramePlan::PassKind::TRANSPARENCY));
    // The scene target's depth is the scene's again after the axes' own.
    GLint depth = 0;
    functions().glBindFramebuffer(GL_READ_FRAMEBUFFER, renderer.target().framebuffer());
    functions().glGetFramebufferAttachmentParameteriv(
        GL_READ_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &depth);
    functions().glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    EXPECT_EQ(depth, static_cast<GLint>(renderer.target().depthTexture()));
    // The state the passes leave: the scene's colour, blending off, the depth test and writes on.
    EXPECT_EQ(functions().glIsEnabled(GL_BLEND), GL_FALSE);
    EXPECT_EQ(functions().glIsEnabled(GL_DEPTH_TEST), GL_TRUE);
    expectNoError("after the state was read");
}

TEST_F(GeometryPassOpenGl, RefusesObjectsThatAreNotThePlans)
{
    SceneRenderer renderer(currentGlFunctions(), integerState(GL_MAX_TEXTURE_SIZE), 0);
    ASSERT_TRUE(renderer.isReady());
    RocketScene     scene(renderer.loadCheck());
    const FramePlan plan = scene.plan(RenderMode::FINISHED, renderer.unfinishedMaterials());
    // The same count of objects of another build (new ids), and fewer objects.
    scene.rebuild(renderer.loadCheck());
    const std::span<const SceneObject> rebuilt = scene.orchestrator().getObjects();
    EXPECT_THROW(EXPECT_FALSE(renderer.geometry().render(plan, rebuilt).has_value()), BugError);
    EXPECT_THROW(EXPECT_FALSE(renderer.geometry().render(plan, rebuilt.first(1)).has_value()),
                 BugError);
    expectNoError("after the refused draws");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
