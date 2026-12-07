//     Universidade Federal do Rio Grande do Sul
//             Instituto de Informática
//       Departamento de Informática Aplicada
//
//    INF01047 Computação Gráfica e Visualização I
//               Prof. Eduardo Gastal
//
//     CÓDIGO BASE PARA O TRABALHO FINAL
//

// Arquivos "headers" padrões de C podem ser incluídos em um
// programa C++, sendo necessário somente adicionar o caractere
// "c" antes de seu nome, e remover o sufixo ".h". Exemplo:
//    #include <stdio.h> // Em C
//  vira
//    #include <cstdio> // Em C++
//
#include <cmath>
#include <cstdio>
#include <cstdlib>

// Headers abaixo são específicos de C++
#include <set>
#include <map>
#include <stack>
#include <string>
#include <vector>
#include <limits>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>

// Headers das bibliotecas OpenGL
#include <glad/glad.h>   // Criação de contexto OpenGL 3.3
#include <GLFW/glfw3.h>  // Criação de janelas do sistema operacional

// Headers da biblioteca GLM: criação de matrizes e vetores.
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// Headers da biblioteca para carregar modelos obj
#include <tiny_obj_loader.h>

#include <stb_image.h>

// Headers locais, definidos na pasta "include/"
#include "utils.h"
#include "matrices.h"

#ifndef PROJECT_ROOT
#define PROJECT_ROOT "../.."
#endif

std::string ProjectPath(const std::string& relativePath)
{
    return std::string(PROJECT_ROOT) + "/" + relativePath;
}

// Estrutura que representa um modelo geométrico carregado a partir de um
// arquivo ".obj". Veja https://en.wikipedia.org/wiki/Wavefront_.obj_file .
struct ObjModel
{
    tinyobj::attrib_t                 attrib;
    std::vector<tinyobj::shape_t>     shapes;
    std::vector<tinyobj::material_t>  materials;

    // Este construtor lê o modelo de um arquivo utilizando a biblioteca tinyobjloader.
    // Veja: https://github.com/syoyo/tinyobjloader
    ObjModel(const char* filename, const char* basepath = NULL, bool triangulate = true)
    {
        printf("Carregando objetos do arquivo \"%s\"...\n", filename);

        // Se basepath == NULL, então setamos basepath como o dirname do
        // filename, para que os arquivos MTL sejam corretamente carregados caso
        // estejam no mesmo diretório dos arquivos OBJ.
        std::string fullpath(filename);
        std::string dirname;
        if (basepath == NULL)
        {
            auto i = fullpath.find_last_of("/");
            if (i != std::string::npos)
            {
                dirname = fullpath.substr(0, i+1);
                basepath = dirname.c_str();
            }
        }

        std::string warn;
        std::string err;
        bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, filename, basepath, triangulate);

        if (!err.empty())
            fprintf(stderr, "\n%s\n", err.c_str());

        if (!ret)
            throw std::runtime_error("Erro ao carregar modelo.");

        for (size_t shape = 0; shape < shapes.size(); ++shape)
        {
            if (shapes[shape].name.empty())
            {
                fprintf(stderr,
                        "*********************************************\n"
                        "Erro: Objeto sem nome dentro do arquivo '%s'.\n"
                        "Veja https://www.inf.ufrgs.br/~eslgastal/fcg-faq-etc.html#Modelos-3D-no-formato-OBJ .\n"
                        "*********************************************\n",
                    filename);
                throw std::runtime_error("Objeto sem nome.");
            }
            printf("- Objeto '%s'\n", shapes[shape].name.c_str());
        }

        printf("OK.\n");
    }
};


// Declaração de funções utilizadas para pilha de matrizes de modelagem.
void PushMatrix(glm::mat4 M);
void PopMatrix(glm::mat4& M);

struct MaterialTextures
{
    GLuint diffuse;
    GLuint emissive;
};

// Declaração de várias funções utilizadas em main().  Essas estão definidas
// logo após a definição de main() neste arquivo.
void BuildTrianglesAndAddToVirtualScene(
    ObjModel*,
    const std::vector<MaterialTextures>& materialTextures = {}); // Constrói representação de um ObjModel como malha de triângulos para renderização
void ComputeNormals(ObjModel* model); // Computa normais de um ObjModel, caso não existam.
void LoadShadersFromFiles(); // Carrega os shaders de vértice e fragmento, criando um programa de GPU
GLuint LoadTextureImage(
    const char* filename,
    GLenum wrap_mode = GL_CLAMP_TO_EDGE,
    GLuint textureunit = 0); // Função que carrega imagens de textura
void DrawVirtualObject(const char* object_name); // Desenha um objeto armazenado em g_VirtualScene
void CreateDirectLightShadowMaps();
void RenderDirectLightShadowMaps();
GLuint LoadShader_Vertex(const char* filename);   // Carrega um vertex shader
GLuint LoadShader_Fragment(const char* filename); // Carrega um fragment shader
void LoadShader(const char* filename, GLuint shader_id); // Função utilizada pelas duas acima
GLuint CreateGpuProgram(GLuint vertex_shader_id, GLuint fragment_shader_id); // Cria um programa de GPU
void PrintObjModelInfo(ObjModel*); // Função para debugging

// Declaração de funções auxiliares para renderizar texto dentro da janela
// OpenGL. Estas funções estão definidas no arquivo "textrendering.cpp".
void TextRendering_Init();
float TextRendering_LineHeight(GLFWwindow* window);
float TextRendering_CharWidth(GLFWwindow* window);
void TextRendering_PrintString(GLFWwindow* window, const std::string &str, float x, float y, float scale = 1.0f);
void TextRendering_PrintMatrix(GLFWwindow* window, glm::mat4 M, float x, float y, float scale = 1.0f);
void TextRendering_PrintVector(GLFWwindow* window, glm::vec4 v, float x, float y, float scale = 1.0f);
void TextRendering_PrintMatrixVectorProduct(GLFWwindow* window, glm::mat4 M, glm::vec4 v, float x, float y, float scale = 1.0f);
void TextRendering_PrintMatrixVectorProductMoreDigits(GLFWwindow* window, glm::mat4 M, glm::vec4 v, float x, float y, float scale = 1.0f);
void TextRendering_PrintMatrixVectorProductDivW(GLFWwindow* window, glm::mat4 M, glm::vec4 v, float x, float y, float scale = 1.0f);

// Funções abaixo renderizam como texto na janela OpenGL algumas matrizes e
// outras informações do programa. Definidas após main().
void TextRendering_ShowModelViewProjection(GLFWwindow* window, glm::mat4 projection, glm::mat4 view, glm::mat4 model, glm::vec4 p_model);
void TextRendering_ShowEulerAngles(GLFWwindow* window);
void TextRendering_ShowProjection(GLFWwindow* window);
void TextRendering_ShowFramesPerSecond(GLFWwindow* window);

// Funções callback para comunicação com o sistema operacional e interação do
// usuário. Veja mais comentários nas definições das mesmas, abaixo.
void FramebufferSizeCallback(GLFWwindow* window, int width, int height);
void ErrorCallback(int error, const char* description);
void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mode);
void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
void CursorPosCallback(GLFWwindow* window, double xpos, double ypos);
void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset);

// Definimos uma estrutura que armazenará dados necessários para renderizar
// cada objeto da cena virtual.
struct SceneObject
{
    std::string  name;        // Nome do objeto
    size_t       first_index; // Índice do primeiro vértice dentro do vetor indices[] definido em BuildTrianglesAndAddToVirtualScene()
    size_t       num_indices; // Número de índices do objeto dentro do vetor indices[] definido em BuildTrianglesAndAddToVirtualScene()
    GLenum       rendering_mode; // Modo de rasterização (GL_TRIANGLES, GL_TRIANGLE_STRIP, etc.)
    GLuint       vertex_array_object_id; // ID do VAO onde estão armazenados os atributos do modelo
    glm::vec3    bbox_min; // Axis-Aligned Bounding Box do objeto
    glm::vec3    bbox_max;
    GLuint       texture_id;
    GLuint       emissive_texture_id;
    glm::vec3    material_color;
    glm::vec3    material_specular;
    float        shininess;
    float        opacity;
};

// Abaixo definimos variáveis globais utilizadas em várias funções do código.

// A cena virtual é uma lista de objetos nomeados, guardados em um dicionário
// (map).  Veja dentro da função BuildTrianglesAndAddToVirtualScene() como que são incluídos
// objetos dentro da variável g_VirtualScene, e veja na função main() como
// estes são acessados.
std::map<std::string, SceneObject> g_VirtualScene;

// Pilha que guardará as matrizes de modelagem.
std::stack<glm::mat4>  g_MatrixStack;

// Razão de proporção da janela (largura/altura). Veja função FramebufferSizeCallback().
float g_ScreenRatio = 1.0f;

// Ângulos de Euler que controlam a rotação de um dos cubos da cena virtual
float g_AngleX = 0.0f;
float g_AngleY = 0.0f;
float g_AngleZ = 0.0f;
#define STARTING_POINT glm::vec3(6.372, 1.480, -3.129) // Ponto inicial da câmera
bool g_RightMouseButtonPressed = false; // Análogo para botão direito do mouse
bool g_MiddleMouseButtonPressed = false; // Análogo para botão do meio do mouse

// A orientação da câmera é controlada pelo mouse; a posição inicial é definida abaixo.
float g_CameraTheta = 0.0f; // Ângulo horizontal
float g_CameraPhi = 0.0f;   // Ângulo vertical
float g_CameraDistance = 3.5f; // Zoom da projeção ortográfica
glm::vec3 g_CameraPosition = STARTING_POINT;

// Variáveis que controlam rotação do antebraço
float g_ForearmAngleZ = 0.0f;
float g_ForearmAngleX = 0.0f;

// Variáveis que controlam translação do torso
float g_TorsoPositionX = 0.0f;
float g_TorsoPositionY = 0.0f;

// Variável que controla o tipo de projeção utilizada: perspectiva ou ortográfica.
bool g_UsePerspectiveProjection = true;

// Variável que controla se o texto informativo será mostrado na tela.
bool g_ShowInfoText = true;

// Variáveis que definem um programa de GPU (shaders). Veja função LoadShadersFromFiles().
GLuint g_GpuProgramID = 0;
GLint g_model_uniform;
GLint g_view_uniform;
GLint g_projection_uniform;
GLint g_object_id_uniform;
GLint g_bbox_min_uniform;
GLint g_bbox_max_uniform;
GLint g_material_color_uniform;
GLint g_material_specular_uniform;
GLint g_shininess_uniform;
GLint g_opacity_uniform;
GLint g_emissive_texture_uniform;
GLint g_has_emissive_texture_uniform;
GLint g_default_light_direction_uniform;
GLint g_default_light_color_uniform;
GLint g_point_light_color_uniform;
GLint g_point_light_intensity_uniform;
GLint g_directional_shadow_matrix_uniform;
GLint g_point_shadow_far_plane_uniform;
GLint g_shadow_receiver_uniform;
GLint g_fog_cement_start_z_uniform;
GLint g_fog_yard_boundary_x_uniform;
GLint g_fog_start_offset_uniform;
GLint g_fog_end_distance_uniform;
GLint g_fog_density_uniform;
GLint g_fog_color_uniform;

