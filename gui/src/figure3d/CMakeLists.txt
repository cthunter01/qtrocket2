# GUI area 7, figure3d: the 3D view (Milestone 6, plan section 13.2): the OpenGL foundation (the functions, shader
# programs, meshes, render targets and textures on the GPU), the renderer and its passes, the QOpenGLWidget that
# shows them and the 3D view's host; the meshes, the scene, the camera and the materials are the core's figure3d/.
# The only area that may hold QOpenGLWidget, QOpenGLContext and QOffscreenSurface, and every OpenGL call goes through
# QOpenGLFunctions_3_2_Core (lint.layers, CLAUDE.md). It comes before figure/, whose RocketPanel hosts the 3D view.
# Each source with its header (${gui_include_dir}/figure3d/X.h): AUTOMOC reads only the headers listed here. No source
# yet: the GL foundation adds the first (Milestone 6, run 1).
