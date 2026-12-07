#include "player_hitbox.h"

#include <cmath>
#include <vector>

namespace
{
    constexpr int SPHERE_STACKS = 16;
    constexpr int SPHERE_SLICES = 24;
    constexpr float CAMERA_CLEARANCE = 0.05f;

    PlayerHitbox::EllipsoidShape g_PlayerHitbox = {
        glm::vec3(0.0f),
        glm::vec3(0.24f, 0.70f, 0.24f)
    };
    bool g_IsVisible = false;
    GLuint g_VertexArray = 0;
    GLuint g_VertexBuffer = 0;
    GLsizei g_VertexCount = 0;

    struct MeshVertex
    {
        glm::vec3 position;
        glm::vec3 normal;
    };

    void AppendVertex(std::vector<float>& vertices, const MeshVertex& vertex)
    {
        vertices.push_back(vertex.position.x);
        vertices.push_back(vertex.position.y);
        vertices.push_back(vertex.position.z);
        vertices.push_back(1.0f);
        vertices.push_back(vertex.normal.x);
        vertices.push_back(vertex.normal.y);
        vertices.push_back(vertex.normal.z);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
    }

    void AppendTriangle(
        std::vector<float>& vertices,
        const MeshVertex& first,
        const MeshVertex& second,
        const MeshVertex& third)
    {
        AppendVertex(vertices, first);
        AppendVertex(vertices, second);
        AppendVertex(vertices, third);
    }

    MeshVertex SphereVertex(float latitude, float longitude)
    {
        const float radial = std::sin(latitude);
        const float xDirection = std::cos(longitude);
        const float zDirection = std::sin(longitude);
        return {
            glm::vec3(radial * xDirection, std::cos(latitude), radial * zDirection),
            glm::vec3(
                radial * xDirection,
                std::cos(latitude),
                radial * zDirection)
        };
    }
}

namespace PlayerHitbox
{
    void Update(const glm::vec3& cameraPosition)
    {
        g_PlayerHitbox.center =
            cameraPosition - glm::vec3(
                0.0f, g_PlayerHitbox.radii.y + CAMERA_CLEARANCE, 0.0f);
    }

    const EllipsoidShape& Get()
    {
        return g_PlayerHitbox;
    }

    void Initialize()
    {
        std::vector<float> vertices;
        const float pi = 3.14159265358979323846f;

        for (int stack = 0; stack < SPHERE_STACKS; ++stack)
        {
            const float top =
                pi * static_cast<float>(stack) / SPHERE_STACKS;
            const float bottom =
                pi * static_cast<float>(stack + 1) / SPHERE_STACKS;

            for (int slice = 0; slice < SPHERE_SLICES; ++slice)
            {
                const float left =
                    2.0f * pi * static_cast<float>(slice) / SPHERE_SLICES;
                const float right =
                    2.0f * pi * static_cast<float>(slice + 1) / SPHERE_SLICES;
                const MeshVertex topLeft = SphereVertex(top, left);
                const MeshVertex topRight = SphereVertex(top, right);
                const MeshVertex bottomLeft = SphereVertex(bottom, left);
                const MeshVertex bottomRight = SphereVertex(bottom, right);

                AppendTriangle(vertices, topLeft, topRight, bottomLeft);
                AppendTriangle(vertices, topRight, bottomRight, bottomLeft);
            }
        }

        g_VertexCount = static_cast<GLsizei>(vertices.size() / 10);
        glGenVertexArrays(1, &g_VertexArray);
        glGenBuffers(1, &g_VertexBuffer);
        glBindVertexArray(g_VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, g_VertexBuffer);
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

    void ToggleVisibility()
    {
        g_IsVisible = !g_IsVisible;
    }

    bool IsVisible()
    {
        return g_IsVisible;
    }

    GLuint GetVertexArray()
    {
        return g_VertexArray;
    }

    GLsizei GetVertexCount()
    {
        return g_VertexCount;
    }
}