GLuint g_TextureImage0 = 0;
GLuint g_TextureImage1 = 0;
GLuint g_TextureImage2 = 0;
constexpr int g_PointLightCount = 2;
glm::vec3 g_PointLightPositions[g_PointLightCount] = {};
constexpr int g_DirectionalShadowMapSize = 2048;
constexpr int g_PointShadowMapSize = 1024;
constexpr float g_PointShadowNearPlane = 0.1f;
GLuint g_DirectShadowProgramID = 0;
GLuint g_DirectShadowFramebuffer = 0;
GLuint g_DirectionalShadowTexture = 0;
GLuint g_PointShadowCubemaps[g_PointLightCount] = {};
GLint g_ShadowModelUniform = -1;
GLint g_ShadowLightViewProjectionUniform = -1;
GLint g_ShadowPointPassUniform = -1;
GLint g_ShadowPointPositionUniform = -1;
GLint g_ShadowPointFarPlaneUniform = -1;
GLint g_PointLightPositionUniforms[g_PointLightCount] = {};
glm::mat4 g_DirectionalLightViewProjection(1.0f);
float g_PointShadowFarPlane = 1.0f;
constexpr float g_FogStartOffset = 0.0f;
constexpr float g_FogEndDistance = 3.1f;
constexpr float g_FogDensity = 1.2f;
const glm::vec3 g_FogColor(0.001f, 0.0009f, 0.0012f);

constexpr int SPHERE = 0;
constexpr int TEXTURED = 5;
constexpr int MATERIAL_COLOR = 6;


glm::vec3 GetCameraFront()
{
    const float cosPhi = std::cos(g_CameraPhi);
    return glm::normalize(glm::vec3(
        cosPhi * std::sin(g_CameraTheta),
        std::sin(g_CameraPhi),
        -cosPhi * std::cos(g_CameraTheta)
    ));
}

void PrintCameraPosition()
{
    printf("Camera position: (%.3f, %.3f, %.3f)\n",
        g_CameraPosition.x, g_CameraPosition.y, g_CameraPosition.z);
}

void PrintVirtualObjectPosition(const char* objectName)
{
    const auto object = g_VirtualScene.find(objectName);
    if (object == g_VirtualScene.end())
    {
        fprintf(stderr, "ERROR: Cannot print position; object '%s' was not found.\n",
            objectName);
        return;
    }

    const glm::vec3 position =
        (object->second.bbox_min + object->second.bbox_max) * 0.5f;
    printf("%s position (bounding-box center): (%.3f, %.3f, %.3f)\n",
        objectName, position.x, position.y, position.z);
}

// Find the nearest upward-facing floor edge ahead of the initial camera along -Z.
float FindNearFloorEdgeZ(const ObjModel& model, const char* shapeName, float cameraZ)
{
    float edgeZ = std::numeric_limits<float>::lowest();
    bool foundEdge = false;

    for (const tinyobj::shape_t& shape : model.shapes)
    {
        if (shape.name != shapeName)
            continue;

        const tinyobj::mesh_t& mesh = shape.mesh;
        for (size_t triangle = 0; triangle < mesh.num_face_vertices.size(); ++triangle)
        {
            assert(mesh.num_face_vertices[triangle] == 3);

            float averageNormalY = 0.0f;
            float vertexZ[3];
            bool hasNormals = true;
            for (size_t vertex = 0; vertex < 3; ++vertex)
            {
                const tinyobj::index_t index = mesh.indices[3 * triangle + vertex];
                if (index.normal_index == -1)
                {
                    hasNormals = false;
                    break;
                }

                averageNormalY +=
                    model.attrib.normals[3 * index.normal_index + 1];
                vertexZ[vertex] =
                    model.attrib.vertices[3 * index.vertex_index + 2];
            }

            if (!hasNormals || averageNormalY / 3.0f < 0.9f)
                continue;

            for (float z : vertexZ)
            {
                if (z < cameraZ && z > edgeZ)
                {
                    edgeZ = z;
                    foundEdge = true;
                }
            }
        }
    }

    if (!foundEdge)
        throw std::runtime_error("Cannot find the near edge of the Cement floor.");

    return edgeZ;
}

void DrawObjectsFromTheScene(
    glm::mat4& model,
    const std::string& objectName,
    int objectId)
{
    const SceneObject& sceneObject = g_VirtualScene.at(objectName);
    model = Matrix_Identity();
    glUniformMatrix4fv(g_model_uniform, 1, GL_FALSE, glm::value_ptr(model));
    if (sceneObject.texture_id != 0)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneObject.texture_id);
        objectId = TEXTURED;
    }
    else if (sceneObject.opacity < 1.0f || sceneObject.name == "Arcade")
    {
        objectId = MATERIAL_COLOR;
    }
    else if (objectId == SPHERE)
    {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_TextureImage0);
    }
    glUniform1i(g_object_id_uniform, objectId);
    glUniform3f(
        g_material_color_uniform,
        sceneObject.material_color.r,
        sceneObject.material_color.g,
        sceneObject.material_color.b);
    glUniform3f(
        g_material_specular_uniform,
        sceneObject.material_specular.r,
        sceneObject.material_specular.g,
        sceneObject.material_specular.b);
    glUniform1f(g_shininess_uniform, sceneObject.shininess);
    glUniform1f(g_opacity_uniform, sceneObject.opacity);
    glUniform1i(
        g_has_emissive_texture_uniform,
        sceneObject.emissive_texture_id != 0 ? 1 : 0);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, sceneObject.emissive_texture_id);
    glUniform1i(g_shadow_receiver_uniform, sceneObject.name == "Cement" ? 1 : 0);
    DrawVirtualObject(objectName.c_str());
}

