// Based on http://hamelot.io/visualization/opengl-text-without-any-external-libraries/
//   and on https://github.com/rougier/freetype-gl
#include <cmath>
#include <string>
#include <vector>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include "shader_program.h"
#include "text_rendering.h"
#include "utils.h"
#include "dejavufont.h"

const GLchar* const textvertexshader_source = ""
"#version 330\n"
"layout (location = 0) in vec4 position;\n"
"out vec2 texCoords;\n"
"void main()\n"
"{\n"
    "gl_Position = vec4(position.xy, 0, 1);\n"
    "texCoords = position.zw;\n"
"}\n"
"\0";

const GLchar* const textfragmentshader_source = ""
"#version 330\n"
"uniform sampler2D tex;\n"
"uniform vec4 textColor;\n"
"uniform int solidColor;\n"
"in vec2 texCoords;\n"
"out vec4 fragColor;\n"
"void main()\n"
"{\n"
    "if (solidColor != 0)\n"
    "    fragColor = textColor;\n"
    "else\n"
    "    fragColor = vec4(textColor.rgb, textColor.a * texture(tex, texCoords).r);\n"
"}\n"
"\0";

void TextRendering_LoadShader(const GLchar* const shader_string, GLuint shader_id)
{
    // Define o código do shader, contido na string "shader_string"
    glShaderSource(shader_id, 1, &shader_string, NULL);

    // Compila o código do shader (em tempo de execução)
    glCompileShader(shader_id);

    // Verificamos se ocorreu algum erro ou "warning" durante a compilação
    GLint compiled_ok;
    glGetShaderiv(shader_id, GL_COMPILE_STATUS, &compiled_ok);

    GLint log_length = 0;
    glGetShaderiv(shader_id, GL_INFO_LOG_LENGTH, &log_length);

    // Alocamos memória para guardar o log de compilação.
    // A chamada "new" em C++ é equivalente ao "malloc()" do C.
    GLchar* log = new GLchar[log_length];
    glGetShaderInfoLog(shader_id, log_length, &log_length, log);

    // Imprime no terminal qualquer erro ou "warning" de compilação
    if ( log_length != 0 )
    {
        std::string  output;

        if ( !compiled_ok )
        {
            output += "ERROR: OpenGL compilation failed.\n";
            output += "== Start of compilation log\n";
            output += log;
            output += "== End of compilation log\n";
        }
        else
        {
            output += "ERROR: OpenGL compilation failed.\n";
            output += "== Start of compilation log\n";
            output += log;
            output += "== End of compilation log\n";
        }

        fprintf(stderr, "%s", output.c_str());
    }

    // A chamada "delete" em C++ é equivalente ao "free()" do C
    delete [] log;
}

GLuint textVAO;
GLuint textVBO;
GLuint textprogram_id;
GLuint texttexture_id;
GLint textColorUniform;
GLint solidColorUniform;

namespace
{
    uint32_t DecodeUtf8Codepoint(const std::string& text, size_t& offset)
    {
        const size_t start = offset;
        const unsigned char first =
            static_cast<unsigned char>(text[offset++]);
        if (first < 0x80)
            return first;

        size_t continuationCount = 0;
        uint32_t codepoint = 0;
        if ((first & 0xE0) == 0xC0)
        {
            continuationCount = 1;
            codepoint = first & 0x1F;
        }
        else if ((first & 0xF0) == 0xE0)
        {
            continuationCount = 2;
            codepoint = first & 0x0F;
        }
        else if ((first & 0xF8) == 0xF0)
        {
            continuationCount = 3;
            codepoint = first & 0x07;
        }
        else
        {
            return '?';
        }

        if (start + continuationCount >= text.size())
            return '?';

        for (size_t index = 0; index < continuationCount; ++index)
        {
            const unsigned char continuation =
                static_cast<unsigned char>(text[offset]);
            if ((continuation & 0xC0) != 0x80)
            {
                offset = start + 1;
                return '?';
            }
            codepoint =
                (codepoint << 6) | static_cast<uint32_t>(continuation & 0x3F);
            ++offset;
        }

        return codepoint;
    }

