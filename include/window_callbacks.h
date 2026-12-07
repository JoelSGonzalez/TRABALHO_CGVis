#ifndef WINDOW_CALLBACKS_H
#define WINDOW_CALLBACKS_H

#include "shader_program.h"

#include <GLFW/glfw3.h>

namespace WindowCallbacks
{
    enum class RenderMode
    {
        ShadowsFullResolution,
        NoShadowsFullResolution,
        NoShadowsReducedResolution,
        ShadowsReducedResolution
    };

    struct Context
    {
        float screenRatio;
        ShaderProgram::Program* shaderProgram;
        RenderMode renderMode;
        bool shadowMapsDirty;
        bool securityCameraActive;
        bool testFeaturesEnabled;
        double customerWaitDuration;
        explicit Context(ShaderProgram::Program& program);
    };

    void InstallErrorHandler();
    void Install(GLFWwindow* window, Context& context);
    float GetScreenRatio(const Context& context);
}

#endif
