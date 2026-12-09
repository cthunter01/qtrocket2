# GUI area 7, figure3d: the 3D view (Milestone 6, plan section 13.2): the OpenGL foundation (the functions, shader
# programs, meshes, render targets and textures on the GPU), the renderer and its passes, the QOpenGLWidget that
# shows them and the 3D view's host; the meshes, the scene, the camera and the materials are the core's figure3d/.
# The only area that may hold QOpenGLWidget, QOpenGLContext and QOffscreenSurface, and every OpenGL call goes through
# QOpenGLFunctions_3_2_Core (lint.layers, CLAUDE.md). It comes before figure/, whose RocketPanel hosts the 3D view.
# Each source with its header (${gui_include_dir}/figure3d/X.h): AUTOMOC reads only the headers listed here.
target_sources(QtRocket_gui PRIVATE
    AmbientOcclusionPass.cpp ${gui_include_dir}/figure3d/AmbientOcclusionPass.h
    BackgroundPass.cpp ${gui_include_dir}/figure3d/BackgroundPass.h
    BuiltinTextures.cpp ${gui_include_dir}/figure3d/BuiltinTextures.h
    CameraPointOfInterestPass.cpp ${gui_include_dir}/figure3d/CameraPointOfInterestPass.h
    CaretsPass.cpp ${gui_include_dir}/figure3d/CaretsPass.h
    DecalTextureCache.cpp ${gui_include_dir}/figure3d/DecalTextureCache.h
    DecalTextureLookup.cpp ${gui_include_dir}/figure3d/DecalTextureLookup.h
    DesktopView3DBackend.cpp ${gui_include_dir}/figure3d/DesktopView3DBackend.h
    FullscreenQuad.cpp ${gui_include_dir}/figure3d/FullscreenQuad.h
    FxaaPass.cpp ${gui_include_dir}/figure3d/FxaaPass.h
    GeometryPass.cpp ${gui_include_dir}/figure3d/GeometryPass.h
    GlError.cpp ${gui_include_dir}/figure3d/GlError.h
    GlErrors.cpp ${gui_include_dir}/figure3d/GlErrors.h
    GlFunctions.cpp ${gui_include_dir}/figure3d/GlFunctions.h
    GlMesh.cpp ${gui_include_dir}/figure3d/GlMesh.h
    GlMeshCache.cpp ${gui_include_dir}/figure3d/GlMeshCache.h
    ${gui_include_dir}/figure3d/GlProbeReport.h
    GlSceneState.cpp ${gui_include_dir}/figure3d/GlSceneState.h
    GlSceneWidget.cpp ${gui_include_dir}/figure3d/GlSceneWidget.h
    GlSupport.cpp ${gui_include_dir}/figure3d/GlSupport.h
    GlTexture.cpp ${gui_include_dir}/figure3d/GlTexture.h
    GpuMemoryProfile.cpp ${gui_include_dir}/figure3d/GpuMemoryProfile.h
    MainShaderUniforms.cpp ${gui_include_dir}/figure3d/MainShaderUniforms.h
    MaterialBinder.cpp ${gui_include_dir}/figure3d/MaterialBinder.h
    OutlinePass.cpp ${gui_include_dir}/figure3d/OutlinePass.h
    PostProcessTarget.cpp ${gui_include_dir}/figure3d/PostProcessTarget.h
    QtMessageHold.cpp ${gui_include_dir}/figure3d/QtMessageHold.h
    RealisticRenderer.cpp ${gui_include_dir}/figure3d/RealisticRenderer.h
    RenderTarget.cpp ${gui_include_dir}/figure3d/RenderTarget.h
    SceneInteraction.cpp ${gui_include_dir}/figure3d/SceneInteraction.h
    SceneLighting.cpp ${gui_include_dir}/figure3d/SceneLighting.h
    SceneSynchronizer.cpp ${gui_include_dir}/figure3d/SceneSynchronizer.h
    ShaderProgram.cpp ${gui_include_dir}/figure3d/ShaderProgram.h
    ShadowPass.cpp ${gui_include_dir}/figure3d/ShadowPass.h
    ${gui_include_dir}/figure3d/TextureBinder.h
    TextureImage.cpp ${gui_include_dir}/figure3d/TextureImage.h
    ${gui_include_dir}/figure3d/TextureObject.h
    TextureStateManager.cpp ${gui_include_dir}/figure3d/TextureStateManager.h
    ${gui_include_dir}/figure3d/TransparencyOutputMode.h
    View3D.cpp ${gui_include_dir}/figure3d/View3D.h
    ${gui_include_dir}/figure3d/View3DClick.h
    View3DFailurePanel.cpp ${gui_include_dir}/figure3d/View3DFailurePanel.h
    WeightedBlendedTransparency.cpp ${gui_include_dir}/figure3d/WeightedBlendedTransparency.h
)
