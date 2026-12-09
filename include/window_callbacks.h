
#ifndef WINDOW_CALLBACKS_H
#define WINDOW_CALLBACKS_H

#include <string>

#include "shader_program.h"

struct GLFWwindow;

namespace WindowCallbacks
{
    enum class ComputerInterfaceButton
    {
        None,
        OuterCamera,
        DisplayInfo
    };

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
        bool pcCameraActive;
        bool mainMenuActive;
        bool winScreenActive;
        bool gameOverScreenActive;
        std::string gameOverCause;
        bool playRequested;
        float pcCameraPitchDegrees;
        ComputerInterfaceButton computerInterfaceButton;
        bool computerInterfaceShowingInfo;
        bool cameraExitKeyDown;
        bool testFeaturesEnabled;
        double customerWaitDuration;

        explicit Context(ShaderProgram::Program& program);
    };

    void Install(GLFWwindow* window, Context& context);
    void InstallErrorHandler();
    float GetScreenRatio(const Context& context);
}

#endif
