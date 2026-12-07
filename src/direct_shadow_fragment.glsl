#version 330 core

in vec3 position_world;

uniform bool point_light_pass;
uniform vec3 point_light_position;
uniform float point_shadow_far_plane;

void main()
{
    gl_FragDepth = gl_FragCoord.z;
    if (point_light_pass)
        gl_FragDepth = length(position_world - point_light_position) /
            point_shadow_far_plane;
}
