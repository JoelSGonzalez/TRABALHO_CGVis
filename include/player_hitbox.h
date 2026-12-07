#ifndef PLAYER_HITBOX_H
#define PLAYER_HITBOX_H

#include <glad/glad.h>
#include <glm/vec3.hpp>

namespace PlayerHitbox
{
    struct EllipsoidShape
    {
        glm::vec3 center;
        glm::vec3 radii;
    };

    void Update(const glm::vec3& cameraPosition);
    const EllipsoidShape& Get();
    void Initialize();
    void ToggleVisibility();
    bool IsVisible();
    GLuint GetVertexArray();
    GLsizei GetVertexCount();
}

#endif