void CreateDirectLightShadowMaps()
{
    const GLuint vertexShader =
        LoadShader_Vertex(ProjectPath("src/direct_shadow_vertex.glsl").c_str());
    const GLuint fragmentShader =
        LoadShader_Fragment(ProjectPath("src/direct_shadow_fragment.glsl").c_str());
    g_DirectShadowProgramID = CreateGpuProgram(vertexShader, fragmentShader);
    g_ShadowModelUniform = glGetUniformLocation(g_DirectShadowProgramID, "model");
    g_ShadowLightViewProjectionUniform =
        glGetUniformLocation(g_DirectShadowProgramID, "light_view_projection");
    g_ShadowPointPassUniform =
        glGetUniformLocation(g_DirectShadowProgramID, "point_light_pass");
    g_ShadowPointPositionUniform =
        glGetUniformLocation(g_DirectShadowProgramID, "point_light_position");
    g_ShadowPointFarPlaneUniform =
        glGetUniformLocation(g_DirectShadowProgramID, "point_shadow_far_plane");

    glGenFramebuffers(1, &g_DirectShadowFramebuffer);
    glGenTextures(1, &g_DirectionalShadowTexture);
    glBindTexture(GL_TEXTURE_2D, g_DirectionalShadowTexture);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_DEPTH_COMPONENT24,
        g_DirectionalShadowMapSize,
        g_DirectionalShadowMapSize,
        0,
        GL_DEPTH_COMPONENT,
        GL_FLOAT,
        NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const GLfloat borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glGenTextures(g_PointLightCount, g_PointShadowCubemaps);
    for (int light = 0; light < g_PointLightCount; ++light)
    {
        glBindTexture(GL_TEXTURE_CUBE_MAP, g_PointShadowCubemaps[light]);
        for (int face = 0; face < 6; ++face)
        {
            glTexImage2D(
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                0,
                GL_DEPTH_COMPONENT24,
                g_PointShadowMapSize,
                g_PointShadowMapSize,
                0,
                GL_DEPTH_COMPONENT,
                GL_FLOAT,
                NULL);
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, g_DirectShadowFramebuffer);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_2D,
        g_DirectionalShadowTexture,
        0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Directional shadow framebuffer is incomplete.");

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_CUBE_MAP_POSITIVE_X,
        g_PointShadowCubemaps[0],
        0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Point-light shadow framebuffer is incomplete.");

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderShadowCasters()
{
    for (const auto& entry : g_VirtualScene)
    {
        const SceneObject& object = entry.second;
        if (object.opacity < 1.0f)
            continue;

        const glm::mat4 model = Matrix_Identity();
        glUniformMatrix4fv(
            g_ShadowModelUniform,
            1,
            GL_FALSE,
            glm::value_ptr(model));
        glBindVertexArray(object.vertex_array_object_id);
        glDrawElements(
            object.rendering_mode,
            static_cast<GLsizei>(object.num_indices),
            GL_UNSIGNED_INT,
            reinterpret_cast<void*>(object.first_index * sizeof(GLuint)));
    }
    glBindVertexArray(0);
}

void RenderDirectLightShadowMaps()
{
    glm::vec3 sceneMin(std::numeric_limits<float>::max());
    glm::vec3 sceneMax(std::numeric_limits<float>::lowest());
    for (const auto& entry : g_VirtualScene)
    {
        const SceneObject& object = entry.second;
        sceneMin = glm::min(sceneMin, object.bbox_min);
        sceneMax = glm::max(sceneMax, object.bbox_max);
    }

    const glm::vec3 sceneCenter = (sceneMin + sceneMax) * 0.5f;
    const float sceneRadius = glm::length(sceneMax - sceneMin) * 0.65f + 1.0f;
    const glm::vec3 directionalLight =
        glm::normalize(glm::vec3(0.4f, 1.0f, 0.25f));
    const glm::mat4 directionalView = glm::lookAt(
        sceneCenter + directionalLight * (sceneRadius * 2.0f),
        sceneCenter,
        glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 directionalProjection = glm::ortho(
        -sceneRadius,
        sceneRadius,
        -sceneRadius,
        sceneRadius,
        0.1f,
        sceneRadius * 4.0f);
    g_DirectionalLightViewProjection = directionalProjection * directionalView;

    g_PointShadowFarPlane = g_PointShadowNearPlane;
    for (int light = 0; light < g_PointLightCount; ++light)
    {
        for (int corner = 0; corner < 8; ++corner)
        {
            const glm::vec3 position(
                (corner & 1) ? sceneMax.x : sceneMin.x,
                (corner & 2) ? sceneMax.y : sceneMin.y,
                (corner & 4) ? sceneMax.z : sceneMin.z);
            g_PointShadowFarPlane = std::max(
                g_PointShadowFarPlane,
                glm::length(position - g_PointLightPositions[light]));
        }
    }
    g_PointShadowFarPlane += 1.0f;

    GLint previousViewport[4];
    glGetIntegerv(GL_VIEWPORT, previousViewport);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glUseProgram(g_DirectShadowProgramID);
    glUniform1f(g_ShadowPointFarPlaneUniform, g_PointShadowFarPlane);
    glBindFramebuffer(GL_FRAMEBUFFER, g_DirectShadowFramebuffer);

    glViewport(
        0,
        0,
        g_DirectionalShadowMapSize,
        g_DirectionalShadowMapSize);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_2D,
        g_DirectionalShadowTexture,
        0);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUniform1i(g_ShadowPointPassUniform, GL_FALSE);
    glUniformMatrix4fv(
        g_ShadowLightViewProjectionUniform,
        1,
        GL_FALSE,
        glm::value_ptr(g_DirectionalLightViewProjection));
    RenderShadowCasters();

    const glm::mat4 pointProjection = glm::perspective(
        1.57079632679f,
        1.0f,
        g_PointShadowNearPlane,
        g_PointShadowFarPlane);
    const glm::vec3 directions[] = {
        glm::vec3(1.0f, 0.0f, 0.0f),
        glm::vec3(-1.0f, 0.0f, 0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec3(0.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f),
        glm::vec3(0.0f, 0.0f, -1.0f)
    };
    const glm::vec3 upVectors[] = {
        glm::vec3(0.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f),
        glm::vec3(0.0f, 0.0f, -1.0f),
        glm::vec3(0.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, -1.0f, 0.0f)
    };
    glViewport(0, 0, g_PointShadowMapSize, g_PointShadowMapSize);
    glUniform1i(g_ShadowPointPassUniform, GL_TRUE);
    for (int light = 0; light < g_PointLightCount; ++light)
    {
        const glm::vec3& lightPosition = g_PointLightPositions[light];
        glUniform3f(
            g_ShadowPointPositionUniform,
            lightPosition.x,
            lightPosition.y,
            lightPosition.z);
        for (int face = 0; face < 6; ++face)
        {
            glFramebufferTexture2D(
                GL_FRAMEBUFFER,
                GL_DEPTH_ATTACHMENT,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                g_PointShadowCubemaps[light],
                0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Point-light shadow framebuffer is incomplete.");

            const glm::mat4 pointView = glm::lookAt(
                lightPosition,
                lightPosition + directions[face],
                upVectors[face]);
            const glm::mat4 pointViewProjection = pointProjection * pointView;
            glClear(GL_DEPTH_BUFFER_BIT);
            glUniformMatrix4fv(
                g_ShadowLightViewProjectionUniform,
                1,
                GL_FALSE,
                glm::value_ptr(pointViewProjection));
            RenderShadowCasters();
        }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(g_GpuProgramID);
    glViewport(
        previousViewport[0],
        previousViewport[1],
        previousViewport[2],
        previousViewport[3]);
}

int main(int argc, char* argv[])
{
    // Inicializamos a biblioteca GLFW, utilizada para criar uma janela do
    // sistema operacional, onde poderemos renderizar com OpenGL.
    int success = glfwInit();
    if (!success)
    {
        fprintf(stderr, "ERROR: glfwInit() failed.\n");
        std::exit(EXIT_FAILURE);
    }

    // Definimos o callback para impressão de erros da GLFW no terminal
    glfwSetErrorCallback(ErrorCallback);

    // Pedimos para utilizar OpenGL versão 3.3 (ou superior)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);

    #ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    #endif

    // Pedimos para utilizar o perfil "core", isto é, utilizaremos somente as
    // funções modernas de OpenGL.
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Criamos uma janela do sistema operacional, com 1920 colunas e 1080 linhas
    // de pixels, e com título "INF01047 ...".
    const int windowWidth = 1920;
    const int windowHeight = 1080;
    GLFWwindow* window;
    window = glfwCreateWindow(windowWidth, windowHeight, "INF01047 - Seu Cartao - Seu Nome", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        fprintf(stderr, "ERROR: glfwCreateWindow() failed.\n");
        std::exit(EXIT_FAILURE);
    }
    glfwSetCursorPos(window, windowWidth / 2.0, windowHeight / 2.0);

    // Definimos a função de callback que será chamada sempre que o usuário
    // pressionar alguma tecla do teclado ...
    glfwSetKeyCallback(window, KeyCallback);
    // ... ou clicar os botões do mouse ...
    glfwSetMouseButtonCallback(window, MouseButtonCallback);
    // ... ou movimentar o cursor do mouse em cima da janela ...
    glfwSetCursorPosCallback(window, CursorPosCallback);
    // ... ou rolar a "rodinha" do mouse.
    glfwSetScrollCallback(window, ScrollCallback);

    // Indicamos que as chamadas OpenGL deverão renderizar nesta janela
    glfwMakeContextCurrent(window);

    // Carregamento de todas funções definidas por OpenGL 3.3, utilizando a
    // biblioteca GLAD.
    gladLoadGLLoader((GLADloadproc) glfwGetProcAddress);

    // Definimos a função de callback que será chamada sempre que a janela for
    // redimensionada, por consequência alterando o tamanho do "framebuffer"
    // (região de memória onde são armazenados os pixels da imagem).
    glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
    int framebufferWidth;
    int framebufferHeight;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    FramebufferSizeCallback(window, framebufferWidth, framebufferHeight);

    // Imprimimos no terminal informações sobre a GPU do sistema
    const GLubyte *vendor      = glGetString(GL_VENDOR);
    const GLubyte *renderer    = glGetString(GL_RENDERER);
    const GLubyte *glversion   = glGetString(GL_VERSION);
    const GLubyte *glslversion = glGetString(GL_SHADING_LANGUAGE_VERSION);

    printf("GPU: %s, %s, OpenGL %s, GLSL %s\n", vendor, renderer, glversion, glslversion);

    // Carregamos os shaders de vértices e de fragmentos que serão utilizados
    // para renderização. Veja slides 180-200 do documento Aula_03_Rendering_Pipeline_Grafico.pdf.
    //
    LoadShadersFromFiles();

    // Carregamos imagens para serem utilizadas como textura
    g_TextureImage0 = LoadTextureImage(ProjectPath("data/red_brick_diff_1k.jpg").c_str(), GL_CLAMP_TO_EDGE, 0); // TextureImage0
    g_TextureImage1 = LoadTextureImage(ProjectPath("data/rocky_terrain_02_diff_1k.jpg").c_str(), GL_CLAMP_TO_EDGE, 1); // TextureImage1
    g_TextureImage2 = LoadTextureImage(ProjectPath("data/floor_tiles_06_diff_4k.jpg").c_str(), GL_REPEAT, 2); // TextureImage2

    // Construímos a representação de objetos geométricos através de malhas de triângulos
    const std::string architecturePath = ProjectPath("data/architecture.obj");
    ObjModel architecturemodel(architecturePath.c_str());
    ComputeNormals(&architecturemodel);
    std::vector<MaterialTextures> architectureMaterialTextures;
    std::map<std::string, GLuint> loadedMaterialTextures;
    const auto loadMaterialTexture = [&loadedMaterialTextures](
        const std::string& textureName) -> GLuint
    {
        if (textureName.empty())
            return 0;

        auto texture = loadedMaterialTextures.find(textureName);
        if (texture == loadedMaterialTextures.end())
        {
            const std::string filename = ProjectPath("data/" + textureName);
            const GLuint textureId = LoadTextureImage(filename.c_str(), GL_REPEAT, 0);
            texture = loadedMaterialTextures.emplace(textureName, textureId).first;
        }
        return texture->second;
    };
    for (const tinyobj::material_t& material : architecturemodel.materials)
    {
        architectureMaterialTextures.push_back(MaterialTextures{
            loadMaterialTexture(material.diffuse_texname),
            loadMaterialTexture(material.emissive_texname)});
    }
    BuildTrianglesAndAddToVirtualScene(&architecturemodel, architectureMaterialTextures);
    const char* gasLightObjectNames[g_PointLightCount] = {
        "GasstationLight_LOW",
        "GasstationLight_LOW.001"
    };
    for (int light = 0; light < g_PointLightCount; ++light)
    {
        glm::vec3 boundsMin(std::numeric_limits<float>::max());
        glm::vec3 boundsMax(std::numeric_limits<float>::lowest());
        bool foundGasLight = false;
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (object.name != gasLightObjectNames[light])
                continue;

            boundsMin = glm::min(boundsMin, object.bbox_min);
            boundsMax = glm::max(boundsMax, object.bbox_max);
            foundGasLight = true;
        }
        if (!foundGasLight)
            throw std::runtime_error(
                std::string("Cannot find gas-light mesh: ") +
                gasLightObjectNames[light]);

        g_PointLightPositions[light] = glm::vec3(
            (boundsMin.x + boundsMax.x) * 0.5f,
            boundsMin.y - 0.04f,
            (boundsMin.z + boundsMax.z) * 0.5f);
    }
    CreateDirectLightShadowMaps();
    const SceneObject& yardGrass = g_VirtualScene.at("Grass");
    const float cementStartZ =
        FindNearFloorEdgeZ(architecturemodel, "Cement", g_CameraPosition.z);
    const float yardGrassBoundaryX = yardGrass.bbox_min.x;
    PrintVirtualObjectPosition("NPC_starting_point_corridor");
    PrintVirtualObjectPosition("NPC_endpoint");
    PrintVirtualObjectPosition("NPC_starting_point_yard");
    

    if ( argc > 1 )
    {
        ObjModel model(argv[1]);
        BuildTrianglesAndAddToVirtualScene(&model);
    }

    // Inicializamos o código para renderização de texto.
    TextRendering_Init();

    // Habilitamos o Z-buffer. Veja slides 104-116 do documento Aula_09_Projecoes.pdf.
    glEnable(GL_DEPTH_TEST);

    // Habilitamos o Backface Culling. Veja slides 8-13 do documento Aula_02_Fundamentos_Matematicos.pdf, slides 23-34 do documento Aula_13_Clipping_and_Culling.pdf e slides 112-123 do documento Aula_14_Laboratorio_3_Revisao.pdf.
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    RenderDirectLightShadowMaps();

    // Ficamos em um loop infinito, renderizando, até que o usuário feche a janela
    float previousFrameTime = static_cast<float>(glfwGetTime());
    while (!glfwWindowShouldClose(window))
    {
        const float currentFrameTime = static_cast<float>(glfwGetTime());
        const float deltaTime = std::min(currentFrameTime - previousFrameTime, 0.1f);
        previousFrameTime = currentFrameTime;

        const glm::vec3 cameraFront = GetCameraFront();
        const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
        const glm::vec3 movementForward = glm::normalize(
            glm::vec3(cameraFront.x, 0.0f, cameraFront.z));
        const glm::vec3 cameraRight = glm::normalize(
            glm::cross(movementForward, worldUp));
        glm::vec3 movement(0.0f);
        const float movementSpeed = 3.0f;

        // Consultamos as teclas a cada frame para não depender da repetição do teclado.
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            movement += movementForward;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            movement -= movementForward;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            movement += cameraRight;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            movement -= cameraRight;
        if(glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
            movement += worldUp;
        if(glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
            movement -= worldUp;

        if (glm::length(movement) > 0.0f)
            g_CameraPosition += glm::normalize(movement) * movementSpeed * deltaTime;

        // Aqui executamos as operações de renderização

        // Definimos a cor do fundo do framebuffer para combinar com o nevoeiro.
        // definida como coeficientes RGBA: Red, Green, Blue, Alpha; isto é:
        // Vermelho, Verde, Azul, Alpha (valor de transparência).
        // Conversaremos sobre sistemas de cores nas aulas de Modelos de Iluminação.
        //
        //           R     G     B     A
        const float inverseGamma = 1.0f / 2.2f;
        glClearColor(
            std::pow(g_FogColor.r, inverseGamma),
            std::pow(g_FogColor.g, inverseGamma),
            std::pow(g_FogColor.b, inverseGamma),
            1.0f);

        // "Pintamos" todos os pixels do framebuffer com a cor definida acima,
        // e também resetamos todos os pixels do Z-buffer (depth buffer).
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Pedimos para a GPU utilizar o programa de GPU criado acima (contendo
        // os shaders de vértice e fragmentos).
        glUseProgram(g_GpuProgramID);

        const glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);

        // Computamos a matriz "View" utilizando os parâmetros da câmera para
        // definir o sistema de coordenadas da câmera.  Veja slides 2-14, 184-190 e 236-242 do documento Aula_08_Sistemas_de_Coordenadas.pdf.
        glm::mat4 view = glm::lookAt(
            g_CameraPosition, g_CameraPosition + cameraFront, cameraUp);

        // Agora computamos a matriz de Projeção.
        glm::mat4 projection;

        // Note que, no sistema de coordenadas da câmera, os planos near e far
        // estão no sentido negativo! Veja slides 176-204 do documento Aula_09_Projecoes.pdf.
        float nearplane = -0.1f;  // Posição do "near plane"
        float farplane  = -100.0f; // Posição do "far plane"

        if (g_UsePerspectiveProjection)
        {
            // Projeção Perspectiva.
            // Para definição do field of view (FOV), veja slides 205-215 do documento Aula_09_Projecoes.pdf.
            float field_of_view = 3.141592 / 3.0f;
            projection = Matrix_Perspective(field_of_view, g_ScreenRatio, nearplane, farplane);
        }
        else
        {
            // Projeção Ortográfica.
            // Para definição dos valores l, r, b, t ("left", "right", "bottom", "top"),
            // PARA PROJEÇÃO ORTOGRÁFICA veja slides 219-224 do documento Aula_09_Projecoes.pdf.
            // Para simular um "zoom" ortográfico, computamos o valor de "t"
            // utilizando a variável g_CameraDistance.
            float t = 1.5f*g_CameraDistance/2.5f;
            float b = -t;
            float r = t*g_ScreenRatio;
            float l = -r;
            projection = Matrix_Orthographic(l, r, b, t, nearplane, farplane);
        }

        glm::mat4 model = Matrix_Identity(); // Transformação identidade de modelagem

        // Enviamos as matrizes "view" e "projection" para a placa de vídeo
        // (GPU). Veja o arquivo "shader_vertex.glsl", onde estas são
        // efetivamente aplicadas em todos os pontos.
        glUniformMatrix4fv(g_view_uniform       , 1 , GL_FALSE , glm::value_ptr(view));
        glUniformMatrix4fv(g_projection_uniform , 1 , GL_FALSE , glm::value_ptr(projection));
        glUniformMatrix4fv(
            g_directional_shadow_matrix_uniform,
            1,
            GL_FALSE,
            glm::value_ptr(g_DirectionalLightViewProjection));
        glUniform1f(g_point_shadow_far_plane_uniform, g_PointShadowFarPlane);
        glUniform3f(g_default_light_direction_uniform, 0.4f, 1.0f, 0.25f);
        glUniform3f(g_default_light_color_uniform, 0.035f, 0.04f, 0.055f);
        for (int light = 0; light < g_PointLightCount; ++light)
        {
            const glm::vec3& position = g_PointLightPositions[light];
            glUniform3f(
                g_PointLightPositionUniforms[light],
                position.x,
                position.y,
                position.z);
        }
        glUniform3f(g_point_light_color_uniform, 1.0f, 0.88f, 0.72f);
        glUniform1f(g_point_light_intensity_uniform, 4.0f);
        glUniform1f(g_fog_cement_start_z_uniform, cementStartZ);
        glUniform1f(g_fog_yard_boundary_x_uniform, yardGrassBoundaryX);
        glUniform1f(g_fog_start_offset_uniform, g_FogStartOffset);
        glUniform1f(g_fog_end_distance_uniform, g_FogEndDistance);
        glUniform1f(g_fog_density_uniform, g_FogDensity);
        glUniform3f(
            g_fog_color_uniform,
            g_FogColor.r,
            g_FogColor.g,
            g_FogColor.b);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, g_DirectionalShadowTexture);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_CUBE_MAP, g_PointShadowCubemaps[0]);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_CUBE_MAP, g_PointShadowCubemaps[1]);
        glActiveTexture(GL_TEXTURE0);

        std::vector<std::string> transparentObjects;
        for (const auto& sceneEntry : g_VirtualScene)
        {
            const std::string& objectName = sceneEntry.first;
            if (sceneEntry.second.opacity < 1.0f)
            {
                transparentObjects.push_back(objectName);
                continue;
            }

            DrawObjectsFromTheScene(model, objectName, SPHERE);
        }

        std::sort(
            transparentObjects.begin(),
            transparentObjects.end(),
            [&view](const std::string& left, const std::string& right)
            {
                const SceneObject& leftObject = g_VirtualScene.at(left);
                const SceneObject& rightObject = g_VirtualScene.at(right);
                const glm::vec3 leftCenter = (leftObject.bbox_min + leftObject.bbox_max) * 0.5f;
                const glm::vec3 rightCenter = (rightObject.bbox_min + rightObject.bbox_max) * 0.5f;
                const float leftDepth = (view * glm::vec4(leftCenter, 1.0f)).z;
                const float rightDepth = (view * glm::vec4(rightCenter, 1.0f)).z;
                return leftDepth < rightDepth;
            });

        if (!transparentObjects.empty())
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            for (const std::string& objectName : transparentObjects)
            {
                DrawObjectsFromTheScene(model, objectName, SPHERE);
            }
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        // Imprimimos na tela os ângulos de Euler que controlam a rotação do
        // terceiro cubo.
        TextRendering_ShowEulerAngles(window);

        // Imprimimos na informação sobre a matriz de projeção sendo utilizada.
        TextRendering_ShowProjection(window);

        // Imprimimos na tela informação sobre o número de quadros renderizados
        // por segundo (frames per second).
        TextRendering_ShowFramesPerSecond(window);

        // O framebuffer onde OpenGL executa as operações de renderização não
        // é o mesmo que está sendo mostrado para o usuário, caso contrário
        // seria possível ver artefatos conhecidos como "screen tearing". A
        // chamada abaixo faz a troca dos buffers, mostrando para o usuário
        // tudo que foi renderizado pelas funções acima.
        // Veja o link: https://en.wikipedia.org/w/index.php?title=Multiple_buffering&oldid=793452829#Double_buffering_in_computer_graphics
        glfwSwapBuffers(window);

        // Verificamos com o sistema operacional se houve alguma interação do
        // usuário (teclado, mouse, ...). Caso positivo, as funções de callback
        // definidas anteriormente usando glfwSet*Callback() serão chamadas
        // pela biblioteca GLFW.
        glfwPollEvents();
    }

    // Finalizamos o uso dos recursos do sistema operacional
    glfwTerminate();

    // Fim do programa
    return 0;
}

// Função que carrega uma imagem para ser utilizada como textura
GLuint LoadTextureImage(const char* filename, GLenum wrap_mode, GLuint textureunit)
{
    printf("Carregando imagem \"%s\"... ", filename);

    // Primeiro fazemos a leitura da imagem do disco
    stbi_set_flip_vertically_on_load(true);
    int width;
    int height;
    int channels;
    unsigned char *data = stbi_load(filename, &width, &height, &channels, 3);

    if ( data == NULL )
    {
        fprintf(stderr, "ERROR: Cannot open image file \"%s\".\n", filename);
        std::exit(EXIT_FAILURE);
    }

    printf("OK (%dx%d).\n", width, height);

    // Agora criamos objetos na GPU com OpenGL para armazenar a textura
    GLuint texture_id;
    glGenTextures(1, &texture_id);

    // Parâmetros de amostragem da textura.
    glActiveTexture(GL_TEXTURE0 + textureunit);
    glBindTexture(GL_TEXTURE_2D, texture_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_mode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_mode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Agora enviamos a imagem lida do disco para a GPU
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(data);

    return texture_id;
}

// Função que desenha um objeto armazenado em g_VirtualScene. Veja definição
// dos objetos na função BuildTrianglesAndAddToVirtualScene().
void DrawVirtualObject(const char* object_name)
{
    // "Ligamos" o VAO. Informamos que queremos utilizar os atributos de
    // vértices apontados pelo VAO criado pela função BuildTrianglesAndAddToVirtualScene(). Veja
    // comentários detalhados dentro da definição de BuildTrianglesAndAddToVirtualScene().
    glBindVertexArray(g_VirtualScene[object_name].vertex_array_object_id);

    // Setamos as variáveis "bbox_min" e "bbox_max" do fragment shader
    // com os parâmetros da axis-aligned bounding box (AABB) do modelo.
    glm::vec3 bbox_min = g_VirtualScene[object_name].bbox_min;
    glm::vec3 bbox_max = g_VirtualScene[object_name].bbox_max;
    glUniform4f(g_bbox_min_uniform, bbox_min.x, bbox_min.y, bbox_min.z, 1.0f);
    glUniform4f(g_bbox_max_uniform, bbox_max.x, bbox_max.y, bbox_max.z, 1.0f);

    // Pedimos para a GPU rasterizar os vértices dos eixos XYZ
    // apontados pelo VAO como linhas. Veja a definição de
    // g_VirtualScene[""] dentro da função BuildTrianglesAndAddToVirtualScene(), e veja
    // a documentação da função glDrawElements() em
    // http://docs.gl/gl3/glDrawElements.
    glDrawElements(
        g_VirtualScene[object_name].rendering_mode,
        g_VirtualScene[object_name].num_indices,
        GL_UNSIGNED_INT,
        (void*)(g_VirtualScene[object_name].first_index * sizeof(GLuint))
    );

    // "Desligamos" o VAO, evitando assim que operações posteriores venham a
    // alterar o mesmo. Isso evita bugs.
    glBindVertexArray(0);
}

// Função que carrega os shaders de vértices e de fragmentos que serão
// utilizados para renderização. Veja slides 180-200 do documento Aula_03_Rendering_Pipeline_Grafico.pdf.
//
void LoadShadersFromFiles()
{
    // Note que o caminho para os arquivos "shader_vertex.glsl" e
    // "shader_fragment.glsl" estão fixados, sendo que assumimos a existência
    // da seguinte estrutura no sistema de arquivos:
    //
    //    + FCG_Lab_01/
    //    |
    //    +--+ bin/
    //    |  |
    //    |  +--+ Release/  (ou Debug/ ou Linux/)
    //    |     |
    //    |     o-- main.exe
    //    |
    //    +--+ src/
    //       |
    //       o-- shader_vertex.glsl
    //       |
    //       o-- shader_fragment.glsl
    //
    GLuint vertex_shader_id =
        LoadShader_Vertex(ProjectPath("src/shader_vertex.glsl").c_str());
    GLuint fragment_shader_id =
        LoadShader_Fragment(ProjectPath("src/shader_fragment.glsl").c_str());

    // Deletamos o programa de GPU anterior, caso ele exista.
    if ( g_GpuProgramID != 0 )
        glDeleteProgram(g_GpuProgramID);

    // Criamos um programa de GPU utilizando os shaders carregados acima.
    g_GpuProgramID = CreateGpuProgram(vertex_shader_id, fragment_shader_id);

    // Buscamos o endereço das variáveis definidas dentro do Vertex Shader.
    // Utilizaremos estas variáveis para enviar dados para a placa de vídeo
    // (GPU)! Veja arquivo "shader_vertex.glsl" e "shader_fragment.glsl".
    g_model_uniform      = glGetUniformLocation(g_GpuProgramID, "model"); // Variável da matriz "model"
    g_view_uniform       = glGetUniformLocation(g_GpuProgramID, "view"); // Variável da matriz "view" em shader_vertex.glsl
    g_projection_uniform = glGetUniformLocation(g_GpuProgramID, "projection"); // Variável da matriz "projection" em shader_vertex.glsl
    g_object_id_uniform  = glGetUniformLocation(g_GpuProgramID, "object_id"); // Variável "object_id" em shader_fragment.glsl
    g_bbox_min_uniform   = glGetUniformLocation(g_GpuProgramID, "bbox_min");
    g_bbox_max_uniform   = glGetUniformLocation(g_GpuProgramID, "bbox_max");
    g_material_color_uniform = glGetUniformLocation(g_GpuProgramID, "material_color");
    g_material_specular_uniform = glGetUniformLocation(g_GpuProgramID, "material_specular");
    g_shininess_uniform = glGetUniformLocation(g_GpuProgramID, "material_shininess");
    g_opacity_uniform = glGetUniformLocation(g_GpuProgramID, "opacity");
    g_emissive_texture_uniform =
        glGetUniformLocation(g_GpuProgramID, "EmissiveTexture");
    g_has_emissive_texture_uniform =
        glGetUniformLocation(g_GpuProgramID, "has_emissive_texture");
    g_default_light_direction_uniform =
        glGetUniformLocation(g_GpuProgramID, "default_light_direction");
    g_default_light_color_uniform =
        glGetUniformLocation(g_GpuProgramID, "default_light_color");
    for (int light = 0; light < g_PointLightCount; ++light)
    {
        const std::string uniformName =
            "point_light_positions[" + std::to_string(light) + "]";
        g_PointLightPositionUniforms[light] =
            glGetUniformLocation(g_GpuProgramID, uniformName.c_str());
    }
    g_point_light_color_uniform =
        glGetUniformLocation(g_GpuProgramID, "point_light_color");
    g_point_light_intensity_uniform =
        glGetUniformLocation(g_GpuProgramID, "point_light_intensity");
    g_directional_shadow_matrix_uniform =
        glGetUniformLocation(g_GpuProgramID, "directional_shadow_matrix");
    g_point_shadow_far_plane_uniform =
        glGetUniformLocation(g_GpuProgramID, "point_shadow_far_plane");
    g_shadow_receiver_uniform =
        glGetUniformLocation(g_GpuProgramID, "shadow_receiver");
    g_fog_cement_start_z_uniform =
        glGetUniformLocation(g_GpuProgramID, "fog_cement_start_z");
    g_fog_yard_boundary_x_uniform =
        glGetUniformLocation(g_GpuProgramID, "fog_yard_boundary_x");
    g_fog_start_offset_uniform =
        glGetUniformLocation(g_GpuProgramID, "fog_start_offset");
    g_fog_end_distance_uniform =
        glGetUniformLocation(g_GpuProgramID, "fog_end_distance");
    g_fog_density_uniform =
        glGetUniformLocation(g_GpuProgramID, "fog_density");
    g_fog_color_uniform =
        glGetUniformLocation(g_GpuProgramID, "fog_color");

    // Variáveis em "shader_fragment.glsl" para acesso das imagens de textura
    glUseProgram(g_GpuProgramID);
    glUniform1i(glGetUniformLocation(g_GpuProgramID, "TextureImage0"), 0);
    glUniform1i(glGetUniformLocation(g_GpuProgramID, "TextureImage1"), 1);
    glUniform1i(glGetUniformLocation(g_GpuProgramID, "TextureImage2"), 2);
    glUniform1i(glGetUniformLocation(g_GpuProgramID, "directional_shadow_map"), 3);
    glUniform1i(glGetUniformLocation(g_GpuProgramID, "point_shadow_map0"), 4);
    glUniform1i(g_emissive_texture_uniform, 5);
    glUniform1i(glGetUniformLocation(g_GpuProgramID, "point_shadow_map1"), 6);
    glUseProgram(0);
}

// Função que pega a matriz M e guarda a mesma no topo da pilha
void PushMatrix(glm::mat4 M)
{
    g_MatrixStack.push(M);
}

// Função que remove a matriz atualmente no topo da pilha e armazena a mesma na variável M
void PopMatrix(glm::mat4& M)
{
    if ( g_MatrixStack.empty() )
    {
        M = Matrix_Identity();
    }
    else
    {
        M = g_MatrixStack.top();
        g_MatrixStack.pop();
    }
}

// Função que computa as normais de um ObjModel, caso elas não tenham sido
// especificadas dentro do arquivo ".obj"
void ComputeNormals(ObjModel* model)
{
    if ( !model->attrib.normals.empty() )
        return;

    // Primeiro computamos as normais para todos os TRIÂNGULOS.
    // Segundo, computamos as normais dos VÉRTICES através do método proposto
    // por Gouraud, onde a normal de cada vértice vai ser a média das normais de
    // todas as faces que compartilham este vértice e que pertencem ao mesmo "smoothing group".

    // Obtemos a lista dos smoothing groups que existem no objeto
    std::set<unsigned int> sgroup_ids;
    for (size_t shape = 0; shape < model->shapes.size(); ++shape)
    {
        size_t num_triangles = model->shapes[shape].mesh.num_face_vertices.size();

        assert(model->shapes[shape].mesh.smoothing_group_ids.size() == num_triangles);

        for (size_t triangle = 0; triangle < num_triangles; ++triangle)
        {
            assert(model->shapes[shape].mesh.num_face_vertices[triangle] == 3);
            unsigned int sgroup = model->shapes[shape].mesh.smoothing_group_ids[triangle];
            assert(sgroup >= 0);
            sgroup_ids.insert(sgroup);
        }
    }

    size_t num_vertices = model->attrib.vertices.size() / 3;
    model->attrib.normals.reserve( 3*num_vertices );

    // Processamos um smoothing group por vez
    for (const unsigned int & sgroup : sgroup_ids)
    {
        std::vector<int> num_triangles_per_vertex(num_vertices, 0);
        std::vector<glm::vec4> vertex_normals(num_vertices, glm::vec4(0.0f,0.0f,0.0f,0.0f));

        // Acumulamos as normais dos vértices de todos triângulos deste smoothing group
        for (size_t shape = 0; shape < model->shapes.size(); ++shape)
        {
            size_t num_triangles = model->shapes[shape].mesh.num_face_vertices.size();

            for (size_t triangle = 0; triangle < num_triangles; ++triangle)
            {
                unsigned int sgroup_tri = model->shapes[shape].mesh.smoothing_group_ids[triangle];

                if (sgroup_tri != sgroup)
                    continue;

                glm::vec4  vertices[3];
                for (size_t vertex = 0; vertex < 3; ++vertex)
                {
                    tinyobj::index_t idx = model->shapes[shape].mesh.indices[3*triangle + vertex];
                    const float vx = model->attrib.vertices[3*idx.vertex_index + 0];
                    const float vy = model->attrib.vertices[3*idx.vertex_index + 1];
                    const float vz = model->attrib.vertices[3*idx.vertex_index + 2];
                    vertices[vertex] = glm::vec4(vx,vy,vz,1.0);
                }

                const glm::vec4  a = vertices[0];
                const glm::vec4  b = vertices[1];
                const glm::vec4  c = vertices[2];

                const glm::vec4  n = crossproduct(b-a,c-a);

                for (size_t vertex = 0; vertex < 3; ++vertex)
                {
                    tinyobj::index_t idx = model->shapes[shape].mesh.indices[3*triangle + vertex];
                    num_triangles_per_vertex[idx.vertex_index] += 1;
                    vertex_normals[idx.vertex_index] += n;
                }
            }
        }

        // Computamos a média das normais acumuladas
        std::vector<size_t> normal_indices(num_vertices, 0);

        for (size_t vertex_index = 0; vertex_index < vertex_normals.size(); ++vertex_index)
        {
            if (num_triangles_per_vertex[vertex_index] == 0)
                continue;

            glm::vec4 n = vertex_normals[vertex_index] / (float)num_triangles_per_vertex[vertex_index];
            n /= norm(n);

            model->attrib.normals.push_back( n.x );
            model->attrib.normals.push_back( n.y );
            model->attrib.normals.push_back( n.z );

            size_t normal_index = (model->attrib.normals.size() / 3) - 1;
            normal_indices[vertex_index] = normal_index;
        }

        // Escrevemos os índices das normais para os vértices dos triângulos deste smoothing group
        for (size_t shape = 0; shape < model->shapes.size(); ++shape)
        {
            size_t num_triangles = model->shapes[shape].mesh.num_face_vertices.size();

            for (size_t triangle = 0; triangle < num_triangles; ++triangle)
            {
                unsigned int sgroup_tri = model->shapes[shape].mesh.smoothing_group_ids[triangle];

                if (sgroup_tri != sgroup)
                    continue;

                for (size_t vertex = 0; vertex < 3; ++vertex)
                {
                    tinyobj::index_t idx = model->shapes[shape].mesh.indices[3*triangle + vertex];
                    model->shapes[shape].mesh.indices[3*triangle + vertex].normal_index =
                        normal_indices[ idx.vertex_index ];
                }
            }
        }

    }
}

// Constrói triângulos para futura renderização a partir de um ObjModel.
void BuildTrianglesAndAddToVirtualScene(
    ObjModel* model,
    const std::vector<MaterialTextures>& materialTextures)
{
    GLuint vertex_array_object_id;
    glGenVertexArrays(1, &vertex_array_object_id);
    glBindVertexArray(vertex_array_object_id);

    std::vector<GLuint> indices;
    std::vector<float>  model_coefficients;
    std::vector<float>  normal_coefficients;
    std::vector<float>  texture_coefficients;

    for (size_t shape = 0; shape < model->shapes.size(); ++shape)
    {
        size_t num_triangles = model->shapes[shape].mesh.num_face_vertices.size();
        std::map<int, std::vector<size_t>> trianglesByMaterial;
        if (materialTextures.empty())
        {
            for (size_t triangle = 0; triangle < num_triangles; ++triangle)
                trianglesByMaterial[-1].push_back(triangle);
        }
        else
        {
            for (size_t triangle = 0; triangle < num_triangles; ++triangle)
            {
                const int materialId = triangle < model->shapes[shape].mesh.material_ids.size()
                    ? model->shapes[shape].mesh.material_ids[triangle]
                    : -1;
                trianglesByMaterial[materialId].push_back(triangle);
            }
        }

        for (const auto& materialGroup : trianglesByMaterial)
        {
            const int materialId = materialGroup.first;
            const size_t first_index = indices.size();

            const float minval = std::numeric_limits<float>::lowest();
            const float maxval = std::numeric_limits<float>::max();
            glm::vec3 bbox_min(maxval, maxval, maxval);
            glm::vec3 bbox_max(minval, minval, minval);

            for (size_t triangle : materialGroup.second)
            {
                assert(model->shapes[shape].mesh.num_face_vertices[triangle] == 3);

                for (size_t vertex = 0; vertex < 3; ++vertex)
                {
                    tinyobj::index_t idx = model->shapes[shape].mesh.indices[3*triangle + vertex];
                    indices.push_back(static_cast<GLuint>(indices.size()));

                    const float vx = model->attrib.vertices[3*idx.vertex_index + 0];
                    const float vy = model->attrib.vertices[3*idx.vertex_index + 1];
                    const float vz = model->attrib.vertices[3*idx.vertex_index + 2];
                    model_coefficients.push_back(vx);
                    model_coefficients.push_back(vy);
                    model_coefficients.push_back(vz);
                    model_coefficients.push_back(1.0f);

                    bbox_min.x = std::min(bbox_min.x, vx);
                    bbox_min.y = std::min(bbox_min.y, vy);
                    bbox_min.z = std::min(bbox_min.z, vz);
                    bbox_max.x = std::max(bbox_max.x, vx);
                    bbox_max.y = std::max(bbox_max.y, vy);
                    bbox_max.z = std::max(bbox_max.z, vz);

                    if (idx.normal_index != -1)
                    {
                        const float nx = model->attrib.normals[3*idx.normal_index + 0];
                        const float ny = model->attrib.normals[3*idx.normal_index + 1];
                        const float nz = model->attrib.normals[3*idx.normal_index + 2];
                        normal_coefficients.push_back(nx);
                        normal_coefficients.push_back(ny);
                        normal_coefficients.push_back(nz);
                        normal_coefficients.push_back(0.0f);
                    }

                    if (idx.texcoord_index != -1)
                    {
                        const float u = model->attrib.texcoords[2*idx.texcoord_index + 0];
                        const float v = model->attrib.texcoords[2*idx.texcoord_index + 1];
                        texture_coefficients.push_back(u);
                        texture_coefficients.push_back(v);
                    }
                }
            }

            if (indices.size() == first_index)
                continue;

            SceneObject theobject;
            theobject.name = model->shapes[shape].name;
            theobject.first_index = first_index;
            theobject.num_indices = indices.size() - first_index;
            theobject.rendering_mode = GL_TRIANGLES;
            theobject.vertex_array_object_id = vertex_array_object_id;
            theobject.bbox_min = bbox_min;
            theobject.bbox_max = bbox_max;
            theobject.texture_id = materialId >= 0 &&
                static_cast<size_t>(materialId) < materialTextures.size()
                ? materialTextures[materialId].diffuse
                : 0;
            theobject.emissive_texture_id = materialId >= 0 &&
                static_cast<size_t>(materialId) < materialTextures.size()
                ? materialTextures[materialId].emissive
                : 0;
            theobject.opacity = 1.0f;
            theobject.material_color = glm::vec3(1.0f);
            theobject.material_specular = glm::vec3(0.25f);
            theobject.shininess = 32.0f;
            if (materialId >= 0 &&
                static_cast<size_t>(materialId) < model->materials.size())
            {
                const tinyobj::material_t& material = model->materials[materialId];
                theobject.opacity = std::max(
                    0.0f,
                    std::min(1.0f, static_cast<float>(material.dissolve)));
                theobject.material_color = glm::vec3(
                    static_cast<float>(material.diffuse[0]),
                    static_cast<float>(material.diffuse[1]),
                    static_cast<float>(material.diffuse[2]));
                theobject.material_specular = glm::vec3(
                    static_cast<float>(material.specular[0]),
                    static_cast<float>(material.specular[1]),
                    static_cast<float>(material.specular[2]));
                theobject.shininess = std::max(
                    1.0f,
                    std::min(512.0f, static_cast<float>(material.shininess)));
            }

            std::string sceneObjectKey = theobject.name;
            if (trianglesByMaterial.size() > 1)
                sceneObjectKey += "#material_" + std::to_string(materialId);
            g_VirtualScene[sceneObjectKey] = theobject;
        }
    }

    GLuint VBO_model_coefficients_id;
    glGenBuffers(1, &VBO_model_coefficients_id);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_model_coefficients_id);
    glBufferData(GL_ARRAY_BUFFER, model_coefficients.size() * sizeof(float), NULL, GL_STATIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, model_coefficients.size() * sizeof(float), model_coefficients.data());
    GLuint location = 0; // "(location = 0)" em "shader_vertex.glsl"
    GLint  number_of_dimensions = 4; // vec4 em "shader_vertex.glsl"
    glVertexAttribPointer(location, number_of_dimensions, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(location);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if ( !normal_coefficients.empty() )
    {
        GLuint VBO_normal_coefficients_id;
        glGenBuffers(1, &VBO_normal_coefficients_id);
        glBindBuffer(GL_ARRAY_BUFFER, VBO_normal_coefficients_id);
        glBufferData(GL_ARRAY_BUFFER, normal_coefficients.size() * sizeof(float), NULL, GL_STATIC_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, normal_coefficients.size() * sizeof(float), normal_coefficients.data());
        location = 1; // "(location = 1)" em "shader_vertex.glsl"
        number_of_dimensions = 4; // vec4 em "shader_vertex.glsl"
        glVertexAttribPointer(location, number_of_dimensions, GL_FLOAT, GL_FALSE, 0, 0);
        glEnableVertexAttribArray(location);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    if ( !texture_coefficients.empty() )
    {
        GLuint VBO_texture_coefficients_id;
        glGenBuffers(1, &VBO_texture_coefficients_id);
        glBindBuffer(GL_ARRAY_BUFFER, VBO_texture_coefficients_id);
        glBufferData(GL_ARRAY_BUFFER, texture_coefficients.size() * sizeof(float), NULL, GL_STATIC_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, texture_coefficients.size() * sizeof(float), texture_coefficients.data());
        location = 2; // "(location = 1)" em "shader_vertex.glsl"
        number_of_dimensions = 2; // vec2 em "shader_vertex.glsl"
        glVertexAttribPointer(location, number_of_dimensions, GL_FLOAT, GL_FALSE, 0, 0);
        glEnableVertexAttribArray(location);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    GLuint indices_id;
    glGenBuffers(1, &indices_id);

    // "Ligamos" o buffer. Note que o tipo agora é GL_ELEMENT_ARRAY_BUFFER.
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices_id);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), NULL, GL_STATIC_DRAW);
    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, indices.size() * sizeof(GLuint), indices.data());
    // glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); // XXX Errado!
    //

    // "Desligamos" o VAO, evitando assim que operações posteriores venham a
    // alterar o mesmo. Isso evita bugs.
    glBindVertexArray(0);
}

// Carrega um Vertex Shader de um arquivo GLSL. Veja definição de LoadShader() abaixo.
GLuint LoadShader_Vertex(const char* filename)
{
    // Criamos um identificador (ID) para este shader, informando que o mesmo
    // será aplicado nos vértices.
    GLuint vertex_shader_id = glCreateShader(GL_VERTEX_SHADER);

    // Carregamos e compilamos o shader
    LoadShader(filename, vertex_shader_id);

    // Retorna o ID gerado acima
    return vertex_shader_id;
}

// Carrega um Fragment Shader de um arquivo GLSL . Veja definição de LoadShader() abaixo.
GLuint LoadShader_Fragment(const char* filename)
{
    // Criamos um identificador (ID) para este shader, informando que o mesmo
    // será aplicado nos fragmentos.
    GLuint fragment_shader_id = glCreateShader(GL_FRAGMENT_SHADER);

    // Carregamos e compilamos o shader
    LoadShader(filename, fragment_shader_id);

    // Retorna o ID gerado acima
    return fragment_shader_id;
}

// Função auxilar, utilizada pelas duas funções acima. Carrega código de GPU de
// um arquivo GLSL e faz sua compilação.
void LoadShader(const char* filename, GLuint shader_id)
{
    // Lemos o arquivo de texto indicado pela variável "filename"
    // e colocamos seu conteúdo em memória, apontado pela variável
    // "shader_string".
    std::ifstream file;
    try {
        file.exceptions(std::ifstream::failbit);
        file.open(filename);
    } catch ( std::exception& e ) {
        fprintf(stderr, "ERROR: Cannot open file \"%s\".\n", filename);
        std::exit(EXIT_FAILURE);
    }
    std::stringstream shader;
    shader << file.rdbuf();
    std::string str = shader.str();
    const GLchar* shader_string = str.c_str();
    const GLint   shader_string_length = static_cast<GLint>( str.length() );

    // Define o código do shader GLSL, contido na string "shader_string"
    glShaderSource(shader_id, 1, &shader_string, &shader_string_length);

    // Compila o código do shader GLSL (em tempo de execução)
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
            output += "ERROR: OpenGL compilation of \"";
            output += filename;
            output += "\" failed.\n";
            output += "== Start of compilation log\n";
            output += log;
            output += "== End of compilation log\n";
        }
        else
        {
            output += "WARNING: OpenGL compilation of \"";
            output += filename;
            output += "\".\n";
            output += "== Start of compilation log\n";
            output += log;
            output += "== End of compilation log\n";
        }

        fprintf(stderr, "%s", output.c_str());
    }

    // A chamada "delete" em C++ é equivalente ao "free()" do C
    delete [] log;
}

