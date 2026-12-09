#version 330 core

uniform vec3 interface_color;

out vec4 color;

void main()
{
    color = vec4(interface_color, 1.0);
}
