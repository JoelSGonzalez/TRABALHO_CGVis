#include "movement.h"
#include "npc.h"
#include "player_hitbox.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

namespace
{
    struct CollisionBounds
    {
        std::string objectName;
        glm::vec3 minimum;
        glm::vec3 maximum;
    };

    struct CollisionTriangle
    {
        glm::vec3 a;
        glm::vec3 b;
        glm::vec3 c;
    };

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
    bool g_ShowInfoText = false;
    bool g_PlayerMovementLocked = false;
    bool g_MouseLookEnabled = true;
    bool g_RightMouseButtonPressed = false;
    bool g_MiddleMouseButtonPressed = false;
    double g_LastCursorPosX = 0.0;
    double g_LastCursorPosY = 0.0;
    bool g_CursorPositionInitialized = false;
    std::vector<CollisionBounds> g_CollisionBounds;
    std::vector<CollisionTriangle> g_CollisionTriangles;
    glm::vec3 g_PlayerRadii(0.0f);
    glm::vec3 g_PlayerCenterOffset(0.0f);

    glm::vec3 ClosestPointOnTriangle(
        const glm::vec3& point,
        const glm::vec3& a,
        const glm::vec3& b,
        const glm::vec3& c)
    {
        const glm::vec3 ab = b - a;
        const glm::vec3 ac = c - a;
        const glm::vec3 ap = point - a;
        const float d1 = glm::dot(ab, ap);
        const float d2 = glm::dot(ac, ap);
        if (d1 <= 0.0f && d2 <= 0.0f)
            return a;

        const glm::vec3 bp = point - b;
        const float d3 = glm::dot(ab, bp);
        const float d4 = glm::dot(ac, bp);
        if (d3 >= 0.0f && d4 <= d3)
            return b;

        const float vc = d1 * d4 - d3 * d2;
        if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
            return a + (d1 / (d1 - d3)) * ab;

        const glm::vec3 cp = point - c;
        const float d5 = glm::dot(ab, cp);
        const float d6 = glm::dot(ac, cp);
        if (d6 >= 0.0f && d5 <= d6)
            return c;

        const float vb = d5 * d2 - d1 * d6;
        if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
            return a + (d2 / (d2 - d6)) * ac;

        const float va = d3 * d6 - d5 * d4;
        if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
            return b + ((d4 - d3) / ((d4 - d3) + (d5 - d6))) * (c - b);

        const float inverseSum = 1.0f / (va + vb + vc);
        return a + (vb * inverseSum) * ab + (vc * inverseSum) * ac;
    }

    bool IsBlockedByStaticGeometry(
        const glm::vec3& center,
        const glm::vec3& radii)
    {
        for (const CollisionBounds& bounds : g_CollisionBounds)
        {
            const glm::vec3 closest(
                center.x < bounds.minimum.x ? bounds.minimum.x :
                    (center.x > bounds.maximum.x ? bounds.maximum.x : center.x),
                center.y < bounds.minimum.y ? bounds.minimum.y :
                    (center.y > bounds.maximum.y ? bounds.maximum.y : center.y),
                center.z < bounds.minimum.z ? bounds.minimum.z :
                    (center.z > bounds.maximum.z ? bounds.maximum.z : center.z));
            const glm::vec3 normalizedDistance =
                (center - closest) / radii;
            if (glm::dot(normalizedDistance, normalizedDistance) <= 1.0f)
                return true;
        }

        for (const CollisionTriangle& triangle : g_CollisionTriangles)
        {
            const glm::vec3 a = (triangle.a - center) / radii;
            const glm::vec3 b = (triangle.b - center) / radii;
            const glm::vec3 c = (triangle.c - center) / radii;
            const glm::vec3 closest = ClosestPointOnTriangle(glm::vec3(0.0f), a, b, c);
            if (glm::dot(closest, closest) <= 1.0f)
                return true;
        }

        return false;
    }

    bool IsPlayerColliding(const glm::vec3& cameraPosition)
    {
        const glm::vec3 center = cameraPosition + g_PlayerCenterOffset;
        if (IsBlockedByStaticGeometry(center, g_PlayerRadii))
            return true;

        PlayerHitbox::EllipsoidShape npcHitbox;
        if (NPC::GetHitbox(npcHitbox))
        {
            // The identical, axis-aligned ellipsoids overlap within their summed radii.
            const glm::vec3 combinedRadii =
                g_PlayerRadii + npcHitbox.radii;
            const glm::vec3 normalizedDistance =
                (center - npcHitbox.center) / combinedRadii;
            if (glm::dot(normalizedDistance, normalizedDistance) <= 1.0f)
                return true;
        }
        return false;
    }

