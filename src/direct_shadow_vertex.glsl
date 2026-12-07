#version 330 core

layout (location = 0) in vec4 model_coefficients;

uniform mat4 model;
uniform mat4 light_view_projection;

out vec3 position_world;

void main()
{
    vec4 worldPosition = model * model_coefficients;
    position_world = worldPosition.xyz;
    gl_Position = light_view_projection * worldPosition;
}