// Esta função cria um programa de GPU, o qual contém obrigatoriamente um
// Vertex Shader e um Fragment Shader.
GLuint CreateGpuProgram(GLuint vertex_shader_id, GLuint fragment_shader_id)
{
    // Criamos um identificador (ID) para este programa de GPU
    GLuint program_id = glCreateProgram();

    // Definição dos dois shaders GLSL que devem ser executados pelo programa
    glAttachShader(program_id, vertex_shader_id);
    glAttachShader(program_id, fragment_shader_id);

    // Linkagem dos shaders acima ao programa
    glLinkProgram(program_id);

    // Verificamos se ocorreu algum erro durante a linkagem
    GLint linked_ok = GL_FALSE;
    glGetProgramiv(program_id, GL_LINK_STATUS, &linked_ok);

    // Imprime no terminal qualquer erro de linkagem
    if ( linked_ok == GL_FALSE )
    {
        GLint log_length = 0;
        glGetProgramiv(program_id, GL_INFO_LOG_LENGTH, &log_length);

        // Alocamos memória para guardar o log de compilação.
        // A chamada "new" em C++ é equivalente ao "malloc()" do C.
        GLchar* log = new GLchar[log_length];

        glGetProgramInfoLog(program_id, log_length, &log_length, log);

        std::string output;

        output += "ERROR: OpenGL linking of program failed.\n";
        output += "== Start of link log\n";
        output += log;
        output += "\n== End of link log\n";

        // A chamada "delete" em C++ é equivalente ao "free()" do C
        delete [] log;

        fprintf(stderr, "%s", output.c_str());
    }

    // Os "Shader Objects" podem ser marcados para deleção após serem linkados 
    glDeleteShader(vertex_shader_id);
    glDeleteShader(fragment_shader_id);

    // Retornamos o ID gerado acima
    return program_id;
}

