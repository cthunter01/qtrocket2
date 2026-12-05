// From OpenRocket (https://github.com/openrocket/openrocket), swing/src/main/resources/shaders/billboard_fragment.glsl, GPL-3.0-or-later.
#version 140

out vec4 FragColor;

uniform vec3 color;

void main()
{
    FragColor = vec4(color, 1.0);
}
