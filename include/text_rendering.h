#ifndef TEXT_RENDERING_H
#define TEXT_RENDERING_H

#include <string>

#include <GLFW/glfw3.h>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

void TextRendering_Init();
float TextRendering_LineHeight(GLFWwindow* window);
float TextRendering_CharWidth(GLFWwindow* window);
float TextRendering_StringWidth(
    GLFWwindow* window,
    const std::string& text,
    float scale);
void TextRendering_PrintString(
    GLFWwindow* window,
    const std::string& str,
    float x,
    float y,
    float scale);
void TextRendering_PrintStringColored(
    GLFWwindow* window,
    const std::string& str,
    float x,
    float y,
    float scale,
    float red,
    float green,
    float blue,
    float opacity);
void TextRendering_PrintRectangle(
    float left,
    float bottom,
    float right,
    float top,
    float red,
    float green,
    float blue,
    float opacity);
void TextRendering_PrintCircle(
    float centerX,
    float centerY,
    float radiusX,
    float radiusY,
    bool filled,
    float red,
    float green,
    float blue,
    float opacity,
    float outlineThickness);
void TextRendering_PrintMatrix(
    GLFWwindow* window,
    glm::mat4 matrix,
    float x,
    float y,
    float scale);
void TextRendering_PrintVector(
    GLFWwindow* window,
    glm::vec4 vector,
    float x,
    float y,
    float scale);
void TextRendering_PrintMatrixVectorProduct(
    GLFWwindow* window,
    glm::mat4 matrix,
    glm::vec4 vector,
    float x,
    float y,
    float scale);
void TextRendering_PrintMatrixVectorProductMoreDigits(
    GLFWwindow* window,
    glm::mat4 matrix,
    glm::vec4 vector,
    float x,
    float y,
    float scale);
void TextRendering_PrintMatrixVectorProductDivW(
    GLFWwindow* window,
    glm::mat4 matrix,
    glm::vec4 vector,
    float x,
    float y,
    float scale);
void TextRendering_PrintStringOutlined(
    GLFWwindow* window,
    const std::string& str,
    float x,
    float y,
    float scale,
    float red,
    float green,
    float blue,
    float opacity,
    float outlineThickness = 1.0f);

#endif
