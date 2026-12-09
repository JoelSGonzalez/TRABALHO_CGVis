#include "debug_display.h"

#include "movement.h"
#include "text_rendering.h"

#include <algorithm>
#include <cstdio>

#include <glm/vec2.hpp>
#include <cstdio>
#include <string>

namespace DebugDisplay
{
    namespace
    {
        void PrintOverlayPanel(
            GLFWwindow* window,
            float left,
            float bottom,
            float right,
            float top)
        {
            const float border = TextRendering_CharWidth(window) * 0.3f;
            TextRendering_PrintRectangle(
                left, bottom, right, top, 0.06f, 0.08f, 0.12f, 0.92f);
            TextRendering_PrintRectangle(
                left + border,
                bottom + border,
                right - border,
                top - border,
                0.94f,
                0.93f,
                0.86f,
                0.82f);
        }
    }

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

    void ShowTestFeatureState(
        GLFWwindow* window,
        bool testFeaturesEnabled)
    {
        if (!Movement::ShowsInfoText())
            return;

        const float lineHeight = TextRendering_LineHeight(window);
        const float charWidth = TextRendering_CharWidth(window);
        const char* state = testFeaturesEnabled
            ? "Test features: ON (customer timer paused)"
            : "Test features: OFF";
        const float textWidth =
            TextRendering_StringWidth(window, state, 1.0f);
        const float horizontalPadding = charWidth;
        const float verticalPadding = lineHeight * 0.15f;
        const float x = 1.0f - textWidth - horizontalPadding;
        const float y = -1.0f + 2 * lineHeight / 10;
        PrintOverlayPanel(
            window,
            x - horizontalPadding,
            y - verticalPadding,
            1.0f,
            y + lineHeight + verticalPadding);
        TextRendering_PrintString(window, state, x, y, 1.0f);
    }

    void ShowKeyPressInfo(GLFWwindow* window, const char* format, double value)
{
    if (!Movement::ShowsInfoText())
        return;

    char text[128];
    std::snprintf(text, sizeof(text), format, value);

    const float lineHeight = TextRendering_LineHeight(window);
    const float charWidth = TextRendering_CharWidth(window);
    const float textWidth = TextRendering_StringWidth(window, text, 1.0f);

    const float horizontalPadding = charWidth;
    const float verticalPadding = lineHeight * 0.15f;

    const float x = 1.0f - textWidth - horizontalPadding;
    const float y = -1.0f + 2 * lineHeight / 10;

    PrintOverlayPanel(window, x - horizontalPadding, y - verticalPadding, 1.0f, y + lineHeight + verticalPadding);
    TextRendering_PrintString(window, text, x, y, 1.0f);
}

    void ShowWindowClosedTimerBar(
        GLFWwindow* window,
        float seconds,
        float limitSeconds)
    {
        if (!Movement::ShowsInfoText() || limitSeconds <= 0.0f)
            return;

        const float lineHeight = TextRendering_LineHeight(window);
        const float charWidth = TextRendering_CharWidth(window);
        const float horizontalPadding = charWidth;
        const float verticalPadding = lineHeight * 0.15f;
        const float x = -1.0f + horizontalPadding * 2.0f;
        const float labelY = 1.0f - lineHeight;
        const float barWidth = 0.28f;
        const float barHeight = lineHeight * 0.35f;
        const float barTop = labelY - lineHeight * 0.15f;
        const float barBottom = barTop - barHeight;
        const float fillRatio =
            std::max(0.0f, std::min(seconds / limitSeconds, 1.0f));

        PrintOverlayPanel(
            window,
            x - horizontalPadding,
            barBottom - verticalPadding,
            x + barWidth + horizontalPadding,
            1.0f);
        TextRendering_PrintString(window, "Window closed", x, labelY, 1.0f);
        TextRendering_PrintRectangle(
            x,
            barBottom,
            x + barWidth,
            barTop,
            0.12f,
            0.12f,
            0.12f,
            1.0f);
        if (fillRatio > 0.0f)
        {
            TextRendering_PrintRectangle(
                x,
                barBottom,
                x + barWidth * fillRatio,
                barTop,
                0.1f,
                0.75f,
                0.2f,
                1.0f);
        }
    }