// Definição da função que será chamada sempre que a janela do sistema
// operacional for redimensionada, por consequência alterando o tamanho do
// "framebuffer" (região de memória onde são armazenados os pixels da imagem).
void FramebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    // Indicamos que queremos renderizar em toda região do framebuffer. A
    // função "glViewport" define o mapeamento das "normalized device
    // coordinates" (NDC) para "pixel coordinates".  Essa é a operação de
    // "Screen Mapping" ou "Viewport Mapping" vista em aula ({+ViewportMapping2+}).
    glViewport(0, 0, width, height);

    // Atualizamos também a razão que define a proporção da janela (largura /
    // altura), a qual será utilizada na definição das matrizes de projeção,
    // tal que não ocorra distorções durante o processo de "Screen Mapping"
    // acima, quando NDC é mapeado para coordenadas de pixels. Veja slides 205-215 do documento Aula_09_Projecoes.pdf.
    //
    // O cast para float é necessário pois números inteiros são arredondados ao
    // serem divididos!
    g_ScreenRatio = (float)width / height;
}

// Variáveis globais que armazenam a última posição do cursor do mouse, para
// que possamos calcular quanto que o mouse se movimentou entre dois instantes
// de tempo. Utilizadas no callback CursorPosCallback() abaixo.
double g_LastCursorPosX, g_LastCursorPosY;
bool g_CursorPositionInitialized = false;

