#include "scene.h"

#include "movement.h"
#include "npc.h"
#include "project_paths.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stb_image.h>

namespace Scene
{
    namespace
    {
        constexpr int SPHERE = 0;
        constexpr int FLOOR = 4;
        constexpr int TEXTURED = 5;
        constexpr int MATERIAL_COLOR = 6;
        constexpr float NpcLocalLightIntensity = 15.0f;
        constexpr float NpcLocalLightForwardOffset = 0.75f;
        constexpr float NpcLocalLightHeightOffset = 0.4f;
        const glm::vec3 NpcLocalLightColor(1.0f, 0.92f, 0.78f);
        const Bounds ComputerScreenBounds = {
            glm::vec3(-0.539905f, 0.836105f, -2.645f),
            glm::vec3(-0.334162f, 1.021006f, -2.642687f)
        };

        struct MaterialTextures
        {
            GLuint diffuse;
            GLuint emissive;
        };

        struct SceneObject
        {
            std::string name;
            size_t firstIndex;
            size_t numIndices;
            GLenum renderingMode;
            GLuint vertexArrayObjectId;
            glm::vec3 bboxMin;
            glm::vec3 bboxMax;
            GLuint textureId;
            GLuint emissiveTextureId;
            glm::vec3 materialColor;
            glm::vec3 materialSpecular;
            float shininess;
            float opacity;
        };

        struct FloorTriangle
        {
            glm::vec3 vertices[3];
        };

        std::map<std::string, SceneObject> g_VirtualScene;
        std::vector<FloorTriangle> g_FloorTriangles;

        struct ObjectPlacement
        {
            glm::vec3 center;
            float rotationYDegrees;
        };

        std::map<std::string, std::vector<ObjectPlacement>>
            g_ObjectPlacements;
        std::map<std::string, glm::vec3> g_ObjectPivots;
        std::map<std::string, size_t> g_SnackCounts;
        std::map<std::string, Bounds> g_SnackSpaceBounds;
        std::string g_HeldSnack;
        constexpr size_t InitialSnackCount = 6;
        constexpr size_t MaxSnackCount = InitialSnackCount;
        constexpr size_t MaxSnackStackHeight = 3;
        constexpr float SnackInstanceSpacingZ = 0.1f;
        constexpr float SnackInstanceSpacingX = 0.21f;
        std::array<bool, 4> g_WindowOpenStates = {{
            false, false, false, false
        }};
        constexpr size_t InteractableWindowCount = 2;
        bool g_EntryDoorOpen = false;
        constexpr float FrontWindowsOpenAngleDegrees = 45.0f;
        constexpr float EntryDoorOpenAngleDegrees = 90.0f;
        constexpr float FRONT_WINDOW_MONSTER_EXTERIOR_OFFSET = 0.5f;
        constexpr float SCENE_FLOOR_HEIGHT = 0.0f;

        struct SceneObjectInstance
        {
            glm::vec3 position;
            glm::vec3 scale;
        };

        const std::array<SceneObjectInstance, 4>& WindowGlassInstances()
        {
            static const std::array<SceneObjectInstance, 4> instances = {{
                {
                    glm::vec3(2.095286f, 1.890032f, -5.301137f),
                    glm::vec3(1.545896f, 0.849712f, 1.0f)
                },
                {
                    glm::vec3(3.819048f, 1.890032f, -5.301137f),
                    glm::vec3(1.700028f, 0.849712f, 1.0f)
                },
                {
                    glm::vec3(-1.408072f, 2.100980f, -5.301137f),
                    glm::vec3(1.401845f, 0.749443f, 1.0f)
                },
                {
                    glm::vec3(-1.659092f, 1.856476f, 0.290001f),
                    glm::vec3(1.604484f, 0.920039f, 1.0f)
                }
            }};
            return instances;
        }

        glm::mat4 GetClosedWindowGlassModel(size_t instanceIndex)
        {
            const SceneObjectInstance& instance =
                WindowGlassInstances()[instanceIndex];
            glm::mat4 model(1.0f);
            model = glm::translate(model, instance.position);
            model = glm::scale(model, instance.scale);
            return model;
        }

        glm::mat4 GetWindowGlassModel(size_t instanceIndex)
        {
            const SceneObjectInstance& instance =
                WindowGlassInstances()[instanceIndex];
            if (!g_WindowOpenStates[instanceIndex])
                return GetClosedWindowGlassModel(instanceIndex);

            constexpr float DegreesToRadians =
                0.01745329251994329577f;
            const glm::vec3 hinge =
                instance.position + glm::vec3(0.0f, instance.scale.y, 0.0f);
            const float openAngle =
                instanceIndex < 3
                ? FrontWindowsOpenAngleDegrees
                : -FrontWindowsOpenAngleDegrees;
            glm::mat4 model(1.0f);
            model = glm::translate(model, hinge);
            model = glm::rotate(
                model,
                openAngle * DegreesToRadians,
                glm::vec3(1.0f, 0.0f, 0.0f));
            model = glm::translate(
                model, glm::vec3(0.0f, -instance.scale.y, 0.0f));
            model = glm::scale(model, instance.scale);
            return model;
        }

        glm::vec3 TransformWindowGlassPoint(
            size_t instanceIndex,
            const glm::vec3& point)
        {
            return glm::vec3(
                GetWindowGlassModel(instanceIndex) * glm::vec4(point, 1.0f));
        }

