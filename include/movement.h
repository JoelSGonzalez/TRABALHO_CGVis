#ifndef MOVEMENT_H
#define MOVEMENT_H

#include <string>

#include <glm/vec3.hpp>

struct GLFWwindow;

namespace Movement
{
    glm::vec3 GetCameraPosition();
    glm::vec3 GetCameraFront();
    float GetCameraDistance();
    bool UsesPerspectiveProjection();
    bool ShowsInfoText();
    void GetEulerAngles(float& x, float& y, float& z);

    void RegisterCollisionBounds(
        const std::string& objectName,
        const glm::vec3& minimum,
        const glm::vec3& maximum);
    void ClearCollisionBounds(const std::string& objectName);
    void RegisterCollisionTriangle(
        const std::string& objectName,
        const glm::vec3& a,
        const glm::vec3& b,
        const glm::vec3& c);
    void UpdateCamera(GLFWwindow* window, float deltaTime);
    void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    void CursorPosCallback(GLFWwindow* window, double xpos, double ypos);
    void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
    void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
}

#endif
