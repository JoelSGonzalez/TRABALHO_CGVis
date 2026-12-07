#include "debug_display.h"

#include "movement.h"
#include "text_rendering.h"

#include <cstdio>

#include <glm/vec2.hpp>

namespace DebugDisplay
{
    void ShowModelViewProjection(
        GLFWwindow* window,
        glm::mat4 projection,
        glm::mat4 view,
        glm::mat4 model,
        glm::vec4 modelPoint)
    {
        if (!Movement::ShowsInfoText())
            return;

        const glm::vec4 worldPoint = model * modelPoint;
        const glm::vec4 cameraPoint = view * worldPoint;
        const glm::vec4 clipPoint = projection * cameraPoint;
        const glm::vec4 ndcPoint = clipPoint / clipPoint.w;
        const float padding = TextRendering_LineHeight(window);

        TextRendering_PrintString(
            window,
            " Model matrix             Model     In World Coords.",
            -1.0f,
            1.0f - padding,
            1.0f);
        TextRendering_PrintMatrixVectorProduct(
            window, model, modelPoint, -1.0f, 1.0f - 2 * padding, 1.0f);
        TextRendering_PrintString(
            window, "                                        |  ",
            -1.0f, 1.0f - 6 * padding, 1.0f);
        TextRendering_PrintString(
            window, "                            .-----------'  ",
            -1.0f, 1.0f - 7 * padding, 1.0f);
        TextRendering_PrintString(
            window, "                            V              ",
            -1.0f, 1.0f - 8 * padding, 1.0f);
        TextRendering_PrintString(
            window,
            " View matrix              World     In Camera Coords.",
            -1.0f,
            1.0f - 9 * padding,
            1.0f);
        TextRendering_PrintMatrixVectorProduct(
            window, view, worldPoint, -1.0f, 1.0f - 10 * padding, 1.0f);
        TextRendering_PrintString(
            window, "                                        |  ",
            -1.0f, 1.0f - 14 * padding, 1.0f);
        TextRendering_PrintString(
            window, "                            .-----------'  ",
            -1.0f, 1.0f - 15 * padding, 1.0f);
        TextRendering_PrintString(
            window, "                            V              ",
            -1.0f, 1.0f - 16 * padding, 1.0f);
        TextRendering_PrintString(
            window,
            " Projection matrix        Camera                    In NDC",
            -1.0f,
            1.0f - 17 * padding,
            1.0f);
        TextRendering_PrintMatrixVectorProductDivW(
            window, projection, cameraPoint, -1.0f, 1.0f - 18 * padding, 1.0f);

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        const glm::vec2 ndcMin(-1.0f, -1.0f);
        const glm::vec2 ndcMax(1.0f, 1.0f);
        const glm::vec2 pixelMin(0.0f, 0.0f);
        const glm::vec2 pixelMax(
            static_cast<float>(width), static_cast<float>(height));
        glm::mat4 viewportMapping(1.0f);
        viewportMapping[0][0] =
            (pixelMax.x - pixelMin.x) / (ndcMax.x - ndcMin.x);
        viewportMapping[1][1] =
            (pixelMax.y - pixelMin.y) / (ndcMax.y - ndcMin.y);
        viewportMapping[3][0] =
            (ndcMax.x * pixelMin.x - ndcMin.x * pixelMax.x) /
            (ndcMax.x - ndcMin.x);
        viewportMapping[3][1] =
            (ndcMax.y * pixelMin.y - ndcMin.y * pixelMax.y) /
            (ndcMax.y - ndcMin.y);

        TextRendering_PrintString(
            window,
            "                                                       |  ",
            -1.0f,
            1.0f - 22 * padding,
            1.0f);
        TextRendering_PrintString(
            window,
            "                            .--------------------------'  ",
            -1.0f,
            1.0f - 23 * padding,
            1.0f);
        TextRendering_PrintString(
            window,
            "                            V                           ",
            -1.0f,
            1.0f - 24 * padding,
            1.0f);
        TextRendering_PrintString(
            window,
            " Viewport matrix           NDC      In Pixel Coords.",
            -1.0f,
            1.0f - 25 * padding,
            1.0f);
        TextRendering_PrintMatrixVectorProductMoreDigits(
            window,
            viewportMapping,
            ndcPoint,
            -1.0f,
            1.0f - 26 * padding,
            1.0f);
    }

    void ShowEulerAngles(GLFWwindow* window)
    {
        if (!Movement::ShowsInfoText())
            return;

        const float padding = TextRendering_LineHeight(window);
        char buffer[80];
        float angleX = 0.0f;
        float angleY = 0.0f;
        float angleZ = 0.0f;
        Movement::GetEulerAngles(angleX, angleY, angleZ);
        std::snprintf(
            buffer,
            sizeof(buffer),
            "Euler Angles rotation matrix = Z(%.2f)*Y(%.2f)*X(%.2f)\n",
            angleZ,
            angleY,
            angleX);
        TextRendering_PrintString(
            window, buffer, -1.0f + padding / 10, -1.0f + 2 * padding / 10,
            1.0f);
    }

    void ShowProjection(GLFWwindow* window)
    {
        if (!Movement::ShowsInfoText())
            return;

        const float lineHeight = TextRendering_LineHeight(window);
        const float charWidth = TextRendering_CharWidth(window);
        if (Movement::UsesPerspectiveProjection())
        {
            TextRendering_PrintString(
                window,
                "Perspective",
                1.0f - 13 * charWidth,
                -1.0f + 2 * lineHeight / 10,
                1.0f);
        }
        else
        {
            TextRendering_PrintString(
                window,
                "Orthographic",
                1.0f - 13 * charWidth,
                -1.0f + 2 * lineHeight / 10,
                1.0f);
        }
    }

    void ShowFramesPerSecond(GLFWwindow* window)
    {
        if (!Movement::ShowsInfoText())
            return;

        static float oldSeconds = static_cast<float>(glfwGetTime());
        static int elapsedFrames = 0;
        static char buffer[20] = "?? fps";
        static int characterCount = 7;

        ++elapsedFrames;
        const float seconds = static_cast<float>(glfwGetTime());
        const float elapsedSeconds = seconds - oldSeconds;
        if (elapsedSeconds > 1.0f)
        {
            characterCount = std::snprintf(
                buffer,
                sizeof(buffer),
                "%.2f fps",
                elapsedFrames / elapsedSeconds);
            oldSeconds = seconds;
            elapsedFrames = 0;
        }

        const float lineHeight = TextRendering_LineHeight(window);
        const float charWidth = TextRendering_CharWidth(window);
        TextRendering_PrintString(
            window,
            buffer,
            1.0f - (characterCount + 1) * charWidth,
            1.0f - lineHeight,
            1.0f);
    }
}
