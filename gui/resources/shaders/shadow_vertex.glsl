// From OpenRocket (https://github.com/openrocket/openrocket), swing/src/main/resources/shaders/shadow_vertex.glsl, GPL-3.0-or-later.
#version 140

in vec3 aPos;

uniform mat4 model;
uniform mat4 lightSpaceMatrix;

void main()
{
    gl_Position = lightSpaceMatrix * model * vec4(aPos, 1.0);
}
