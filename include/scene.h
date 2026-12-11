#ifndef SCENE_H
#define SCENE_H

#include "shader_program.h"

#include <glad/glad.h>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <tiny_obj_loader.h>

#include <string>
#include <cstddef>
#include <vector>

namespace Scene
{
    struct ObjModel
    {
        tinyobj::attrib_t attrib;
        std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials;

        ObjModel(
            const char* filename,
            const char* basepath = nullptr,
            bool triangulate = true);
    };

    struct Bounds
    {
        glm::vec3 min;
        glm::vec3 max;
    };

    enum class InteractionTarget
    {
        None,
        Window,
        Door,
        ComputerScreen,
        Customer,
        Wardrobe,
        SnackSpace
    };

    void RenderNpcModel(
        const glm::vec3& center,
        const glm::vec3& dimensions,
        const ShaderProgram::Uniforms& uniforms,
        GLuint sphereTexture,
        const std::string& npcName,
        float rotationYRadians = 0.0f);


    struct InteractionHit
    {
        InteractionTarget target;
        std::size_t instanceIndex;
        std::string objectName;
    };

    struct InteractionResult
    {
        InteractionTarget target;
        bool shadowCastersChanged;
    };

    Bounds GetComputerScreenBounds();
    ObjModel LoadModel(
        const char* filename,
        const std::string& materialTextureDirectory = std::string());
    void LoadObjectInstances(const char* filename);
    void ResetInteractiveState();
    void ToggleFrontWindows();
    bool AreFrontWindowsOpen();
    glm::vec3 GetFrontWindowMonsterSpawnPoint(std::size_t windowIndex);
    bool FindFloorPointBelow(
        const glm::vec3& origin,
        float maxDistance,
        glm::vec3& floorPoint);
    void ToggleEntryDoor();
    bool IsEntryDoorOpen();
    Bounds GetEntryDoorClosedBounds();
    bool DoBoundsIntersect(const Bounds& first, const Bounds& second);
    InteractionResult InteractWithTarget(
        const glm::vec3& origin,
        const glm::vec3& direction,
        float maxDistance,
        bool acceptCustomer);
    InteractionHit GetInteractionHit(
        const glm::vec3& origin,
        const glm::vec3& direction,
        float maxDistance);
    void RenderInteractionTarget(
        const InteractionHit& hit,
        GLint modelUniform);
    void RenderHeldSnack(
        const glm::mat4& view,
        const ShaderProgram::Uniforms& uniforms);
    void RenderIdCard(
        const glm::mat4& model,
        const ShaderProgram::Uniforms& uniforms);
    GLuint LoadTextureImage(
        const char* filename,
        GLenum wrapMode = GL_CLAMP_TO_EDGE,
        GLuint textureUnit = 0);
    void Render(
        const ShaderProgram::Uniforms& uniforms,
        GLuint sphereTexture);
    void RenderTransparent(
        const glm::mat4& view,
        const ShaderProgram::Uniforms& uniforms,
        GLuint sphereTexture);
    void RenderShadowCasters(GLint modelUniform);
    Bounds GetSceneBounds();
    Bounds GetObjectBounds(const std::string& objectName);
    Bounds GetIdCardBounds();
    glm::vec3 GetSceneObjectCenter(const std::string& objectName);
    float FindNearFloorEdgeZ(
        const ObjModel& model,
        const char* shapeName,
        float cameraZ);
    void PrintVirtualObjectPosition(const char* objectName);
}

#endif