    void ShowCustomerCounters(
        GLFWwindow* window,
        unsigned int goodNpcAccepted,
        unsigned int goodNpcRejected,
        unsigned int doppelgangerAccepted,
        unsigned int doppelgangerRejected)
    {
        char goodNpcText[96];
        char doppelgangerText[96];
        std::snprintf(
            goodNpcText,
            sizeof(goodNpcText),
            "Good NPC  Accepted: %u  Rejected: %u",
            goodNpcAccepted,
            goodNpcRejected);
        std::snprintf(
            doppelgangerText,
            sizeof(doppelgangerText),
            "Doppelganger  Accepted: %u  Rejected: %u",
            doppelgangerAccepted,
            doppelgangerRejected);

        const float textScale = 0.8f;
        const float lineHeight =
            TextRendering_LineHeight(window) * textScale;
        const float charWidth = TextRendering_CharWidth(window);
        const float horizontalPadding = charWidth;
        const float verticalPadding = lineHeight * 0.15f;
        const float x = -1.0f + horizontalPadding * 2.0f;
        const float y = -1.0f + lineHeight * 0.2f;
        const float goodNpcWidth =
            TextRendering_StringWidth(window, goodNpcText, textScale);
        const float doppelgangerWidth =
            TextRendering_StringWidth(window, doppelgangerText, textScale);
        const float textWidth = std::max(goodNpcWidth, doppelgangerWidth);

        PrintOverlayPanel(
            window,
            x - horizontalPadding,
            y - verticalPadding,
            x + textWidth + horizontalPadding,
            y + 2.0f * lineHeight + verticalPadding);
        TextRendering_PrintStringColored(
            window,
            goodNpcText,
            x,
            y,
            textScale,
            0.0f,
            0.4f,
            0.0f,
            1.0f);
        TextRendering_PrintStringColored(
            window,
            doppelgangerText,
            x,
            y + lineHeight,
            textScale,
            0.55f,
            0.4f,
            0.0f,
            1.0f);
    }

    void ShowNpcStudentInfo(
        GLFWwindow* window,
        const std::string& characterType,
        const std::string& name,
        const std::string& card,
        const std::string& course)
    {
        if (!Movement::ShowsInfoText())
            return;

        const std::string lines[] = {
            "NPC: " + characterType,
            "Name: " + name,
            "Card: " + card,
            "Course: " + course
        };
        const float textScale = 0.7f;
        const float lineHeight =
            TextRendering_LineHeight(window) * textScale;
        const float charWidth = TextRendering_CharWidth(window);
        const float horizontalPadding = charWidth;
        const float verticalPadding = lineHeight * 0.15f;
        const float x = -1.0f + horizontalPadding * 2.0f;
        const float y = 1.0f - lineHeight * 2.2f;
        float textWidth = 0.0f;
        for (size_t index = 0; index < 4; ++index)
        {
            textWidth = std::max(
                textWidth,
                TextRendering_StringWidth(window, lines[index], textScale));
        }

        PrintOverlayPanel(
            window,
            x - horizontalPadding,
            y - 3.0f * lineHeight - verticalPadding,
            x + textWidth + horizontalPadding,
            y + verticalPadding);
        for (size_t index = 0; index < 4; ++index)
        {
            TextRendering_PrintStringColored(
                window,
                lines[index],
                x,
                y - static_cast<float>(index) * lineHeight,
                textScale,
                0.04f,
                0.06f,
                0.10f,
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
        ++elapsedFrames;
        const float seconds = static_cast<float>(glfwGetTime());
        const float elapsedSeconds = seconds - oldSeconds;
        if (elapsedSeconds > 1.0f)
        {
            std::snprintf(
                buffer, sizeof(buffer), "%.2f fps", elapsedFrames / elapsedSeconds);
            oldSeconds = seconds;
            elapsedFrames = 0;
        }

        const float lineHeight = TextRendering_LineHeight(window);
        const float charWidth = TextRendering_CharWidth(window);
        const float horizontalPadding = charWidth;
        const float verticalPadding = lineHeight * 0.15f;
        const float textWidth = TextRendering_StringWidth(window, buffer, 1.0f);
        const float x = 1.0f - textWidth - horizontalPadding;
        const float y = 1.0f - lineHeight;
        PrintOverlayPanel(
            window,
            x - horizontalPadding,
            y - verticalPadding,
            1.0f,
            1.0f);
        TextRendering_PrintString(
            window,
            buffer,
            x,
            y,
            1.0f);
    }
}
