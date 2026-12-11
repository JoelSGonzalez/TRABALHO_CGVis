#ifndef SHADER_PROGRAM_H
#define SHADER_PROGRAM_H

#include <glad/glad.h>

namespace ShaderProgram
{
    constexpr int PointLightCount = 2;

    struct Uniforms
    {
        GLint model;
        GLint view;
        GLint projection;
        GLint objectId;
        GLint bboxMin;
        GLint bboxMax;
        GLint materialColor;
        GLint materialSpecular;
        GLint shininess;
        GLint opacity;
        GLint emissiveTexture;
        GLint hasEmissiveTexture;
        GLint defaultLightDirection;
        GLint defaultLightColor;
        GLint pointLightPositions[PointLightCount];
        GLint pointLightColor;
        GLint pointLightIntensity;
        GLint npcLightEnabled;
        GLint npcLightPosition;
        GLint npcLightColor;
        GLint npcLightIntensity;
        GLint directionalShadowMatrix;
        GLint pointShadowFarPlane;
        GLint shadowReceiver;
        GLint shadowsEnabled;
        GLint fogCementStartZ;
        GLint fogYardBoundaryX;
        GLint fogStartOffset;
        GLint fogEndDistance;
        GLint fogDensity;
        GLint fogColor;
        GLint securityCameraActive;
    };

    struct Program
    {
        GLuint id;
        Uniforms uniforms;

        Program();
    };

    void Reload(Program& program);
    GLuint LoadShaderVertex(const char* filename);
    GLuint LoadShaderFragment(const char* filename);
    void LoadShader(const char* filename, GLuint shaderId);
    GLuint CreateGpuProgram(GLuint vertexShaderId, GLuint fragmentShaderId);
}

#endif
