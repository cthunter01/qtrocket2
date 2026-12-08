# The tests of the GUI area figure3d (gui/src/figure3d): XTests.cpp for the class X, lower_snake_case_tests.cpp
# for tests about no one class, in alphabetical order (ignoring case). A test that makes an OpenGL context belongs to
# a gl suite, named <Class>OpenGl in a file whose name contains OpenGl (CLAUDE.md, lint.layers; the fixture's own:
# OpenGlEnvironmentTest); no other does. The ctest gui.opengl runs them (tests/gui/CMakeLists.txt).
target_sources(QtRocket_gui_tests PRIVATE
    BuiltinTexturesTests.cpp
    CaretsPassOpenGlTests.cpp
    CaretsPassTests.cpp
    DecalTextureCacheOpenGlTests.cpp
    DecalTextureCacheTests.cpp
    DecalTextureLookupTests.cpp
    DesktopView3DBackendTests.cpp
    ExampleRendersOpenGlTests.cpp
    figure3d_resources_tests.cpp
    FullscreenQuadOpenGlTests.cpp
    FxaaPassOpenGlTests.cpp
    GeometryPassOpenGlTests.cpp
    GeometryPassTests.cpp
    GlErrorsOpenGlTests.cpp
    GlErrorsTests.cpp
    GlFunctionsOpenGlTests.cpp
    GlMeshCacheOpenGlTests.cpp
    GlMeshOpenGlTests.cpp
    GlSceneStateOpenGlTests.cpp
    GlSceneWidgetOpenGlTests.cpp
    GlSupportOpenGlTests.cpp
    GlSupportTests.cpp
    GlTextureOpenGlTests.cpp
    GpuMemoryProfileOpenGlTests.cpp
    GpuMemoryProfileTests.cpp
    MainProgramTestSupport.cpp
    MainShaderUniformsTests.cpp
    MaterialBinderOpenGlTests.cpp
    MaterialBinderTests.cpp
    OpenGlEnvironmentTests.cpp
    OutlinePassOpenGlTests.cpp
    PostProcessTargetOpenGlTests.cpp
    QtMessageHoldTests.cpp
    RealisticRendererOpenGlTests.cpp
    RealisticRendererTests.cpp
    RendererTestSupport.cpp
    RenderTargetOpenGlTests.cpp
    SceneInteractionTests.cpp
    SceneLightingOpenGlTests.cpp
    SceneSynchronizerTests.cpp
    SceneSynchronizerTestSupport.cpp
    shader_contract_tests.cpp
    ShaderProgramOpenGlTests.cpp
    ShaderProgramTests.cpp
    TextureImageTests.cpp
    TextureStateManagerOpenGlTests.cpp
    TextureTestSupport.cpp
    view3d_design_edits_tests.cpp
    View3DFailurePanelTests.cpp
    View3DMouse.cpp
    View3DTests.cpp
    WeightedBlendedTransparencyOpenGlTests.cpp
)
