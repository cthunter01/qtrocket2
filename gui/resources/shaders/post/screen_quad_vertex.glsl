// From OpenRocket (https://github.com/openrocket/openrocket), swing/src/main/resources/shaders/post/screen_quad_vertex.glsl, GPL-3.0-or-later.
#version 140
in vec2 aPos;
in vec2 aTexCoords;

out vec2 TexCoords;

void main()
{
    TexCoords = aTexCoords;
    gl_Position = vec4(aPos.x, aPos.y, 0.0, 1.0);
}
