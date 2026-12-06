# Shaders

The GLSL programs of the 3D view (Milestone 6), compiled into `QtRocket_gui` by `gui/resources/CMakeLists.txt`
(each file at `:/shaders/<its path here>`: `:/shaders/vertex.glsl`, `:/shaders/post/fxaa_fragment.glsl`, ...).
They are OpenRocket's own, from `swing/src/main/resources/shaders/` (commit 5f164fd0e), copied byte for byte with
one line added before the first: an attribution comment,

```glsl
// From OpenRocket (https://github.com/openrocket/openrocket), swing/src/main/resources/shaders/<path>, GPL-3.0-or-later.
```

GLSL allows comments and white space before `#version`, so the next line, `#version 140` in every file, is still
the first thing the compiler reads (GLSL 1.40, valid in the OpenGL 3.2 core profile QtRocket asks for). Nothing
else is changed: the files keep OpenRocket's line ends (LF), two of them (`post/outline_vertex.glsl`,
`post/outline_fragment.glsl`) end without a newline, and `fragment.glsl` keeps two em dashes (U+2014, UTF-8) in a
comment (its lines 219 and 220 here). Like OpenRocket's `GLShader` (GLShader.java:131-142), the code binds the
attribute locations and `FragColor`'s output location before it links a program (GLSL 1.40 has no
`layout(location = ...)`).

Part of OpenRocket, Copyright (C) 2007-2026 Sampo Niskanen and others, GNU General Public License version 3 or later
(`NOTICE`), like QtRocket.

| File | Lines | Bytes in OpenRocket | SHA-256 of OpenRocket's file | Used by (OpenRocket) |
| --- | --- | --- | --- | --- |
| `vertex.glsl` | 44 | 1281 | `c150fb5212f9cb21fdc1b038f0738b6ec5d692a3e0a488c02850a00ae44617fb` | the main program: the geometry, its transparent part and the outline's mask (RealisticRenderer.java:62-63) |
| `fragment.glsl` | 454 | 16632 | `516a1547c86dfe982d6746536df602801a4a7ab1768969c6372de4ebed7807d8` | the main program, with `vertex.glsl` |
| `billboard_vertex.glsl` | 29 | 1129 | `eb6715eb69de183db908f7dc5d8c6d920c3ffdf2013c3994a986f64648d21b80` | the CG and CP carets (CaretsPass.java:96) and the rotation pivot's marker (CameraPointOfInterestPass.java:41) |
| `billboard_fragment.glsl` | 10 | 106 | `5b42cfd581388751c617c5c1edbc650d418300e9612a8186d4eec9ce17ab4841` | with `billboard_vertex.glsl` |
| `shadow_vertex.glsl` | 11 | 159 | `ae99dcd441cbed555ad561c450fa57c83f6e20eb9c86da54a6845c40f513ad7d` | the shadow map's depth pass (ShadowPass.java:144) |
| `shadow_fragment.glsl` | 6 | 121 | `6bf371f83ec2af441b001ff270c01f1be91acff1d3b37d4ce690a796585d3ace` | with `shadow_vertex.glsl` |
| `post/screen_quad_vertex.glsl` | 11 | 163 | `81e3381478a5c7a25011662a79469cee9eb631a1cb0fad922458e8c041dbf385` | the full-screen quad of the present (FullscreenQuad.java:51), ambient occlusion (AmbientOcclusionPass.java:50) and the transparency composite (WeightedBlendedTransparency.java:74) |
| `post/screen_quad_fragment.glsl` | 28 | 886 | `abf1af14dc4d3108dbf5a79d8c4745879276e2bd570b7725fe7370304500808f` | the present into the window, with its gamma (FullscreenQuad.java:52) |
| `post/outline_vertex.glsl` | 12 | 163 | `87bd8a9f58a80b16f0830bc091c8962d4be9e86ed0533163cd9feb6608b271a2` | the selection's outline (OutlinePass.java:117) |
| `post/outline_fragment.glsl` | 46 | 1072 | `2ab5dbd0988616dfbbaf5c062366cacea852f7092282b3776e5bff53cf66eb27` | with `post/outline_vertex.glsl` |
| `post/transparency_composite_fragment.glsl` | 26 | 675 | `a9bf1336013f090c173d5fa8d4bcd004f3e687caf67485ec9b8c7893190fcacc` | the weighted blended transparency's composite (WeightedBlendedTransparency.java:75) |
| `post/fxaa_vertex.glsl` | 11 | 163 | `81e3381478a5c7a25011662a79469cee9eb631a1cb0fad922458e8c041dbf385` | FXAA (FXAAPass.java:44); the same bytes as `post/screen_quad_vertex.glsl` |
| `post/fxaa_fragment.glsl` | 75 | 2291 | `1363b75a17a01e6fd9708d3c7307178ac561a8d790631b116a79669d91520856` | with `post/fxaa_vertex.glsl` |
| `post/ambient_occlusion_fragment.glsl` | 202 | 6867 | `e796119ff7c9255e0102a69be980e5c2b8480cdd5fcac61dd735e43f4f1d1b76` | ambient occlusion (AmbientOcclusionPass.java:50) |

Each file here is the attribution line followed by OpenRocket's bytes: the lines, bytes and SHA-256 above are those
of OpenRocket's file, which is the file here without its first line (the lines counted as a text editor shows them,
the last one with or without its newline). The test `Figure3DResources` (`tests/gui/figure3d/
figure3d_resources_tests.cpp`) compares each file without its first line with the SHA-256 above, and each texture
with the SHA-256 of `textures/README.md`: a shader or texture that is no longer OpenRocket's bytes fails it.

`post/fxaa_fragment.glsl` carries no header of its own. OpenRocket's history adds it (as `#version 330 core`) in
commit 20182d602 "Import LWJGL 3d rendering code" (Sibo Van Gool, 2025-12-10, the commit that brought OpenRocket's
present 3D renderer), whose message names no source; 60b903fe1 "Fix ps copy image" made it keep the alpha (vec4
samples) and c19c96658 "Support OpenGL 3.1 rendering" made it `#version 140`.
Its algorithm, constants (`FXAA_REDUCE_MIN` 1/128, `FXAA_REDUCE_MUL` 1/8, `FXAA_SPAN_MAX` 8), luma weights and the
uniform names `rt_w` and `rt_h` are those of the FXAA 2 pixel shader (Timothy Lottes' "FXAA v2" console preset) as
Geeks3D published it in GLSL for GeeXLab in 2011 (JeGX, "Fast Approximate Anti-Aliasing (FXAA) Demo (GLSL)"; the
page states no licence), whose WebGL clean-ups are under permissive licences (Armin Ronacher's webgl-meincraft,
BSD-style; Matt DesLauriers' glsl-fxaa, MIT, which names Geeks3D as the origin). OpenRocket's file is a rewrite of
it (the WebGL versions' neighbour offsets, vec4 samples, GLSL 1.40) and is shipped by OpenRocket under its
GPL-3.0-or-later; no licence that GPL-3.0-or-later cannot take is evident, so QtRocket ships it as it ships the
others.

Not here: OpenRocket's other shaders, which the design view does not run: `background/` (Photo Studio's
backgrounds; the checkerboard only behind a translucent background, which QtRocket never stores),
`post/motion_blur_*` (Photo Studio), `flame_*`, `particle_*` and `volumetric_smoke_*` (Photo Studio's flames and
smoke), `textured_particle_*` and `noise/simplex_noise.glsl` (no user in OpenRocket) and `ui/hud_*` (the HUD
texture, which QtRocket replaces by a widget over the view).