// Função callback chamada sempre que o usuário aperta algum dos botões do mouse
void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS)
    {
        // Se o usuário pressionou o botão esquerdo do mouse, guardamos a
        // posição atual do cursor nas variáveis g_LastCursorPosX e
        // g_LastCursorPosY.  Também, setamos a variável
        // g_RightMouseButtonPressed como true, para saber que o usuário está
        // com o botão esquerdo pressionado.
        glfwGetCursorPos(window, &g_LastCursorPosX, &g_LastCursorPosY);
        g_CursorPositionInitialized = true;
        g_RightMouseButtonPressed = true;
    }
    if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_RELEASE)
    {
        // Quando o usuário soltar o botão esquerdo do mouse, atualizamos a
        // variável abaixo para false.
        g_RightMouseButtonPressed = false;
    }
    if (button == GLFW_MOUSE_BUTTON_MIDDLE && action == GLFW_PRESS)
    {
        // Se o usuário pressionou o botão esquerdo do mouse, guardamos a
        // posição atual do cursor nas variáveis g_LastCursorPosX e
        // g_LastCursorPosY.  Também, setamos a variável
        // g_MiddleMouseButtonPressed como true, para saber que o usuário está
        // com o botão esquerdo pressionado.
        glfwGetCursorPos(window, &g_LastCursorPosX, &g_LastCursorPosY);
        g_CursorPositionInitialized = true;
        g_MiddleMouseButtonPressed = true;
    }
    if (button == GLFW_MOUSE_BUTTON_MIDDLE && action == GLFW_RELEASE)
    {
        // Quando o usuário soltar o botão esquerdo do mouse, atualizamos a
        // variável abaixo para false.
        g_MiddleMouseButtonPressed = false;
    }
}

