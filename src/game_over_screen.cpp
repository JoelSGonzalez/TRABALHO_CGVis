#include "game_over_screen.h"
#include "win_screen.h"

#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "text_rendering.h"

namespace
{
    constexpr float MenuButtonCenterY = -0.08f;
    constexpr float MenuButtonHalfWidth = 0.27f;
    constexpr float MenuButtonHalfHeight = 0.09f;

    void ClearRectangle(
        int framebufferWidth,
        int framebufferHeight,
        float centerX,
        float centerY,
        float halfWidth,
        float halfHeight,
        float red,
        float green,
        float blue)
    {
        const int left = static_cast<int>(
            (centerX - halfWidth + 1.0f) * 0.5f * framebufferWidth);
        const int bottom = static_cast<int>(
            (centerY - halfHeight + 1.0f) * 0.5f * framebufferHeight);
        const int width = static_cast<int>(
            halfWidth * framebufferWidth);
        const int height = static_cast<int>(
            halfHeight * framebufferHeight);

        glScissor(left, bottom, width, height);
        glClearColor(red, green, blue, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

namespace GameOverScreen
{
    bool IsMenuButtonHovered(GLFWwindow* window)
    {
        int width = 0;
        int height = 0;
        glfwGetWindowSize(window, &width, &height);
        if (width <= 0 || height <= 0)
            return false;

        double cursorX = 0.0;
        double cursorY = 0.0;
        glfwGetCursorPos(window, &cursorX, &cursorY);
        const float ndcX =
            2.0f * static_cast<float>(cursorX) / width - 1.0f;
        const float ndcY =
            1.0f - 2.0f * static_cast<float>(cursorY) / height;
        return ndcX >= -MenuButtonHalfWidth &&
            ndcX <= MenuButtonHalfWidth &&
            ndcY >= MenuButtonCenterY - MenuButtonHalfHeight &&
            ndcY <= MenuButtonCenterY + MenuButtonHalfHeight;
    }

    void Render(GLFWwindow* window, bool dead, const std::string& cause)
    {
        if (!dead)
        {
            WinScreen::Render(window);
            return;
        }

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0)
            return;

        const GLboolean depthTestEnabled = glIsEnabled(GL_DEPTH_TEST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.28f, 0.03f, 0.03f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const bool buttonHovered = IsMenuButtonHovered(window);
        glEnable(GL_SCISSOR_TEST);
        // Button border (brighter red)
        ClearRectangle(
            width,
            height,
            0.0f,
            MenuButtonCenterY,
            MenuButtonHalfWidth + 0.012f,
            MenuButtonHalfHeight + 0.015f,
            0.70f,
            0.10f,
            0.10f);
        // Button fill (hover-sensitive)
        ClearRectangle(
            width,
            height,
            0.0f,
            MenuButtonCenterY,
            MenuButtonHalfWidth,
            MenuButtonHalfHeight,
            buttonHovered ? 0.50f : 0.35f,
            buttonHovered ? 0.08f : 0.04f,
            buttonHovered ? 0.08f : 0.04f);
        glDisable(GL_SCISSOR_TEST);

        const std::string title = "Game Over";
        const float titleScale = 1.5f;
        const float titleWidth =
            TextRendering_StringWidth(window, title, titleScale);
        TextRendering_PrintStringColored(
            window,
            title,
            -titleWidth * 0.5f,
            0.35f,
            titleScale,
            1.0f,
            1.0f,
            1.0f,
            1.0f);

        if (!cause.empty())
        {
            const float causeScale = 0.9f;
            const float causeWidth =
                TextRendering_StringWidth(window, cause, causeScale);
            const float lineHeight =
                TextRendering_LineHeight(window) * titleScale;
            TextRendering_PrintStringColored(
                window,
                cause,
                -causeWidth * 0.5f,
                0.35f - lineHeight,
                causeScale,
                1.0f,
                0.75f,
                0.75f,
                1.0f);
        }

        const std::string menuLabel = "Menu Principal";
        const float labelScale = 1.3f;
        const float labelWidth =
            TextRendering_StringWidth(window, menuLabel, labelScale);
        const float lineHeight =
            TextRendering_LineHeight(window) * labelScale;
        TextRendering_PrintStringColored(
            window,
            menuLabel,
            -labelWidth * 0.5f,
            MenuButtonCenterY - lineHeight * 0.25f,
            labelScale,
            1.0f,
            1.0f,
            1.0f,
            1.0f);

        if (depthTestEnabled)
            glEnable(GL_DEPTH_TEST);
    }
}