    uint32_t GetFontCodepoint(uint32_t codepoint)
    {
        switch (codepoint)
        {
        case 0x00C0: case 0x00C1: case 0x00C2: case 0x00C3: case 0x00C4:
        case 0x00E0: case 0x00E1: case 0x00E2: case 0x00E3: case 0x00E4:
            return codepoint < 0x00E0 ? 'A' : 'a';
        case 0x00C7:
            return 'C';
        case 0x00E7:
            return 'c';
        case 0x00C8: case 0x00C9: case 0x00CA: case 0x00CB:
        case 0x00E8: case 0x00E9: case 0x00EA: case 0x00EB:
            return codepoint < 0x00E0 ? 'E' : 'e';
        case 0x00CC: case 0x00CD: case 0x00CE: case 0x00CF:
        case 0x00EC: case 0x00ED: case 0x00EE: case 0x00EF:
            return codepoint < 0x00E0 ? 'I' : 'i';
        case 0x00D1:
            return 'N';
        case 0x00F1:
            return 'n';
        case 0x00D2: case 0x00D3: case 0x00D4: case 0x00D5: case 0x00D6:
        case 0x00F2: case 0x00F3: case 0x00F4: case 0x00F5: case 0x00F6:
            return codepoint < 0x00E0 ? 'O' : 'o';
        case 0x00D9: case 0x00DA: case 0x00DB: case 0x00DC:
        case 0x00F9: case 0x00FA: case 0x00FB: case 0x00FC:
            return codepoint < 0x00E0 ? 'U' : 'u';
        case 0x00DD:
            return 'Y';
        case 0x00FD: case 0x00FF:
            return 'y';
        default:
            return codepoint;
        }
    }

    texture_glyph_t* FindTextGlyph(uint32_t codepoint)
    {
        const uint32_t fontCodepoint = GetFontCodepoint(codepoint);
        for (size_t index = 0; index < dejavufont.glyphs_count; ++index)
        {
            if (dejavufont.glyphs[index].codepoint == fontCodepoint)
                return &dejavufont.glyphs[index];
        }
        return 0;
    }
}

void TextRendering_Init()
{
    GLuint sampler;

    glGenBuffers(1, &textVBO);
    glGenVertexArrays(1, &textVAO);
    glGenTextures(1, &texttexture_id);
    glGenSamplers(1, &sampler);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glCheckError();

    GLuint textvertexshader_id = glCreateShader(GL_VERTEX_SHADER);
    TextRendering_LoadShader(textvertexshader_source, textvertexshader_id);
    glCheckError();

    GLuint textfragmentshader_id = glCreateShader(GL_FRAGMENT_SHADER);
    TextRendering_LoadShader(textfragmentshader_source, textfragmentshader_id);
    glCheckError();

    textprogram_id = ShaderProgram::CreateGpuProgram(
        textvertexshader_id, textfragmentshader_id);
    glLinkProgram(textprogram_id);
    glCheckError();

    GLuint texttex_uniform;
    texttex_uniform = glGetUniformLocation(textprogram_id, "tex");
    textColorUniform = glGetUniformLocation(textprogram_id, "textColor");
    solidColorUniform = glGetUniformLocation(textprogram_id, "solidColor");
    glCheckError();

    GLuint textureunit = 31;
    glActiveTexture(GL_TEXTURE0 + textureunit);
    glBindTexture(GL_TEXTURE_2D, texttexture_id);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_R8,
        static_cast<GLsizei>(dejavufont.tex_width),
        static_cast<GLsizei>(dejavufont.tex_height),
        0,
        GL_RED,
        GL_UNSIGNED_BYTE,
        dejavufont.tex_data);
    glBindSampler(textureunit, sampler);
    glCheckError();

    glBindVertexArray(textVAO);

    glBindBuffer(GL_ARRAY_BUFFER, textVBO);
    glBufferData(GL_ARRAY_BUFFER, 24 * sizeof(float), NULL, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(0);
    glCheckError();

    glUseProgram(textprogram_id);
    glUniform1i(texttex_uniform, textureunit);
    glUseProgram(0);
    glCheckError();

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    glCheckError();
}

float textscale = 1.5f;

void TextRendering_PrintString(
    GLFWwindow* window,
    const std::string& str,
    float x,
    float y,
    float scale = 1.0f)
{
    TextRendering_PrintStringColored(
        window, str, x, y, scale, 0.0f, 0.0f, 0.0f, 1.0f);
}

