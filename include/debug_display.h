#ifndef DEBUG_DISPLAY_H
#define DEBUG_DISPLAY_H

#include <GLFW/glfw3.h>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <string>

namespace DebugDisplay
{
    void ShowModelViewProjection(
        GLFWwindow* window,
        glm::mat4 projection,
        glm::mat4 view,
        glm::mat4 model,
        glm::vec4 modelPoint);
    void ShowTestFeatureState(GLFWwindow* window, bool testFeaturesEnabled);
    void ShowFramesPerSecond(GLFWwindow* window);
    void ShowKeyPressInfo(GLFWwindow* window, const char* format, double value);
    void ShowWindowClosedTimerBar(
        GLFWwindow* window,
        float seconds,
        float limitSeconds);
    void ShowCustomerCounters(
        GLFWwindow* window,
        unsigned int goodNpcAccepted,
        unsigned int goodNpcRejected,
        unsigned int doppelgangerAccepted,
        unsigned int doppelgangerRejected);
    void ShowNpcStudentInfo(
        GLFWwindow* window,
        const std::string& characterType,
        const std::string& name,
        const std::string& card,
        const std::string& course);
}

#endif
