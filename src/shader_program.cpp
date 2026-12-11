#include "shader_program.h"

#include "project_paths.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace ShaderProgram
{
    Program::Program()
        : id(0),
          uniforms()
    {
    }

    void Reload(Program& program)
    {
        const std::string vertexPath =
            ProjectPaths::Resolve("src/shader_vertex.glsl");
        const std::string fragmentPath =
            ProjectPaths::Resolve("src/shader_fragment.glsl");
        const GLuint vertexShader = LoadShaderVertex(vertexPath.c_str());
        const GLuint fragmentShader = LoadShaderFragment(fragmentPath.c_str());

        if (program.id != 0)
            glDeleteProgram(program.id);
        program.id = CreateGpuProgram(vertexShader, fragmentShader);

        Uniforms& uniforms = program.uniforms;
        uniforms.model = glGetUniformLocation(program.id, "model");
        uniforms.view = glGetUniformLocation(program.id, "view");
        uniforms.projection = glGetUniformLocation(program.id, "projection");
        uniforms.objectId = glGetUniformLocation(program.id, "object_id");
        uniforms.bboxMin = glGetUniformLocation(program.id, "bbox_min");
        uniforms.bboxMax = glGetUniformLocation(program.id, "bbox_max");
        uniforms.materialColor =
            glGetUniformLocation(program.id, "material_color");
        uniforms.materialSpecular =
            glGetUniformLocation(program.id, "material_specular");
        uniforms.shininess =
            glGetUniformLocation(program.id, "material_shininess");
        uniforms.opacity = glGetUniformLocation(program.id, "opacity");
        uniforms.emissiveTexture =
            glGetUniformLocation(program.id, "EmissiveTexture");
        uniforms.hasEmissiveTexture =
            glGetUniformLocation(program.id, "has_emissive_texture");
        uniforms.defaultLightDirection =
            glGetUniformLocation(program.id, "default_light_direction");
        uniforms.defaultLightColor =
            glGetUniformLocation(program.id, "default_light_color");
        for (int light = 0; light < PointLightCount; ++light)
        {
            const std::string uniformName =
                "point_light_positions[" + std::to_string(light) + "]";
            uniforms.pointLightPositions[light] =
                glGetUniformLocation(program.id, uniformName.c_str());
        }
        uniforms.pointLightColor =
            glGetUniformLocation(program.id, "point_light_color");
        uniforms.pointLightIntensity =
            glGetUniformLocation(program.id, "point_light_intensity");
        uniforms.npcLightEnabled =
            glGetUniformLocation(program.id, "npc_light_enabled");
        uniforms.npcLightPosition =
            glGetUniformLocation(program.id, "npc_light_position");
        uniforms.npcLightColor =
            glGetUniformLocation(program.id, "npc_light_color");
        uniforms.npcLightIntensity =
            glGetUniformLocation(program.id, "npc_light_intensity");
        uniforms.directionalShadowMatrix =
            glGetUniformLocation(program.id, "directional_shadow_matrix");
        uniforms.pointShadowFarPlane =
            glGetUniformLocation(program.id, "point_shadow_far_plane");
        uniforms.shadowReceiver =
            glGetUniformLocation(program.id, "shadow_receiver");
        uniforms.shadowsEnabled =
            glGetUniformLocation(program.id, "shadows_enabled");
        uniforms.fogCementStartZ =
            glGetUniformLocation(program.id, "fog_cement_start_z");
        uniforms.fogYardBoundaryX =
            glGetUniformLocation(program.id, "fog_yard_boundary_x");
        uniforms.fogStartOffset =
            glGetUniformLocation(program.id, "fog_start_offset");
        uniforms.fogEndDistance =
            glGetUniformLocation(program.id, "fog_end_distance");
        uniforms.fogDensity =
            glGetUniformLocation(program.id, "fog_density");
        uniforms.fogColor = glGetUniformLocation(program.id, "fog_color");
        uniforms.securityCameraActive =
            glGetUniformLocation(program.id, "security_camera_active");

        glUseProgram(program.id);
        glUniform1i(glGetUniformLocation(program.id, "TextureImage0"), 0);
        glUniform1i(glGetUniformLocation(program.id, "TextureImage1"), 1);
        glUniform1i(glGetUniformLocation(program.id, "TextureImage2"), 2);
        glUniform1i(
            glGetUniformLocation(program.id, "directional_shadow_map"), 3);
        glUniform1i(
            glGetUniformLocation(program.id, "point_shadow_map0"), 4);
        glUniform1i(uniforms.emissiveTexture, 5);
        glUniform1i(
            glGetUniformLocation(program.id, "point_shadow_map1"), 6);
        glUseProgram(0);
    }

    GLuint LoadShaderVertex(const char* filename)
    {
        const GLuint shaderId = glCreateShader(GL_VERTEX_SHADER);
        LoadShader(filename, shaderId);
        return shaderId;
    }

    GLuint LoadShaderFragment(const char* filename)
    {
        const GLuint shaderId = glCreateShader(GL_FRAGMENT_SHADER);
        LoadShader(filename, shaderId);
        return shaderId;
    }

    void LoadShader(const char* filename, GLuint shaderId)
    {
        std::ifstream file;
        try
        {
            file.exceptions(std::ifstream::failbit);
            file.open(filename);
        }
        catch (const std::exception&)
        {
            std::fprintf(stderr, "ERROR: Cannot open file \"%s\".\n", filename);
            std::exit(EXIT_FAILURE);
        }

        std::stringstream shader;
        shader << file.rdbuf();
        const std::string source = shader.str();
        const GLchar* shaderSource = source.c_str();
        const GLint shaderLength = static_cast<GLint>(source.length());
        glShaderSource(shaderId, 1, &shaderSource, &shaderLength);
        glCompileShader(shaderId);

        GLint compiled = GL_FALSE;
        glGetShaderiv(shaderId, GL_COMPILE_STATUS, &compiled);
        GLint logLength = 0;
        glGetShaderiv(shaderId, GL_INFO_LOG_LENGTH, &logLength);
        GLchar* log = new GLchar[logLength];
        glGetShaderInfoLog(shaderId, logLength, &logLength, log);
        if (logLength != 0)
        {
            std::string output;
            if (!compiled)
            {
                output += "ERROR: OpenGL compilation of \"";
                output += filename;
                output += "\" failed.\n";
            }
            else
            {
                output += "WARNING: OpenGL compilation of \"";
                output += filename;
                output += "\".\n";
            }
            output += "== Start of compilation log\n";
            output += log;
            output += "== End of compilation log\n";
            std::fprintf(stderr, "%s", output.c_str());
        }
        delete[] log;
    }

    GLuint CreateGpuProgram(GLuint vertexShaderId, GLuint fragmentShaderId)
    {
        const GLuint programId = glCreateProgram();
        glAttachShader(programId, vertexShaderId);
        glAttachShader(programId, fragmentShaderId);
        glLinkProgram(programId);

        GLint linked = GL_FALSE;
        glGetProgramiv(programId, GL_LINK_STATUS, &linked);
        if (!linked)
        {
            GLint logLength = 0;
            glGetProgramiv(programId, GL_INFO_LOG_LENGTH, &logLength);
            GLchar* log = new GLchar[logLength];
            glGetProgramInfoLog(programId, logLength, &logLength, log);
            std::string output =
                "ERROR: OpenGL linking of program failed.\n"
                "== Start of link log\n";
            output += log;
            output += "\n== End of link log\n";
            delete[] log;
            std::fprintf(stderr, "%s", output.c_str());
        }

        glDeleteShader(vertexShaderId);
        glDeleteShader(fragmentShaderId);
        return programId;
    }
}
