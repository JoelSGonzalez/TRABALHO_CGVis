#include "window_callbacks.h"

#include "movement.h"
#include "npc.h"
#include "player_hitbox.h"
#include "scene.h"

#include <cstdio>

namespace WindowCallbacks
{
    namespace
    {
        void FramebufferSizeCallback(
            GLFWwindow* window,
            int width,
            int height)
        {
            glViewport(0, 0, width, height);
            Context* context = static_cast<Context*>(
                glfwGetWindowUserPointer(window));
            if (context != nullptr && height != 0)
                context->screenRatio = static_cast<float>(width) / height;
        }

        void KeyCallback(
            GLFWwindow* window,
            int key,
            int scancode,
            int action,
            int mods)
        {
            Movement::KeyCallback(window, key, scancode, action, mods);
            Context* context = static_cast<Context*>(
                glfwGetWindowUserPointer(window));
            if (key == GLFW_KEY_SPACE && action == GLFW_PRESS)
                Scene::ToggleFrontWindows();
            if (key == GLFW_KEY_1 && action == GLFW_PRESS &&
                context != nullptr)
            {
                context->alternateCustomerTimers =
                    !context->alternateCustomerTimers;
                NPC::SetTestTimerAlternation(
                    context->alternateCustomerTimers);
                std::fprintf(
                    stdout,
                    "Alternating customer timers: %s%s\n",
                    context->alternateCustomerTimers ? "enabled" : "disabled",
                    context->alternateCustomerTimers
                    ? " (10, 15, 20 seconds)"
                    : " (10 seconds)");
                std::fflush(stdout);
            }

            if (key == GLFW_KEY_B && action == GLFW_PRESS &&
                context != nullptr)
            {
                switch (context->renderMode)
                {
                case RenderMode::ShadowsFullResolution:
                    context->renderMode =
                        RenderMode::NoShadowsFullResolution;
                    break;
                case RenderMode::NoShadowsFullResolution:
                    context->renderMode =
                        RenderMode::NoShadowsReducedResolution;
                    break;
                case RenderMode::NoShadowsReducedResolution:
                    context->renderMode = RenderMode::ShadowsReducedResolution;
                    break;
                case RenderMode::ShadowsReducedResolution:
                    context->renderMode = RenderMode::ShadowsFullResolution;
                    break;
                }

                const char* modeName = "shadows, full resolution";
                switch (context->renderMode)
                {
                case RenderMode::ShadowsFullResolution:
                    modeName = "shadows, full resolution";
                    break;
                case RenderMode::NoShadowsFullResolution:
                    modeName = "no shadows, full resolution";
                    break;
                case RenderMode::NoShadowsReducedResolution:
                    modeName = "no shadows, half resolution";
                    break;
                case RenderMode::ShadowsReducedResolution:
                    modeName = "shadows, half resolution";
                    break;
                }
                std::fprintf(stdout, "Rendering mode: %s\n", modeName);
                std::fflush(stdout);
            }

            if (key == GLFW_KEY_R && action == GLFW_PRESS)
            {
                if (context == nullptr || context->shaderProgram == nullptr)
                    return;

                ShaderProgram::Reload(*context->shaderProgram);
                std::fprintf(stdout, "Shaders recarregados!\n");
                std::fflush(stdout);
            }
        }

        void MouseButtonCallback(
            GLFWwindow* window,
            int button,
            int action,
            int mods)
        {
            Movement::MouseButtonCallback(window, button, action, mods);
            if ((button != GLFW_MOUSE_BUTTON_LEFT &&
                 button != GLFW_MOUSE_BUTTON_RIGHT) ||
                action != GLFW_PRESS)
            {
                return;
            }

            Context* context = static_cast<Context*>(
                glfwGetWindowUserPointer(window));
            if (context != nullptr && context->securityCameraActive)
            {
                context->securityCameraActive = false;
                Movement::SetMouseLookEnabled(true);
                return;
            }

            const Scene::InteractionTarget target =
                Scene::InteractWithTarget(
                    Movement::GetCameraPosition(),
                    Movement::GetCameraFront(),
                    2.5f * PlayerHitbox::Get().radii.y,
                    button == GLFW_MOUSE_BUTTON_LEFT);
            if (target == Scene::InteractionTarget::ComputerScreen &&
                context != nullptr)
            {
                context->securityCameraActive = true;
                Movement::SetMouseLookEnabled(false);
            }
            else if (target == Scene::InteractionTarget::Door &&
                context != nullptr)
            {
                context->shadowMapsDirty = true;
            }
        }

        void ErrorCallback(int, const char* description)
        {
            std::fprintf(stderr, "ERROR: GLFW: %s\n", description);
        }
    }

    Context::Context(ShaderProgram::Program& program)
        : screenRatio(1.0f),
          shaderProgram(&program),
          renderMode(RenderMode::ShadowsReducedResolution),
          shadowMapsDirty(false),
          securityCameraActive(false),
          alternateCustomerTimers(false)
    {
    }

    void Install(GLFWwindow* window, Context& context)
    {
        glfwSetWindowUserPointer(window, &context);
        glfwSetKeyCallback(window, KeyCallback);
        glfwSetMouseButtonCallback(window, MouseButtonCallback);
        glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
    }

    void InstallErrorHandler()
    {
        glfwSetErrorCallback(ErrorCallback);
    }

    float GetScreenRatio(const Context& context)
    {
        return context.screenRatio;
    }
}
