#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <regex>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec2.hpp>
#include "debug_display.h"
#include "main_menu.h"
#include "win_screen.h"
#include "game_over_screen.h"
#include "matrices.h"
#include "movement.h"
#include "npc.h"
#include "player_hitbox.h"
#include "project_paths.h"
#include "scene.h"
#include "shader_program.h"
#include "shadow_mapping.h"
#include "text_rendering.h"
#include "window_behaviour.h"
#include "window_callbacks.h"
#include "window_threat.h"
#include "jumpscare.h"

namespace
{
    // Game-over cause strings — edit these to change what the screen shows.
    constexpr const char* GAME_OVER_CAUSE_MONSTER        = "O monstro te capturou.";
    constexpr const char* GAME_OVER_CAUSE_NPC_REJECTED   = "Voc\xC3\xAA rejeitou um aluno.";
    constexpr const char* GAME_OVER_CAUSE_WINDOW_CLOSED  = "Voc\xC3\xAA deixou a janela fechada por tempo demais.";
    constexpr const char* GAME_OVER_CAUSE_WINDOW_MONSTER = "O monstro da janela te capturou.";

    constexpr int MaterialColorObjectId = 6;
    constexpr float FogStartOffset = 0.0f;
    constexpr float FogEndDistance = 3.1f;
    constexpr float FogDensity = 1.2f;
    constexpr float InteractionOutlineThicknessPixels = 10.0f;
    constexpr float NpcModelHeadingOffsetDegrees = 90.0f;
    constexpr float WindowMonsterRotationYDegrees = 90.0f;
    const glm::vec3 FogColor(0.001f, 0.0009f, 0.0012f);
    const glm::vec3 CorridorCameraPosition(11.85f, 2.45f, -8.85f);
    const glm::vec3 CorridorCameraWallEdgeTarget(
        7.0765f, 1.4f, -5.5106f);
    const glm::vec3 PC_CAMERA_POSITION(-0.488, 1.214, -2.011);
    constexpr float ComputerInterfaceDepthOffset = 0.0003f;
    constexpr float OuterCameraButtonMinU = 0.12f;
    constexpr float OuterCameraButtonMaxU = 0.88f;
    constexpr float OuterCameraButtonMinV = 0.58f;
    constexpr float OuterCameraButtonMaxV = 0.80f;
    constexpr float DisplayInfoButtonMinU = 0.12f;
    constexpr float DisplayInfoButtonMaxU = 0.88f;
    constexpr float DisplayInfoButtonMinV = 0.22f;
    constexpr float DisplayInfoButtonMaxV = 0.44f;

    struct RenderTarget
    {
        GLuint framebuffer;
        GLuint colorTexture;
        GLuint maskFramebuffer;
        GLuint maskTexture;
        GLuint depthBuffer;
        int width;
        int height;
    };

    struct InteractionMaskProgram
    {
        GLuint id;
        GLint model;
        GLint view;
        GLint projection;
    };

    struct InteractionCompositeProgram
    {
        GLuint id;
        GLint maskTexture;
        GLint viewportSize;
        GLint thicknessPixels;
    };

    struct ComputerInterfaceRenderer
    {
        GLuint id;
        GLuint vertexArray;
        GLuint vertexBuffer;
        GLint view;
        GLint projection;
        GLint color;
    };

    struct IdCardFieldUv
    {
        float u0;
        float u1;
        float v0;
        float v1;
    };

    struct IdCardFields
    {
        IdCardFieldUv name;
        IdCardFieldUv card;
        IdCardFieldUv course;
    };

    glm::vec3 GetComputerScreenPoint(
        const Scene::Bounds& bounds,
        float u,
        float v,
        float depthOffset)
    {
        return glm::vec3(
            bounds.min.x + (bounds.max.x - bounds.min.x) * u,
            bounds.min.y + (bounds.max.y - bounds.min.y) * v,
            bounds.max.z + depthOffset);
    }

    IdCardFieldUv ReadIdCardFieldUv(
        const std::string& json,
        const std::string& fieldName)
    {
        const std::string number = "([-+]?[0-9]*\\.?[0-9]+)";
        const std::string fieldPattern =
            "\"" + fieldName +
            "\"\\s*:\\s*\\{[^}]*\"uv\"\\s*:\\s*\\{\\s*"
            "\"u0\"\\s*:\\s*" + number + "\\s*,\\s*"
            "\"u1\"\\s*:\\s*" + number + "\\s*,\\s*"
            "\"v0\"\\s*:\\s*" + number + "\\s*,\\s*"
            "\"v1\"\\s*:\\s*" + number + "\\s*\\}\\s*\\}";
        const std::regex expression(fieldPattern);
        std::smatch match;
        if (!std::regex_search(json, match, expression))
        {
            throw std::runtime_error(
                "Missing UV bounds for ID card field: " + fieldName);
        }

        const IdCardFieldUv field = {
            std::stof(match[1].str()),
            std::stof(match[2].str()),
            std::stof(match[3].str()),
            std::stof(match[4].str())
        };
        if (field.u0 < 0.0f || field.u1 > 1.0f ||
            field.v0 < 0.0f || field.v1 > 1.0f ||
            field.u0 >= field.u1 || field.v0 >= field.v1)
        {
            throw std::runtime_error(
                "Invalid UV bounds for ID card field: " + fieldName);
        }
        return field;
    }

