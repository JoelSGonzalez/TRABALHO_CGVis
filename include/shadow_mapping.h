#ifndef SHADOW_MAPPING_H
#define SHADOW_MAPPING_H

#include "shader_program.h"

#include <glad/glad.h>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace ShadowMapping
{
    struct Resources
    {
        GLuint programId;
        GLuint framebuffer;
        GLuint directionalTexture;
        GLuint pointCubemaps[ShaderProgram::PointLightCount];
        GLint modelUniform;
        GLint lightViewProjectionUniform;
        GLint pointPassUniform;
        GLint pointPositionUniform;
        GLint pointFarPlaneUniform;
        glm::mat4 directionalLightViewProjection;
        float pointShadowFarPlane;

        Resources();
    };

    void Initialize(Resources& resources);
    void Render(
        Resources& resources,
        const glm::vec3* pointLightPositions);
    void BindForSceneRendering(
        const Resources& resources,
        const ShaderProgram::Uniforms& uniforms);
}

#endif