void TextRendering_PrintStringColored(
    GLFWwindow* window,
    const std::string& str,
    float x,
    float y,
    float scale,
    float red,
    float green,
    float blue,
    float opacity)
{
    scale *= textscale;
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    float sx = scale / width;
    float sy = scale / height;

    for (size_t i = 0; i < str.size();)
    {
        const uint32_t codepoint = DecodeUtf8Codepoint(str, i);
        texture_glyph_t* glyph = FindTextGlyph(codepoint);
        if (!glyph) {
            continue;
        }
        x += glyph->kerning[0].kerning;
        float x0 = (float) (x + glyph->offset_x * sx);
        float y0 = (float) (y + glyph->offset_y * sy);
        float x1 = (float) (x0 + glyph->width * sx);
        float y1 = (float) (y0 - glyph->height * sy);

        float s0 = glyph->s0 - 0.5f/dejavufont.tex_width;
        float t0 = glyph->t0 - 0.5f/dejavufont.tex_height;
        float s1 = glyph->s1 - 0.5f/dejavufont.tex_width;
        float t1 = glyph->t1 - 0.5f/dejavufont.tex_height;

        struct {float x, y, s, t;} data[6] = {
            { x0, y0, s0, t0 },
            { x0, y1, s0, t1 },
            { x1, y1, s1, t1 },
            { x0, y0, s0, t0 },
            { x1, y1, s1, t1 },
            { x1, y0, s1, t0 }
        };

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDepthFunc(GL_ALWAYS);
        glBindBuffer(GL_ARRAY_BUFFER, textVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, 24 * sizeof(float), data);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glUseProgram(textprogram_id);
        glUniform1i(solidColorUniform, GL_FALSE);
        glUniform4f(textColorUniform, red, green, blue, opacity);
        glBindVertexArray(textVAO);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        glBindVertexArray(0);
        glUseProgram(0);
        glDepthFunc(GL_LESS);

        glDisable(GL_BLEND);

        x += (glyph->advance_x * sx);
    }
}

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
    float outlineThickness)
{
    int width, height;
    glfwGetWindowSize(window, &width, &height);

    if (width == 0 || height == 0)
        return;

    // Considera a escala global e a escala específica do texto.
    const float effectiveScale = scale * textscale;

    // Deslocamento proporcional ao tamanho dos glifos.
    const float offsetX =
        outlineThickness * effectiveScale / width;

    const float offsetY =
        outlineThickness * effectiveScale / height;

    // O contorno é desenhado em oito direções.
    const float offsets[8][2] = {
        {-offsetX,  0.0f},
        { offsetX,  0.0f},
        { 0.0f, -offsetY},
        { 0.0f,  offsetY},
        {-offsetX, -offsetY},
        {-offsetX,  offsetY},
        { offsetX, -offsetY},
        { offsetX,  offsetY}
    };

    // Desenha primeiro o contorno preto.
    for (const auto& offset : offsets)
    {
        TextRendering_PrintStringColored(
            window,
            str,
            x + offset[0],
            y + offset[1],
            scale,
            0.0f,
            0.0f,
            0.0f,
            opacity);
    }

    // Desenha o texto original por cima.
    TextRendering_PrintStringColored(
        window,
        str,
        x,
        y,
        scale,
        red,
        green,
        blue,
        opacity);
}

float TextRendering_StringWidth(
    GLFWwindow* window,
    const std::string& text,
    float scale)
{
    int width = 0;
    int height = 0;
    glfwGetWindowSize(window, &width, &height);
    if (width == 0 || height == 0)
        return 0.0f;

    const float sx = scale * textscale / width;
    float textWidth = 0.0f;
    for (size_t i = 0; i < text.size();)
    {
        const uint32_t codepoint = DecodeUtf8Codepoint(text, i);
        texture_glyph_t* glyph = FindTextGlyph(codepoint);
        if (glyph == 0)
            continue;

        textWidth += glyph->kerning[0].kerning;
        textWidth += glyph->advance_x * sx;
    }
    return textWidth;
}

