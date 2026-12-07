#include "window_callbacks.h"

#include "movement.h"
#include "npc.h"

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
            if (key == GLFW_KEY_B && action == GLFW_PRESS)
                NPC::TogglePathVisibility();

            if (key == GLFW_KEY_R && action == GLFW_PRESS)
            {
                Context* context = static_cast<Context*>(
                    glfwGetWindowUserPointer(window));
                if (context == nullptr || context->shaderProgram == nullptr)
                    return;

                ShaderProgram::Reload(*context->shaderProgram);
                std::fprintf(stdout, "Shaders recarregados!\n");
                std::fflush(stdout);
            }
        }

        void ErrorCallback(int, const char* description)
        {
            std::fprintf(stderr, "ERROR: GLFW: %s\n", description);
        }
    }

    Context::Context(ShaderProgram::Program& program)
        : screenRatio(1.0f),
          shaderProgram(&program)
    {
    }

    void Install(GLFWwindow* window, Context& context)
    {
        glfwSetWindowUserPointer(window, &context);
        glfwSetKeyCallback(window, KeyCallback);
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
