#version 330 core

layout (location = 0) in vec4 model_coefficients;

uniform mat4 model;
uniform mat4 light_view_projection;

out vec3 world_position;

void main()
{
    vec4 worldPosition = model * model_coefficients;
    world_position = worldPosition.xyz;
    gl_Position = light_view_projection * worldPosition;
}