    bool TryMoveCamera(const glm::vec3& displacement, float& clearFraction)
    {
        const float stepSize = 0.5f * std::min(
            g_PlayerRadii.x,
            std::min(g_PlayerRadii.y, g_PlayerRadii.z));
        const int stepCount = std::max(
            1,
            static_cast<int>(std::ceil(glm::length(displacement) / stepSize)));
        float lastClearFraction = 0.0f;

        for (int step = 1; step <= stepCount; ++step)
        {
            const float fraction = static_cast<float>(step) / stepCount;
            const glm::vec3 candidate =
                g_CameraPosition + displacement * fraction;
            if (!IsPlayerColliding(candidate))
            {
                lastClearFraction = fraction;
                continue;
            }

            float blockedFraction = fraction;
            for (int iteration = 0; iteration < 20; ++iteration)
            {
                const float midpoint =
                    (lastClearFraction + blockedFraction) * 0.5f;
                const glm::vec3 midpointPosition =
                    g_CameraPosition + displacement * midpoint;
                if (IsPlayerColliding(midpointPosition))
                    blockedFraction = midpoint;
                else
                    lastClearFraction = midpoint;
            }
            g_CameraPosition += displacement * lastClearFraction;
            clearFraction = lastClearFraction;
            return false;
        }

        g_CameraPosition += displacement;
        clearFraction = 1.0f;
        return true;
    }

    void MoveCamera(const glm::vec3& displacement)
    {
        const PlayerHitbox::EllipsoidShape& playerHitbox = PlayerHitbox::Get();
        g_PlayerRadii = playerHitbox.radii;
        g_PlayerCenterOffset = playerHitbox.center - g_CameraPosition;

        float clearFraction;
        if (TryMoveCamera(displacement, clearFraction))
            return;

        const glm::vec3 remaining = displacement * (1.0f - clearFraction);
        TryMoveCamera(glm::vec3(remaining.x, 0.0f, 0.0f), clearFraction);
        TryMoveCamera(glm::vec3(0.0f, 0.0f, remaining.z), clearFraction);
        TryMoveCamera(glm::vec3(0.0f, remaining.y, 0.0f), clearFraction);
    }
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

    void SetPerspectiveProjection(bool enabled)
    {
        g_UsePerspectiveProjection = enabled;
    }

    void SetInfoTextVisible(bool visible)
    {
        g_ShowInfoText = visible;
    }

    void ResetModelPose()
    {
        g_AngleX = 0.0f;
        g_AngleY = 0.0f;
        g_AngleZ = 0.0f;
        g_ForearmAngleX = 0.0f;
        g_ForearmAngleZ = 0.0f;
        g_TorsoPositionX = 0.0f;
        g_TorsoPositionY = 0.0f;
    }

    void GetEulerAngles(float& x, float& y, float& z)
    {
        x = g_AngleX;
        y = g_AngleY;
        z = g_AngleZ;
    }

    void RegisterCollisionBounds(
        const std::string& objectName,
        const glm::vec3& minimum,
        const glm::vec3& maximum)
    {
        if (objectName == "the_construction" ||
            objectName.compare(0, 4, "NPC_") == 0)
            return;

        g_CollisionBounds.push_back({ objectName, minimum, maximum });
    }

    void ClearCollisionBounds(const std::string& objectName)
    {
        g_CollisionBounds.erase(
            std::remove_if(
                g_CollisionBounds.begin(),
                g_CollisionBounds.end(),
                [&objectName](const CollisionBounds& bounds)
                {
                    return bounds.objectName == objectName;
                }),
            g_CollisionBounds.end());
    }

    void RegisterCollisionTriangle(
        const std::string& objectName,
        const glm::vec3& a,
        const glm::vec3& b,
        const glm::vec3& c)
    {
        if (objectName != "the_construction" ||
            glm::length(glm::cross(b - a, c - a)) <= 1e-8f)
            return;

        g_CollisionTriangles.push_back({ a, b, c });
    }

    bool IsStaticPositionBlocked(
        const glm::vec3& center,
        const glm::vec3& radii)
    {
        return IsBlockedByStaticGeometry(center, radii);
    }

    void SetMouseLookEnabled(bool enabled)
    {
        g_MouseLookEnabled = enabled;
        g_CursorPositionInitialized = false;
    }

    void SetPlayerMovementLocked(bool locked)
    {
        g_PlayerMovementLocked = locked;
    }

    void ResetForNewGame()
    {
        g_AngleX = 0.0f;
        g_AngleY = 0.0f;
        g_AngleZ = 0.0f;
        g_ForearmAngleZ = 0.0f;
        g_ForearmAngleX = 0.0f;
        g_TorsoPositionX = 0.0f;
        g_TorsoPositionY = 0.0f;
        g_CameraTheta = 0.0f;
        g_CameraPhi = 0.0f;
        g_CameraDistance = 3.5f;
        g_CameraPosition = STARTING_POINT;
        g_UsePerspectiveProjection = true;
        g_ShowInfoText = false;
        g_PlayerMovementLocked = false;
        g_MouseLookEnabled = true;
        g_RightMouseButtonPressed = false;
        g_MiddleMouseButtonPressed = false;
        g_LastCursorPosX = 0.0;
        g_LastCursorPosY = 0.0;
        g_CursorPositionInitialized = false;
    }

    void UpdateCamera(GLFWwindow* window, float deltaTime)
    {
        if (g_PlayerMovementLocked)
            return;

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

        if (glm::length(movement) > 0.0f)
        {
            const glm::vec3 displacement =
                glm::normalize(movement) * movementSpeed * deltaTime;
            MoveCamera(displacement);
        }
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
        g_LastCursorPosX = xpos;
        g_LastCursorPosY = ypos;
        if (!g_MouseLookEnabled)
            return;

        if (!g_RightMouseButtonPressed && !g_MiddleMouseButtonPressed)
        {
            g_CameraTheta += 0.0001f * dx;
            g_CameraPhi -= 0.0001f * dy;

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
    }
}