    IdCardFields LoadIdCardFields()
    {
        const std::string path =
            ProjectPaths::Resolve("data/textures/id_card_fields.json");
        std::ifstream input(path.c_str());
        if (!input)
            throw std::runtime_error("Unable to open ID card fields: " + path);

        const std::string json{
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
        if (input.bad())
            throw std::runtime_error("Unable to read ID card fields: " + path);

        const std::regex uvOriginPattern(
            R"json("uv_origin"\s*:\s*"bottom-left")json");
        if (!std::regex_search(json, uvOriginPattern))
        {
            throw std::runtime_error(
                "ID card fields must use a bottom-left UV origin: " + path);
        }

        IdCardFields fields;
        fields.name = ReadIdCardFieldUv(json, "nome");
        fields.card = ReadIdCardFieldUv(json, "cartao");
        fields.course = ReadIdCardFieldUv(json, "curso");
        return fields;
    }

    glm::mat4 GetCameraRelativeIdCardModel(
        const glm::mat4& view,
        const Scene::Bounds& bounds)
    {
        const glm::vec3 center = (bounds.min + bounds.max) * 0.5f;
        glm::mat4 model = glm::inverse(view);
        model = glm::translate(model, glm::vec3(0.0f, -0.1f, -0.55f));
        model = glm::rotate(
            model, glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(3.0f));
        model = glm::translate(model, -center);
        return model;
    }

    ComputerInterfaceRenderer CreateComputerInterfaceRenderer()
    {
        const std::string vertexPath =
            ProjectPaths::Resolve("src/computer_interface_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve("src/computer_interface_fragment.glsl");
        const GLuint vertexShader =
            ShaderProgram::LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader =
            ShaderProgram::LoadShaderFragment(fragmentPath.c_str());
        ComputerInterfaceRenderer renderer = {};
        renderer.id = ShaderProgram::CreateGpuProgram(
            vertexShader, fragmentShader);
        renderer.view = glGetUniformLocation(renderer.id, "view");
        renderer.projection =
            glGetUniformLocation(renderer.id, "projection");
        renderer.color =
            glGetUniformLocation(renderer.id, "interface_color");

        glGenVertexArrays(1, &renderer.vertexArray);
        glGenBuffers(1, &renderer.vertexBuffer);
        glBindVertexArray(renderer.vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, renderer.vertexBuffer);
        glBufferData(
            GL_ARRAY_BUFFER,
            18 * sizeof(float),
            nullptr,
            GL_DYNAMIC_DRAW);
        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        return renderer;
    }

    void DrawComputerInterfaceRectangle(
        const ComputerInterfaceRenderer& renderer,
        const Scene::Bounds& bounds,
        float minU,
        float minV,
        float maxU,
        float maxV,
        float depthOffset,
        const glm::vec3& color)
    {
        const glm::vec3 bottomLeft =
            GetComputerScreenPoint(bounds, minU, minV, depthOffset);
        const glm::vec3 bottomRight =
            GetComputerScreenPoint(bounds, maxU, minV, depthOffset);
        const glm::vec3 topRight =
            GetComputerScreenPoint(bounds, maxU, maxV, depthOffset);
        const glm::vec3 topLeft =
            GetComputerScreenPoint(bounds, minU, maxV, depthOffset);
        const float vertices[] = {
            bottomLeft.x, bottomLeft.y, bottomLeft.z,
            bottomRight.x, bottomRight.y, bottomRight.z,
            topRight.x, topRight.y, topRight.z,
            bottomLeft.x, bottomLeft.y, bottomLeft.z,
            topRight.x, topRight.y, topRight.z,
            topLeft.x, topLeft.y, topLeft.z
        };

        glBindBuffer(GL_ARRAY_BUFFER, renderer.vertexBuffer);
        glBufferSubData(
            GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
        glUniform3f(renderer.color, color.r, color.g, color.b);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    void RenderComputerInterface(
        const ComputerInterfaceRenderer& renderer,
        const Scene::Bounds& bounds,
        const glm::mat4& view,
        const glm::mat4& projection,
        bool showingInfoPage,
        WindowCallbacks::ComputerInterfaceButton hoveredButton)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        glUseProgram(renderer.id);
        glUniformMatrix4fv(
            renderer.view, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(
            renderer.projection, 1, GL_FALSE, glm::value_ptr(projection));
        glBindVertexArray(renderer.vertexArray);

        DrawComputerInterfaceRectangle(
            renderer,
            bounds,
            0.0f,
            0.0f,
            1.0f,
            1.0f,
            ComputerInterfaceDepthOffset,
            glm::vec3(
                136.0f / 255.0f,
                191.0f / 255.0f,
                252.0f / 255.0f));
        if (!showingInfoPage)
        {
            const glm::vec3 outerCameraColor =
                hoveredButton ==
                    WindowCallbacks::ComputerInterfaceButton::OuterCamera
                ? glm::vec3(0.08f, 0.34f, 0.62f)
                : glm::vec3(0.06f, 0.24f, 0.44f);
            DrawComputerInterfaceRectangle(
                renderer,
                bounds,
                OuterCameraButtonMinU,
                OuterCameraButtonMinV,
                OuterCameraButtonMaxU,
                OuterCameraButtonMaxV,
                ComputerInterfaceDepthOffset + 0.0001f,
                outerCameraColor);
            const glm::vec3 displayInfoColor =
                hoveredButton ==
                    WindowCallbacks::ComputerInterfaceButton::DisplayInfo
                ? glm::vec3(0.30f, 0.39f, 0.50f)
                : glm::vec3(0.23f, 0.31f, 0.41f);
            DrawComputerInterfaceRectangle(
                renderer,
                bounds,
                DisplayInfoButtonMinU,
                DisplayInfoButtonMinV,
                DisplayInfoButtonMaxU,
                DisplayInfoButtonMaxV,
                ComputerInterfaceDepthOffset + 0.0001f,
                displayInfoColor);
        }

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glUseProgram(0);
        glDepthFunc(GL_LESS);
    }

    bool ProjectToNdc(
        const glm::vec3& point,
        const glm::mat4& view,
        const glm::mat4& projection,
        glm::vec2& ndc)
    {
        const glm::vec4 clip =
            projection * view * glm::vec4(point, 1.0f);
        if (clip.w <= 1e-6f)
            return false;

        ndc = glm::vec2(clip.x / clip.w, clip.y / clip.w);
        return true;
    }

    glm::vec3 GetIdCardPoint(
        const Scene::Bounds& bounds,
        float u,
        float v)
    {
        return glm::vec3(
            bounds.min.x + (bounds.max.x - bounds.min.x) * u,
            bounds.max.y,
            bounds.max.z - (bounds.max.z - bounds.min.z) * v);
    }

    void RenderIdCardFieldText(
        GLFWwindow* window,
        const Scene::Bounds& cardBounds,
        const glm::mat4& cardModel,
        const glm::mat4& view,
        const glm::mat4& projection,
        const IdCardFieldUv& field,
        const std::string& value)
    {
        const glm::vec3 cardPoints[] = {
            GetIdCardPoint(cardBounds, field.u0, field.v0),
            GetIdCardPoint(cardBounds, field.u1, field.v0),
            GetIdCardPoint(cardBounds, field.u1, field.v1),
            GetIdCardPoint(cardBounds, field.u0, field.v1)
        };
        float left = std::numeric_limits<float>::max();
        float right = std::numeric_limits<float>::lowest();
        float bottom = std::numeric_limits<float>::max();
        float top = std::numeric_limits<float>::lowest();
        for (size_t index = 0; index < 4; ++index)
        {
            const glm::vec3 worldPoint = glm::vec3(
                cardModel * glm::vec4(cardPoints[index], 1.0f));
            glm::vec2 ndc;
            if (!ProjectToNdc(worldPoint, view, projection, ndc))
                return;

            left = std::min(left, ndc.x);
            right = std::max(right, ndc.x);
            bottom = std::min(bottom, ndc.y);
            top = std::max(top, ndc.y);
        }

        const float fieldWidth = right - left;
        const float fieldHeight = top - bottom;
        const float baseLineHeight = TextRendering_LineHeight(window);
        const float textWidth =
            TextRendering_StringWidth(window, value, 1.0f);
        if (fieldWidth <= 0.0f ||
            fieldHeight <= 0.0f ||
            baseLineHeight <= 0.0f ||
            textWidth <= 0.0f)
        {
            return;
        }

        const float leftPadding = fieldWidth * 0.025f;
        const float availableWidth = fieldWidth - 2.0f * leftPadding;
        const float scale = std::min(
            1.0f,
            std::min(
                availableWidth / textWidth,
                fieldHeight * 0.72f / baseLineHeight));
        if (scale <= 0.0f)
            return;

        const float lineHeight = baseLineHeight * scale;
        TextRendering_PrintStringColored(
            window,
            value,
            left + leftPadding,
            (top + bottom) * 0.5f - lineHeight * 0.25f,
            scale,
            0.08f,
            0.09f,
            0.13f,
            1.0f);
    }

    void RenderIdCardInfo(
        GLFWwindow* window,
        const Scene::Bounds& cardBounds,
        const glm::mat4& cardModel,
        const glm::mat4& view,
        const glm::mat4& projection,
        const IdCardFields& fields,
        const NPC::StudentInfo& studentInfo)
    {
        RenderIdCardFieldText(
            window,
            cardBounds,
            cardModel,
            view,
            projection,
            fields.name,
            studentInfo.name);
        RenderIdCardFieldText(
            window,
            cardBounds,
            cardModel,
            view,
            projection,
            fields.card,
            studentInfo.card);
        RenderIdCardFieldText(
            window,
            cardBounds,
            cardModel,
            view,
            projection,
            fields.course,
            studentInfo.course);
    }

    void RenderComputerInterfaceLabels(
        GLFWwindow* window,
        const Scene::Bounds& bounds,
        const glm::mat4& view,
        const glm::mat4& projection,
        bool showingInfoPage,
        bool hasStudentInfo,
        const NPC::StudentInfo& studentInfo)
    {
        int windowWidth = 0;
        int windowHeight = 0;
        glfwGetWindowSize(window, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0)
            return;

        const float labelDepth =
            ComputerInterfaceDepthOffset + 0.0002f;
        if (showingInfoPage)
        {
            std::string lines[3];
            size_t lineCount = 0;
            if (hasStudentInfo)
            {
                lines[lineCount++] = "Name: " + studentInfo.name;
                lines[lineCount++] = "Card: " + studentInfo.card;
                lines[lineCount++] = "Course: " + studentInfo.course;
            }
            else
            {
                lines[lineCount++] = "No customer info available";
            }

            const glm::vec3 leftPoint = GetComputerScreenPoint(
                bounds, 0.08f, 0.5f, labelDepth);
            const glm::vec3 rightPoint = GetComputerScreenPoint(
                bounds, 0.92f, 0.5f, labelDepth);
            const glm::vec3 topPoint = GetComputerScreenPoint(
                bounds, 0.5f, 0.9f, labelDepth);
            const glm::vec3 bottomPoint = GetComputerScreenPoint(
                bounds, 0.5f, 0.1f, labelDepth);
            glm::vec2 leftNdc;
            glm::vec2 rightNdc;
            glm::vec2 topNdc;
            glm::vec2 bottomNdc;
            if (!ProjectToNdc(leftPoint, view, projection, leftNdc) ||
                !ProjectToNdc(rightPoint, view, projection, rightNdc) ||
                !ProjectToNdc(topPoint, view, projection, topNdc) ||
                !ProjectToNdc(bottomPoint, view, projection, bottomNdc))
            {
                return;
            }

            float widestLine = 0.0f;
            for (size_t index = 0; index < lineCount; ++index)
            {
                widestLine = std::max(
                    widestLine,
                    TextRendering_StringWidth(window, lines[index], 1.0f));
            }
            const float availableWidth =
                std::abs(rightNdc.x - leftNdc.x) * 0.86f;
            const float availableHeight =
                std::abs(topNdc.y - bottomNdc.y) * 0.82f;
            const float baseLineHeight = TextRendering_LineHeight(window);
            if (widestLine <= 0.0f || baseLineHeight <= 0.0f)
                return;

            const float scale = std::min(
                1.0f,
                std::min(
                    availableWidth / widestLine,
                    availableHeight /
                        (baseLineHeight * static_cast<float>(lineCount))));
            if (scale <= 0.0f)
                return;

            const float lineHeight = baseLineHeight * scale;
            const float firstLineY =
                (topNdc.y + bottomNdc.y) * 0.5f +
                lineHeight * (static_cast<float>(lineCount) - 1.0f) *
                    0.5f;
            const float textX =
                std::min(leftNdc.x, rightNdc.x) +
                std::abs(rightNdc.x - leftNdc.x) * 0.07f;
            for (size_t index = 0; index < lineCount; ++index)
            {
                TextRendering_PrintStringColored(
                    window,
                    lines[index],
                    textX,
                    firstLineY - lineHeight * static_cast<float>(index),
                    scale,
                    0.04f,
                    0.06f,
                    0.10f,
                    1.0f);
            }
            return;
        }

        const float labelDefinitions[][4] = {
            {
                OuterCameraButtonMinU,
                OuterCameraButtonMinV,
                OuterCameraButtonMaxU,
                OuterCameraButtonMaxV
            },
            {
                DisplayInfoButtonMinU,
                DisplayInfoButtonMinV,
                DisplayInfoButtonMaxU,
                DisplayInfoButtonMaxV
            }
        };
        const char* labels[] = { "Outer camera", "Display info" };

        for (std::size_t index = 0; index < 2; ++index)
        {
            const float* button = labelDefinitions[index];
            const float centerU = (button[0] + button[2]) * 0.5f;
            const float centerV = (button[1] + button[3]) * 0.5f;
            const glm::vec3 center = GetComputerScreenPoint(
                bounds, centerU, centerV, labelDepth);
            const glm::vec3 bottom = GetComputerScreenPoint(
                bounds, centerU, button[1], labelDepth);
            const glm::vec3 top = GetComputerScreenPoint(
                bounds, centerU, button[3], labelDepth);
            glm::vec2 centerNdc;
            glm::vec2 bottomNdc;
            glm::vec2 topNdc;
            if (!ProjectToNdc(center, view, projection, centerNdc) ||
                !ProjectToNdc(bottom, view, projection, bottomNdc) ||
                !ProjectToNdc(top, view, projection, topNdc))
            {
                continue;
            }

            const float projectedButtonHeight =
                std::abs(topNdc.y - bottomNdc.y);
            const float baseLineHeight = TextRendering_LineHeight(window);
            if (projectedButtonHeight <= 0.0f ||
                baseLineHeight <= 0.0f)
            {
                continue;
            }
            const float scale = std::min(
                1.5f,
                projectedButtonHeight * 0.52f / baseLineHeight);
            if (scale <= 0.05f)
                continue;
            const float textWidth = TextRendering_StringWidth(
                window, labels[index], scale);
            const float lineHeight =
                TextRendering_LineHeight(window) * scale;
            TextRendering_PrintStringColored(
                window,
                labels[index],
                centerNdc.x - textWidth * 0.5f,
                centerNdc.y - lineHeight * 0.25f,
                scale,
                1.0f,
                1.0f,
                1.0f,
                1.0f);
        }
    }

    WindowCallbacks::ComputerInterfaceButton GetComputerInterfaceButton(
        GLFWwindow* window,
        const Scene::Bounds& bounds,
        const glm::vec3& cameraPosition,
        const glm::mat4& view,
        const glm::mat4& projection,
        bool showingInfoPage)
    {
        if (showingInfoPage)
            return WindowCallbacks::ComputerInterfaceButton::None;

        int windowWidth = 0;
        int windowHeight = 0;
        glfwGetWindowSize(window, &windowWidth, &windowHeight);
        if (windowWidth <= 0 || windowHeight <= 0)
            return WindowCallbacks::ComputerInterfaceButton::None;

        double cursorX = 0.0;
        double cursorY = 0.0;
        glfwGetCursorPos(window, &cursorX, &cursorY);
        const float ndcX =
            2.0f * static_cast<float>(cursorX) / windowWidth - 1.0f;
        const float ndcY =
            1.0f - 2.0f * static_cast<float>(cursorY) / windowHeight;
        const glm::mat4 inverseViewProjection =
            glm::inverse(projection * view);
        glm::vec4 farWorld = inverseViewProjection *
            glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
        if (std::abs(farWorld.w) <= 1e-6f)
            return WindowCallbacks::ComputerInterfaceButton::None;
        farWorld /= farWorld.w;

        const glm::vec3 ray = glm::vec3(farWorld) - cameraPosition;
        const float rayLength = glm::length(ray);
        if (rayLength <= 1e-6f)
            return WindowCallbacks::ComputerInterfaceButton::None;
        const glm::vec3 rayDirection = ray / rayLength;
        if (rayDirection.z >= -1e-6f)
            return WindowCallbacks::ComputerInterfaceButton::None;

        const float interfaceZ =
            bounds.max.z + ComputerInterfaceDepthOffset + 0.0001f;
        const float distance =
            (interfaceZ - cameraPosition.z) / rayDirection.z;
        if (distance < 0.0f)
            return WindowCallbacks::ComputerInterfaceButton::None;

        const glm::vec3 point =
            cameraPosition + distance * rayDirection;
        if (point.x < bounds.min.x || point.x > bounds.max.x ||
            point.y < bounds.min.y || point.y > bounds.max.y)
        {
            return WindowCallbacks::ComputerInterfaceButton::None;
        }

        const float u =
            (point.x - bounds.min.x) / (bounds.max.x - bounds.min.x);
        const float v =
            (point.y - bounds.min.y) / (bounds.max.y - bounds.min.y);
        if (u >= OuterCameraButtonMinU &&
            u <= OuterCameraButtonMaxU &&
            v >= OuterCameraButtonMinV &&
            v <= OuterCameraButtonMaxV)
        {
            return WindowCallbacks::ComputerInterfaceButton::OuterCamera;
        }
        if (u >= DisplayInfoButtonMinU &&
            u <= DisplayInfoButtonMaxU &&
            v >= DisplayInfoButtonMinV &&
            v <= DisplayInfoButtonMaxV)
        {
            return WindowCallbacks::ComputerInterfaceButton::DisplayInfo;
        }
        return WindowCallbacks::ComputerInterfaceButton::None;
    }

    InteractionMaskProgram CreateInteractionMaskProgram()
    {
        const std::string vertexPath =
            ProjectPaths::Resolve("src/interaction_outline_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve("src/interaction_outline_fragment.glsl");
        const GLuint vertexShader =
            ShaderProgram::LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader =
            ShaderProgram::LoadShaderFragment(fragmentPath.c_str());
        InteractionMaskProgram program = {};
        program.id = ShaderProgram::CreateGpuProgram(
            vertexShader, fragmentShader);
        program.model = glGetUniformLocation(program.id, "model");
        program.view = glGetUniformLocation(program.id, "view");
        program.projection = glGetUniformLocation(program.id, "projection");
        return program;
    }

    InteractionCompositeProgram CreateInteractionCompositeProgram()
    {
        const std::string vertexPath =
            ProjectPaths::Resolve(
                "src/interaction_outline_composite_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve(
                "src/interaction_outline_composite_fragment.glsl");
        const GLuint vertexShader =
            ShaderProgram::LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader =
            ShaderProgram::LoadShaderFragment(fragmentPath.c_str());
        InteractionCompositeProgram program = {};
        program.id = ShaderProgram::CreateGpuProgram(
            vertexShader, fragmentShader);
        program.maskTexture =
            glGetUniformLocation(program.id, "interaction_mask");
        program.viewportSize =
            glGetUniformLocation(program.id, "viewport_size");
        program.thicknessPixels =
            glGetUniformLocation(program.id, "outline_thickness_pixels");
        glUseProgram(program.id);
        glUniform1i(program.maskTexture, 0);
        glUseProgram(0);
        return program;
    }

    void RenderInteractionMask(
        const Scene::InteractionHit& hit,
        GLuint maskFramebuffer,
        const InteractionMaskProgram& program,
        const glm::mat4& view,
        const glm::mat4& projection,
        int width,
        int height)
    {
        if (width <= 0 || height <= 0)
            return;

        glBindFramebuffer(GL_FRAMEBUFFER, maskFramebuffer);
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (hit.target == Scene::InteractionTarget::None)
            return;

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);

        glUseProgram(program.id);
        glUniformMatrix4fv(
            program.view, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(
            program.projection, 1, GL_FALSE, glm::value_ptr(projection));
        Scene::RenderInteractionTarget(hit, program.model);

        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glUseProgram(0);
    }

    void CompositeInteractionOutline(
        GLuint vertexArray,
        GLuint maskTexture,
        const InteractionCompositeProgram& program,
        int width,
        int height)
    {
        if (width <= 0 || height <= 0)
            return;

        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program.id);
        glUniform2f(
            program.viewportSize,
            static_cast<float>(width),
            static_cast<float>(height));
        glUniform1f(
            program.thicknessPixels,
            InteractionOutlineThicknessPixels);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, maskTexture);
        glBindVertexArray(vertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glUseProgram(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }

    const char* GetInteractionActionCaption(
        Scene::InteractionTarget target)
    {
        switch (target)
        {
        case Scene::InteractionTarget::Window:
            return "Open/close both windows";
        case Scene::InteractionTarget::Door:
            return "Open/close door";
        case Scene::InteractionTarget::ComputerScreen:
            return "View security camera";
        case Scene::InteractionTarget::Customer:
            return "Accept or reject customer";
        case Scene::InteractionTarget::Wardrobe:
            return "Take least-stocked snack";
        case Scene::InteractionTarget::SnackSpace:
            return "Place snack in matching space";
        default:
            return nullptr;
        }
    }

    void RenderCrosshairPrompt(
        GLFWwindow* window,
        const Scene::InteractionHit& hit,
        bool cameraActive,
        int width,
        int height)
    {
        if (width <= 0 || height <= 0)
            return;

        std::string caption;
        std::string status;
        if (cameraActive)
        {
            caption = "Press E to return to player camera";
        }
        else if (hit.target == Scene::InteractionTarget::Customer)
        {
            caption = "Left-click: Accept  |  Right-click: Reject";
            float secondsRemaining = 0.0f;
            if (NPC::GetCustomerTimeRemaining(secondsRemaining) && Movement::ShowsInfoText())
            {
                char timerText[48] = {};
                std::snprintf(
                    timerText,
                    sizeof(timerText),
                    "Auto-reject in %d s",
                    static_cast<int>(std::ceil(secondsRemaining)));
                status = timerText;
            }

        }
        else if (
            hit.target == Scene::InteractionTarget::Wardrobe ||
            hit.target == Scene::InteractionTarget::SnackSpace)
        {
            caption = std::string("Left-click: ") +
                GetInteractionActionCaption(hit.target);
        }
        else if (hit.target != Scene::InteractionTarget::None)
        {
            const char* action = GetInteractionActionCaption(hit.target);
            caption = std::string("Left/right-click: ") + action;
        }

        if (caption.empty())
        {
            const float outlineHalfWidth = 4.0f / width;
            const float outlineHalfHeight = 4.0f / height;
            const float crosshairHalfWidth = 2.0f / width;
            const float crosshairHalfHeight = 2.0f / height;
            TextRendering_PrintRectangle(
                -outlineHalfWidth,
                -outlineHalfHeight,
                outlineHalfWidth,
                outlineHalfHeight,
                0.02f,
                0.02f,
                0.02f,
                1.0f);
            TextRendering_PrintRectangle(
                -crosshairHalfWidth,
                -crosshairHalfHeight,
                crosshairHalfWidth,
                crosshairHalfHeight,
                1.0f,
                1.0f,
                1.0f,
                1.0f);
            return;
        }

        const float pixelsToNdcX = 2.0f / width;
        const float pixelsToNdcY = 2.0f / height;
        const float radiusPixels = 20.0f;
        const float radiusX = radiusPixels * pixelsToNdcX;
        const float radiusY = radiusPixels * pixelsToNdcY;
        const float badgeOffsetX = 1.55f * radiusX;
        const char* buttonLabels[] = { "L", "R" };
        const float buttonPositions[] = { -badgeOffsetX, badgeOffsetX };
        const float lineHeight = TextRendering_LineHeight(window);
        for (size_t button = 0; button < 2; ++button)
        {
            TextRendering_PrintCircle(
                buttonPositions[button],
                0.0f,
                radiusX,
                radiusY,
                false,
                0.95f,
                0.95f,
                0.88f,
                1.0f,
                1.8f);
            const std::string label = buttonLabels[button];
            constexpr float buttonLabelScale = 1.5f;

            const float labelWidth =
                TextRendering_StringWidth(window, label, buttonLabelScale);

            TextRendering_PrintStringOutlined(
                window,
                label,
                buttonPositions[button] - 0.5f * labelWidth,
                -0.36f * lineHeight,
                buttonLabelScale,
                1.0f,
                1.0f,
                1.0f,
                1.0f,
                0.8f);
        }

        const float captionScale = 2.8f;
        const float captionWidth =
            TextRendering_StringWidth(window, caption, captionScale);
        const float statusWidth = status.empty()
            ? 0.0f
            : TextRendering_StringWidth(window, status, captionScale);
        const float captionLineHeight = captionScale * lineHeight;
        const float captionBaseline =
            -radiusY - 4.0f * pixelsToNdcY - captionLineHeight;

        const float statusLineHeight =
            status.empty() ? 0.0f : captionLineHeight;

        // Texto principal com contorno preto.
        TextRendering_PrintStringOutlined(
            window,
            caption,
            -0.5f * captionWidth,
            captionBaseline,
            captionScale,
            0.95f,
            0.95f,
            0.88f,
            1.0f,
            1.0f);

        // Temporizador, quando disponível.
        if (!status.empty()) {
            const float statusBaseline =
                captionBaseline - statusLineHeight;

            TextRendering_PrintStringOutlined(
                window,
                status,
                -0.5f * statusWidth,
                statusBaseline,
                captionScale,
                1.0f,
                0.78f,
                0.44f,
                1.0f,
                1.0f);
        }
    }

    void ResizeRenderTarget(RenderTarget& target, int width, int height)
    {
        if (target.framebuffer == 0)
        {
            glGenFramebuffers(1, &target.framebuffer);
            glGenFramebuffers(1, &target.maskFramebuffer);
            glGenTextures(1, &target.colorTexture);
            glGenTextures(1, &target.maskTexture);
            glGenRenderbuffers(1, &target.depthBuffer);
        }

        if (target.width == width && target.height == height)
            return;

        target.width = width;
        target.height = height;
        GLint previousActiveTexture = GL_TEXTURE0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
        glActiveTexture(GL_TEXTURE0);
        GLint previousTexture = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glBindTexture(GL_TEXTURE_2D, target.colorTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr);
        glBindTexture(GL_TEXTURE_2D, target.maskTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            nullptr);
        glBindTexture(GL_TEXTURE_2D, previousTexture);
        glActiveTexture(previousActiveTexture);

        glBindRenderbuffer(GL_RENDERBUFFER, target.depthBuffer);
        glRenderbufferStorage(
            GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);

        glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            target.colorTexture,
            0);
        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER,
            target.depthBuffer);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) !=
            GL_FRAMEBUFFER_COMPLETE)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            throw std::runtime_error(
                "Scene framebuffer is incomplete.");
        }

        glBindFramebuffer(GL_FRAMEBUFFER, target.maskFramebuffer);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            target.maskTexture,
            0);
        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER,
            GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER,
            target.depthBuffer);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) !=
            GL_FRAMEBUFFER_COMPLETE)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            throw std::runtime_error(
                "Interaction mask framebuffer is incomplete.");
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    Scene::InteractionHit GetCameraViewInteractionHit(
        const glm::vec3& cameraPosition,
        const glm::vec3& cameraFront,
        float maxDistance)
    {
        Scene::InteractionHit hit =
            Scene::GetInteractionHit(
                cameraPosition, cameraFront, maxDistance);
        if (hit.target != Scene::InteractionTarget::None)
            return hit;

        const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        const glm::vec3 cameraRight =
            glm::normalize(glm::cross(cameraFront, worldUp));
        const glm::vec3 cameraUp =
            glm::normalize(glm::cross(cameraRight, cameraFront));
        const float horizontalOffsets[] = { -0.25f, 0.0f, 0.25f };
        const float verticalOffsets[] = { -0.1f, 0.0f, 0.1f };
        float closestOffsetSquared =
            std::numeric_limits<float>::max();

        for (const float horizontalOffset : horizontalOffsets)
        {
            for (const float verticalOffset : verticalOffsets)
            {
                if (horizontalOffset == 0.0f && verticalOffset == 0.0f)
                    continue;

                const glm::vec3 rayDirection = glm::normalize(
                    cameraFront +
                    horizontalOffset * cameraRight +
                    verticalOffset * cameraUp);
                const Scene::InteractionHit candidate =
                    Scene::GetInteractionHit(
                        cameraPosition, rayDirection, maxDistance);
                const float offsetSquared =
                    horizontalOffset * horizontalOffset +
                    verticalOffset * verticalOffset;
                if (candidate.target != Scene::InteractionTarget::None &&
                    offsetSquared < closestOffsetSquared)
                {
                    hit = candidate;
                    closestOffsetSquared = offsetSquared;
                }
            }
        }

        return hit;
    }
}