// Função callback chamada sempre que o usuário movimentar o cursor do mouse em
// cima da janela OpenGL.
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

    if (!g_RightMouseButtonPressed && !g_MiddleMouseButtonPressed)
    {
        g_CameraTheta += 0.01f*dx;
        g_CameraPhi   -= 0.01f*dy;

        float phimax = 3.141592f/2 - 0.01f;
        float phimin = -phimax;

        if (g_CameraPhi > phimax)
            g_CameraPhi = phimax;

        if (g_CameraPhi < phimin)
            g_CameraPhi = phimin;
    }

    if (g_RightMouseButtonPressed)
    {
        g_ForearmAngleZ -= 0.01f*dx;
        g_ForearmAngleX += 0.01f*dy;
    }

    if (g_MiddleMouseButtonPressed)
    {
        g_TorsoPositionX += 0.01f*dx;
        g_TorsoPositionY -= 0.01f*dy;
    }

    g_LastCursorPosX = xpos;
    g_LastCursorPosY = ypos;
}

// Função callback chamada sempre que o usuário movimenta a "rodinha" do mouse.
void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset)
{
    if (g_UsePerspectiveProjection)
    {
        g_CameraPosition += GetCameraFront() * (0.1f * static_cast<float>(yoffset));
    }
    else
    {
        g_CameraDistance -= 0.1f * static_cast<float>(yoffset);
        const float verysmallnumber = std::numeric_limits<float>::epsilon();
        if (g_CameraDistance < verysmallnumber)
            g_CameraDistance = verysmallnumber;
    }
}

void Correcao_KeyCallback(int key, int action, int mod);

// Definição da função que será chamada sempre que o usuário pressionar alguma
// tecla do teclado. Veja http://www.glfw.org/docs/latest/input_guide.html#input_key
void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mod)
{
    // =======================
    // Não modifique esta chamada! Ela é utilizada para correção automatizada dos
    // laboratórios. Deve ser sempre o primeiro comando desta função KeyCallback().
    Correcao_KeyCallback(key, action, mod);
    // =======================

    // Se o usuário pressionar a tecla ESC, fechamos a janela.
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, GL_TRUE);

    // O código abaixo implementa a seguinte lógica:
    //   Se apertar tecla X       então g_AngleX += delta;
    //   Se apertar tecla shift+X então g_AngleX -= delta;
    //   Se apertar tecla Y       então g_AngleY += delta;
    //   Se apertar tecla shift+Y então g_AngleY -= delta;
    //   Se apertar tecla Z       então g_AngleZ += delta;
    //   Se apertar tecla shift+Z então g_AngleZ -= delta;

    // if (key == GLFW_KEY_X && action == GLFW_PRESS)
    // {
    //     g_AngleX += (mod & GLFW_MOD_SHIFT) ? -delta : delta;
    // }

    // if (key == GLFW_KEY_Y && action == GLFW_PRESS)
    // {
    //     g_AngleY += (mod & GLFW_MOD_SHIFT) ? -delta : delta;
    // }
    // if (key == GLFW_KEY_Z && action == GLFW_PRESS)
    // {
    //     g_AngleZ += (mod & GLFW_MOD_SHIFT) ? -delta : delta;
    // }

    // Se o usuário apertar a tecla espaço, resetamos os ângulos de Euler para zero.
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS)
    {
        g_AngleX = 0.0f;
        g_AngleY = 0.0f;
        g_AngleZ = 0.0f;
        g_ForearmAngleX = 0.0f;
        g_ForearmAngleZ = 0.0f;
        g_TorsoPositionX = 0.0f;
        g_TorsoPositionY = 0.0f;
    }

    // Se o usuário apertar a tecla P, utilizamos projeção perspectiva.
    if (key == GLFW_KEY_P && action == GLFW_PRESS)
    {
        g_UsePerspectiveProjection = true;
    }

    // Se o usuário apertar a tecla O, utilizamos projeção ortográfica.
    if (key == GLFW_KEY_O && action == GLFW_PRESS)
    {
        g_UsePerspectiveProjection = false;
    }

    // Se o usuário apertar a tecla H, fazemos um "toggle" do texto informativo mostrado na tela.
    if (key == GLFW_KEY_H && action == GLFW_PRESS)
    {
        g_ShowInfoText = !g_ShowInfoText;
    }

    // Se o usuário apertar a tecla R, recarregamos os shaders dos arquivos "shader_fragment.glsl" e "shader_vertex.glsl".
    if (key == GLFW_KEY_R && action == GLFW_PRESS)
    {
        LoadShadersFromFiles();
        fprintf(stdout,"Shaders recarregados!\n");
        fflush(stdout);
    }
}

// Definimos o callback para impressão de erros da GLFW no terminal
void ErrorCallback(int error, const char* description)
{
    fprintf(stderr, "ERROR: GLFW: %s\n", description);
}

// Esta função recebe um vértice com coordenadas de modelo p_model e passa o
// mesmo por todos os sistemas de coordenadas armazenados nas matrizes model,
// view, e projection; e escreve na tela as matrizes e pontos resultantes
// dessas transformações.
void TextRendering_ShowModelViewProjection(
    GLFWwindow* window,
    glm::mat4 projection,
    glm::mat4 view,
    glm::mat4 model,
    glm::vec4 p_model
)
{
    if ( !g_ShowInfoText )
        return;

    glm::vec4 p_world = model*p_model;
    glm::vec4 p_camera = view*p_world;
    glm::vec4 p_clip = projection*p_camera;
    glm::vec4 p_ndc = p_clip / p_clip.w;

    float pad = TextRendering_LineHeight(window);

    TextRendering_PrintString(window, " Model matrix             Model     In World Coords.", -1.0f, 1.0f-pad, 1.0f);
    TextRendering_PrintMatrixVectorProduct(window, model, p_model, -1.0f, 1.0f-2*pad, 1.0f);

    TextRendering_PrintString(window, "                                        |  ", -1.0f, 1.0f-6*pad, 1.0f);
    TextRendering_PrintString(window, "                            .-----------'  ", -1.0f, 1.0f-7*pad, 1.0f);
    TextRendering_PrintString(window, "                            V              ", -1.0f, 1.0f-8*pad, 1.0f);

    TextRendering_PrintString(window, " View matrix              World     In Camera Coords.", -1.0f, 1.0f-9*pad, 1.0f);
    TextRendering_PrintMatrixVectorProduct(window, view, p_world, -1.0f, 1.0f-10*pad, 1.0f);

    TextRendering_PrintString(window, "                                        |  ", -1.0f, 1.0f-14*pad, 1.0f);
    TextRendering_PrintString(window, "                            .-----------'  ", -1.0f, 1.0f-15*pad, 1.0f);
    TextRendering_PrintString(window, "                            V              ", -1.0f, 1.0f-16*pad, 1.0f);

    TextRendering_PrintString(window, " Projection matrix        Camera                    In NDC", -1.0f, 1.0f-17*pad, 1.0f);
    TextRendering_PrintMatrixVectorProductDivW(window, projection, p_camera, -1.0f, 1.0f-18*pad, 1.0f);

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    glm::vec2 a = glm::vec2(-1, -1);
    glm::vec2 b = glm::vec2(+1, +1);
    glm::vec2 p = glm::vec2( 0,  0);
    glm::vec2 q = glm::vec2(width, height);

    glm::mat4 viewport_mapping = Matrix(
        (q.x - p.x)/(b.x-a.x), 0.0f, 0.0f, (b.x*p.x - a.x*q.x)/(b.x-a.x),
        0.0f, (q.y - p.y)/(b.y-a.y), 0.0f, (b.y*p.y - a.y*q.y)/(b.y-a.y),
        0.0f , 0.0f , 1.0f , 0.0f ,
        0.0f , 0.0f , 0.0f , 1.0f
    );

    TextRendering_PrintString(window, "                                                       |  ", -1.0f, 1.0f-22*pad, 1.0f);
    TextRendering_PrintString(window, "                            .--------------------------'  ", -1.0f, 1.0f-23*pad, 1.0f);
    TextRendering_PrintString(window, "                            V                           ", -1.0f, 1.0f-24*pad, 1.0f);

    TextRendering_PrintString(window, " Viewport matrix           NDC      In Pixel Coords.", -1.0f, 1.0f-25*pad, 1.0f);
    TextRendering_PrintMatrixVectorProductMoreDigits(window, viewport_mapping, p_ndc, -1.0f, 1.0f-26*pad, 1.0f);
}