        glm::mat4 GetEntryDoorModel(const SceneObject& object)
        {
            glm::mat4 model(1.0f);
            if (!g_EntryDoorOpen)
                return model;

            constexpr float DegreesToRadians =
                0.01745329251994329577f;
            const glm::vec3 hinge(
                (object.bboxMin.x + object.bboxMax.x) * 0.5f,
                0.0f,
                object.bboxMax.z);
            model = glm::translate(model, hinge);
            model = glm::rotate(
                model,
                EntryDoorOpenAngleDegrees * DegreesToRadians,
                glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::translate(model, -hinge);
            return model;
        }

        bool IsNpcOverlappingClosedEntryDoor()
        {
            PlayerHitbox::EllipsoidShape npcHitbox;
            if (!NPC::GetHitbox(npcHitbox))
                return false;

            const Bounds doorBounds = GetEntryDoorClosedBounds();
            const Bounds npcBounds = {
                npcHitbox.center - npcHitbox.radii,
                npcHitbox.center + npcHitbox.radii
            };
            return DoBoundsIntersect(npcBounds, doorBounds);
        }

        glm::mat4 GetObjectPlacementModel(
            const ObjectPlacement& placement,
            const glm::vec3& pivot)
        {
            constexpr float DegreesToRadians =
                0.01745329251994329577f;
            glm::mat4 model(1.0f);
            model = glm::translate(model, placement.center);
            model = glm::rotate(
                model,
                placement.rotationYDegrees * DegreesToRadians,
                glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::translate(model, -pivot);
            return model;
        }

        Bounds TransformBounds(
            const glm::vec3& minimum,
            const glm::vec3& maximum,
            const glm::mat4& model)
        {
            Bounds bounds = {
                glm::vec3(std::numeric_limits<float>::max()),
                glm::vec3(std::numeric_limits<float>::lowest())
            };
            for (int corner = 0; corner < 8; ++corner)
            {
                const glm::vec3 point(
                    (corner & 1) != 0 ? maximum.x : minimum.x,
                    (corner & 2) != 0 ? maximum.y : minimum.y,
                    (corner & 4) != 0 ? maximum.z : minimum.z);
                const glm::vec3 transformed =
                    glm::vec3(model * glm::vec4(point, 1.0f));
                bounds.min = glm::min(bounds.min, transformed);
                bounds.max = glm::max(bounds.max, transformed);
            }
            return bounds;
        }

        bool IntersectRayBounds(
            const glm::vec3& origin,
            const glm::vec3& direction,
            const glm::vec3& minimum,
            const glm::vec3& maximum,
            float maxDistance,
            float& distance)
        {
            float nearDistance = 0.0f;
            float farDistance = maxDistance;
            for (int axis = 0; axis < 3; ++axis)
            {
                if (std::abs(direction[axis]) <= 1e-6f)
                {
                    if (origin[axis] < minimum[axis] ||
                        origin[axis] > maximum[axis])
                    {
                        return false;
                    }
                    continue;
                }

                float first =
                    (minimum[axis] - origin[axis]) / direction[axis];
                float second =
                    (maximum[axis] - origin[axis]) / direction[axis];
                if (first > second)
                    std::swap(first, second);
                nearDistance = std::max(nearDistance, first);
                farDistance = std::min(farDistance, second);
                if (nearDistance > farDistance)
                    return false;
            }

            if (farDistance < 0.0f)
                return false;
            distance = nearDistance >= 0.0f ? nearDistance : farDistance;
            return distance <= maxDistance;
        }

        void IncludeBounds(Bounds& target, const Bounds& source)
        {
            target.min = glm::min(target.min, source.min);
            target.max = glm::max(target.max, source.max);
        }

        glm::vec3 GetShapeBoundsCenter(
            const ObjModel& model,
            const tinyobj::shape_t& shape)
        {
            glm::vec3 minimum(std::numeric_limits<float>::max());
            glm::vec3 maximum(std::numeric_limits<float>::lowest());
            for (const tinyobj::index_t& index : shape.mesh.indices)
            {
                const glm::vec3 point(
                    model.attrib.vertices[3 * index.vertex_index],
                    model.attrib.vertices[3 * index.vertex_index + 1],
                    model.attrib.vertices[3 * index.vertex_index + 2]);
                minimum = glm::min(minimum, point);
                maximum = glm::max(maximum, point);
            }
            return (minimum + maximum) * 0.5f;
        }

        ObjectPlacement GetSnackPlacement(
            const glm::vec3& initialCenter,
            size_t instance)
        {
            glm::vec3 center = initialCenter;
            center.x += static_cast<float>(
                instance / MaxSnackStackHeight) * SnackInstanceSpacingX;
            center.z += static_cast<float>(
                instance % MaxSnackStackHeight) * SnackInstanceSpacingZ;
            return ObjectPlacement{center, 0.0f};
        }

        bool IsSnackObject(const std::string& objectName)
        {
            return objectName.compare(0, 6, "Snack_") == 0;
        }

        bool IsIdCardObject(const std::string& objectName)
        {
            static const char expected[] = "id_card";
            if (objectName.size() != sizeof(expected) - 1)
                return false;

            for (size_t index = 0; index < sizeof(expected) - 1; ++index)
            {
                if (std::tolower(
                        static_cast<unsigned char>(objectName[index])) !=
                    expected[index])
                {
                    return false;
                }
            }
            return true;
        }

        bool IsRepeatedInstanceCopy(const std::string& shapeName)
        {
            for (const auto& entry : g_ObjectPlacements)
            {
                const std::string prefix = entry.first + ".";
                if (shapeName.compare(0, prefix.size(), prefix) == 0)
                    return true;
            }
            return false;
        }

        Bounds GetObjectWorldBounds(const SceneObject& object)
        {
            Bounds bounds = {
                glm::vec3(std::numeric_limits<float>::max()),
                glm::vec3(std::numeric_limits<float>::lowest())
            };

            if (object.name == "window_glass")
            {
                for (size_t instanceIndex = 0;
                     instanceIndex < WindowGlassInstances().size();
                     ++instanceIndex)
                {
                    const Bounds instanceBounds = TransformBounds(
                        object.bboxMin,
                        object.bboxMax,
                        GetWindowGlassModel(instanceIndex));
                    IncludeBounds(bounds, instanceBounds);
                }
                return bounds;
            }

            if (object.name == "main_entry_door_barrier")
            {
                return TransformBounds(
                    object.bboxMin,
                    object.bboxMax,
                    GetEntryDoorModel(object));
            }

            const auto placements = g_ObjectPlacements.find(object.name);
            if (placements == g_ObjectPlacements.end())
            {
                bounds.min = object.bboxMin;
                bounds.max = object.bboxMax;
                return bounds;
            }

            const glm::vec3& pivot = g_ObjectPivots.at(object.name);
            for (const ObjectPlacement& placement : placements->second)
            {
                const Bounds instanceBounds = TransformBounds(
                    object.bboxMin,
                    object.bboxMax,
                    GetObjectPlacementModel(placement, pivot));
                IncludeBounds(bounds, instanceBounds);
            }
            return bounds;
        }

        void RegisterSceneObjectCollisionBounds(const SceneObject& object)
        {
            if (object.name == "window_glass")
            {
                for (size_t instanceIndex = 0;
                     instanceIndex < WindowGlassInstances().size();
                     ++instanceIndex)
                {
                    const Bounds bounds = TransformBounds(
                        object.bboxMin,
                        object.bboxMax,
                        GetWindowGlassModel(instanceIndex));
                    Movement::RegisterCollisionBounds(
                        object.name, bounds.min, bounds.max);
                }
                return;
            }

            if (object.name == "main_entry_door_barrier")
            {
                Movement::RegisterCollisionBounds(
                    object.name, object.bboxMin, object.bboxMax);
                return;
            }

            const auto placements = g_ObjectPlacements.find(object.name);
            if (placements == g_ObjectPlacements.end())
            {
                Movement::RegisterCollisionBounds(
                    object.name, object.bboxMin, object.bboxMax);
                return;
            }

            const glm::vec3& pivot = g_ObjectPivots.at(object.name);
            for (const ObjectPlacement& placement : placements->second)
            {
                const Bounds bounds = TransformBounds(
                    object.bboxMin,
                    object.bboxMax,
                    GetObjectPlacementModel(placement, pivot));
                Movement::RegisterCollisionBounds(
                    object.name, bounds.min, bounds.max);
            }
        }

        std::mt19937& GetSnackRandomEngine()
        {
            static std::mt19937 engine{std::random_device{}()};
            return engine;
        }

        bool RemoveRandomSnack()
        {
            size_t remainingSnackCount = 0;
            for (const auto& snack : g_SnackCounts)
                remainingSnackCount += snack.second;
            if (remainingSnackCount == 0)
                return false;
            
            std::uniform_int_distribution<int> itemsTaken(1, remainingSnackCount);
            int quantity = itemsTaken(GetSnackRandomEngine());
            std::uniform_int_distribution<size_t> distribution(
                0, remainingSnackCount - quantity);
            size_t selectedSnack = distribution(GetSnackRandomEngine());
            for (auto& snack : g_SnackCounts)
            {
                if (selectedSnack >= snack.second)
                {
                    selectedSnack -= snack.second;
                    continue;
                }

                const auto placements =
                    g_ObjectPlacements.find(snack.first);
                if (placements == g_ObjectPlacements.end() ||
                    placements->second.size() != snack.second)
                {
                    throw std::runtime_error(
                        "Snack count does not match its scene instances: " +
                        snack.first);
                }

                placements->second.pop_back();
                --snack.second;
                return true;
            }

            throw std::runtime_error(
                "Unable to select a snack from the remaining count.");
        }

        bool HasSnackCapacity()
        {
            for (const auto& snack : g_SnackCounts)
            {
                if (snack.second < MaxSnackCount)
                    return true;
            }
            return false;
        }

        std::string GetLeastStockedSnack()
        {
            if (g_SnackCounts.empty())
                return std::string();

            size_t leastCount = std::numeric_limits<size_t>::max();
            std::vector<std::string> candidates;
            for (const auto& snack : g_SnackCounts)
            {
                if (snack.second >= MaxSnackCount)
                    continue;

                if (snack.second < leastCount)
                {
                    leastCount = snack.second;
                    candidates.clear();
                }
                if (snack.second == leastCount)
                    candidates.push_back(snack.first);
            }

            if (candidates.empty())
                return std::string();

            std::uniform_int_distribution<size_t> distribution(
                0, candidates.size() - 1);
            return candidates[distribution(GetSnackRandomEngine())];
        }

        bool PlaceHeldSnack()
        {
            if (g_HeldSnack.empty())
                return false;

            auto count = g_SnackCounts.find(g_HeldSnack);
            auto placements = g_ObjectPlacements.find(g_HeldSnack);
            auto pivot = g_ObjectPivots.find(g_HeldSnack);
            if (count == g_SnackCounts.end() ||
                placements == g_ObjectPlacements.end() ||
                pivot == g_ObjectPivots.end() ||
                placements->second.size() != count->second)
            {
                throw std::runtime_error(
                    "Held snack does not have a valid scene placement: " +
                    g_HeldSnack);
            }
            if (count->second >= MaxSnackCount)
                return false;

            bool foundObject = false;
            for (const auto& entry : g_VirtualScene)
            {
                if (entry.second.name == g_HeldSnack)
                {
                    foundObject = true;
                    break;
                }
            }
            if (!foundObject)
            {
                throw std::runtime_error(
                    "Cannot find held snack object: " + g_HeldSnack);
            }

            const ObjectPlacement placement =
                GetSnackPlacement(pivot->second, count->second);
            placements->second.push_back(placement);
            ++count->second;

            for (const auto& entry : g_VirtualScene)
            {
                const SceneObject& object = entry.second;
                if (object.name != g_HeldSnack)
                    continue;

                const Bounds placementBounds = TransformBounds(
                    object.bboxMin,
                    object.bboxMax,
                    GetObjectPlacementModel(placement, pivot->second));
                auto snackBounds =
                    g_SnackSpaceBounds.find(g_HeldSnack);
                if (snackBounds == g_SnackSpaceBounds.end())
                {
                    g_SnackSpaceBounds.emplace(
                        g_HeldSnack, placementBounds);
                }
                else
                {
                    IncludeBounds(snackBounds->second, placementBounds);
                }
            }

            g_HeldSnack.clear();
            return true;
        }

        void RefreshWindowCollisionBounds()
        {
            Movement::ClearCollisionBounds("window_glass");
            for (const auto& entry : g_VirtualScene)
            {
                if (entry.second.name == "window_glass")
                    RegisterSceneObjectCollisionBounds(entry.second);
            }
        }

        void ToggleWindow(size_t instanceIndex)
        {
            if (instanceIndex >= InteractableWindowCount)
                return;

            const bool openWindows =
                !(g_WindowOpenStates[0] && g_WindowOpenStates[1]);
            for (size_t windowIndex = 0;
                 windowIndex < InteractableWindowCount;
                 ++windowIndex)
            {
                g_WindowOpenStates[windowIndex] = openWindows;
            }
            RefreshWindowCollisionBounds();
        }

        bool IsPathDefinitionObject(const SceneObject& object)
        {
            return object.name == "NPC_starting_point_yard" ||
                object.name == "NPC_starting_point_yard.001" ||
                object.name == "NPC_starting_point_corridor" ||
                object.name == "NPC_starting_point_corridor.001" ||
                object.name == "NPC_endpoint";
        }

        void ComputeNormals(ObjModel& model)
        {
            if (!model.attrib.normals.empty())
                return;

            std::set<unsigned int> smoothingGroupIds;
            for (const tinyobj::shape_t& shape : model.shapes)
            {
                const size_t triangleCount =
                    shape.mesh.num_face_vertices.size();
                assert(shape.mesh.smoothing_group_ids.size() == triangleCount);
                for (size_t triangle = 0; triangle < triangleCount; ++triangle)
                {
                    assert(shape.mesh.num_face_vertices[triangle] == 3);
                    smoothingGroupIds.insert(
                        shape.mesh.smoothing_group_ids[triangle]);
                }
            }

            const size_t vertexCount = model.attrib.vertices.size() / 3;
            model.attrib.normals.reserve(3 * vertexCount);
            for (const unsigned int smoothingGroup : smoothingGroupIds)
            {
                std::vector<int> triangleCounts(vertexCount, 0);
                std::vector<glm::vec4> vertexNormals(
                    vertexCount,
                    glm::vec4(0.0f));

                for (const tinyobj::shape_t& shape : model.shapes)
                {
                    const size_t triangleCount =
                        shape.mesh.num_face_vertices.size();
                    for (size_t triangle = 0; triangle < triangleCount; ++triangle)
                    {
                        if (shape.mesh.smoothing_group_ids[triangle] !=
                            smoothingGroup)
                        {
                            continue;
                        }

                        glm::vec4 vertices[3];
                        for (size_t vertex = 0; vertex < 3; ++vertex)
                        {
                            const tinyobj::index_t index =
                                shape.mesh.indices[3 * triangle + vertex];
                            vertices[vertex] = glm::vec4(
                                model.attrib.vertices[3 * index.vertex_index],
                                model.attrib.vertices[3 * index.vertex_index + 1],
                                model.attrib.vertices[3 * index.vertex_index + 2],
                                1.0f);
                        }

                        const glm::vec3 normal3 = glm::cross(
                            glm::vec3(vertices[1] - vertices[0]),
                            glm::vec3(vertices[2] - vertices[0]));
                        const glm::vec4 normal(normal3, 0.0f);
                        for (size_t vertex = 0; vertex < 3; ++vertex)
                        {
                            const int vertexIndex =
                                shape.mesh.indices[3 * triangle + vertex]
                                    .vertex_index;
                            ++triangleCounts[vertexIndex];
                            vertexNormals[vertexIndex] += normal;
                        }
                    }
                }

                std::vector<size_t> normalIndices(vertexCount, 0);
                for (size_t vertex = 0; vertex < vertexCount; ++vertex)
                {
                    if (triangleCounts[vertex] == 0)
                        continue;

                    glm::vec4 normal =
                        vertexNormals[vertex] /
                        static_cast<float>(triangleCounts[vertex]);
                    normal /= glm::length(glm::vec3(normal));
                    model.attrib.normals.push_back(normal.x);
                    model.attrib.normals.push_back(normal.y);
                    model.attrib.normals.push_back(normal.z);
                    normalIndices[vertex] =
                        model.attrib.normals.size() / 3 - 1;
                }

                for (tinyobj::shape_t& shape : model.shapes)
                {
                    const size_t triangleCount =
                        shape.mesh.num_face_vertices.size();
                    for (size_t triangle = 0; triangle < triangleCount; ++triangle)
                    {
                        if (shape.mesh.smoothing_group_ids[triangle] !=
                            smoothingGroup)
                        {
                            continue;
                        }

                        for (size_t vertex = 0; vertex < 3; ++vertex)
                        {
                            tinyobj::index_t& index =
                                shape.mesh.indices[3 * triangle + vertex];
                            index.normal_index = static_cast<int>(
                                normalIndices[index.vertex_index]);
                        }
                    }
                }
            }
        }

        void DrawVirtualObject(
            const SceneObject& object,
            const ShaderProgram::Uniforms& uniforms)
        {
            glBindVertexArray(object.vertexArrayObjectId);
            glUniform4f(
                uniforms.bboxMin,
                object.bboxMin.x,
                object.bboxMin.y,
                object.bboxMin.z,
                1.0f);
            glUniform4f(
                uniforms.bboxMax,
                object.bboxMax.x,
                object.bboxMax.y,
                object.bboxMax.z,
                1.0f);
            glDrawElements(
                object.renderingMode,
                static_cast<GLsizei>(object.numIndices),
                GL_UNSIGNED_INT,
                reinterpret_cast<void*>(
                    object.firstIndex * sizeof(GLuint)));
            glBindVertexArray(0);
        }

        void DrawSceneObject(
            const SceneObject& object,
            int objectId,
            GLuint sphereTexture,
            const ShaderProgram::Uniforms& uniforms,
            const glm::mat4& model)
        {
            glUniformMatrix4fv(
                uniforms.model, 1, GL_FALSE, glm::value_ptr(model));
            if (object.name == "the_floor")
            {
                objectId = FLOOR;
            }
            else if (object.textureId != 0)
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, object.textureId);
                objectId = TEXTURED;
            }
            else if (
                object.opacity < 1.0f ||
                object.name == "Arcade" ||
                object.name == "main_entry_door_barrier")
            {
                objectId = MATERIAL_COLOR;
            }
            else if (objectId == SPHERE)
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, sphereTexture);
            }