void TextRendering_PrintRectangle(
    float left,
    float bottom,
    float right,
    float top,
    float red,
    float green,
    float blue,
    float opacity)
{
    const float data[] = {
        left, top, 0.0f, 0.0f,
        left, bottom, 0.0f, 0.0f,
        right, bottom, 0.0f, 0.0f,
        left, top, 0.0f, 0.0f,
        right, bottom, 0.0f, 0.0f,
        right, top, 0.0f, 0.0f
    };

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthFunc(GL_ALWAYS);
    glBindBuffer(GL_ARRAY_BUFFER, textVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(data), data);
    glUseProgram(textprogram_id);
    glUniform1i(solidColorUniform, GL_TRUE);
    glUniform4f(textColorUniform, red, green, blue, opacity);
    glBindVertexArray(textVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glUseProgram(0);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
}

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
    float outlineThickness)
{
    if (radiusX <= 0.0f || radiusY <= 0.0f)
        return;

    const int segmentCount = 48;
    std::vector<float> data;
    if (filled)
    {
        data.push_back(centerX);
        data.push_back(centerY);
        data.push_back(0.0f);
        data.push_back(0.0f);
    }

    const int perimeterVertices = filled ? segmentCount + 1 : segmentCount;
    for (int segment = 0; segment < perimeterVertices; ++segment)
    {
        const float angle =
            2.0f * 3.14159265358979323846f * segment / segmentCount;
        data.push_back(centerX + radiusX * std::cos(angle));
        data.push_back(centerY + radiusY * std::sin(angle));
        data.push_back(0.0f);
        data.push_back(0.0f);
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthFunc(GL_ALWAYS);
    glBindBuffer(GL_ARRAY_BUFFER, textVBO);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(data.size() * sizeof(float)),
        data.data(),
        GL_DYNAMIC_DRAW);
    glUseProgram(textprogram_id);
    glUniform1i(solidColorUniform, GL_TRUE);
    glUniform4f(textColorUniform, red, green, blue, opacity);
    glBindVertexArray(textVAO);
    glLineWidth(outlineThickness);
    glDrawArrays(
        filled ? GL_TRIANGLE_FAN : GL_LINE_LOOP,
        0,
        static_cast<GLsizei>(data.size() / 4));
    glBindVertexArray(0);
    glUseProgram(0);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
}

float TextRendering_LineHeight(GLFWwindow* window)
{
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    return dejavufont.height / height * textscale;
}

float TextRendering_CharWidth(GLFWwindow* window)
{
    int width, height;
    glfwGetWindowSize(window, &width, &height);
    return dejavufont.glyphs[32].advance_x / width * textscale;
}

void TextRendering_PrintMatrix(GLFWwindow* window, glm::mat4 M, float x, float y, float scale = 1.0f)
{
    char buffer[40];
    float lineheight = TextRendering_LineHeight(window) * scale;

    snprintf(buffer, 40, "[%+0.2f %+0.2f %+0.2f %+0.2f]", M[0][0], M[1][0], M[2][0], M[3][0]);
    TextRendering_PrintString(window, buffer, x, y, scale);
    snprintf(buffer, 40, "[%+0.2f %+0.2f %+0.2f %+0.2f]", M[0][1], M[1][1], M[2][1], M[3][1]);
    TextRendering_PrintString(window, buffer, x, y - lineheight, scale);
    snprintf(buffer, 40, "[%+0.2f %+0.2f %+0.2f %+0.2f]", M[0][2], M[1][2], M[2][2], M[3][2]);
    TextRendering_PrintString(window, buffer, x, y - 2*lineheight, scale);
    snprintf(buffer, 40, "[%+0.2f %+0.2f %+0.2f %+0.2f]", M[0][3], M[1][3], M[2][3], M[3][3]);
    TextRendering_PrintString(window, buffer, x, y - 3*lineheight, scale);
}

void TextRendering_PrintVector(GLFWwindow* window, glm::vec4 v, float x, float y, float scale = 1.0f)
{
    char buffer[10];
    float lineheight = TextRendering_LineHeight(window) * scale;

    snprintf(buffer, 10, "[%+0.2f]", v.x);
    TextRendering_PrintString(window, buffer, x, y, scale);
    snprintf(buffer, 10, "[%+0.2f]", v.y);
    TextRendering_PrintString(window, buffer, x, y - lineheight, scale);
    snprintf(buffer, 10, "[%+0.2f]", v.z);
    TextRendering_PrintString(window, buffer, x, y - 2*lineheight, scale);
    snprintf(buffer, 10, "[%+0.2f]", v.w);
    TextRendering_PrintString(window, buffer, x, y - 3*lineheight, scale);
}