// Escrevemos na tela os ângulos de Euler definidos nas variáveis globais
// g_AngleX, g_AngleY, e g_AngleZ.
void TextRendering_ShowEulerAngles(GLFWwindow* window)
{
    if ( !g_ShowInfoText )
        return;

    float pad = TextRendering_LineHeight(window);

    char buffer[80];
    snprintf(buffer, 80, "Euler Angles rotation matrix = Z(%.2f)*Y(%.2f)*X(%.2f)\n", g_AngleZ, g_AngleY, g_AngleX);

    TextRendering_PrintString(window, buffer, -1.0f+pad/10, -1.0f+2*pad/10, 1.0f);
}

// Escrevemos na tela qual matriz de projeção está sendo utilizada.
void TextRendering_ShowProjection(GLFWwindow* window)
{
    if ( !g_ShowInfoText )
        return;

    float lineheight = TextRendering_LineHeight(window);
    float charwidth = TextRendering_CharWidth(window);

    if ( g_UsePerspectiveProjection )
        TextRendering_PrintString(window, "Perspective", 1.0f-13*charwidth, -1.0f+2*lineheight/10, 1.0f);
    else
        TextRendering_PrintString(window, "Orthographic", 1.0f-13*charwidth, -1.0f+2*lineheight/10, 1.0f);
}

// Escrevemos na tela o número de quadros renderizados por segundo (frames per
// second).
void TextRendering_ShowFramesPerSecond(GLFWwindow* window)
{
    if ( !g_ShowInfoText )
        return;

    // Variáveis estáticas (static) mantém seus valores entre chamadas
    // subsequentes da função!
    static float old_seconds = (float)glfwGetTime();
    static int   ellapsed_frames = 0;
    static char  buffer[20] = "?? fps";
    static int   numchars = 7;

    ellapsed_frames += 1;

    // Recuperamos o número de segundos que passou desde a execução do programa
    float seconds = (float)glfwGetTime();

    // Número de segundos desde o último cálculo do fps
    float ellapsed_seconds = seconds - old_seconds;

    if ( ellapsed_seconds > 1.0f )
    {
        numchars = snprintf(buffer, 20, "%.2f fps", ellapsed_frames / ellapsed_seconds);
    
        old_seconds = seconds;
        ellapsed_frames = 0;
    }

    float lineheight = TextRendering_LineHeight(window);
    float charwidth = TextRendering_CharWidth(window);

    TextRendering_PrintString(window, buffer, 1.0f-(numchars + 1)*charwidth, 1.0f-lineheight, 1.0f);
}

// Função para debugging: imprime no terminal todas informações de um modelo
// geométrico carregado de um arquivo ".obj".
// Veja: https://github.com/syoyo/tinyobjloader/blob/22883def8db9ef1f3ffb9b404318e7dd25fdbb51/loader_example.cc#L98
void PrintObjModelInfo(ObjModel* model)
{
  const tinyobj::attrib_t                & attrib    = model->attrib;
  const std::vector<tinyobj::shape_t>    & shapes    = model->shapes;
  const std::vector<tinyobj::material_t> & materials = model->materials;

  printf("# of vertices  : %d\n", (int)(attrib.vertices.size() / 3));
  printf("# of normals   : %d\n", (int)(attrib.normals.size() / 3));
  printf("# of texcoords : %d\n", (int)(attrib.texcoords.size() / 2));
  printf("# of shapes    : %d\n", (int)shapes.size());
  printf("# of materials : %d\n", (int)materials.size());

  for (size_t v = 0; v < attrib.vertices.size() / 3; v++) {
    printf("  v[%ld] = (%f, %f, %f)\n", static_cast<long>(v),
           static_cast<const double>(attrib.vertices[3 * v + 0]),
           static_cast<const double>(attrib.vertices[3 * v + 1]),
           static_cast<const double>(attrib.vertices[3 * v + 2]));
  }

  for (size_t v = 0; v < attrib.normals.size() / 3; v++) {
    printf("  n[%ld] = (%f, %f, %f)\n", static_cast<long>(v),
           static_cast<const double>(attrib.normals[3 * v + 0]),
           static_cast<const double>(attrib.normals[3 * v + 1]),
           static_cast<const double>(attrib.normals[3 * v + 2]));
  }

  for (size_t v = 0; v < attrib.texcoords.size() / 2; v++) {
    printf("  uv[%ld] = (%f, %f)\n", static_cast<long>(v),
           static_cast<const double>(attrib.texcoords[2 * v + 0]),
           static_cast<const double>(attrib.texcoords[2 * v + 1]));
  }

  // For each shape
  for (size_t i = 0; i < shapes.size(); i++) {
    printf("shape[%ld].name = %s\n", static_cast<long>(i),
           shapes[i].name.c_str());
    printf("Size of shape[%ld].indices: %lu\n", static_cast<long>(i),
           static_cast<unsigned long>(shapes[i].mesh.indices.size()));

    size_t index_offset = 0;

    assert(shapes[i].mesh.num_face_vertices.size() ==
           shapes[i].mesh.material_ids.size());

    printf("shape[%ld].num_faces: %lu\n", static_cast<long>(i),
           static_cast<unsigned long>(shapes[i].mesh.num_face_vertices.size()));

    // For each face
    for (size_t f = 0; f < shapes[i].mesh.num_face_vertices.size(); f++) {
      size_t fnum = shapes[i].mesh.num_face_vertices[f];

      printf("  face[%ld].fnum = %ld\n", static_cast<long>(f),
             static_cast<unsigned long>(fnum));

      // For each vertex in the face
      for (size_t v = 0; v < fnum; v++) {
        tinyobj::index_t idx = shapes[i].mesh.indices[index_offset + v];
        printf("    face[%ld].v[%ld].idx = %d/%d/%d\n", static_cast<long>(f),
               static_cast<long>(v), idx.vertex_index, idx.normal_index,
               idx.texcoord_index);
      }

      printf("  face[%ld].material_id = %d\n", static_cast<long>(f),
             shapes[i].mesh.material_ids[f]);

      index_offset += fnum;
    }

    printf("shape[%ld].num_tags: %lu\n", static_cast<long>(i),
           static_cast<unsigned long>(shapes[i].mesh.tags.size()));
    for (size_t t = 0; t < shapes[i].mesh.tags.size(); t++) {
      printf("  tag[%ld] = %s ", static_cast<long>(t),
             shapes[i].mesh.tags[t].name.c_str());
      printf(" ints: [");
      for (size_t j = 0; j < shapes[i].mesh.tags[t].intValues.size(); ++j) {
        printf("%ld", static_cast<long>(shapes[i].mesh.tags[t].intValues[j]));
        if (j < (shapes[i].mesh.tags[t].intValues.size() - 1)) {
          printf(", ");
        }
      }
      printf("]");

      printf(" floats: [");
      for (size_t j = 0; j < shapes[i].mesh.tags[t].floatValues.size(); ++j) {
        printf("%f", static_cast<const double>(
                         shapes[i].mesh.tags[t].floatValues[j]));
        if (j < (shapes[i].mesh.tags[t].floatValues.size() - 1)) {
          printf(", ");
        }
      }
      printf("]");

      printf(" strings: [");
      for (size_t j = 0; j < shapes[i].mesh.tags[t].stringValues.size(); ++j) {
        printf("%s", shapes[i].mesh.tags[t].stringValues[j].c_str());
        if (j < (shapes[i].mesh.tags[t].stringValues.size() - 1)) {
          printf(", ");
        }
      }
      printf("]");
      printf("\n");
    }
  }

  for (size_t i = 0; i < materials.size(); i++) {
    printf("material[%ld].name = %s\n", static_cast<long>(i),
           materials[i].name.c_str());
    printf("  material.Ka = (%f, %f ,%f)\n",
           static_cast<const double>(materials[i].ambient[0]),
           static_cast<const double>(materials[i].ambient[1]),
           static_cast<const double>(materials[i].ambient[2]));
    printf("  material.Kd = (%f, %f ,%f)\n",
           static_cast<const double>(materials[i].diffuse[0]),
           static_cast<const double>(materials[i].diffuse[1]),
           static_cast<const double>(materials[i].diffuse[2]));
    printf("  material.Ks = (%f, %f ,%f)\n",
           static_cast<const double>(materials[i].specular[0]),
           static_cast<const double>(materials[i].specular[1]),
           static_cast<const double>(materials[i].specular[2]));
    printf("  material.Tr = (%f, %f ,%f)\n",
           static_cast<const double>(materials[i].transmittance[0]),
           static_cast<const double>(materials[i].transmittance[1]),
           static_cast<const double>(materials[i].transmittance[2]));
    printf("  material.Ke = (%f, %f ,%f)\n",
           static_cast<const double>(materials[i].emission[0]),
           static_cast<const double>(materials[i].emission[1]),
           static_cast<const double>(materials[i].emission[2]));
    printf("  material.Ns = %f\n",
           static_cast<const double>(materials[i].shininess));
    printf("  material.Ni = %f\n", static_cast<const double>(materials[i].ior));
    printf("  material.dissolve = %f\n",
           static_cast<const double>(materials[i].dissolve));
    printf("  material.illum = %d\n", materials[i].illum);
    printf("  material.map_Ka = %s\n", materials[i].ambient_texname.c_str());
    printf("  material.map_Kd = %s\n", materials[i].diffuse_texname.c_str());
    printf("  material.map_Ks = %s\n", materials[i].specular_texname.c_str());
    printf("  material.map_Ns = %s\n",
           materials[i].specular_highlight_texname.c_str());
    printf("  material.map_bump = %s\n", materials[i].bump_texname.c_str());
    printf("  material.map_d = %s\n", materials[i].alpha_texname.c_str());
    printf("  material.disp = %s\n", materials[i].displacement_texname.c_str());
    printf("  <<PBR>>\n");
    printf("  material.Pr     = %f\n", materials[i].roughness);
    printf("  material.Pm     = %f\n", materials[i].metallic);
    printf("  material.Ps     = %f\n", materials[i].sheen);
    printf("  material.Pc     = %f\n", materials[i].clearcoat_thickness);
    printf("  material.Pcr    = %f\n", materials[i].clearcoat_thickness);
    printf("  material.aniso  = %f\n", materials[i].anisotropy);
    printf("  material.anisor = %f\n", materials[i].anisotropy_rotation);
    printf("  material.map_Ke = %s\n", materials[i].emissive_texname.c_str());
    printf("  material.map_Pr = %s\n", materials[i].roughness_texname.c_str());
    printf("  material.map_Pm = %s\n", materials[i].metallic_texname.c_str());
    printf("  material.map_Ps = %s\n", materials[i].sheen_texname.c_str());
    printf("  material.norm   = %s\n", materials[i].normal_texname.c_str());
    std::map<std::string, std::string>::const_iterator it(
        materials[i].unknown_parameter.begin());
    std::map<std::string, std::string>::const_iterator itEnd(
        materials[i].unknown_parameter.end());

    for (; it != itEnd; it++) {
      printf("  material.%s = %s\n", it->first.c_str(), it->second.c_str());
    }
    printf("\n");
  }
}

// set makeprg=cd\ ..\ &&\ make\ run\ >/dev/null
// vim: set spell spelllang=pt_br :