int main(int argc, char* argv[])
{
    if (!glfwInit())
    {
        std::fprintf(stderr, "ERROR: glfwInit() failed.\n");
        std::exit(EXIT_FAILURE);
    }
    WindowCallbacks::InstallErrorHandler();

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* primaryMonitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* videoMode = primaryMonitor == nullptr
        ? nullptr
        : glfwGetVideoMode(primaryMonitor);
    if (videoMode == nullptr)
    {
        glfwTerminate();
        std::fprintf(stderr, "ERROR: primary monitor video mode unavailable.\n");
        std::exit(EXIT_FAILURE);
    }

    GLFWwindow* window = glfwCreateWindow(
        videoMode->width,
        videoMode->height,
        "INF01047 - Seu Cartao - Seu Nome",
        primaryMonitor,
        nullptr);
    if (window == nullptr)
    {
        glfwTerminate();
        std::fprintf(stderr, "ERROR: glfwCreateWindow() failed.\n");
        std::exit(EXIT_FAILURE);
    }
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    ShaderProgram::Program shaderProgram;
    WindowCallbacks::Context callbackContext(shaderProgram);
    WindowCallbacks::Install(window, callbackContext);
    glfwSetCursorPosCallback(window, Movement::CursorPosCallback);
    Movement::SetMouseLookEnabled(false);

    glfwMakeContextCurrent(window);
    gladLoadGLLoader(
        reinterpret_cast<GLADloadproc>(glfwGetProcAddress));
    PlayerHitbox::Update(Movement::GetCameraPosition());

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    callbackContext.screenRatio =
        framebufferHeight == 0
        ? 1.0f
        : static_cast<float>(framebufferWidth) / framebufferHeight;

    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* glVersion = glGetString(GL_VERSION);
    const GLubyte* glslVersion = glGetString(GL_SHADING_LANGUAGE_VERSION);
    std::printf(
        "GPU: %s, %s, OpenGL %s, GLSL %s\n",
        vendor,
        renderer,
        glVersion,
        glslVersion);

    ShaderProgram::Reload(shaderProgram);
    const InteractionMaskProgram interactionMaskProgram =
        CreateInteractionMaskProgram();
    const InteractionCompositeProgram interactionCompositeProgram =
        CreateInteractionCompositeProgram();
    GLuint interactionCompositeVertexArray = 0;
    glGenVertexArrays(1, &interactionCompositeVertexArray);
    const GLuint textureImage0 = Scene::LoadTextureImage(
        ProjectPaths::Resolve("data/red_brick_diff_1k.jpg").c_str(),
        GL_CLAMP_TO_EDGE,
        0);
    Scene::LoadTextureImage(
        ProjectPaths::Resolve("data/rocky_terrain_02_diff_1k.jpg").c_str(),
        GL_CLAMP_TO_EDGE,
        1);
    Scene::LoadTextureImage(
        ProjectPaths::Resolve("data/floor_tiles_06_diff_4k.jpg").c_str(),
        GL_REPEAT,
        2);

    const std::string sceneInstancesPath =
        ProjectPaths::Resolve("data/scene_instances.txt");
    Scene::LoadObjectInstances(sceneInstancesPath.c_str());
    const std::string architecturePath =
        ProjectPaths::Resolve("data/architecture.obj");
    const float cementStartZ = [&architecturePath]()
    {
        const Scene::ObjModel architectureModel =
            Scene::LoadModel(architecturePath.c_str(), "data");
        return Scene::FindNearFloorEdgeZ(
            architectureModel,
            "Cement",
            Movement::GetCameraPosition().z);
    }();
    const std::string entryDoorBarrierPath =
        ProjectPaths::Resolve("data/entry_door_barrier.obj");
    Scene::LoadModel(entryDoorBarrierPath.c_str(), "data");
    const std::string windowGlassPath =
        ProjectPaths::Resolve("data/window_glass.obj");
    Scene::LoadModel(windowGlassPath.c_str(), "data");
    const Scene::Bounds idCardBounds = Scene::GetIdCardBounds();
    const IdCardFields idCardFields = LoadIdCardFields();
    const glm::vec3 pcCameraPosition = PC_CAMERA_POSITION;
    const glm::vec3 computerPosition =
        Scene::GetSceneObjectCenter("Computer");
    const glm::vec3 pcCameraDirection =
        computerPosition - pcCameraPosition;
    const float pcCameraDirectionLength =
        glm::length(pcCameraDirection);
    if (pcCameraDirectionLength <= 1e-6f)
    {
        throw std::runtime_error(
            "Pc_cam and Computer centers must be different.");
    }
    const glm::vec3 pcCameraFront =
        pcCameraDirection / pcCameraDirectionLength;
    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    glm::vec3 pcCameraUp =
        worldUp - glm::dot(worldUp, pcCameraFront) * pcCameraFront;
    if (glm::length(pcCameraUp) <= 1e-6f)
    {
        const glm::vec3 fallbackUp(1.0f, 0.0f, 0.0f);
        pcCameraUp =
            fallbackUp -
            glm::dot(fallbackUp, pcCameraFront) * pcCameraFront;
    }
    pcCameraUp = glm::normalize(pcCameraUp);
    const glm::vec3 pcCameraRight =
        glm::normalize(glm::cross(pcCameraFront, pcCameraUp));
    const Scene::Bounds computerScreenBounds =
        Scene::GetComputerScreenBounds();
    const ShaderProgram::Uniforms& uniforms = shaderProgram.uniforms;
    const NPC::RenderContext npcRenderContext = {
        uniforms.model,
        uniforms.objectId,
        uniforms.bboxMin,
        uniforms.bboxMax,
        uniforms.materialColor,
        uniforms.materialSpecular,
        uniforms.shininess,
        uniforms.opacity,
        uniforms.hasEmissiveTexture,
        uniforms.shadowReceiver,
        uniforms.fogDensity,
        MaterialColorObjectId,
        FogDensity
    };
    NPC::Initialize(
        Scene::GetSceneObjectCenter("NPC_starting_point_yard.001"),
        Scene::GetSceneObjectCenter("NPC_starting_point_yard"),
        Scene::GetSceneObjectCenter("NPC_starting_point_corridor.001"),
        Scene::GetSceneObjectCenter("NPC_starting_point_corridor"),
        Scene::GetSceneObjectCenter("NPC_endpoint"),
        npcRenderContext);
    std::string ModelNames;
    glm::vec3 pointLightPositions[ShaderProgram::PointLightCount] = {};
    const char* gasLightObjectNames[ShaderProgram::PointLightCount] = {
        "GasstationLight_LOW",
        "GasstationLight_LOW.001"
    };
    for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
    {
        const Scene::Bounds bounds =
            Scene::GetObjectBounds(gasLightObjectNames[light]);
        pointLightPositions[light] = glm::vec3(
            (bounds.min.x + bounds.max.x) * 0.5f,
            bounds.min.y - 1.0f,
            (bounds.min.z + bounds.max.z) * 0.5f);
    }

    ShadowMapping::Resources shadowResources;
    ShadowMapping::Initialize(shadowResources);
    const float yardGrassBoundaryX =
        Scene::GetObjectBounds("Grass").min.x;
    Scene::PrintVirtualObjectPosition("NPC_starting_point_corridor");
    Scene::PrintVirtualObjectPosition("NPC_endpoint");
    Scene::PrintVirtualObjectPosition("NPC_starting_point_yard");
    Scene::PrintVirtualObjectPosition("Pc_cam");

    if (argc > 1)
        Scene::LoadModel(argv[1]);

    TextRendering_Init();
    const ComputerInterfaceRenderer computerInterfaceRenderer =
        CreateComputerInterfaceRenderer();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    ShadowMapping::Render(shadowResources, pointLightPositions);
    
    RenderTarget renderTarget = {};
    std::fprintf(
        stdout,
        "Rendering mode: shadows, half resolution (B cycles modes)\n");

    float previousFrameTime = static_cast<float>(glfwGetTime());
    float gameplayElapsedTime = 0.0f;
    while (!glfwWindowShouldClose(window))
    {
        if (callbackContext.playRequested)
        {
            callbackContext.playRequested = false;
            callbackContext.mainMenuActive = false;
            callbackContext.winScreenActive = false;
            callbackContext.gameOverScreenActive = false;
            callbackContext.gameOverCause = "";
            callbackContext.securityCameraActive = false;
            callbackContext.pcCameraActive = false;
            callbackContext.pcCameraPitchDegrees = -6.0f;
            callbackContext.computerInterfaceButton =
                WindowCallbacks::ComputerInterfaceButton::None;
            callbackContext.computerInterfaceShowingInfo = false;
            callbackContext.cameraExitKeyDown = false;

            Scene::ResetInteractiveState();
            NPC::ResetForNewGame();
            WindowThreat::Reset();
            callbackContext.customerWaitDuration =
                NPC::GetSelectedCustomerWaitDuration();
            Movement::ResetForNewGame();
            Movement::SetMouseLookEnabled(true);
            PlayerHitbox::Update(Movement::GetCameraPosition());
            WindowBehaviour::Reset();
            callbackContext.shadowMapsDirty = true;
            gameplayElapsedTime = 0.0f;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
            previousFrameTime = static_cast<float>(glfwGetTime());
        }

        if (callbackContext.mainMenuActive)
        {
            MainMenu::Render(window);
            glfwSwapBuffers(window);
            glfwPollEvents();
            previousFrameTime = static_cast<float>(glfwGetTime());
            continue;
        }

        if (callbackContext.winScreenActive)
        {
            WinScreen::Render(window);
            glfwSwapBuffers(window);
            glfwPollEvents();
            previousFrameTime = static_cast<float>(glfwGetTime());
            continue;
        }

        if (callbackContext.gameOverScreenActive)
        {
            GameOverScreen::Render(window, true, callbackContext.gameOverCause);
            glfwSwapBuffers(window);
            glfwPollEvents();
            previousFrameTime = static_cast<float>(glfwGetTime());
            continue;
        }

        if (callbackContext.shadowMapsDirty)
        {
            ShadowMapping::Render(shadowResources, pointLightPositions);
            callbackContext.shadowMapsDirty = false;
        }

        const float currentFrameTime = static_cast<float>(glfwGetTime());
        const float deltaTime =
            std::min(currentFrameTime - previousFrameTime, 0.1f);
        previousFrameTime = currentFrameTime;
        gameplayElapsedTime += deltaTime;

        WindowBehaviour::Update(
            deltaTime, Scene::AreFrontWindowsOpen());
        WindowThreat::Update(
            deltaTime, Scene::AreFrontWindowsOpen());
        NPC::Update(deltaTime);
        Jumpscare::Update(deltaTime);
        {
            const char* gameOverCause = nullptr;
            if (NPC::IsMonsterCaughtPlayer())
                gameOverCause = GAME_OVER_CAUSE_MONSTER;
            else if (NPC::IsGoodNpcRejected())
                gameOverCause = GAME_OVER_CAUSE_NPC_REJECTED;
            else if (WindowBehaviour::ShouldCloseGame())
                gameOverCause = GAME_OVER_CAUSE_WINDOW_CLOSED;
            else if (WindowThreat::ShouldCloseGame())
                gameOverCause = GAME_OVER_CAUSE_WINDOW_MONSTER;

            if (gameOverCause != nullptr)
            {
                callbackContext.gameOverScreenActive = true;
                callbackContext.gameOverCause = gameOverCause;
                callbackContext.securityCameraActive = false;
                callbackContext.pcCameraActive = false;
                callbackContext.computerInterfaceButton =
                    WindowCallbacks::ComputerInterfaceButton::None;
                callbackContext.computerInterfaceShowingInfo = false;
                callbackContext.cameraExitKeyDown = false;
                Movement::SetMouseLookEnabled(false);
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                GameOverScreen::Render(window, true, callbackContext.gameOverCause);
                glfwSwapBuffers(window);
                glfwPollEvents();
                previousFrameTime = static_cast<float>(glfwGetTime());
                continue;
            }
        }
        constexpr float WIN_TIME_SECONDS = 120.0f;
        if (gameplayElapsedTime >= WIN_TIME_SECONDS)
        {
            callbackContext.winScreenActive = true;
            callbackContext.securityCameraActive = false;
            callbackContext.pcCameraActive = false;
            callbackContext.computerInterfaceButton =
                WindowCallbacks::ComputerInterfaceButton::None;
            callbackContext.computerInterfaceShowingInfo = false;
            callbackContext.cameraExitKeyDown = false;
            Movement::SetMouseLookEnabled(false);
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            GameOverScreen::Render(window, false, "");
            glfwSwapBuffers(window);
            glfwPollEvents();
            previousFrameTime = static_cast<float>(glfwGetTime());
            continue;
        }
        const bool cameraViewActive =
            callbackContext.securityCameraActive ||
            callbackContext.pcCameraActive;
        if (!cameraViewActive && !callbackContext.cameraExitKeyDown)
        {
            Movement::UpdateCamera(window, deltaTime);
            PlayerHitbox::Update(Movement::GetCameraPosition());
        }
        const glm::vec3 cameraPosition =
            callbackContext.securityCameraActive
            ? CorridorCameraPosition
            : callbackContext.pcCameraActive
                ? pcCameraPosition
                : Movement::GetCameraPosition();
        const glm::mat3 pcCameraPitchRotation = glm::mat3(glm::rotate(
            glm::mat4(1.0f),
            glm::radians(callbackContext.pcCameraPitchDegrees),
            pcCameraRight));
        const glm::vec3 adjustedPcCameraFront = glm::normalize(
            pcCameraPitchRotation * pcCameraFront);
        const glm::vec3 adjustedPcCameraUp = glm::normalize(
            pcCameraPitchRotation * pcCameraUp);
        const glm::vec3 cameraFront =
            callbackContext.securityCameraActive
            ? glm::normalize(
                CorridorCameraWallEdgeTarget - CorridorCameraPosition)
            : callbackContext.pcCameraActive
                ? adjustedPcCameraFront
                : Movement::GetCameraFront();
        const float interactionDistance =
            callbackContext.securityCameraActive
            ? 20.0f
            : 2.5f * PlayerHitbox::Get().radii.y;
        const Scene::InteractionHit interactionHit =
            callbackContext.securityCameraActive
            ? GetCameraViewInteractionHit(
                cameraPosition, cameraFront, interactionDistance)
            : callbackContext.pcCameraActive
                ? Scene::InteractionHit{}
                : Scene::GetInteractionHit(
                    cameraPosition, cameraFront, interactionDistance);
        int outputWidth = 0;
        int outputHeight = 0;
        glfwGetFramebufferSize(window, &outputWidth, &outputHeight);
        const WindowCallbacks::RenderMode renderMode =
            callbackContext.renderMode;
        const bool shadowsEnabled =
            renderMode == WindowCallbacks::RenderMode::ShadowsFullResolution ||
            renderMode == WindowCallbacks::RenderMode::ShadowsReducedResolution;
        const bool reducedResolution =
            renderMode ==
                WindowCallbacks::RenderMode::NoShadowsReducedResolution ||
            renderMode ==
                WindowCallbacks::RenderMode::ShadowsReducedResolution;
        const int renderWidth = std::max(
            reducedResolution ? outputWidth / 2 : outputWidth, 1);
        const int renderHeight = std::max(
            reducedResolution ? outputHeight / 2 : outputHeight, 1);

        ResizeRenderTarget(renderTarget, renderWidth, renderHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, renderTarget.framebuffer);
        glViewport(0, 0, renderWidth, renderHeight);

        const float inverseGamma = 1.0f / 2.2f;
        glClearColor(
            std::pow(FogColor.r, inverseGamma),
            std::pow(FogColor.g, inverseGamma),
            std::pow(FogColor.b, inverseGamma),
            1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram.id);
        glUniform1i(uniforms.shadowsEnabled, shadowsEnabled ? 1 : 0);
        glUniform1i(
            uniforms.securityCameraActive,
            callbackContext.securityCameraActive ? 1 : 0);

        const glm::vec3 cameraUp =
            callbackContext.pcCameraActive ? adjustedPcCameraUp : worldUp;
        const glm::mat4 view = glm::lookAt(
            cameraPosition,
            cameraPosition + cameraFront,
            cameraUp);
        const float nearPlane = -0.1f;
        const float farPlane = -100.0f;
        glm::mat4 projection;
        if (cameraViewActive ||
            Movement::UsesPerspectiveProjection())
        {
            const float fieldOfView = 3.141592f / 3.0f;
            projection = Matrix_Perspective(
                fieldOfView,
                WindowCallbacks::GetScreenRatio(callbackContext),
                nearPlane,
                farPlane);
        }
        else
        {
            const float top =
                1.5f * Movement::GetCameraDistance() / 2.5f;
            const float bottom = -top;
            const float right =
                top * WindowCallbacks::GetScreenRatio(callbackContext);
            const float left = -right;
            projection = Matrix_Orthographic(
                left, right, bottom, top, nearPlane, farPlane);
        }

        NPC::StudentInfo sourceStudentInfo;
        NPC::StudentInfo presentedStudentInfo;
        const bool hasStudentInfo =
            NPC::GetStudentInfo(sourceStudentInfo, presentedStudentInfo);
        const bool idCardVisible =
            callbackContext.pcCameraActive && hasStudentInfo;
        const glm::mat4 idCardModel = idCardVisible
            ? GetCameraRelativeIdCardModel(view, idCardBounds)
            : glm::mat4(1.0f);
        if (callbackContext.pcCameraActive)
        {
            callbackContext.computerInterfaceButton =
                GetComputerInterfaceButton(
                    window,
                    computerScreenBounds,
                    cameraPosition,
                    view,
                    projection,
                    callbackContext.computerInterfaceShowingInfo);
        }
        else
        {
            callbackContext.computerInterfaceButton =
                WindowCallbacks::ComputerInterfaceButton::None;
        }

        glUniformMatrix4fv(
            uniforms.view, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(
            uniforms.projection, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3f(
            uniforms.defaultLightDirection, 0.4f, 1.0f, 0.25f);
        glUniform3f(
            uniforms.defaultLightColor, 0.035f, 0.04f, 0.055f);
        for (int light = 0; light < ShaderProgram::PointLightCount; ++light)
        {
            const glm::vec3& position = pointLightPositions[light];
            glUniform3f(
                uniforms.pointLightPositions[light],
                position.x,
                position.y,
                position.z);
        }
        glUniform3f(uniforms.pointLightColor, 1.0f, 0.88f, 0.72f);
        glUniform1f(uniforms.pointLightIntensity, 4.0f);
        glUniform1f(uniforms.fogCementStartZ, cementStartZ);
        glUniform1f(uniforms.fogYardBoundaryX, yardGrassBoundaryX);
        glUniform1f(uniforms.fogStartOffset, FogStartOffset);
        glUniform1f(uniforms.fogEndDistance, FogEndDistance);
        glUniform1f(uniforms.fogDensity, FogDensity);
        glUniform3f(
            uniforms.fogColor,
            FogColor.r,
            FogColor.g,
            FogColor.b);
        ShadowMapping::BindForSceneRendering(shadowResources, uniforms);

        Scene::Render(uniforms, textureImage0);
        if (idCardVisible)
            Scene::RenderIdCard(idCardModel, uniforms);
        if (callbackContext.pcCameraActive)
        {
            RenderComputerInterface(
                computerInterfaceRenderer,
                computerScreenBounds,
                view,
                projection,
                callbackContext.computerInterfaceShowingInfo,
                callbackContext.computerInterfaceButton);
            glUseProgram(shaderProgram.id);
        }
        if (!cameraViewActive)
            Scene::RenderHeldSnack(view, uniforms);
        NPC::Draw();
        // Render the regular NPC using its current hitbox.
    PlayerHitbox::EllipsoidShape npcHitbox;

    if (NPC::GetHitbox(npcHitbox))
    {    
        NPC::CharacterType characterType;

        if (NPC::GetCharacterType(characterType) &&
            characterType == NPC::CharacterType::Monster)
        {
            ModelNames = "Monster_NPC";
        }
        else
        {
        ModelNames = "Female_NPC";
        }

        glm::vec3 npcDirection;
        float npcRotationY = 0.0f;
        if (NPC::GetFacingDirection(npcDirection))
        {
            npcRotationY =
                std::atan2(npcDirection.x, npcDirection.z) +
                glm::radians(NpcModelHeadingOffsetDegrees);
        }

        Scene::RenderNpcModel(
            npcHitbox.center,
            npcHitbox.radii * 2.0f,
            uniforms,
            textureImage0,
            ModelNames,
            npcRotationY);
}
        glm::vec3 windowMonsterFloorPosition;
        if (WindowThreat::GetMonsterPosition(windowMonsterFloorPosition))
        {   
            const int windowOffset = 1;
            windowMonsterFloorPosition.y += npcHitbox.radii.y + windowOffset;
            windowMonsterFloorPosition.z -= 0.5f;
            Scene::RenderNpcModel(
                windowMonsterFloorPosition,
                glm::vec3(1.0f, 2.0f, 1.0f),
                uniforms,
                textureImage0,
                "Monster_NPC",
                glm::radians(WindowMonsterRotationYDegrees));

        }
        Scene::RenderTransparent(view, uniforms, textureImage0);
        if (!cameraViewActive)
        {
            RenderInteractionMask(
                interactionHit,
                renderTarget.maskFramebuffer,
                interactionMaskProgram,
                view,
                projection,
                renderWidth,
                renderHeight);
        }
        if (outputWidth > 0 && outputHeight > 0)
        {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, renderTarget.framebuffer);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glBlitFramebuffer(
                0,
                0,
                renderWidth,
                renderHeight,
                0,
                0,
                outputWidth,
                outputHeight,
                GL_COLOR_BUFFER_BIT,
                reducedResolution ? GL_LINEAR : GL_NEAREST);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, outputWidth, outputHeight);
        if (callbackContext.pcCameraActive)
        {
            RenderComputerInterfaceLabels(
                window,
                computerScreenBounds,
                view,
                projection,
                callbackContext.computerInterfaceShowingInfo,
                hasStudentInfo,
                sourceStudentInfo);
        }
        if (idCardVisible)
        {
            RenderIdCardInfo(
                window,
                idCardBounds,
                idCardModel,
                view,
                projection,
                idCardFields,
                presentedStudentInfo);
        }
        if (!cameraViewActive &&
            interactionHit.target != Scene::InteractionTarget::None)
        {
            CompositeInteractionOutline(
                interactionCompositeVertexArray,
                renderTarget.maskTexture,
                interactionCompositeProgram,
                outputWidth,
                outputHeight);
        }
        if (Movement::ShowsInfoText())
        {
            if (hasStudentInfo)
            {
                NPC::CharacterType characterType;
                if (NPC::GetCharacterType(characterType))
                {
                    const char* typeName =
                        characterType == NPC::CharacterType::GoodNpc
                        ? "Good NPC"
                        : "Doppelganger";
                    DebugDisplay::ShowNpcStudentInfo(
                        window,
                        typeName,
                        presentedStudentInfo.name,
                        presentedStudentInfo.card,
                        presentedStudentInfo.course);
                }
            }

            DebugDisplay::ShowWindowClosedTimerBar(
                window,
                WindowBehaviour::GetClosedDuration(),
                WindowBehaviour::GetClosedDurationLimit());
            DebugDisplay::ShowKeyPressInfo(
                window,
                "Customer wait time: %.0f seconds",
                callbackContext.customerWaitDuration);
            const NPC::CustomerCounters customerCounters =
                NPC::GetCustomerCounters();
            DebugDisplay::ShowCustomerCounters(
                window,
                customerCounters.goodNpcAccepted,
                customerCounters.goodNpcRejected,
                customerCounters.doppelgangerAccepted,
                customerCounters.doppelgangerRejected);
            DebugDisplay::ShowFramesPerSecond(window);
        }

        RenderCrosshairPrompt(
            window,
            interactionHit,
            cameraViewActive,
            outputWidth,
            outputHeight);
        Jumpscare::Render();
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    if (renderTarget.framebuffer != 0)
    {
        glDeleteFramebuffers(1, &renderTarget.framebuffer);
        glDeleteFramebuffers(1, &renderTarget.maskFramebuffer);
        glDeleteTextures(1, &renderTarget.colorTexture);
        glDeleteTextures(1, &renderTarget.maskTexture);
        glDeleteRenderbuffers(1, &renderTarget.depthBuffer);
    }
    glDeleteProgram(interactionMaskProgram.id);
    glDeleteProgram(interactionCompositeProgram.id);
    glDeleteProgram(computerInterfaceRenderer.id);
    glDeleteBuffers(1, &computerInterfaceRenderer.vertexBuffer);
    glDeleteVertexArrays(1, &computerInterfaceRenderer.vertexArray);
    glDeleteVertexArrays(1, &interactionCompositeVertexArray);
    glfwTerminate();
    return 0;
}
