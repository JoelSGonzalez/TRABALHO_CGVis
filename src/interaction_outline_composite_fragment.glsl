#version 330 core

in vec2 texture_coordinates;

uniform sampler2D interaction_mask;
uniform vec2 viewport_size;
uniform float outline_thickness_pixels;

out vec4 color;

void main()
{
    if (texture(interaction_mask, texture_coordinates).r > 0.02)
    {
        color = vec4(0.0);
        return;
    }

    const vec2 directions[12] = vec2[12](
        vec2(1.0, 0.0),
        vec2(0.8660254, 0.5),
        vec2(0.5, 0.8660254),
        vec2(0.0, 1.0),
        vec2(-0.5, 0.8660254),
        vec2(-0.8660254, 0.5),
        vec2(-1.0, 0.0),
        vec2(-0.8660254, -0.5),
        vec2(-0.5, -0.8660254),
        vec2(0.0, -1.0),
        vec2(0.5, -0.8660254),
        vec2(0.8660254, -0.5));

    float alpha = 0.0;
    for (int direction = 0; direction < 12; ++direction)
    {
        for (int step = 1; step <= 4; ++step)
        {
            float distance =
                outline_thickness_pixels * float(step) / 4.0;
            vec2 sampleCoordinates =
                texture_coordinates +
                directions[direction] * distance / viewport_size;
            float coverage =
                texture(interaction_mask, sampleCoordinates).r;
            float softness = 1.0 - 0.65 * distance /
                outline_thickness_pixels;
            alpha = max(alpha, coverage * softness);
        }
    }

    color = vec4(1.0, 1.0, 1.0, alpha * 0.75);
}
