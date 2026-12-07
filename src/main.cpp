#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "debug_display.h"
#include "matrices.h"
#include "movement.h"
#include "npc.h"
#include "player_hitbox.h"
#include "project_paths.h"
#include "scene.h"
#include "shader_program.h"
#include "shadow_mapping.h"
#include "text_rendering.h"
#include "window_callbacks.h"

namespace
{
    constexpr int MaterialColorObjectId = 6;
    constexpr float FogStartOffset = 0.0f;
    constexpr float FogEndDistance = 3.1f;
    constexpr float FogDensity = 1.2f;
    const glm::vec3 FogColor(0.001f, 0.0009f, 0.0012f);
}

int main(int argc, char* argv[])
{
    if (!glfwInit())
    {
        std::fprintf(stderr, "ERROR: glfwInit() failed.\n");
        std::exit(EXIT_FAILURE);
    }
    WindowCallbacks::InstallErrorHandler();

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    const int windowWidth = 1920;
    const int windowHeight = 1080;
    GLFWwindow* window = glfwCreateWindow(
        windowWidth,
        windowHeight,
        "INF01047 - Seu Cartao - Seu Nome",
        nullptr,
        nullptr);
    if (window == nullptr)
    {
        glfwTerminate();
        std::fprintf(stderr, "ERROR: glfwCreateWindow() failed.\n");
        std::exit(EXIT_FAILURE);
    }
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    ShaderProgram::Program shaderProgram;
    WindowCallbacks::Context callbackContext(shaderProgram);
    WindowCallbacks::Install(window, callbackContext);
    glfwSetMouseButtonCallback(window, Movement::MouseButtonCallback);
    glfwSetCursorPosCallback(window, Movement::CursorPosCallback);
    glfwSetScrollCallback(window, Movement::ScrollCallback);

    glfwMakeContextCurrent(window);
    gladLoadGLLoader(
        reinterpret_cast<GLADloadproc>(glfwGetProcAddress));
    PlayerHitbox::Update(Movement::GetCameraPosition());

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    callbackContext.screenRatio =
        framebufferHeight == 0
        ? 1.0f
        : static_cast<float>(framebufferWidth) / framebufferHeight;

    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* glVersion = glGetString(GL_VERSION);
    const GLubyte* glslVersion = glGetString(GL_SHADING_LANGUAGE_VERSION);
    std::printf(
        "GPU: %s, %s, OpenGL %s, GLSL %s\n",
        vendor,
        renderer,
        glVersion,
        glslVersion);

    ShaderProgram::Reload(shaderProgram);
    const GLuint textureImage0 = Scene::LoadTextureImage(
        ProjectPaths::Resolve("data/red_brick_diff_1k.jpg").c_str(),
        GL_CLAMP_TO_EDGE,
        0);
    Scene::LoadTextureImage(
        ProjectPaths::Resolve("data/rocky_terrain_02_diff_1k.jpg").c_str(),
        GL_CLAMP_TO_EDGE,
        1);
    Scene::LoadTextureImage(
        ProjectPaths::Resolve("data/floor_tiles_06_diff_4k.jpg").c_str(),
        GL_REPEAT,
        2);

    const std::string architecturePath =
        ProjectPaths::Resolve("data/architecture.obj");
    const Scene::ObjModel architectureModel =
        Scene::LoadModel(architecturePath.c_str(), "data");
    const ShaderProgram::Uniforms& uniforms = shaderProgram.uniforms;
    const NPC::RenderContext npcRenderContext = {
        uniforms.model,
        uniforms.objectId,
        uniforms.bboxMin,
        uniforms.bboxMax,
        uniforms.materialColor,
        uniforms.materialSpecular,
        uniforms.shininess,
        uniforms.opacity,
        uniforms.hasEmissiveTexture,
        uniforms.shadowReceiver,
        uniforms.fogDensity,
        MaterialColorObjectId,
        FogDensity
    };
    NPC::Initialize(
        Scene::GetSceneObjectCenter("NPC_starting_point_yard"),
        Scene::GetSceneObjectCenter("NPC_starting_point_corridor"),
        Scene::GetSceneObjectCenter("NPC_endpoint"),
        npcRenderContext);

    glm::vec3 pointLightPositions[ShaderProgram::PointLightCount] = {};
    const char* gasLightObjectNames[ShaderProgram::PointLightCount] = {
        "GasstationLight_LOW",
        "GasstationLight_LOW.001"
    };
    for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
    {
        const Scene::Bounds bounds =
            Scene::GetObjectBounds(gasLightObjectNames[light]);
        pointLightPositions[light] = glm::vec3(
            (bounds.min.x + bounds.max.x) * 0.5f,
            bounds.min.y - 1.0f,
            (bounds.min.z + bounds.max.z) * 0.5f);
    }

    ShadowMapping::Resources shadowResources;
    ShadowMapping::Initialize(shadowResources);
    const float cementStartZ = Scene::FindNearFloorEdgeZ(
        architectureModel,
        "Cement",
        Movement::GetCameraPosition().z);
    const float yardGrassBoundaryX =
        Scene::GetObjectBounds("Grass").min.x;
    Scene::PrintVirtualObjectPosition("NPC_starting_point_corridor");
    Scene::PrintVirtualObjectPosition("NPC_endpoint");
    Scene::PrintVirtualObjectPosition("NPC_starting_point_yard");

    if (argc > 1)
        Scene::LoadModel(argv[1]);

    TextRendering_Init();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    ShadowMapping::Render(shadowResources, pointLightPositions);

    float previousFrameTime = static_cast<float>(glfwGetTime());
    while (!glfwWindowShouldClose(window))
    {
        const float currentFrameTime = static_cast<float>(glfwGetTime());
        const float deltaTime =
            std::min(currentFrameTime - previousFrameTime, 0.1f);
        previousFrameTime = currentFrameTime;

        NPC::Update(deltaTime);
        Movement::UpdateCamera(window, deltaTime);
        const glm::vec3 cameraPosition = Movement::GetCameraPosition();
        PlayerHitbox::Update(cameraPosition);
        const glm::vec3 cameraFront = Movement::GetCameraFront();

        const float inverseGamma = 1.0f / 2.2f;
        glClearColor(
            std::pow(FogColor.r, inverseGamma),
            std::pow(FogColor.g, inverseGamma),
            std::pow(FogColor.b, inverseGamma),
            1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram.id);

        const glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);
        const glm::mat4 view = glm::lookAt(
            cameraPosition,
            cameraPosition + cameraFront,
            cameraUp);
        const float nearPlane = -0.1f;
        const float farPlane = -100.0f;
        glm::mat4 projection;
        if (Movement::UsesPerspectiveProjection())
        {
            const float fieldOfView = 3.141592f / 3.0f;
            projection = Matrix_Perspective(
                fieldOfView,
                WindowCallbacks::GetScreenRatio(callbackContext),
                nearPlane,
                farPlane);
        }
        else
        {
            const float top =
                1.5f * Movement::GetCameraDistance() / 2.5f;
            const float bottom = -top;
            const float right =
                top * WindowCallbacks::GetScreenRatio(callbackContext);
            const float left = -right;
            projection = Matrix_Orthographic(
                left, right, bottom, top, nearPlane, farPlane);
        }

        glUniformMatrix4fv(
            uniforms.view, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(
            uniforms.projection, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3f(
            uniforms.defaultLightDirection, 0.4f, 1.0f, 0.25f);
        glUniform3f(
            uniforms.defaultLightColor, 0.035f, 0.04f, 0.055f);
        for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
        {
            const glm::vec3& position = pointLightPositions[light];
            glUniform3f(
                uniforms.pointLightPositions[light],
                position.x,
                position.y,
                position.z);
        }
        glUniform3f(uniforms.pointLightColor, 1.0f, 0.88f, 0.72f);
        glUniform1f(uniforms.pointLightIntensity, 4.0f);
        glUniform1f(uniforms.fogCementStartZ, cementStartZ);
        glUniform1f(uniforms.fogYardBoundaryX, yardGrassBoundaryX);
        glUniform1f(uniforms.fogStartOffset, FogStartOffset);
        glUniform1f(uniforms.fogEndDistance, FogEndDistance);
        glUniform1f(uniforms.fogDensity, FogDensity);
        glUniform3f(
            uniforms.fogColor,
            FogColor.r,
            FogColor.g,
            FogColor.b);
        ShadowMapping::BindForSceneRendering(shadowResources, uniforms);

        Scene::Render(view, uniforms, textureImage0);
        NPC::Draw();
        DebugDisplay::ShowEulerAngles(window);
        DebugDisplay::ShowProjection(window);
        DebugDisplay::ShowFramesPerSecond(window);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
