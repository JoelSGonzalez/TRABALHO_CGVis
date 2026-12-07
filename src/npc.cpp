#include "npc.h"

#include "npc_path.h"
#include "player_hitbox.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace
{
    constexpr int NPC_PATH_SEGMENTS = 100;
    constexpr bool NPC_SPHERES_ENABLED = true;
    constexpr float NPC_SPHERE_SPEED = 2.25f;
    constexpr float NPC_SPHERE_WAIT_SECONDS = 3.0f;
    constexpr int NPC_SPHERE_STACKS = 14;
    constexpr int NPC_SPHERE_SLICES = 20;

    enum class SphereState
    {
        Unloaded,
        Outbound,
        Waiting,
        Returning
    };

    struct SphereAnimation
    {
        SphereState state;
        size_t routeIndex;
        float distanceAlongRoute;
        float waitRemaining;
        glm::vec3 position;
    };

    struct PathDrawRange
    {
        GLint firstVertex;
        GLsizei vertexCount;
        GLint colorIndex;
    };

    NPC::RenderContext g_RenderContext = {};
    bool g_PathsVisible = false;
    glm::vec3 g_YardStart(0.0f);
    glm::vec3 g_CorridorStart(0.0f);
    glm::vec3 g_Endpoint(0.0f);
    GLuint g_PathVertexArray = 0;
    GLuint g_PathVertexBuffer = 0;
    GLuint g_SphereVertexArray = 0;
    GLuint g_SphereVertexBuffer = 0;
    GLsizei g_SphereVertexCount = 0;
    std::vector<PathDrawRange> g_PathDrawRanges;
    std::vector<glm::vec3> g_RoutePoints[2];
    std::vector<float> g_RouteCumulativeDistances[2];
    float g_RouteLengths[2] = {};
    std::mt19937 g_RandomEngine;
    SphereAnimation g_Sphere = {
        SphereState::Unloaded,
        0,
        0.0f,
        0.0f,
        glm::vec3(0.0f)
    };

    void AppendVertex(
        std::vector<float>& vertices,
        const glm::vec3& position,
        const glm::vec3& normal)
    {
        vertices.push_back(position.x);
        vertices.push_back(position.y);
        vertices.push_back(position.z);
        vertices.push_back(1.0f);
        vertices.push_back(normal.x);
        vertices.push_back(normal.y);
        vertices.push_back(normal.z);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
    }

    void AppendPath(
        const std::vector<NPCPath::CubicBezier>& curves,
        GLint colorIndex,
        size_t routeIndex,
        std::vector<float>& vertices)
    {
        const GLint firstVertex = static_cast<GLint>(vertices.size() / 10);
        std::vector<glm::vec3>& routePoints = g_RoutePoints[routeIndex];
        for (size_t curveIndex = 0; curveIndex < curves.size(); ++curveIndex)
        {
            const int firstSegment = curveIndex == 0 ? 0 : 1;
            for (int segment = firstSegment;
                 segment <= NPC_PATH_SEGMENTS;
                 ++segment)
            {
                const float t =
                    static_cast<float>(segment) / NPC_PATH_SEGMENTS;
                const glm::vec3 position = curves[curveIndex].Evaluate(t);
                AppendVertex(vertices, position, glm::vec3(0.0f, 1.0f, 0.0f));
                routePoints.push_back(position);
            }
        }

        g_PathDrawRanges.push_back(PathDrawRange{
            firstVertex,
            static_cast<GLsizei>(vertices.size() / 10) - firstVertex,
            colorIndex
        });

        std::vector<float>& cumulative =
            g_RouteCumulativeDistances[routeIndex];
        cumulative.push_back(0.0f);
        for (size_t point = 1; point < routePoints.size(); ++point)
        {
            cumulative.push_back(
                cumulative.back() +
                glm::length(routePoints[point] - routePoints[point - 1]));
        }
        g_RouteLengths[routeIndex] = cumulative.back();
    }

    void UploadVertices(
        const std::vector<float>& vertices,
        GLuint& vertexArray,
        GLuint& vertexBuffer)
    {
        glGenVertexArrays(1, &vertexArray);
        glGenBuffers(1, &vertexBuffer);
        glBindVertexArray(vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
            vertices.data(),
            GL_STATIC_DRAW);

        const GLsizei stride = 10 * sizeof(float);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, stride, nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(
            1, 4, GL_FLOAT, GL_FALSE, stride,
            reinterpret_cast<void*>(4 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            2, 2, GL_FLOAT, GL_FALSE, stride,
            reinterpret_cast<void*>(8 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void RebuildPathVisualization()
    {
        std::vector<float> vertices;
        g_PathDrawRanges.clear();
        for (size_t routeIndex = 0; routeIndex < 2; ++routeIndex)
        {
            g_RoutePoints[routeIndex].clear();
            g_RouteCumulativeDistances[routeIndex].clear();
            g_RouteLengths[routeIndex] = 0.0f;
        }

        AppendPath(
            NPCPath::CreateYardToEndpointPath(g_YardStart, g_Endpoint),
            0,
            0,
            vertices);
        AppendPath(
            NPCPath::CreateCorridorToEndpointPath(
                g_CorridorStart,
                g_Endpoint),
            1,
            1,
            vertices);

        if (g_PathVertexArray != 0)
            glDeleteVertexArrays(1, &g_PathVertexArray);
        if (g_PathVertexBuffer != 0)
            glDeleteBuffers(1, &g_PathVertexBuffer);
        UploadVertices(vertices, g_PathVertexArray, g_PathVertexBuffer);
    }

    void InitializePathVisualization(
        const glm::vec3& yardStart,
        const glm::vec3& corridorStart,
        const glm::vec3& endpoint)
    {
        g_YardStart = yardStart;
        g_CorridorStart = corridorStart;
        g_Endpoint = endpoint;
        RebuildPathVisualization();
    }

    glm::vec3 GetRoutePosition(size_t routeIndex, float distance)
    {
        const std::vector<glm::vec3>& points = g_RoutePoints[routeIndex];
        const std::vector<float>& cumulative =
            g_RouteCumulativeDistances[routeIndex];
        if (distance <= 0.0f)
            return points.front();
        if (distance >= g_RouteLengths[routeIndex])
            return points.back();

        const auto upper =
            std::lower_bound(cumulative.begin(), cumulative.end(), distance);
        const size_t upperIndex =
            static_cast<size_t>(upper - cumulative.begin());
        const float segmentLength =
            cumulative[upperIndex] - cumulative[upperIndex - 1];
        const float segmentPosition =
            (distance - cumulative[upperIndex - 1]) / segmentLength;
        return points[upperIndex - 1] +
            (points[upperIndex] - points[upperIndex - 1]) * segmentPosition;
    }

    void SpawnSphere()
    {
        std::uniform_int_distribution<int> startingPoint(0, 1);
        g_Sphere.routeIndex =
            static_cast<size_t>(startingPoint(g_RandomEngine));
        g_Sphere.distanceAlongRoute = 0.0f;
        g_Sphere.waitRemaining = 0.0f;
        g_Sphere.position = GetRoutePosition(g_Sphere.routeIndex, 0.0f);
        g_Sphere.state = SphereState::Outbound;
    }

    void UpdateSphere(float deltaTime)
    {
        if (g_Sphere.state == SphereState::Unloaded)
        {
            SpawnSphere();
            return;
        }

        if (g_Sphere.state == SphereState::Outbound)
        {
            g_Sphere.distanceAlongRoute += NPC_SPHERE_SPEED * deltaTime;
            if (g_Sphere.distanceAlongRoute >=
                g_RouteLengths[g_Sphere.routeIndex])
            {
                g_Sphere.distanceAlongRoute =
                    g_RouteLengths[g_Sphere.routeIndex];
                g_Sphere.waitRemaining = NPC_SPHERE_WAIT_SECONDS;
                g_Sphere.state = SphereState::Waiting;
            }
        }
        else if (g_Sphere.state == SphereState::Waiting)
        {
            g_Sphere.waitRemaining -= deltaTime;
            if (g_Sphere.waitRemaining <= 0.0f)
                g_Sphere.state = SphereState::Returning;
        }
        else if (g_Sphere.state == SphereState::Returning)
        {
            g_Sphere.distanceAlongRoute -= NPC_SPHERE_SPEED * deltaTime;
            if (g_Sphere.distanceAlongRoute <= 0.0f)
            {
                g_Sphere.state = SphereState::Unloaded;
                return;
            }
        }

        g_Sphere.position = GetRoutePosition(
            g_Sphere.routeIndex,
            g_Sphere.distanceAlongRoute);
    }

    glm::vec3 GetUnitSphereVertex(float latitude, float longitude)
    {
        const float horizontalRadius = std::cos(latitude);
        return glm::vec3(
            horizontalRadius * std::cos(longitude),
            std::sin(latitude),
            horizontalRadius * std::sin(longitude));
    }

    void AppendSphereTriangle(
        std::vector<float>& vertices,
        const glm::vec3& first,
        const glm::vec3& second,
        const glm::vec3& third)
    {
        AppendVertex(vertices, first, first);
        AppendVertex(vertices, second, second);
        AppendVertex(vertices, third, third);
    }

    void InitializeSphereMesh()
    {
        std::vector<float> vertices;
        const float pi = 3.14159265358979323846f;
        for (int stack = 0; stack < NPC_SPHERE_STACKS; ++stack)
        {
            const float bottom =
                -0.5f * pi + pi * static_cast<float>(stack) / NPC_SPHERE_STACKS;
            const float top =
                -0.5f * pi +
                pi * static_cast<float>(stack + 1) / NPC_SPHERE_STACKS;
            for (int slice = 0; slice < NPC_SPHERE_SLICES; ++slice)
            {
                const float left =
                    2.0f * pi * static_cast<float>(slice) / NPC_SPHERE_SLICES;
                const float right =
                    2.0f * pi * static_cast<float>(slice + 1) / NPC_SPHERE_SLICES;
                const glm::vec3 bottomLeft = GetUnitSphereVertex(bottom, left);
                const glm::vec3 bottomRight = GetUnitSphereVertex(bottom, right);
                const glm::vec3 topLeft = GetUnitSphereVertex(top, left);
                const glm::vec3 topRight = GetUnitSphereVertex(top, right);

                AppendSphereTriangle(vertices, bottomLeft, topLeft, topRight);
                AppendSphereTriangle(vertices, bottomLeft, topRight, bottomRight);
            }
        }

        g_SphereVertexCount = static_cast<GLsizei>(vertices.size() / 10);
        UploadVertices(vertices, g_SphereVertexArray, g_SphereVertexBuffer);
    }

    void DrawPaths()
    {
        if (!g_PathsVisible)
            return;

        glUniform1i(
            g_RenderContext.objectIdUniform,
            g_RenderContext.materialColorObjectId);
        glUniform3f(
            g_RenderContext.materialSpecularUniform, 0.0f, 0.0f, 0.0f);
        glUniform1f(g_RenderContext.shininessUniform, 1.0f);
        glUniform1f(g_RenderContext.opacityUniform, 1.0f);
        glUniform4f(g_RenderContext.bboxMinUniform, -1.0f, -1.0f, -1.0f, 1.0f);
        glUniform4f(g_RenderContext.bboxMaxUniform, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniform1i(g_RenderContext.hasEmissiveTextureUniform, 0);
        glUniform1i(g_RenderContext.shadowReceiverUniform, 0);
        glUniform1f(g_RenderContext.fogDensityUniform, 0.0f);
        const glm::mat4 model(1.0f);
        glUniformMatrix4fv(
            g_RenderContext.modelUniform, 1, GL_FALSE, glm::value_ptr(model));

        glBindVertexArray(g_PathVertexArray);
        const glm::vec3 colors[] = {
            glm::vec3(1.0f, 0.2f, 0.1f),
            glm::vec3(0.05f, 0.8f, 1.0f)
        };
        for (const PathDrawRange& range : g_PathDrawRanges)
        {
            const glm::vec3& color = colors[range.colorIndex];
            glUniform3f(
                g_RenderContext.materialColorUniform,
                color.r,
                color.g,
                color.b);
            glDrawArrays(
                GL_LINE_STRIP,
                range.firstVertex,
                range.vertexCount);
        }
        glBindVertexArray(0);
        glUniform1f(
            g_RenderContext.fogDensityUniform,
            g_RenderContext.fogDensity);
    }

    void DrawSphere()
    {
        PlayerHitbox::EllipsoidShape hitbox;
        if (!NPC::GetHitbox(hitbox))
            return;

        glUniform1i(
            g_RenderContext.objectIdUniform,
            g_RenderContext.materialColorObjectId);
        glUniform3f(
            g_RenderContext.materialColorUniform, 1.0f, 0.58f, 0.04f);
        glUniform3f(
            g_RenderContext.materialSpecularUniform, 0.3f, 0.3f, 0.3f);
        glUniform1f(g_RenderContext.shininessUniform, 24.0f);
        glUniform1f(g_RenderContext.opacityUniform, 1.0f);
        glUniform4f(g_RenderContext.bboxMinUniform, -1.0f, -1.0f, -1.0f, 1.0f);
        glUniform4f(g_RenderContext.bboxMaxUniform, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniform1i(g_RenderContext.hasEmissiveTextureUniform, 0);
        glUniform1i(g_RenderContext.shadowReceiverUniform, 0);
        glUniform1f(g_RenderContext.fogDensityUniform, 0.0f);

        glm::mat4 model(1.0f);
        model = glm::translate(model, hitbox.center);
        model = glm::scale(model, hitbox.radii);
        glUniformMatrix4fv(
            g_RenderContext.modelUniform, 1, GL_FALSE, glm::value_ptr(model));
        glBindVertexArray(g_SphereVertexArray);
        glDrawArrays(GL_TRIANGLES, 0, g_SphereVertexCount);
        glBindVertexArray(0);
        glUniform1f(
            g_RenderContext.fogDensityUniform,
            g_RenderContext.fogDensity);
    }
}

namespace NPC
{
    void Initialize(
        const glm::vec3& yardStart,
        const glm::vec3& corridorStart,
        const glm::vec3& endpoint,
        const RenderContext& renderContext)
    {
        g_RenderContext = renderContext;
        g_PathsVisible = false;
        InitializePathVisualization(yardStart, corridorStart, endpoint);
        if (NPC_SPHERES_ENABLED)
        {
            g_RandomEngine.seed(std::random_device()());
            InitializeSphereMesh();
        }
    }

    void Update(float deltaTime)
    {
        if (NPC_SPHERES_ENABLED)
            UpdateSphere(deltaTime);
    }

    void Draw()
    {
        DrawPaths();
        if (NPC_SPHERES_ENABLED)
            DrawSphere();
    }

    bool GetHitbox(PlayerHitbox::EllipsoidShape& hitbox)
    {
        if (!NPC_SPHERES_ENABLED ||
            g_Sphere.state == SphereState::Unloaded)
        {
            return false;
        }

        hitbox.radii = PlayerHitbox::Get().radii;
        hitbox.center =
            g_Sphere.position + glm::vec3(0.0f, hitbox.radii.y, 0.0f);
        return true;
    }

    void TogglePathVisibility()
    {
        g_PathsVisible = !g_PathsVisible;
    }

}
