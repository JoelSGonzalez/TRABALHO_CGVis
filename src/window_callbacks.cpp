#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "window_callbacks.h"

#include "movement.h"
#include "main_menu.h"
#include "win_screen.h"
#include "game_over_screen.h"
#include "npc.h"
#include "player_hitbox.h"
#include "scene.h"
#include "shader_program.h"

#include <cstdio>

// Implemented elsewhere.
//void Correcao_KeyCallback(int key, int action, int mods);

namespace WindowCallbacks
{
    namespace
    {
        void FramebufferSizeCallback(GLFWwindow* window, int width, int height)
        {
            glViewport(0, 0, width, height);

            Context* context = static_cast<Context*>(
                glfwGetWindowUserPointer(window));

            if (context != nullptr && height != 0)
                context->screenRatio = static_cast<float>(width) / height;
        }

        void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
        {
            Context* context = static_cast<Context*>(
                glfwGetWindowUserPointer(window));

            if (context != nullptr &&
                key == GLFW_KEY_E &&
                action == GLFW_RELEASE &&
                context->cameraExitKeyDown)
            {
                context->cameraExitKeyDown = false;
                return;
            }

            if (action != GLFW_PRESS)
                return;

            if (context != nullptr &&
                (context->mainMenuActive || context->winScreenActive) &&
                key != GLFW_KEY_ESCAPE)
            {
                return;
            }

            if (context != nullptr &&
                key == GLFW_KEY_E &&
                (context->securityCameraActive ||
                 context->pcCameraActive))
            {
                context->securityCameraActive = false;
                context->pcCameraActive = false;
                context->computerInterfaceButton =
                    ComputerInterfaceButton::None;
                context->computerInterfaceShowingInfo = false;
                context->cameraExitKeyDown = true;
                Movement::SetMouseLookEnabled(true);
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                return;
            }

            switch (key)
            {
            case GLFW_KEY_UP:
                if (context != nullptr && context->pcCameraActive)
                    context->pcCameraPitchDegrees += 2.0f;
                break;

            case GLFW_KEY_DOWN:
                if (context != nullptr && context->pcCameraActive)
                    context->pcCameraPitchDegrees -= 2.0f;
                break;

            case GLFW_KEY_ESCAPE:
                glfwSetWindowShouldClose(window, GL_TRUE);
                break;

            case GLFW_KEY_SPACE:
                Movement::ResetModelPose();
                break;

            case GLFW_KEY_P:
                Movement::SetPerspectiveProjection(true);
                break;

            case GLFW_KEY_O:
                Movement::SetPerspectiveProjection(false);
                break;

            case GLFW_KEY_H:
                Movement::SetInfoTextVisible(!Movement::ShowsInfoText());
                break;

            case GLFW_KEY_1:
                NPC::CycleCustomerWaitDuration();

                if (context != nullptr)
                    context->customerWaitDuration =
                        NPC::GetSelectedCustomerWaitDuration();
                break;

            case GLFW_KEY_B:
                if (context == nullptr)
                    break;

                switch (context->renderMode)
                {
                case RenderMode::ShadowsFullResolution:
                    context->renderMode = RenderMode::NoShadowsFullResolution;
                    break;

                case RenderMode::NoShadowsFullResolution:
                    context->renderMode = RenderMode::NoShadowsReducedResolution;
                    break;

                case RenderMode::NoShadowsReducedResolution:
                    context->renderMode = RenderMode::ShadowsReducedResolution;
                    break;

                case RenderMode::ShadowsReducedResolution:
                    context->renderMode = RenderMode::ShadowsFullResolution;
                    break;
                }

                {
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
                break;

            case GLFW_KEY_C:
                if (context == nullptr || context->pcCameraActive)
                    break;

                context->securityCameraActive =
                    !context->securityCameraActive;
                Movement::SetMouseLookEnabled(
                    !context->securityCameraActive);
                break;

            case GLFW_KEY_R:
                if (context == nullptr || context->shaderProgram == nullptr)
                    break;

                ShaderProgram::Reload(*context->shaderProgram);
                std::fprintf(stdout, "Shaders recarregados!\n");
                std::fflush(stdout);
                break;
            }
        }

        void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
        {
            Context* context = static_cast<Context*>(
                glfwGetWindowUserPointer(window));
            if (context != nullptr && context->gameOverScreenActive)
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT &&
                    action == GLFW_PRESS &&
                    GameOverScreen::IsMenuButtonHovered(window))
                {
                    context->gameOverScreenActive = false;
                    context->gameOverCause = "";
                    context->mainMenuActive = true;
                }
                return;
            }
            if (context != nullptr && context->winScreenActive)
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT &&
                    action == GLFW_PRESS &&
                    WinScreen::IsMenuButtonHovered(window))
                {
                    context->winScreenActive = false;
                    context->mainMenuActive = true;
                }
                return;
            }
            if (context != nullptr && context->mainMenuActive)
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT &&
                    action == GLFW_PRESS &&
                    MainMenu::IsPlayButtonHovered(window))
                {
                    context->playRequested = true;
                }
                return;
            }

            Movement::MouseButtonCallback(window, button, action, mods);

            if (context != nullptr && context->pcCameraActive)
            {
                if (button == GLFW_MOUSE_BUTTON_LEFT &&
                    action == GLFW_PRESS &&
                    context->computerInterfaceButton ==
                        ComputerInterfaceButton::OuterCamera)
                {
                    context->pcCameraActive = false;
                    context->securityCameraActive = true;
                    context->computerInterfaceButton =
                        ComputerInterfaceButton::None;
                    context->computerInterfaceShowingInfo = false;
                    Movement::SetMouseLookEnabled(false);
                    glfwSetInputMode(
                        window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                }
                else if (
                    button == GLFW_MOUSE_BUTTON_LEFT &&
                    action == GLFW_PRESS &&
                    context->computerInterfaceButton ==
                        ComputerInterfaceButton::DisplayInfo)
                {
                    context->computerInterfaceShowingInfo = true;
                    context->computerInterfaceButton =
                        ComputerInterfaceButton::None;
                }
                return;
            }

            if ((button != GLFW_MOUSE_BUTTON_LEFT &&
                 button != GLFW_MOUSE_BUTTON_RIGHT) ||
                action != GLFW_PRESS)
            {
                return;
            }

            if (context != nullptr &&
                (context->securityCameraActive || context->pcCameraActive))
                return;

            const Scene::InteractionResult interaction =
                Scene::InteractWithTarget(
                    Movement::GetCameraPosition(),
                    Movement::GetCameraFront(),
                    2.5f * PlayerHitbox::Get().radii.y,
                    button == GLFW_MOUSE_BUTTON_LEFT);

            const Scene::InteractionTarget target = interaction.target;
            if (target == Scene::InteractionTarget::ComputerScreen &&
                context != nullptr)
            {
                context->pcCameraActive = true;
                context->computerInterfaceButton =
                    ComputerInterfaceButton::None;
                context->computerInterfaceShowingInfo = false;
                Movement::SetMouseLookEnabled(false);
                glfwSetInputMode(
                    window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            }
            else if (
                context != nullptr &&
                (target == Scene::InteractionTarget::Door ||
                 interaction.shadowCastersChanged))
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
          pcCameraActive(false),
          mainMenuActive(true),
          winScreenActive(false),
          gameOverScreenActive(false),
          gameOverCause(""),
          playRequested(false),
          pcCameraPitchDegrees(-6.0f),
          computerInterfaceButton(ComputerInterfaceButton::None),
          computerInterfaceShowingInfo(false),
          cameraExitKeyDown(false),
          testFeaturesEnabled(false),
          customerWaitDuration(NPC::GetSelectedCustomerWaitDuration())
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