            glUniform1i(uniforms.objectId, objectId);
            glUniform3f(
                uniforms.materialColor,
                object.materialColor.r,
                object.materialColor.g,
                object.materialColor.b);
            glUniform3f(
                uniforms.materialSpecular,
                object.materialSpecular.r,
                object.materialSpecular.g,
                object.materialSpecular.b);
            glUniform1f(uniforms.shininess, object.shininess);
            glUniform1f(uniforms.opacity, object.opacity);
            glUniform1i(
                uniforms.hasEmissiveTexture,
                object.emissiveTextureId != 0 ? 1 : 0);
            glActiveTexture(GL_TEXTURE5);
            glBindTexture(GL_TEXTURE_2D, object.emissiveTextureId);
            glUniform1i(
                uniforms.shadowReceiver,
                object.opacity >= 1.0f ? 1 : 0);
            DrawVirtualObject(object, uniforms);
        }

        bool GetNpcModelTransform(
            const glm::vec3& center,
            const glm::vec3& dimensions,
            const std::string& npcName,
            float rotationYRadians,
            glm::mat4& model)
        {
            glm::vec3 bboxMin(std::numeric_limits<float>::max());
            glm::vec3 bboxMax(std::numeric_limits<float>::lowest());
            bool found = false;
            for (const auto& entry : g_VirtualScene)
            {
                const SceneObject& object = entry.second;
                if (object.name != npcName)
                    continue;

                bboxMin = glm::min(bboxMin, object.bboxMin);
                bboxMax = glm::max(bboxMax, object.bboxMax);
                found = true;
            }

            if (!found)
                return false;

            const glm::vec3 modelDimensions = bboxMax - bboxMin;
            if (modelDimensions.x <= 0.0f ||
                modelDimensions.y <= 0.0f ||
                modelDimensions.z <= 0.0f)
            {
                return false;
            }

            const glm::vec3 modelCenter = (bboxMin + bboxMax) * 0.5f;
            model = glm::translate(glm::mat4(1.0f), center);
            model = glm::rotate(
                model, rotationYRadians, glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::scale(model, dimensions / modelDimensions);
            model = glm::translate(model, -modelCenter);
            return true;
        }

        void DrawNpcModelMask(
            const glm::vec3& center,
            const glm::vec3& dimensions,
            const std::string& npcName,
            float rotationYRadians,
            GLint modelUniform)
        {
            glm::mat4 model;
            if (!GetNpcModelTransform(
                    center,
                    dimensions,
                    npcName,
                    rotationYRadians,
                    model))
            {
                return;
            }

            glUniformMatrix4fv(
                modelUniform, 1, GL_FALSE, glm::value_ptr(model));
            for (const auto& entry : g_VirtualScene)
            {
                const SceneObject& object = entry.second;
                if (object.name != npcName)
                    continue;

                glBindVertexArray(object.vertexArrayObjectId);
                glDrawElements(
                    object.renderingMode,
                    static_cast<GLsizei>(object.numIndices),
                    GL_UNSIGNED_INT,
                    reinterpret_cast<void*>(
                        object.firstIndex * sizeof(GLuint)));
            }
            glBindVertexArray(0);
        }

        void BuildTrianglesAndAddToVirtualScene(
            ObjModel& model,
            const std::vector<MaterialTextures>& materialTextures)
        {
            GLuint vertexArrayObjectId = 0;
            glGenVertexArrays(1, &vertexArrayObjectId);
            glBindVertexArray(vertexArrayObjectId);

            std::vector<GLuint> indices;
            std::vector<float> modelCoefficients;
            std::vector<float> normalCoefficients;
            std::vector<float> textureCoefficients;

            for (size_t shapeIndex = 0;
                 shapeIndex < model.shapes.size();
                 ++shapeIndex)
            {
                const tinyobj::shape_t& shape = model.shapes[shapeIndex];
                if (IsRepeatedInstanceCopy(shape.name))
                    continue;

                if (IsSnackObject(shape.name))
                {
                    const glm::vec3 initialCenter =
                        GetShapeBoundsCenter(model, shape);
                    const size_t count =
                        g_SnackCounts[shape.name] = InitialSnackCount;
                    std::vector<ObjectPlacement>& placements =
                        g_ObjectPlacements[shape.name];
                    placements.clear();
                    placements.reserve(count);
                    g_SnackSpaceBounds.erase(shape.name);
                    for (size_t instance = 0; instance < count; ++instance)
                        placements.push_back(
                            GetSnackPlacement(initialCenter, instance));
                    g_ObjectPivots[shape.name] = initialCenter;
                }
                else if (g_ObjectPlacements.find(shape.name) !=
                    g_ObjectPlacements.end())
                {
                    if (shape.mesh.indices.empty())
                    {
                        throw std::runtime_error(
                            "Cannot instance an empty scene object: " +
                            shape.name);
                    }
                    g_ObjectPivots[shape.name] =
                        GetShapeBoundsCenter(model, shape);
                }

                const size_t triangleCount =
                    shape.mesh.num_face_vertices.size();
                std::map<int, std::vector<size_t>> trianglesByMaterial;
                if (materialTextures.empty())
                {
                    for (size_t triangle = 0; triangle < triangleCount; ++triangle)
                        trianglesByMaterial[-1].push_back(triangle);
                }
                else
                {
                    for (size_t triangle = 0; triangle < triangleCount; ++triangle)
                    {
                        const int materialId =
                            triangle < shape.mesh.material_ids.size()
                            ? shape.mesh.material_ids[triangle]
                            : -1;
                        trianglesByMaterial[materialId].push_back(triangle);
                    }
                }

                for (const auto& materialGroup : trianglesByMaterial)
                {
                    const int materialId = materialGroup.first;
                    const size_t firstIndex = indices.size();
                    const float maxValue =
                        std::numeric_limits<float>::max();
                    const float minValue =
                        std::numeric_limits<float>::lowest();
                    glm::vec3 bboxMin(maxValue);
                    glm::vec3 bboxMax(minValue);

                    for (const size_t triangle : materialGroup.second)
                    {
                        assert(shape.mesh.num_face_vertices[triangle] == 3);
                        glm::vec3 triangleVertices[3];
                        for (size_t vertex = 0; vertex < 3; ++vertex)
                        {
                            const tinyobj::index_t index =
                                shape.mesh.indices[3 * triangle + vertex];
                            indices.push_back(
                                static_cast<GLuint>(indices.size()));

                            const float x =
                                model.attrib.vertices[3 * index.vertex_index];
                            const float y =
                                model.attrib.vertices[3 * index.vertex_index + 1];
                            const float z =
                                model.attrib.vertices[3 * index.vertex_index + 2];
                            triangleVertices[vertex] = glm::vec3(x, y, z);
                            modelCoefficients.insert(
                                modelCoefficients.end(), {x, y, z, 1.0f});
                            bboxMin = glm::min(bboxMin, triangleVertices[vertex]);
                            bboxMax = glm::max(bboxMax, triangleVertices[vertex]);

                            if (index.normal_index != -1)
                            {
                                const float nx =
                                    model.attrib.normals[3 * index.normal_index];
                                const float ny =
                                    model.attrib.normals[3 * index.normal_index + 1];
                                const float nz =
                                    model.attrib.normals[3 * index.normal_index + 2];
                                normalCoefficients.insert(
                                    normalCoefficients.end(),
                                    {nx, ny, nz, 0.0f});
                            }
                            if (index.texcoord_index != -1)
                            {
                                textureCoefficients.push_back(
                                    model.attrib.texcoords[
                                        2 * index.texcoord_index]);
                                textureCoefficients.push_back(
                                    model.attrib.texcoords[
                                        2 * index.texcoord_index + 1]);
                            }
                            else
                            {
                                textureCoefficients.push_back(0.0f);
                                textureCoefficients.push_back(0.0f);
                            }
                        }

                        Movement::RegisterCollisionTriangle(
                            shape.name,
                            triangleVertices[0],
                            triangleVertices[1],
                            triangleVertices[2]);
                        if (shape.name == "the_floor")
                        {
                            FloorTriangle floorTriangle = {{
                                triangleVertices[0],
                                triangleVertices[1],
                                triangleVertices[2]
                            }};
                            g_FloorTriangles.push_back(floorTriangle);
                        }
                    }

                    if (indices.size() == firstIndex)
                        continue;

                    SceneObject object = {};
                    object.name = shape.name;
                    object.firstIndex = firstIndex;
                    object.numIndices = indices.size() - firstIndex;
                    object.renderingMode = GL_TRIANGLES;
                    object.vertexArrayObjectId = vertexArrayObjectId;
                    object.bboxMin = bboxMin;
                    object.bboxMax = bboxMax;
                    object.textureId = materialId >= 0 &&
                        static_cast<size_t>(materialId) < materialTextures.size()
                        ? materialTextures[materialId].diffuse
                        : 0;
                    object.emissiveTextureId = materialId >= 0 &&
                        static_cast<size_t>(materialId) < materialTextures.size()
                        ? materialTextures[materialId].emissive
                        : 0;
                    object.opacity = 1.0f;
                    object.materialColor = glm::vec3(1.0f);
                    object.materialSpecular = glm::vec3(0.25f);
                    object.shininess = 32.0f;
                    if (materialId >= 0 &&
                        static_cast<size_t>(materialId) < model.materials.size())
                    {
                        const tinyobj::material_t& material =
                            model.materials[materialId];
                        object.opacity = std::max(
                            0.0f,
                            std::min(
                                1.0f,
                                static_cast<float>(material.dissolve)));
                        object.materialColor = glm::vec3(
                            static_cast<float>(material.diffuse[0]),
                            static_cast<float>(material.diffuse[1]),
                            static_cast<float>(material.diffuse[2]));
                        object.materialSpecular = glm::vec3(
                            static_cast<float>(material.specular[0]),
                            static_cast<float>(material.specular[1]),
                            static_cast<float>(material.specular[2]));
                        object.shininess = std::max(
                            1.0f,
                            std::min(
                                512.0f,
                                static_cast<float>(material.shininess)));
                    }
                    if (IsSnackObject(object.name))
                    {
                        const glm::vec3& pivot =
                            g_ObjectPivots.at(object.name);
                        const std::vector<ObjectPlacement>& placements =
                            g_ObjectPlacements.at(object.name);
                        for (const ObjectPlacement& placement : placements)
                        {
                            const Bounds placementBounds = TransformBounds(
                                object.bboxMin,
                                object.bboxMax,
                                GetObjectPlacementModel(placement, pivot));
                            auto snackBounds =
                                g_SnackSpaceBounds.find(object.name);
                            if (snackBounds == g_SnackSpaceBounds.end())
                            {
                                g_SnackSpaceBounds.emplace(
                                    object.name, placementBounds);
                            }
                            else
                            {
                                IncludeBounds(
                                    snackBounds->second, placementBounds);
                            }
                        }
                    }
                    RegisterSceneObjectCollisionBounds(object);

                    std::string sceneObjectKey = object.name;
                    if (trianglesByMaterial.size() > 1)
                    {
                        sceneObjectKey +=
                            "#material_" + std::to_string(materialId);
                    }
                    g_VirtualScene[sceneObjectKey] = object;
                }
            }

            for (const auto& entry : g_ObjectPlacements)
            {
                if (g_ObjectPivots.find(entry.first) == g_ObjectPivots.end())
                {
                    throw std::runtime_error(
                        "Cannot find source object for instances: " +
                        entry.first);
                }
            }

            GLuint modelBuffer = 0;
            glGenBuffers(1, &modelBuffer);
            glBindBuffer(GL_ARRAY_BUFFER, modelBuffer);
            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(
                    modelCoefficients.size() * sizeof(float)),
                nullptr,
                GL_STATIC_DRAW);
            glBufferSubData(
                GL_ARRAY_BUFFER,
                0,
                static_cast<GLsizeiptr>(
                    modelCoefficients.size() * sizeof(float)),
                modelCoefficients.data());
            glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
            glEnableVertexAttribArray(0);
            glBindBuffer(GL_ARRAY_BUFFER, 0);

            if (!normalCoefficients.empty())
            {
                GLuint normalBuffer = 0;
                glGenBuffers(1, &normalBuffer);
                glBindBuffer(GL_ARRAY_BUFFER, normalBuffer);
                glBufferData(
                    GL_ARRAY_BUFFER,
                    static_cast<GLsizeiptr>(
                        normalCoefficients.size() * sizeof(float)),
                    nullptr,
                    GL_STATIC_DRAW);
                glBufferSubData(
                    GL_ARRAY_BUFFER,
                    0,
                    static_cast<GLsizeiptr>(
                        normalCoefficients.size() * sizeof(float)),
                    normalCoefficients.data());
                glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
                glEnableVertexAttribArray(1);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }

            if (!textureCoefficients.empty())
            {
                GLuint textureBuffer = 0;
                glGenBuffers(1, &textureBuffer);
                glBindBuffer(GL_ARRAY_BUFFER, textureBuffer);
                glBufferData(
                    GL_ARRAY_BUFFER,
                    static_cast<GLsizeiptr>(
                        textureCoefficients.size() * sizeof(float)),
                    nullptr,
                    GL_STATIC_DRAW);
                glBufferSubData(
                    GL_ARRAY_BUFFER,
                    0,
                    static_cast<GLsizeiptr>(
                        textureCoefficients.size() * sizeof(float)),
                    textureCoefficients.data());
                glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
                glEnableVertexAttribArray(2);
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }

            GLuint indexBuffer = 0;
            glGenBuffers(1, &indexBuffer);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
            glBufferData(
                GL_ELEMENT_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(indices.size() * sizeof(GLuint)),
                nullptr,
                GL_STATIC_DRAW);
            glBufferSubData(
                GL_ELEMENT_ARRAY_BUFFER,
                0,
                static_cast<GLsizeiptr>(indices.size() * sizeof(GLuint)),
                indices.data());
            glBindVertexArray(0);
        }
    }

    


    void RenderNpcModel(
    const glm::vec3& center,
    const glm::vec3& dimensions,
    const ShaderProgram::Uniforms& uniforms,
    GLuint sphereTexture,
    const std::string& npcName,
    float rotationYRadians)
    {
        glm::mat4 model;
        if (!GetNpcModelTransform(
                center, dimensions, npcName, rotationYRadians, model))
        {
            return;
        }

        const glm::vec3 npcForward(
            std::sin(rotationYRadians),
            0.0f,
            std::cos(rotationYRadians));
        const glm::vec3 npcLightPosition =
            center +
            npcForward * NpcLocalLightForwardOffset +
            glm::vec3(0.0f, NpcLocalLightHeightOffset, 0.0f);
        glUniform1i(uniforms.npcLightEnabled, 1);
        glUniform3f(
            uniforms.npcLightPosition,
            npcLightPosition.x,
            npcLightPosition.y,
            npcLightPosition.z);
        glUniform3f(
            uniforms.npcLightColor,
            NpcLocalLightColor.r,
            NpcLocalLightColor.g,
            NpcLocalLightColor.b);
        glUniform1f(uniforms.npcLightIntensity, NpcLocalLightIntensity);

        // Draw every material section belonging to the specified NPC.
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;

            if (object.name != npcName)
                continue;

            DrawSceneObject(
                object,
                SPHERE,
                sphereTexture,
                uniforms,
                model);
        }
        glUniform1i(uniforms.npcLightEnabled, 0);
    }

    ObjModel::ObjModel(
        const char* filename,
        const char* basepath,
        bool triangulate)
    {
        std::printf("Carregando objetos do arquivo \"%s\"...\n", filename);

        std::string derivedBasepath;
        if (basepath == nullptr)
        {
            const std::string fullPath(filename);
            const size_t lastSlash = fullPath.find_last_of("/\\");
            if (lastSlash != std::string::npos)
            {
                derivedBasepath = fullPath.substr(0, lastSlash + 1);
                basepath = derivedBasepath.c_str();
            }
        }

        std::string warning;
        std::string error;
        const bool loaded = tinyobj::LoadObj(
            &attrib,
            &shapes,
            &materials,
            &warning,
            &error,
            filename,
            basepath,
            triangulate);
        if (!error.empty())
            std::fprintf(stderr, "\n%s\n", error.c_str());
        if (!loaded)
            throw std::runtime_error("Erro ao carregar modelo.");

        for (const tinyobj::shape_t& shape : shapes)
        {
            if (shape.name.empty())
            {
                std::fprintf(
                    stderr,
                    "*********************************************\n"
                    "Erro: Objeto sem nome dentro do arquivo '%s'.\n"
                    "Veja https://www.inf.ufrgs.br/~eslgastal/fcg-faq-etc.html#Modelos-3D-no-formato-OBJ .\n"
                    "*********************************************\n",
                    filename);
                throw std::runtime_error("Objeto sem nome.");
            }
            std::printf("- Objeto '%s'\n", shape.name.c_str());
        }
        std::printf("OK.\n");
    }

    void LoadObjectInstances(const char* filename)
    {
        std::ifstream input(filename);
        if (!input)
        {
            throw std::runtime_error(
                std::string("Cannot open object instance file: ") + filename);
        }

        std::map<std::string, std::vector<ObjectPlacement>> placements;
        std::string line;
        size_t lineNumber = 0;
        while (std::getline(input, line))
        {
            ++lineNumber;
            const size_t commentPosition = line.find('#');
            if (commentPosition != std::string::npos)
                line.erase(commentPosition);

            std::istringstream row(line);
            std::string objectName;
            if (!(row >> objectName))
                continue;

            ObjectPlacement placement;
            std::string extra;
            if (!(row >> placement.center.x
                      >> placement.center.y
                      >> placement.center.z
                      >> placement.rotationYDegrees) ||
                (row >> extra))
            {
                std::ostringstream error;
                error << "Invalid object instance at "
                    << filename << ":" << lineNumber;
                throw std::runtime_error(error.str());
            }
            placements[objectName].push_back(placement);
        }
        if (input.bad())
        {
            throw std::runtime_error(
                std::string("Error reading object instance file: ") + filename);
        }
        if (placements.empty())
        {
            throw std::runtime_error(
                std::string("Object instance file is empty: ") + filename);
        }

        g_ObjectPlacements.swap(placements);
        g_ObjectPivots.clear();
    }

    ObjModel LoadModel(
        const char* filename,
        const std::string& materialTextureDirectory)
    {
        ObjModel model(filename);
        ComputeNormals(model);

        std::vector<MaterialTextures> materialTextures;
        if (!materialTextureDirectory.empty())
        {
            std::map<std::string, GLuint> loadedTextures;
            const auto loadMaterialTexture =
                [&loadedTextures, &materialTextureDirectory](
                    const std::string& textureName) -> GLuint
            {
                    if (textureName.empty())
                        return 0;

                    auto texture = loadedTextures.find(textureName);
                    if (texture == loadedTextures.end())
                    {
                        const std::string relativePath =
                            materialTextureDirectory + "/" + textureName;
                        const std::string filename =
                            ProjectPaths::Resolve(relativePath);
                        const GLuint textureId =
                            LoadTextureImage(filename.c_str(), GL_REPEAT, 0);
                        texture =
                            loadedTextures.emplace(textureName, textureId).first;
                    }
                    return texture->second;
                };

            for (const tinyobj::material_t& material : model.materials)
            {
                materialTextures.push_back(MaterialTextures{
                    loadMaterialTexture(material.diffuse_texname),
                    loadMaterialTexture(material.emissive_texname)
                });
            }
        }

        BuildTrianglesAndAddToVirtualScene(model, materialTextures);
        return model;
    }

    void ToggleFrontWindows()
    {
        const bool openAllFrontWindows =
            !(g_WindowOpenStates[0] &&
              g_WindowOpenStates[1]);
        for (size_t instanceIndex = 0;
             instanceIndex < InteractableWindowCount;
             ++instanceIndex)
            g_WindowOpenStates[instanceIndex] = openAllFrontWindows;
        RefreshWindowCollisionBounds();
    }

    bool AreFrontWindowsOpen()
    {
        return g_WindowOpenStates[0] && g_WindowOpenStates[1];
    }

    glm::vec3 GetFrontWindowMonsterSpawnPoint(std::size_t windowIndex)
    {
        if (windowIndex >= InteractableWindowCount)
        {
            throw std::out_of_range(
                "Front window monster index is out of range.");
        }

        const SceneObjectInstance& window =
            WindowGlassInstances()[windowIndex];
        return glm::vec3(
            window.position.x + window.scale.x * 0.5f,
            SCENE_FLOOR_HEIGHT,
            window.position.z - FRONT_WINDOW_MONSTER_EXTERIOR_OFFSET);
    }

    void ResetInteractiveState()
    {
        g_WindowOpenStates.fill(false);
        g_EntryDoorOpen = false;
        g_HeldSnack.clear();
        g_SnackSpaceBounds.clear();

        for (auto& snack : g_SnackCounts)
        {
            const auto placements =
                g_ObjectPlacements.find(snack.first);
            const auto pivot = g_ObjectPivots.find(snack.first);
            if (placements == g_ObjectPlacements.end() ||
                pivot == g_ObjectPivots.end())
            {
                throw std::runtime_error(
                    "Cannot reset snack state for: " + snack.first);
            }

            snack.second = InitialSnackCount;
            placements->second.clear();
            placements->second.reserve(InitialSnackCount);
            for (size_t instance = 0;
                 instance < InitialSnackCount;
                 ++instance)
            {
                placements->second.push_back(
                    GetSnackPlacement(pivot->second, instance));
            }
        }

        for (const auto& snack : g_SnackCounts)
        {
            const auto placements =
                g_ObjectPlacements.find(snack.first);
            const auto pivot = g_ObjectPivots.find(snack.first);
            bool foundObject = false;
            for (const auto& entry : g_VirtualScene)
            {
                const SceneObject& object = entry.second;
                if (object.name == "Female_NPC" || object.name == "Monster_NPC")
                continue;
                if (object.name != snack.first)
                    continue;

                foundObject = true;
                for (const ObjectPlacement& placement : placements->second)
                {
                    const Bounds placementBounds = TransformBounds(
                        object.bboxMin,
                        object.bboxMax,
                        GetObjectPlacementModel(placement, pivot->second));
                    auto bounds = g_SnackSpaceBounds.find(snack.first);
                    if (bounds == g_SnackSpaceBounds.end())
                    {
                        g_SnackSpaceBounds.emplace(
                            snack.first, placementBounds);
                    }
                    else
                    {
                        IncludeBounds(bounds->second, placementBounds);
                    }
                }
            }

            if (!foundObject)
            {
                throw std::runtime_error(
                    "Cannot reset missing snack object: " + snack.first);
            }
        }

        RefreshWindowCollisionBounds();
    }

    bool FindFloorPointBelow(
        const glm::vec3& origin,
        float maxDistance,
        glm::vec3& floorPoint)
    {
        const float epsilon = 1e-4f;
        float nearestDistance = maxDistance;
        bool foundFloor = false;

        for (const FloorTriangle& triangle : g_FloorTriangles)
        {
            const glm::vec3& a = triangle.vertices[0];
            const glm::vec3& b = triangle.vertices[1];
            const glm::vec3& c = triangle.vertices[2];
            const float denominator =
                (b.z - c.z) * (a.x - c.x) +
                (c.x - b.x) * (a.z - c.z);
            if (std::abs(denominator) <= epsilon)
                continue;

            const float weightA =
                ((b.z - c.z) * (origin.x - c.x) +
                 (c.x - b.x) * (origin.z - c.z)) / denominator;
            const float weightB =
                ((c.z - a.z) * (origin.x - c.x) +
                 (a.x - c.x) * (origin.z - c.z)) / denominator;
            const float weightC = 1.0f - weightA - weightB;
            if (weightA < -epsilon || weightB < -epsilon ||
                weightC < -epsilon)
            {
                continue;
            }

            const float y =
                weightA * a.y + weightB * b.y + weightC * c.y;
            const float distance = origin.y - y;
            if (distance < -epsilon ||
                distance > maxDistance + epsilon ||
                (foundFloor && distance >= nearestDistance))
            {
                continue;
            }

            nearestDistance = distance;
            floorPoint = glm::vec3(origin.x, y, origin.z);
            foundFloor = true;
        }

        return foundFloor;
    }

    void ToggleEntryDoor()
    {
        if (g_EntryDoorOpen && IsNpcOverlappingClosedEntryDoor())
            return;

        g_EntryDoorOpen = !g_EntryDoorOpen;
    }

    bool IsEntryDoorOpen()
    {
        return g_EntryDoorOpen;
    }

    Bounds GetEntryDoorClosedBounds()
    {
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (object.name == "main_entry_door_barrier")
            {
                return Bounds{ object.bboxMin, object.bboxMax };
            }
        }

        throw std::runtime_error(
            "Cannot find scene object: main_entry_door_barrier");
    }

    bool DoBoundsIntersect(const Bounds& first, const Bounds& second)
    {
        return first.min.x <= second.max.x &&
            first.max.x >= second.min.x &&
            first.min.y <= second.max.y &&
            first.max.y >= second.min.y &&
            first.min.z <= second.max.z &&
            first.max.z >= second.min.z;
    }

    Bounds GetComputerScreenBounds()
    {
        return ComputerScreenBounds;
    }

    InteractionHit GetInteractionHit(
        const glm::vec3& origin,
        const glm::vec3& direction,
        float maxDistance)
    {
        InteractionHit hit = {};
        const float directionLength = glm::length(direction);
        if (directionLength <= 1e-6f || maxDistance <= 0.0f)
            return hit;

        const glm::vec3 rayDirection = direction / directionLength;
        const SceneObject* windowObject = nullptr;
        const SceneObject* doorObject = nullptr;
        const SceneObject* computerObject = nullptr;
        Bounds wardrobeBounds = {
            glm::vec3(std::numeric_limits<float>::max()),
            glm::vec3(std::numeric_limits<float>::lowest())
        };
        bool wardrobeObjectFound = false;
        for (const auto& entry : g_VirtualScene)
        {
            if (entry.second.name == "window_glass")
                windowObject = &entry.second;
            else if (entry.second.name == "main_entry_door_barrier")
                doorObject = &entry.second;
            else if (entry.second.name == "Computer")
                computerObject = &entry.second;
            else if (entry.second.name == "wardrobe")
            {
                IncludeBounds(
                    wardrobeBounds,
                    Bounds{entry.second.bboxMin, entry.second.bboxMax});
                wardrobeObjectFound = true;
            }
        }

        InteractionTarget target = InteractionTarget::None;
        float closestDistance = maxDistance;
        size_t hitInstanceIndex = 0;
        std::string targetObjectName;
        if (NPC::IsCustomerWaiting())
        {
            PlayerHitbox::EllipsoidShape customerHitbox;
            if (NPC::GetHitbox(customerHitbox))
            {
                const glm::vec3 relative =
                    origin - customerHitbox.center;
                const glm::vec3 scaledDirection(
                    rayDirection.x / customerHitbox.radii.x,
                    rayDirection.y / customerHitbox.radii.y,
                    rayDirection.z / customerHitbox.radii.z);
                const glm::vec3 scaledOrigin(
                    relative.x / customerHitbox.radii.x,
                    relative.y / customerHitbox.radii.y,
                    relative.z / customerHitbox.radii.z);
                const float a = glm::dot(scaledDirection, scaledDirection);
                const float b =
                    2.0f * glm::dot(scaledOrigin, scaledDirection);
                const float c =
                    glm::dot(scaledOrigin, scaledOrigin) - 1.0f;
                const float discriminant = b * b - 4.0f * a * c;
                if (discriminant >= 0.0f)
                {
                    float distance =
                        (-b - std::sqrt(discriminant)) / (2.0f * a);
                    if (distance < 0.0f)
                        distance =
                            (-b + std::sqrt(discriminant)) / (2.0f * a);
                    if (distance >= 0.0f && distance <= closestDistance)
                    {
                        closestDistance = distance;
                        target = InteractionTarget::Customer;
                    }
                }
            }
        }

        if (windowObject != nullptr)
        {
            for (size_t instanceIndex = 0;
                 instanceIndex < InteractableWindowCount;
                 ++instanceIndex)
            {
                const glm::mat4 inverseModel =
                    glm::inverse(GetClosedWindowGlassModel(instanceIndex));
                const glm::vec3 localOrigin = glm::vec3(
                    inverseModel * glm::vec4(origin, 1.0f));
                const glm::vec3 localDirection = glm::vec3(
                    inverseModel * glm::vec4(rayDirection, 0.0f));
                if (std::abs(localDirection.z) <= 1e-6f)
                    continue;

                const float distance =
                    (windowObject->bboxMin.z - localOrigin.z) /
                    localDirection.z;
                if (distance < 0.0f || distance > closestDistance)
                    continue;

                const glm::vec3 localHit =
                    localOrigin + localDirection * distance;
                if (localHit.x < windowObject->bboxMin.x ||
                    localHit.x > windowObject->bboxMax.x ||
                    localHit.y < windowObject->bboxMin.y ||
                    localHit.y > windowObject->bboxMax.y)
                {
                    continue;
                }

                closestDistance = distance;
                hitInstanceIndex = instanceIndex;
                target = InteractionTarget::Window;
            }
        }

        if (computerObject != nullptr && rayDirection.z < -1e-6f)
        {
            float distance = 0.0f;
            if (origin.z > ComputerScreenBounds.max.z &&
                IntersectRayBounds(
                    origin,
                    rayDirection,
                    ComputerScreenBounds.min,
                    ComputerScreenBounds.max,
                    closestDistance,
                    distance))
            {
                closestDistance = distance;
                target = InteractionTarget::ComputerScreen;
            }
        }

        if (doorObject != nullptr &&
            !(g_EntryDoorOpen && IsNpcOverlappingClosedEntryDoor()))
        {
            const glm::mat4 inverseModel =
                glm::inverse(GetEntryDoorModel(*doorObject));
            const glm::vec3 localOrigin = glm::vec3(
                inverseModel * glm::vec4(origin, 1.0f));
            const glm::vec3 localDirection = glm::vec3(
                inverseModel * glm::vec4(rayDirection, 0.0f));
            float distance = 0.0f;
            if (IntersectRayBounds(
                    localOrigin,
                    localDirection,
                    doorObject->bboxMin,
                    doorObject->bboxMax,
                    maxDistance,
                    distance) &&
                distance <= closestDistance)
            {
                target = InteractionTarget::Door;
            }
        }

        if (g_HeldSnack.empty() &&
            HasSnackCapacity() &&
            wardrobeObjectFound)
        {
            const auto placements =
                g_ObjectPlacements.find("wardrobe");
            if (placements != g_ObjectPlacements.end())
            {
                const glm::vec3& pivot =
                    g_ObjectPivots.at("wardrobe");
                for (size_t instance = 0;
                     instance < placements->second.size();
                     ++instance)
                {
                    const glm::mat4 inverseModel = glm::inverse(
                        GetObjectPlacementModel(
                            placements->second[instance], pivot));
                    const glm::vec3 localOrigin = glm::vec3(
                        inverseModel * glm::vec4(origin, 1.0f));
                    const glm::vec3 localDirection = glm::vec3(
                        inverseModel * glm::vec4(rayDirection, 0.0f));
                    float distance = 0.0f;
                    if (IntersectRayBounds(
                            localOrigin,
                            localDirection,
                            wardrobeBounds.min,
                            wardrobeBounds.max,
                            closestDistance,
                            distance))
                    {
                        closestDistance = distance;
                        hitInstanceIndex = instance;
                        target = InteractionTarget::Wardrobe;
                        targetObjectName = "wardrobe";
                    }
                }
            }
        }
        else if (!g_HeldSnack.empty())
        {
            const auto snackSpace =
                g_SnackSpaceBounds.find(g_HeldSnack);
            if (snackSpace != g_SnackSpaceBounds.end())
            {
                float distance = 0.0f;
                if (IntersectRayBounds(
                        origin,
                        rayDirection,
                        snackSpace->second.min,
                        snackSpace->second.max,
                        closestDistance,
                        distance))
                {
                    closestDistance = distance;
                    target = InteractionTarget::SnackSpace;
                    targetObjectName = g_HeldSnack;
                }
            }
        }

        hit.target = target;
        hit.instanceIndex = hitInstanceIndex;
        hit.objectName = targetObjectName;
        return hit;
    }

    void RenderInteractionTarget(
        const InteractionHit& hit,
        GLint modelUniform)
    {
        const char* objectName = nullptr;
        glm::mat4 model(1.0f);
        if (hit.target == InteractionTarget::Window)
        {
            objectName = "window_glass";
            if (hit.instanceIndex >= InteractableWindowCount)
                return;
            model = GetWindowGlassModel(hit.instanceIndex);
        }
        else if (hit.target == InteractionTarget::Door)
        {
            objectName = "main_entry_door_barrier";
        }
        else if (hit.target == InteractionTarget::Wardrobe)
        {
            objectName = "wardrobe";
            const auto placements =
                g_ObjectPlacements.find(objectName);
            if (placements == g_ObjectPlacements.end() ||
                hit.instanceIndex >= placements->second.size())
            {
                return;
            }
            model = GetObjectPlacementModel(
                placements->second[hit.instanceIndex],
                g_ObjectPivots.at(objectName));
        }
        else if (hit.target == InteractionTarget::ComputerScreen)
        {
            objectName = "Computer";
        }
        else if (hit.target == InteractionTarget::Customer)
        {
            PlayerHitbox::EllipsoidShape hitbox;
            if (!NPC::GetHitbox(hitbox))
                return;

            NPC::CharacterType characterType;
            const char* npcName =
                NPC::GetCharacterType(characterType) &&
                characterType == NPC::CharacterType::Monster
                ? "Monster_NPC"
                : "Female_NPC";
            float rotationYRadians = 0.0f;
            NPC::GetFacingRotationY(rotationYRadians);
            DrawNpcModelMask(
                hitbox.center,
                hitbox.radii * 2.0f,
                npcName,
                rotationYRadians,
                modelUniform);
            return;
        }
        else
        {
            return;
        }

        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (object.name != objectName)
                continue;

            const glm::mat4 objectModel =
                hit.target == InteractionTarget::Door
                ? GetEntryDoorModel(object)
                : model;
            if (hit.target == InteractionTarget::ComputerScreen)
            {
                const auto placements =
                    g_ObjectPlacements.find(object.name);
                if (placements != g_ObjectPlacements.end())
                {
                    const glm::vec3& pivot =
                        g_ObjectPivots.at(object.name);
                    for (const ObjectPlacement& placement :
                        placements->second)
                    {
                        const glm::mat4 placementModel =
                            GetObjectPlacementModel(placement, pivot);
                        glUniformMatrix4fv(
                            modelUniform,
                            1,
                            GL_FALSE,
                            glm::value_ptr(placementModel));
                        glBindVertexArray(object.vertexArrayObjectId);
                        glDrawElements(
                            object.renderingMode,
                            static_cast<GLsizei>(object.numIndices),
                            GL_UNSIGNED_INT,
                            reinterpret_cast<void*>(
                                object.firstIndex * sizeof(GLuint)));
                    }
                    continue;
                }
            }

            glUniformMatrix4fv(
                modelUniform, 1, GL_FALSE, glm::value_ptr(objectModel));
            glBindVertexArray(object.vertexArrayObjectId);
            glDrawElements(
                object.renderingMode,
                static_cast<GLsizei>(object.numIndices),
                GL_UNSIGNED_INT,
                reinterpret_cast<void*>(
                    object.firstIndex * sizeof(GLuint)));
        }
        glBindVertexArray(0);
    }

    InteractionResult InteractWithTarget(
        const glm::vec3& origin,
        const glm::vec3& direction,
        float maxDistance,
        bool acceptCustomer)
    {
        const InteractionHit hit =
            GetInteractionHit(origin, direction, maxDistance);
        bool shadowCastersChanged = false;
        if (hit.target == InteractionTarget::Window)
            ToggleWindow(hit.instanceIndex);
        else if (hit.target == InteractionTarget::Door)
            ToggleEntryDoor();
        else if (hit.target == InteractionTarget::Customer)
        {
            const bool customerWasWaiting = NPC::IsCustomerWaiting();
            NPC::ResolveCustomer(acceptCustomer);
            if (acceptCustomer && customerWasWaiting)
                shadowCastersChanged = RemoveRandomSnack();
        }
        else if (
            hit.target == InteractionTarget::Wardrobe &&
            acceptCustomer &&
            g_HeldSnack.empty())
        {
            g_HeldSnack = GetLeastStockedSnack();
        }
        else if (
            hit.target == InteractionTarget::SnackSpace &&
            acceptCustomer &&
            hit.objectName == g_HeldSnack)
        {
            shadowCastersChanged = PlaceHeldSnack();
        }
        return InteractionResult{hit.target, shadowCastersChanged};
    }

    GLuint LoadTextureImage(
        const char* filename,
        GLenum wrapMode,
        GLuint textureUnit)
    {
        std::printf("Carregando imagem \"%s\"... ", filename);
        stbi_set_flip_vertically_on_load(true);
        int width = 0;
        int height = 0;
        int channels = 0;
        unsigned char* data = stbi_load(
            filename, &width, &height, &channels, 3);
        if (data == nullptr)
        {
            std::fprintf(
                stderr,
                "ERROR: Cannot open image file \"%s\".\n",
                filename);
            std::exit(EXIT_FAILURE);
        }
        std::printf("OK (%dx%d).\n", width, height);

        GLuint textureId = 0;
        glGenTextures(1, &textureId);
        glActiveTexture(GL_TEXTURE0 + textureUnit);
        glBindTexture(GL_TEXTURE_2D, textureId);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
        glTexParameteri(
            GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_SRGB8,
            width,
            height,
            0,
            GL_RGB,
            GL_UNSIGNED_BYTE,
            data);
        glGenerateMipmap(GL_TEXTURE_2D);
        stbi_image_free(data);
        return textureId;
    }

    void Render(
        const ShaderProgram::Uniforms& uniforms,
        GLuint sphereTexture)
    {
        const glm::mat4 identity(1.0f);
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (IsPathDefinitionObject(object) ||
                IsIdCardObject(object.name) ||
                object.name == "Monster_NPC")
                continue;
            if (object.opacity < 1.0f)
                continue;
            if (object.name == "main_entry_door_barrier")
            {
                DrawSceneObject(
                    object,
                    SPHERE,
                    sphereTexture,
                    uniforms,
                    GetEntryDoorModel(object));
                continue;
            }

            const auto placements = g_ObjectPlacements.find(object.name);
            if (placements == g_ObjectPlacements.end())
            {
                DrawSceneObject(
                    object, SPHERE, sphereTexture, uniforms, identity);
                continue;
            }

            const glm::vec3& pivot = g_ObjectPivots.at(object.name);
            for (const ObjectPlacement& placement : placements->second)
            {
                DrawSceneObject(
                    object,
                    SPHERE,
                    sphereTexture,
                    uniforms,
                    GetObjectPlacementModel(placement, pivot));
            }
        }
    }

    void RenderTransparent(
        const glm::mat4& view,
        const ShaderProgram::Uniforms& uniforms,
        GLuint sphereTexture)
    {
        struct TransparentDraw
        {
            const SceneObject* object;
            glm::mat4 model;
            float viewDepth;
        };

        std::vector<TransparentDraw> transparentObjects;
        const glm::mat4 identity(1.0f);
        const auto addTransparentDraw =
            [&transparentObjects, &view](
                const SceneObject& object,
                const glm::mat4& model,
                const glm::vec3& center)
            {
                TransparentDraw draw;
                draw.object = &object;
                draw.model = model;
                draw.viewDepth = (view * glm::vec4(center, 1.0f)).z;
                transparentObjects.push_back(draw);
            };

        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (IsPathDefinitionObject(object) ||
                IsIdCardObject(object.name) ||
                object.name == "Monster_NPC" ||
                object.opacity >= 1.0f)
            {
                continue;
            }

            const glm::vec3 localCenter =
                (object.bboxMin + object.bboxMax) * 0.5f;
            const auto placements =
                g_ObjectPlacements.find(object.name);
            if (placements != g_ObjectPlacements.end())
            {
                const glm::vec3& pivot =
                    g_ObjectPivots.at(object.name);
                for (const ObjectPlacement& placement : placements->second)
                {
                    const glm::mat4 model =
                        GetObjectPlacementModel(placement, pivot);
                    addTransparentDraw(
                        object,
                        model,
                        glm::vec3(
                            model * glm::vec4(localCenter, 1.0f)));
                }
            }
            else if (object.name == "window_glass")
            {
                for (size_t instanceIndex = 0;
                     instanceIndex < WindowGlassInstances().size();
                     ++instanceIndex)
                {
                    addTransparentDraw(
                        object,
                        GetWindowGlassModel(instanceIndex),
                        TransformWindowGlassPoint(
                            instanceIndex, localCenter));
                }
            }
            else
            {
                addTransparentDraw(object, identity, localCenter);
            }
        }

        std::sort(
            transparentObjects.begin(),
            transparentObjects.end(),
            [](const TransparentDraw& left, const TransparentDraw& right)
            {
                return left.viewDepth < right.viewDepth;
            });

        if (transparentObjects.empty())
            return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        for (const TransparentDraw& draw : transparentObjects)
        {
            DrawSceneObject(
                *draw.object,
                SPHERE,
                sphereTexture,
                uniforms,
                draw.model);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void RenderHeldSnack(
        const glm::mat4& view,
        const ShaderProgram::Uniforms& uniforms)
    {
        if (g_HeldSnack.empty())
            return;

        const auto pivot = g_ObjectPivots.find(g_HeldSnack);
        if (pivot == g_ObjectPivots.end())
        {
            throw std::runtime_error(
                "Cannot find held snack pivot: " + g_HeldSnack);
        }

        float maxDimension = 0.0f;
        bool foundObject = false;
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (object.name != g_HeldSnack)
                continue;

            const glm::vec3 dimensions = object.bboxMax - object.bboxMin;
            maxDimension = std::max(
                maxDimension,
                std::max(dimensions.x, std::max(dimensions.y, dimensions.z)));
            foundObject = true;
        }
        if (!foundObject || maxDimension <= 1e-6f)
        {
            throw std::runtime_error(
                "Cannot render held snack: " + g_HeldSnack);
        }

        glm::mat4 model = glm::inverse(view);
        model = glm::translate(model, glm::vec3(0.0f, -0.18f, -0.65f));
        model = glm::scale(model, glm::vec3(0.18f / maxDimension));
        model = glm::translate(model, -pivot->second);
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (object.name == g_HeldSnack)
            {
                DrawSceneObject(
                    object, SPHERE, 0, uniforms, model);
            }
        }
    }

    void RenderIdCard(
        const glm::mat4& model,
        const ShaderProgram::Uniforms& uniforms)
    {
        bool foundObject = false;
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (!IsIdCardObject(object.name))
                continue;

            DrawSceneObject(
                object, MATERIAL_COLOR, 0, uniforms, model);
            foundObject = true;
        }

        if (!foundObject)
            throw std::runtime_error("Cannot find ID_card scene object.");
    }

    void RenderShadowCasters(GLint modelUniform)
    {
        const glm::mat4 identity(1.0f);
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (IsPathDefinitionObject(object) ||
                IsIdCardObject(object.name) ||
                object.opacity < 1.0f)
                continue;

            if (object.name == "main_entry_door_barrier")
            {
                const glm::mat4 model = GetEntryDoorModel(object);
                glUniformMatrix4fv(
                    modelUniform, 1, GL_FALSE, glm::value_ptr(model));
                glBindVertexArray(object.vertexArrayObjectId);
                glDrawElements(
                    object.renderingMode,
                    static_cast<GLsizei>(object.numIndices),
                    GL_UNSIGNED_INT,
                    reinterpret_cast<void*>(
                        object.firstIndex * sizeof(GLuint)));
                continue;
            }

            const auto placements = g_ObjectPlacements.find(object.name);
            const glm::vec3* pivot = placements == g_ObjectPlacements.end()
                ? nullptr
                : &g_ObjectPivots.at(object.name);
            const size_t instanceCount = placements == g_ObjectPlacements.end()
                ? 1
                : placements->second.size();
            for (size_t instance = 0; instance < instanceCount; ++instance)
            {
                const glm::mat4 model = pivot == nullptr
                    ? identity
                    : GetObjectPlacementModel(
                        placements->second[instance], *pivot);
                glUniformMatrix4fv(
                    modelUniform, 1, GL_FALSE, glm::value_ptr(model));
                glBindVertexArray(object.vertexArrayObjectId);
                glDrawElements(
                    object.renderingMode,
                    static_cast<GLsizei>(object.numIndices),
                    GL_UNSIGNED_INT,
                    reinterpret_cast<void*>(
                        object.firstIndex * sizeof(GLuint)));
            }
        }
        glBindVertexArray(0);
    }

    Bounds GetSceneBounds()
    {
        Bounds bounds = {
            glm::vec3(std::numeric_limits<float>::max()),
            glm::vec3(std::numeric_limits<float>::lowest())
        };
        if (g_VirtualScene.empty())
            throw std::runtime_error("Cannot calculate bounds for an empty scene.");

        for (const auto& entry : g_VirtualScene)
        {
            IncludeBounds(bounds, GetObjectWorldBounds(entry.second));
        }
        return bounds;
    }

    Bounds GetObjectBounds(const std::string& objectName)
    {
        Bounds bounds = {
            glm::vec3(std::numeric_limits<float>::max()),
            glm::vec3(std::numeric_limits<float>::lowest())
        };
        bool foundObject = false;
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (object.name != objectName)
                continue;

            IncludeBounds(bounds, GetObjectWorldBounds(object));
            foundObject = true;
        }
        if (!foundObject)
            throw std::runtime_error("Cannot find scene object: " + objectName);
        return bounds;
    }

    Bounds GetIdCardBounds()
    {
        Bounds bounds = {
            glm::vec3(std::numeric_limits<float>::max()),
            glm::vec3(std::numeric_limits<float>::lowest())
        };
        bool foundObject = false;
        for (const auto& entry : g_VirtualScene)
        {
            const SceneObject& object = entry.second;
            if (!IsIdCardObject(object.name))
                continue;

            IncludeBounds(bounds, GetObjectWorldBounds(object));
            foundObject = true;
        }
        if (!foundObject)
            throw std::runtime_error("Cannot find ID_card scene object.");
        return bounds;
    }

    glm::vec3 GetSceneObjectCenter(const std::string& objectName)
    {
        const Bounds bounds = GetObjectBounds(objectName);
        return (bounds.min + bounds.max) * 0.5f;
    }

    float FindNearFloorEdgeZ(
        const ObjModel& model,
        const char* shapeName,
        float cameraZ)
    {
        float edgeZ = std::numeric_limits<float>::lowest();
        bool foundEdge = false;
        for (const tinyobj::shape_t& shape : model.shapes)
        {
            if (shape.name != shapeName)
                continue;

            const tinyobj::mesh_t& mesh = shape.mesh;
            for (size_t triangle = 0;
                 triangle < mesh.num_face_vertices.size();
                 ++triangle)
            {
                assert(mesh.num_face_vertices[triangle] == 3);
                float averageNormalY = 0.0f;
                float vertexZ[3];
                bool hasNormals = true;
                for (size_t vertex = 0; vertex < 3; ++vertex)
                {
                    const tinyobj::index_t index =
                        mesh.indices[3 * triangle + vertex];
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

                for (const float z : vertexZ)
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
            throw std::runtime_error(
                "Cannot find the near edge of the Cement floor.");
        return edgeZ;
    }

    void PrintVirtualObjectPosition(const char* objectName)
    {
        try
        {
            const glm::vec3 position = GetSceneObjectCenter(objectName);
            std::printf(
                "%s position (bounding-box center): (%.3f, %.3f, %.3f)\n",
                objectName,
                position.x,
                position.y,
                position.z);
        }
        catch (const std::runtime_error& error)
        {
            std::fprintf(
                stderr,
                "ERROR: Cannot print position for '%s': %s\n",
                objectName,
                error.what());
        }
    }
}