void TextRendering_PrintMatrixVectorProduct(GLFWwindow* window, glm::mat4 M, glm::vec4 v, float x, float y, float scale = 1.0f)
{
    char buffer[70];
    float lineheight = TextRendering_LineHeight(window) * scale;

    auto r = M*v;
    snprintf(buffer, 70, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f]     [%+0.2f]\n", M[0][0], M[1][0], M[2][0], M[3][0], v[0], r[0]);
    TextRendering_PrintString(window, buffer, x, y, scale);
    snprintf(buffer, 70, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f]     [%+0.2f]\n", M[0][1], M[1][1], M[2][1], M[3][1], v[1], r[1]);
    TextRendering_PrintString(window, buffer, x, y - lineheight, scale);
    snprintf(buffer, 70, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f] --> [%+0.2f]\n", M[0][2], M[1][2], M[2][2], M[3][2], v[2], r[2]);
    TextRendering_PrintString(window, buffer, x, y - 2*lineheight, scale);
    snprintf(buffer, 70, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f]     [%+0.2f]\n", M[0][3], M[1][3], M[2][3], M[3][3], v[3], r[3]);
    TextRendering_PrintString(window, buffer, x, y - 3*lineheight, scale);
}

void TextRendering_PrintMatrixVectorProductMoreDigits(GLFWwindow* window, glm::mat4 M, glm::vec4 v, float x, float y, float scale = 1.0f)
{
    char buffer[70];
    float lineheight = TextRendering_LineHeight(window) * scale;

    auto r = M*v;
    snprintf(buffer, 70, "[%5.1f %5.1f %5.1f %5.1f][%5.2f]     [%+6.1f]\n", M[0][0], M[1][0], M[2][0], M[3][0], v[0], r[0]);
    TextRendering_PrintString(window, buffer, x, y, scale);
    snprintf(buffer, 70, "[%5.1f %5.1f %5.1f %5.1f][%5.2f]     [%+6.1f]\n", M[0][1], M[1][1], M[2][1], M[3][1], v[1], r[1]);
    TextRendering_PrintString(window, buffer, x, y - lineheight, scale);
    snprintf(buffer, 70, "[%5.1f %5.1f %5.1f %5.1f][%5.2f] --> [%+6.1f]\n", M[0][2], M[1][2], M[2][2], M[3][2], v[2], r[2]);
    TextRendering_PrintString(window, buffer, x, y - 2*lineheight, scale);
    snprintf(buffer, 70, "[%5.1f %5.1f %5.1f %5.1f][%5.2f]     [%+6.1f]\n", M[0][3], M[1][3], M[2][3], M[3][3], v[3], r[3]);
    TextRendering_PrintString(window, buffer, x, y - 3*lineheight, scale);
}

void TextRendering_PrintMatrixVectorProductDivW(GLFWwindow* window, glm::mat4 M, glm::vec4 v, float x, float y, float scale = 1.0f)
{
    auto r = M*v;
    auto w = r[3];

    char buffer[90];
    float lineheight = TextRendering_LineHeight(window) * scale;

    snprintf(buffer, 90, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f]     [%+0.2f]        [%+0.2f]\n", M[0][0], M[1][0], M[2][0], M[3][0], v[0], r[0], r[0]/w);
    TextRendering_PrintString(window, buffer, x, y, scale);
    snprintf(buffer, 90, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f]     [%+0.2f] div. w [%+0.2f]\n", M[0][1], M[1][1], M[2][1], M[3][1], v[1], r[1], r[1]/w);
    TextRendering_PrintString(window, buffer, x, y - lineheight, scale);
    snprintf(buffer, 90, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f] --> [%+0.2f] -----> [%+0.2f]\n", M[0][2], M[1][2], M[2][2], M[3][2], v[2], r[2], r[2]/w);
    TextRendering_PrintString(window, buffer, x, y - 2*lineheight, scale);
    snprintf(buffer, 90, "[%+0.2f %+0.2f %+0.2f %+0.2f][%+0.2f]     [%+0.2f]        [%+0.2f]\n", M[0][3], M[1][3], M[2][3], M[3][3], v[3], r[3], r[3]/w);
    TextRendering_PrintString(window, buffer, x, y - 3*lineheight, scale);
}
