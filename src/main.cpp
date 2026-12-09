#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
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
#include "window_behaviour.h"
#include "window_callbacks.h"

namespace
{
    constexpr int MaterialColorObjectId = 6;
    constexpr float FogStartOffset = 0.0f;
    constexpr float FogEndDistance = 3.1f;
    constexpr float FogDensity = 1.2f;
    constexpr float InteractionOutlineThicknessPixels = 10.0f;
    const glm::vec3 FogColor(0.001f, 0.0009f, 0.0012f);
    const glm::vec3 CorridorCameraPosition(11.85f, 2.45f, -8.85f);
    const glm::vec3 CorridorCameraWallEdgeTarget(
        7.0765f, 1.4f, -5.5106f);

    struct RenderTarget
    {
        GLuint framebuffer;
        GLuint colorTexture;
        GLuint maskFramebuffer;
        GLuint maskTexture;
        GLuint depthBuffer;
        int width;
        int height;
    };

    struct InteractionMaskProgram
    {
        GLuint id;
        GLint model;
        GLint view;
        GLint projection;
    };

    struct InteractionCompositeProgram
    {
        GLuint id;
        GLint maskTexture;
        GLint viewportSize;
        GLint thicknessPixels;
    };

    InteractionMaskProgram CreateInteractionMaskProgram()
    {
        const std::string vertexPath =
            ProjectPaths::Resolve("src/interaction_outline_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve("src/interaction_outline_fragment.glsl");
        const GLuint vertexShader =
            ShaderProgram::LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader =
            ShaderProgram::LoadShaderFragment(fragmentPath.c_str());
        InteractionMaskProgram program = {};
        program.id = ShaderProgram::CreateGpuProgram(
            vertexShader, fragmentShader);
        program.model = glGetUniformLocation(program.id, "model");
        program.view = glGetUniformLocation(program.id, "view");
        program.projection = glGetUniformLocation(program.id, "projection");
        return program;
    }

    InteractionCompositeProgram CreateInteractionCompositeProgram()
    {
        const std::string vertexPath =
            ProjectPaths::Resolve(
                "src/interaction_outline_composite_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve(
                "src/interaction_outline_composite_fragment.glsl");
        const GLuint vertexShader =
            ShaderProgram::LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader =
            ShaderProgram::LoadShaderFragment(fragmentPath.c_str());
        InteractionCompositeProgram program = {};
        program.id = ShaderProgram::CreateGpuProgram(
            vertexShader, fragmentShader);
        program.maskTexture =
            glGetUniformLocation(program.id, "interaction_mask");
        program.viewportSize =
            glGetUniformLocation(program.id, "viewport_size");
        program.thicknessPixels =
            glGetUniformLocation(program.id, "outline_thickness_pixels");
        glUseProgram(program.id);
        glUniform1i(program.maskTexture, 0);
        glUseProgram(0);
        return program;
    }

    void RenderInteractionMask(
        const Scene::InteractionHit& hit,
        GLuint maskFramebuffer,
        const InteractionMaskProgram& program,
        const glm::mat4& view,
        const glm::mat4& projection,
        int width,
        int height)
    {
        if (width <= 0 || height <= 0)
            return;

        glBindFramebuffer(GL_FRAMEBUFFER, maskFramebuffer);
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (hit.target == Scene::InteractionTarget::None)
            return;

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);

        glUseProgram(program.id);
        glUniformMatrix4fv(
            program.view, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(
            program.projection, 1, GL_FALSE, glm::value_ptr(projection));
        Scene::RenderInteractionTarget(hit, program.model);

        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glUseProgram(0);
    }

    void CompositeInteractionOutline(
        GLuint vertexArray,
        GLuint maskTexture,
        const InteractionCompositeProgram& program,
        int width,
        int height)
    {
        if (width <= 0 || height <= 0)
            return;

        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program.id);
        glUniform2f(
            program.viewportSize,
            static_cast<float>(width),
            static_cast<float>(height));
        glUniform1f(
            program.thicknessPixels,
            InteractionOutlineThicknessPixels);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, maskTexture);
        glBindVertexArray(vertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glUseProgram(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }

    const char* GetInteractionActionCaption(
        Scene::InteractionTarget target)
    {
        switch (target)
        {
        case Scene::InteractionTarget::Window:
            return "Open/close both windows";
        case Scene::InteractionTarget::Door:
            return "Open/close door";
        case Scene::InteractionTarget::ComputerScreen:
            return "View security camera";
        case Scene::InteractionTarget::Customer:
            return "Accept or reject customer";
        case Scene::InteractionTarget::Wardrobe:
            return "Take least-stocked snack";
        case Scene::InteractionTarget::SnackSpace:
            return "Place snack in matching space";
        default:
            return nullptr;
        }
    }

    void RenderCrosshairPrompt(
        GLFWwindow* window,
        const Scene::InteractionHit& hit,
        bool cameraActive,
        int width,
        int height)
    {
        if (width <= 0 || height <= 0)
            return;

        std::string caption;
        std::string status;
        if (cameraActive)
        {
            caption = "Press E to return to player camera";
        }
        else if (hit.target == Scene::InteractionTarget::Customer)
        {
            caption = "Left-click: Accept  |  Right-click: Reject";
            float secondsRemaining = 0.0f;
            if (NPC::GetCustomerTimeRemaining(secondsRemaining))
            {
                char timerText[48] = {};
                std::snprintf(
                    timerText,
                    sizeof(timerText),
                    "Auto-reject in %d s",
                    static_cast<int>(std::ceil(secondsRemaining)));
                status = timerText;
            }
        }
        else if (
            hit.target == Scene::InteractionTarget::Wardrobe ||
            hit.target == Scene::InteractionTarget::SnackSpace)
        {
            caption = std::string("Left-click: ") +
                GetInteractionActionCaption(hit.target);
        }
        else if (hit.target != Scene::InteractionTarget::None)
        {
            const char* action = GetInteractionActionCaption(hit.target);
            caption = std::string("Left/right-click: ") + action;
        }

        if (caption.empty())
        {
            const float outlineHalfWidth = 4.0f / width;
            const float outlineHalfHeight = 4.0f / height;
            const float crosshairHalfWidth = 2.0f / width;
            const float crosshairHalfHeight = 2.0f / height;
            TextRendering_PrintRectangle(
                -outlineHalfWidth,
                -outlineHalfHeight,
                outlineHalfWidth,
                outlineHalfHeight,
                0.02f,
                0.02f,
                0.02f,
                1.0f);
            TextRendering_PrintRectangle(
                -crosshairHalfWidth,
                -crosshairHalfHeight,
                crosshairHalfWidth,
                crosshairHalfHeight,
                1.0f,
                1.0f,
                1.0f,
                1.0f);
            return;
        }

        const float pixelsToNdcX = 2.0f / width;
        const float pixelsToNdcY = 2.0f / height;
        const float radiusPixels = 15.0f;
        const float radiusX = radiusPixels * pixelsToNdcX;
        const float radiusY = radiusPixels * pixelsToNdcY;
        const float badgeOffsetX = 1.55f * radiusX;
        const char* buttonLabels[] = { "L", "R" };
        const float buttonPositions[] = { -badgeOffsetX, badgeOffsetX };
        const float lineHeight = TextRendering_LineHeight(window);
        for (size_t button = 0; button < 2; ++button)
        {
            TextRendering_PrintCircle(
                buttonPositions[button],
                0.0f,
                radiusX,
                radiusY,
                true,
                0.025f,
                0.035f,
                0.05f,
                0.86f);
            TextRendering_PrintCircle(
                buttonPositions[button],
                0.0f,
                radiusX,
                radiusY,
                false,
                0.95f,
                0.95f,
                0.88f,
                1.0f);
            const std::string label = buttonLabels[button];
            const float labelWidth =
                TextRendering_StringWidth(window, label, 1.0f);
            TextRendering_PrintStringColored(
                window,
                label,
                buttonPositions[button] - 0.5f * labelWidth,
                -0.36f * lineHeight,
                1.0f,
                1.0f,
                1.0f,
                0.94f,
                1.0f);
        }

        const float captionScale = 0.8f;
        const float captionWidth =
            TextRendering_StringWidth(window, caption, captionScale);
        const float statusWidth = status.empty()
            ? 0.0f
            : TextRendering_StringWidth(window, status, captionScale);
        const float panelWidth = std::max(captionWidth, statusWidth);
        const float captionLineHeight = captionScale * lineHeight;
        const float captionBaseline =
            -radiusY - 4.0f * pixelsToNdcY - captionLineHeight;
        const float horizontalPadding = 8.0f * pixelsToNdcX;
        const float verticalPadding = 3.0f * pixelsToNdcY;
        const float statusLineHeight =
            status.empty() ? 0.0f : captionLineHeight;
        TextRendering_PrintRectangle(
            -0.5f * panelWidth - horizontalPadding,
            captionBaseline - verticalPadding -
                (status.empty() ? 0.0f : statusLineHeight),
            0.5f * panelWidth + horizontalPadding,
            captionBaseline + captionLineHeight + verticalPadding,
            0.025f,
            0.035f,
            0.05f,
            0.82f);
        TextRendering_PrintStringColored(
            window,
            caption,
            -0.5f * captionWidth,
            captionBaseline,
            captionScale,
            0.95f,
            0.95f,
            0.88f,
            1.0f);
        if (!status.empty())
        {
            const float statusBaseline =
                captionBaseline - statusLineHeight;
            TextRendering_PrintStringColored(
                window,
                status,
                -0.5f * statusWidth,
                statusBaseline,
                captionScale,
                1.0f,
                0.78f,
                0.44f,
                1.0f);
        }
    }

    void ResizeRenderTarget(RenderTarget& target, int width, int height)
    {
        if (target.framebuffer == 0)
        {
            glGenFramebuffers(1, &target.framebuffer);
            glGenFramebuffers(1, &target.maskFramebuffer);
            glGenTextures(1, &target.colorTexture);
            glGenTextures(1, &target.maskTexture);
            glGenRenderbuffers(1, &target.depthBuffer);
        }

        if (target.width == width && target.height == height)
            return;

        target.width = width;
        target.height = height;
        GLint previousActiveTexture = GL_TEXTURE0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
        glActiveTexture(GL_TEXTURE0);
        GLint previousTexture = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glBindTexture(GL_TEXTURE_2D, target.colorTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr);
        glBindTexture(GL_TEXTURE_2D, target.maskTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr);
        glBindTexture(GL_TEXTURE_2D, previousTexture);
        glActiveTexture(previousActiveTexture);

        glBindRenderbuffer(GL_RENDERBUFFER, target.depthBuffer);
        glRenderbufferStorage(
            GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);

        glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            target.colorTexture,
            0);
        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER,
            target.depthBuffer);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) !=
            GL_FRAMEBUFFER_COMPLETE)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            throw std::runtime_error(
                "Scene framebuffer is incomplete.");
        }

        glBindFramebuffer(GL_FRAMEBUFFER, target.maskFramebuffer);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            target.maskTexture,
            0);
        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER,
            target.depthBuffer);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) !=
            GL_FRAMEBUFFER_COMPLETE)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            throw std::runtime_error(
                "Interaction mask framebuffer is incomplete.");
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    Scene::InteractionHit GetCameraViewInteractionHit(
        const glm::vec3& cameraPosition,
        const glm::vec3& cameraFront,
        float maxDistance)
    {
        Scene::InteractionHit hit =
            Scene::GetInteractionHit(
                cameraPosition, cameraFront, maxDistance);
        if (hit.target != Scene::InteractionTarget::None)
            return hit;

        const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        const glm::vec3 cameraRight =
            glm::normalize(glm::cross(cameraFront, worldUp));
        const glm::vec3 cameraUp =
            glm::normalize(glm::cross(cameraRight, cameraFront));
        const float horizontalOffsets[] = { -0.25f, 0.0f, 0.25f };
        const float verticalOffsets[] = { -0.1f, 0.0f, 0.1f };
        float closestOffsetSquared =
            std::numeric_limits<float>::max();

        for (const float horizontalOffset : horizontalOffsets)
        {
            for (const float verticalOffset : verticalOffsets)
            {
                if (horizontalOffset == 0.0f && verticalOffset == 0.0f)
                    continue;

                const glm::vec3 rayDirection = glm::normalize(
                    cameraFront +
                    horizontalOffset * cameraRight +
                    verticalOffset * cameraUp);
                const Scene::InteractionHit candidate =
                    Scene::GetInteractionHit(
                        cameraPosition, rayDirection, maxDistance);
                const float offsetSquared =
                    horizontalOffset * horizontalOffset +
                    verticalOffset * verticalOffset;
                if (candidate.target != Scene::InteractionTarget::None &&
                    offsetSquared < closestOffsetSquared)
                {
                    hit = candidate;
                    closestOffsetSquared = offsetSquared;
                }
            }
        }

        return hit;
    }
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

    GLFWmonitor* primaryMonitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* videoMode = primaryMonitor == nullptr
        ? nullptr
        : glfwGetVideoMode(primaryMonitor);
    if (videoMode == nullptr)
    {
        glfwTerminate();
        std::fprintf(stderr, "ERROR: primary monitor video mode unavailable.\n");
        std::exit(EXIT_FAILURE);
    }

    GLFWwindow* window = glfwCreateWindow(
        videoMode->width,
        videoMode->height,
        "INF01047 - Seu Cartao - Seu Nome",
        primaryMonitor,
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
    glfwSetCursorPosCallback(window, Movement::CursorPosCallback);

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
    const InteractionMaskProgram interactionMaskProgram =
        CreateInteractionMaskProgram();
    const InteractionCompositeProgram interactionCompositeProgram =
        CreateInteractionCompositeProgram();
    GLuint interactionCompositeVertexArray = 0;
    glGenVertexArrays(1, &interactionCompositeVertexArray);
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

    const std::string sceneInstancesPath =
        ProjectPaths::Resolve("data/scene_instances.txt");
    Scene::LoadObjectInstances(sceneInstancesPath.c_str());
    const std::string architecturePath =
        ProjectPaths::Resolve("data/architecture.obj");
    const float cementStartZ = [&architecturePath]()
    {
        const Scene::ObjModel architectureModel =
            Scene::LoadModel(architecturePath.c_str(), "data");
        return Scene::FindNearFloorEdgeZ(
            architectureModel,
            "Cement",
            Movement::GetCameraPosition().z);
    }();
    const std::string entryDoorBarrierPath =
        ProjectPaths::Resolve("data/entry_door_barrier.obj");
    Scene::LoadModel(entryDoorBarrierPath.c_str(), "data");
    const std::string windowGlassPath =
        ProjectPaths::Resolve("data/window_glass.obj");
    Scene::LoadModel(windowGlassPath.c_str(), "data");
    const glm::vec3 pcCameraPosition =
        Scene::GetSceneObjectCenter("Pc_cam");
    const glm::vec3 computerPosition =
        Scene::GetSceneObjectCenter("Computer");
    const glm::vec3 pcCameraDirection =
        computerPosition - pcCameraPosition;
    const float pcCameraDirectionLength =
        glm::length(pcCameraDirection);
    if (pcCameraDirectionLength <= 1e-6f)
    {
        throw std::runtime_error(
            "Pc_cam and Computer centers must be different.");
    }
    const glm::vec3 pcCameraFront =
        pcCameraDirection / pcCameraDirectionLength;
    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    glm::vec3 pcCameraUp =
        worldUp - glm::dot(worldUp, pcCameraFront) * pcCameraFront;
    if (glm::length(pcCameraUp) <= 1e-6f)
    {
        const glm::vec3 fallbackUp(1.0f, 0.0f, 0.0f);
        pcCameraUp =
            fallbackUp -
            glm::dot(fallbackUp, pcCameraFront) * pcCameraFront;
    }
    pcCameraUp = glm::normalize(pcCameraUp);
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
        Scene::GetSceneObjectCenter("NPC_starting_point_yard.001"),
        Scene::GetSceneObjectCenter("NPC_starting_point_yard"),
        Scene::GetSceneObjectCenter("NPC_starting_point_corridor.001"),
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
    RenderTarget renderTarget = {};
    std::fprintf(
        stdout,
        "Rendering mode: shadows, half resolution (B cycles modes)\n");

    float previousFrameTime = static_cast<float>(glfwGetTime());
    while (!glfwWindowShouldClose(window))
    {
        if (callbackContext.shadowMapsDirty)
        {
            ShadowMapping::Render(shadowResources, pointLightPositions);
            callbackContext.shadowMapsDirty = false;
        }

        const float currentFrameTime = static_cast<float>(glfwGetTime());
        const float deltaTime =
            std::min(currentFrameTime - previousFrameTime, 0.1f);
        previousFrameTime = currentFrameTime;

        WindowBehaviour::Update(
            deltaTime, Scene::AreFrontWindowsOpen());
        NPC::Update(deltaTime);
        const bool cameraViewActive =
            callbackContext.securityCameraActive ||
            callbackContext.pcCameraActive;
        if (!cameraViewActive && !callbackContext.cameraExitKeyDown)
        {
            Movement::UpdateCamera(window, deltaTime);
            PlayerHitbox::Update(Movement::GetCameraPosition());
        }
        if (NPC::ShouldCloseGame())
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        const glm::vec3 cameraPosition =
            callbackContext.securityCameraActive
            ? CorridorCameraPosition
            : callbackContext.pcCameraActive
                ? pcCameraPosition
                : Movement::GetCameraPosition();
        const glm::vec3 cameraFront =
            callbackContext.securityCameraActive
            ? glm::normalize(
                CorridorCameraWallEdgeTarget - CorridorCameraPosition)
            : callbackContext.pcCameraActive
                ? pcCameraFront
                : Movement::GetCameraFront();
        const float interactionDistance =
            callbackContext.securityCameraActive
            ? 20.0f
            : 2.5f * PlayerHitbox::Get().radii.y;
        const Scene::InteractionHit interactionHit =
            callbackContext.securityCameraActive
            ? GetCameraViewInteractionHit(
                cameraPosition, cameraFront, interactionDistance)
            : callbackContext.pcCameraActive
                ? Scene::InteractionHit{}
                : Scene::GetInteractionHit(
                    cameraPosition, cameraFront, interactionDistance);
        int outputWidth = 0;
        int outputHeight = 0;
        glfwGetFramebufferSize(window, &outputWidth, &outputHeight);
        const WindowCallbacks::RenderMode renderMode =
            callbackContext.renderMode;
        const bool shadowsEnabled =
            renderMode == WindowCallbacks::RenderMode::ShadowsFullResolution ||
            renderMode == WindowCallbacks::RenderMode::ShadowsReducedResolution;
        const bool reducedResolution =
            renderMode ==
                WindowCallbacks::RenderMode::NoShadowsReducedResolution ||
            renderMode ==
                WindowCallbacks::RenderMode::ShadowsReducedResolution;
        const int renderWidth = std::max(
            reducedResolution ? outputWidth / 2 : outputWidth, 1);
        const int renderHeight = std::max(
            reducedResolution ? outputHeight / 2 : outputHeight, 1);

        ResizeRenderTarget(renderTarget, renderWidth, renderHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, renderTarget.framebuffer);
        glViewport(0, 0, renderWidth, renderHeight);

        const float inverseGamma = 1.0f / 2.2f;
        glClearColor(
            std::pow(FogColor.r, inverseGamma),
            std::pow(FogColor.g, inverseGamma),
            std::pow(FogColor.b, inverseGamma),
            1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram.id);
        glUniform1i(uniforms.shadowsEnabled, shadowsEnabled ? 1 : 0);
        glUniform1i(
            uniforms.securityCameraActive,
            callbackContext.securityCameraActive ? 1 : 0);

        const glm::vec3 cameraUp =
            callbackContext.pcCameraActive ? pcCameraUp : worldUp;
        const glm::mat4 view = glm::lookAt(
            cameraPosition,
            cameraPosition + cameraFront,
            cameraUp);
        const float nearPlane = -0.1f;
        const float farPlane = -100.0f;
        glm::mat4 projection;
        if (cameraViewActive ||
            Movement::UsesPerspectiveProjection())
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
        if (!cameraViewActive)
            Scene::RenderHeldSnack(view, uniforms);
        NPC::Draw();
        if (!cameraViewActive)
        {
            RenderInteractionMask(
                interactionHit,
                renderTarget.maskFramebuffer,
                interactionMaskProgram,
                view,
                projection,
                renderWidth,
                renderHeight);
        }
        if (outputWidth > 0 && outputHeight > 0)
        {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, renderTarget.framebuffer);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glBlitFramebuffer(
                0,
                0,
                renderWidth,
                renderHeight,
                0,
                0,
                outputWidth,
                outputHeight,
                GL_COLOR_BUFFER_BIT,
                reducedResolution ? GL_LINEAR : GL_NEAREST);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, outputWidth, outputHeight);
        if (!cameraViewActive &&
            interactionHit.target != Scene::InteractionTarget::None)
        {
            CompositeInteractionOutline(
                interactionCompositeVertexArray,
                renderTarget.maskTexture,
                interactionCompositeProgram,
                outputWidth,
                outputHeight);
        }
        DebugDisplay::ShowWindowClosedTimerBar(
            window,
            WindowBehaviour::GetClosedDuration(),
            WindowBehaviour::GetClosedDurationLimit());
        DebugDisplay::ShowKeyPressInfo(window, "Customer wait time: %.0f seconds", callbackContext.customerWaitDuration);
        const NPC::CustomerCounters customerCounters =
            NPC::GetCustomerCounters();
        DebugDisplay::ShowCustomerCounters(
            window,
            customerCounters.goodNpcAccepted,
            customerCounters.goodNpcRejected,
            customerCounters.doppelgangerAccepted,
            customerCounters.doppelgangerRejected);
        DebugDisplay::ShowFramesPerSecond(window);
        RenderCrosshairPrompt(
            window,
            interactionHit,
            cameraViewActive,
            outputWidth,
            outputHeight);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    if (renderTarget.framebuffer != 0)
    {
        glDeleteFramebuffers(1, &renderTarget.framebuffer);
        glDeleteFramebuffers(1, &renderTarget.maskFramebuffer);
        glDeleteTextures(1, &renderTarget.colorTexture);
        glDeleteTextures(1, &renderTarget.maskTexture);
        glDeleteRenderbuffers(1, &renderTarget.depthBuffer);
    }
    glDeleteProgram(interactionMaskProgram.id);
    glDeleteProgram(interactionCompositeProgram.id);
    glDeleteVertexArrays(1, &interactionCompositeVertexArray);
    glfwTerminate();
    return 0;
}
