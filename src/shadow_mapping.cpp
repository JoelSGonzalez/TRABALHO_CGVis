#include "shadow_mapping.h"

#include "project_paths.h"
#include "scene.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace ShadowMapping
{
    namespace
    {
        constexpr int DirectionalShadowMapSize = 2048;
        constexpr int PointShadowMapSize = 1024;
        constexpr float PointShadowNearPlane = 0.1f;
    }

    Resources::Resources()
        : programId(0),
          framebuffer(0),
          directionalTexture(0),
          pointCubemaps(),
          modelUniform(-1),
          lightViewProjectionUniform(-1),
          pointPassUniform(-1),
          pointPositionUniform(-1),
          pointFarPlaneUniform(-1),
          directionalLightViewProjection(1.0f),
          pointShadowFarPlane(1.0f)
    {
    }

    void Initialize(Resources& resources)
    {
        const std::string vertexPath =
            ProjectPaths::Resolve("src/direct_shadow_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve("src/direct_shadow_fragment.glsl");
        const GLuint vertexShader =
            ShaderProgram::LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader =
            ShaderProgram::LoadShaderFragment(fragmentPath.c_str());
        resources.programId =
            ShaderProgram::CreateGpuProgram(vertexShader, fragmentShader);
        resources.modelUniform =
            glGetUniformLocation(resources.programId, "model");
        resources.lightViewProjectionUniform =
            glGetUniformLocation(resources.programId, "light_view_projection");
        resources.pointPassUniform =
            glGetUniformLocation(resources.programId, "point_light_pass");
        resources.pointPositionUniform =
            glGetUniformLocation(resources.programId, "point_light_position");
        resources.pointFarPlaneUniform =
            glGetUniformLocation(resources.programId, "point_shadow_far_plane");

        glGenFramebuffers(1, &resources.framebuffer);
        glGenTextures(1, &resources.directionalTexture);
        glBindTexture(GL_TEXTURE_2D, resources.directionalTexture);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_DEPTH_COMPONENT24,
            DirectionalShadowMapSize,
            DirectionalShadowMapSize,
            0,
            GL_DEPTH_COMPONENT,
            GL_FLOAT,
            nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        const GLfloat borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
        glTexParameterfv(
            GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

        glGenTextures(
            ShaderProgram::PointLightCount,
            resources.pointCubemaps);
        for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
        {
            glBindTexture(
                GL_TEXTURE_CUBE_MAP, resources.pointCubemaps[light]);
            for (int face = 0; face < 6; ++face)
            {
                glTexImage2D(
                    GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                    0,
                    GL_DEPTH_COMPONENT24,
                    PointShadowMapSize,
                    PointShadowMapSize,
                    0,
                    GL_DEPTH_COMPONENT,
                    GL_FLOAT,
                    nullptr);
            }
            glTexParameteri(
                GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(
                GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(
                GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(
                GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(
                GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, resources.framebuffer);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_TEXTURE_2D,
            resources.directionalTexture,
            0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error(
                "Directional shadow framebuffer is incomplete.");
        }

        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_TEXTURE_CUBE_MAP_POSITIVE_X,
            resources.pointCubemaps[0],
            0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error(
                "Point-light shadow framebuffer is incomplete.");
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void Render(
        Resources& resources,
        const glm::vec3* pointLightPositions)
    {
        const Scene::Bounds sceneBounds = Scene::GetSceneBounds();
        const glm::vec3& sceneMin = sceneBounds.min;
        const glm::vec3& sceneMax = sceneBounds.max;

        const glm::vec3 sceneCenter = (sceneMin + sceneMax) * 0.5f;
        const float sceneRadius =
            glm::length(sceneMax - sceneMin) * 0.65f + 1.0f;
        const glm::vec3 directionalLight =
            glm::normalize(glm::vec3(0.4f, 1.0f, 0.25f));
        const glm::mat4 directionalView = glm::lookAt(
            sceneCenter + directionalLight * (sceneRadius * 2.0f),
            sceneCenter,
            glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::mat4 directionalProjection = glm::ortho(
            -sceneRadius,
            sceneRadius,
            -sceneRadius,
            sceneRadius,
            0.1f,
            sceneRadius * 4.0f);
        resources.directionalLightViewProjection =
            directionalProjection * directionalView;

        resources.pointShadowFarPlane = PointShadowNearPlane;
        for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
        {
            for (int corner = 0; corner < 8; ++corner)
            {
                const glm::vec3 position(
                    (corner & 1) ? sceneMax.x : sceneMin.x,
                    (corner & 2) ? sceneMax.y : sceneMin.y,
                    (corner & 4) ? sceneMax.z : sceneMin.z);
                resources.pointShadowFarPlane = std::max(
                    resources.pointShadowFarPlane,
                    glm::length(position - pointLightPositions[light]));
            }
        }
        resources.pointShadowFarPlane += 1.0f;

        GLint previousViewport[4];
        glGetIntegerv(GL_VIEWPORT, previousViewport);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glUseProgram(resources.programId);
        glUniform1f(
            resources.pointFarPlaneUniform, resources.pointShadowFarPlane);
        glBindFramebuffer(GL_FRAMEBUFFER, resources.framebuffer);

        glViewport(
            0, 0, DirectionalShadowMapSize, DirectionalShadowMapSize);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_TEXTURE_2D,
            resources.directionalTexture,
            0);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUniform1i(resources.pointPassUniform, GL_FALSE);
        glUniformMatrix4fv(
            resources.lightViewProjectionUniform,
            1,
            GL_FALSE,
            glm::value_ptr(resources.directionalLightViewProjection));
        Scene::RenderShadowCasters(resources.modelUniform);

        const glm::mat4 pointProjection = glm::perspective(
            1.57079632679f,
            1.0f,
            PointShadowNearPlane,
            resources.pointShadowFarPlane);
        const glm::vec3 directions[] = {
            glm::vec3(1.0f, 0.0f, 0.0f),
            glm::vec3(-1.0f, 0.0f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f),
            glm::vec3(0.0f, -1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, -1.0f)
        };
        const glm::vec3 upVectors[] = {
            glm::vec3(0.0f, -1.0f, 0.0f),
            glm::vec3(0.0f, -1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, -1.0f),
            glm::vec3(0.0f, -1.0f, 0.0f),
            glm::vec3(0.0f, -1.0f, 0.0f)
        };
        glViewport(0, 0, PointShadowMapSize, PointShadowMapSize);
        glUniform1i(resources.pointPassUniform, GL_TRUE);
        for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
        {
            const glm::vec3& lightPosition = pointLightPositions[light];
            glUniform3f(
                resources.pointPositionUniform,
                lightPosition.x,
                lightPosition.y,
                lightPosition.z);
            for (int face = 0; face < 6; ++face)
            {
                glFramebufferTexture2D(
                    GL_FRAMEBUFFER,
                    GL_DEPTH_ATTACHMENT,
                    GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                    resources.pointCubemaps[light],
                    0);
                if (glCheckFramebufferStatus(GL_FRAMEBUFFER) !=
                    GL_FRAMEBUFFER_COMPLETE)
                {
                    throw std::runtime_error(
                        "Point-light shadow framebuffer is incomplete.");
                }

                const glm::mat4 pointView = glm::lookAt(
                    lightPosition,
                    lightPosition + directions[face],
                    upVectors[face]);
                const glm::mat4 pointViewProjection =
                    pointProjection * pointView;
                glClear(GL_DEPTH_BUFFER_BIT);
                glUniformMatrix4fv(
                    resources.lightViewProjectionUniform,
                    1,
                    GL_FALSE,
                    glm::value_ptr(pointViewProjection));
                Scene::RenderShadowCasters(resources.modelUniform);
            }
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glUseProgram(0);
        glViewport(
            previousViewport[0],
            previousViewport[1],
            previousViewport[2],
            previousViewport[3]);
    }

    void BindForSceneRendering(
        const Resources& resources,
        const ShaderProgram::Uniforms& uniforms)
    {
        glUniformMatrix4fv(
            uniforms.directionalShadowMatrix,
            1,
            GL_FALSE,
            glm::value_ptr(resources.directionalLightViewProjection));
        glUniform1f(
            uniforms.pointShadowFarPlane, resources.pointShadowFarPlane);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, resources.directionalTexture);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_CUBE_MAP, resources.pointCubemaps[0]);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_CUBE_MAP, resources.pointCubemaps[1]);
        glActiveTexture(GL_TEXTURE0);
    }
}
