#include "main_menu.h"

#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "text_rendering.h"

namespace
{
    constexpr float PlayButtonCenterY = -0.08f;
    constexpr float PlayButtonHalfWidth = 0.27f;
    constexpr float PlayButtonHalfHeight = 0.09f;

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

namespace MainMenu
{
    bool IsPlayButtonHovered(GLFWwindow* window)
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
        return ndcX >= -PlayButtonHalfWidth &&
            ndcX <= PlayButtonHalfWidth &&
            ndcY >= PlayButtonCenterY - PlayButtonHalfHeight &&
            ndcY <= PlayButtonCenterY + PlayButtonHalfHeight;
    }

    void Render(GLFWwindow* window)
    {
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
        glClearColor(0.025f, 0.035f, 0.07f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const bool playButtonHovered = IsPlayButtonHovered(window);
        glEnable(GL_SCISSOR_TEST);
        ClearRectangle(
            width,
            height,
            0.0f,
            PlayButtonCenterY,
            PlayButtonHalfWidth + 0.012f,
            PlayButtonHalfHeight + 0.015f,
            0.20f,
            0.57f,
            0.88f);
        ClearRectangle(
            width,
            height,
            0.0f,
            PlayButtonCenterY,
            PlayButtonHalfWidth,
            PlayButtonHalfHeight,
            playButtonHovered ? 0.12f : 0.07f,
            playButtonHovered ? 0.24f : 0.15f,
            playButtonHovered ? 0.38f : 0.25f);
        glDisable(GL_SCISSOR_TEST);

        const std::string title = "Menu Principal";
        const float titleScale = 1.5f;
        const float titleWidth =
            TextRendering_StringWidth(window, title, titleScale);
        TextRendering_PrintStringColored(
            window,
            title,
            -titleWidth * 0.5f,
            0.28f,
            titleScale,
            1.0f,
            1.0f,
            1.0f,
            1.0f);

        const std::string playLabel = "Jogar";
        const float labelScale = 1.3f;
        const float labelWidth =
            TextRendering_StringWidth(window, playLabel, labelScale);
        const float lineHeight =
            TextRendering_LineHeight(window) * labelScale;
        TextRendering_PrintStringColored(
            window,
            playLabel,
            -labelWidth * 0.5f,
            PlayButtonCenterY - lineHeight * 0.25f,
            labelScale,
            1.0f,
            1.0f,
            1.0f,
            1.0f);

        if (depthTestEnabled)
            glEnable(GL_DEPTH_TEST);
    }
}
