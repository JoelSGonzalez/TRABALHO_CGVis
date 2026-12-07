#include "movement.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

void Correcao_KeyCallback(int key, int action, int mods);

namespace
{
    const glm::vec3 STARTING_POINT(6.372f, 1.480f, -3.129f);

    float g_AngleX = 0.0f;
    float g_AngleY = 0.0f;
    float g_AngleZ = 0.0f;
    float g_ForearmAngleZ = 0.0f;
    float g_ForearmAngleX = 0.0f;
    float g_TorsoPositionX = 0.0f;
    float g_TorsoPositionY = 0.0f;
    float g_CameraTheta = 0.0f;
    float g_CameraPhi = 0.0f;
    float g_CameraDistance = 3.5f;
    glm::vec3 g_CameraPosition = STARTING_POINT;
    bool g_UsePerspectiveProjection = true;
    bool g_ShowInfoText = true;
    bool g_RightMouseButtonPressed = false;
    bool g_MiddleMouseButtonPressed = false;
    double g_LastCursorPosX = 0.0;
    double g_LastCursorPosY = 0.0;
    bool g_CursorPositionInitialized = false;
}

namespace Movement
{
    glm::vec3 GetCameraPosition()
    {
        return g_CameraPosition;
    }

    glm::vec3 GetCameraFront()
    {
        const float cosPhi = std::cos(g_CameraPhi);
        return glm::normalize(glm::vec3(
            cosPhi * std::sin(g_CameraTheta),
            std::sin(g_CameraPhi),
            -cosPhi * std::cos(g_CameraTheta)));
    }

    float GetCameraDistance()
    {
        return g_CameraDistance;
    }

    bool UsesPerspectiveProjection()
    {
        return g_UsePerspectiveProjection;
    }

    bool ShowsInfoText()
    {
        return g_ShowInfoText;
    }

    void GetEulerAngles(float& x, float& y, float& z)
    {
        x = g_AngleX;
        y = g_AngleY;
        z = g_AngleZ;
    }

    void UpdateCamera(GLFWwindow* window, float deltaTime)
    {
        const glm::vec3 cameraFront = GetCameraFront();
        const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        const glm::vec3 movementForward = glm::normalize(
            glm::vec3(cameraFront.x, 0.0f, cameraFront.z));
        const glm::vec3 cameraRight = glm::normalize(
            glm::cross(movementForward, worldUp));
        glm::vec3 movement(0.0f);
        const float movementSpeed = 3.0f;

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            movement += movementForward;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            movement -= movementForward;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            movement += cameraRight;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            movement -= cameraRight;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
            movement += worldUp;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
            movement -= worldUp;

        if (glm::length(movement) > 0.0f)
            g_CameraPosition += glm::normalize(movement) * movementSpeed * deltaTime;
    }

    void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
    {
        if (button == GLFW_MOUSE_BUTTON_RIGHT)
        {
            if (action == GLFW_PRESS)
            {
                glfwGetCursorPos(window, &g_LastCursorPosX, &g_LastCursorPosY);
                g_CursorPositionInitialized = true;
                g_RightMouseButtonPressed = true;
            }
            else if (action == GLFW_RELEASE)
            {
                g_RightMouseButtonPressed = false;
            }
        }

        if (button == GLFW_MOUSE_BUTTON_MIDDLE)
        {
            if (action == GLFW_PRESS)
            {
                glfwGetCursorPos(window, &g_LastCursorPosX, &g_LastCursorPosY);
                g_CursorPositionInitialized = true;
                g_MiddleMouseButtonPressed = true;
            }
            else if (action == GLFW_RELEASE)
            {
                g_MiddleMouseButtonPressed = false;
            }
        }
    }

    void CursorPosCallback(GLFWwindow* window, double xpos, double ypos)
    {
        if (!g_CursorPositionInitialized)
        {
            g_LastCursorPosX = xpos;
            g_LastCursorPosY = ypos;
            g_CursorPositionInitialized = true;
            return;
        }

        const float dx = static_cast<float>(xpos - g_LastCursorPosX);
        const float dy = static_cast<float>(ypos - g_LastCursorPosY);

        if (!g_RightMouseButtonPressed && !g_MiddleMouseButtonPressed)
        {
            g_CameraTheta += 0.01f * dx;
            g_CameraPhi -= 0.01f * dy;

            const float phimax = 3.141592f / 2.0f - 0.01f;
            const float phimin = -phimax;
            g_CameraPhi = std::max(phimin, std::min(phimax, g_CameraPhi));
        }

        if (g_RightMouseButtonPressed)
        {
            g_ForearmAngleZ -= 0.01f * dx;
            g_ForearmAngleX += 0.01f * dy;
        }

        if (g_MiddleMouseButtonPressed)
        {
            g_TorsoPositionX += 0.01f * dx;
            g_TorsoPositionY -= 0.01f * dy;
        }

        g_LastCursorPosX = xpos;
        g_LastCursorPosY = ypos;
    }

    void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset)
    {
        if (g_UsePerspectiveProjection)
        {
            g_CameraPosition += GetCameraFront() * (0.1f * static_cast<float>(yoffset));
        }
        else
        {
            g_CameraDistance -= 0.1f * static_cast<float>(yoffset);
            g_CameraDistance = std::max(
                std::numeric_limits<float>::epsilon(), g_CameraDistance);
        }
    }

    void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
        ::Correcao_KeyCallback(key, action, mods);

        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GL_TRUE);

        if (key == GLFW_KEY_SPACE && action == GLFW_PRESS)
        {
            g_AngleX = 0.0f;
            g_AngleY = 0.0f;
            g_AngleZ = 0.0f;
            g_ForearmAngleX = 0.0f;
            g_ForearmAngleZ = 0.0f;
            g_TorsoPositionX = 0.0f;
            g_TorsoPositionY = 0.0f;
        }

        if (key == GLFW_KEY_P && action == GLFW_PRESS)
            g_UsePerspectiveProjection = true;

        if (key == GLFW_KEY_O && action == GLFW_PRESS)
            g_UsePerspectiveProjection = false;

        if (key == GLFW_KEY_H && action == GLFW_PRESS)
            g_ShowInfoText = !g_ShowInfoText;
    }
}
