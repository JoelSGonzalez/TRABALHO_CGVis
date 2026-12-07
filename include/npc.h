#ifndef NPC_H
#define NPC_H

#include <glad/glad.h>
#include <glm/vec3.hpp>

#include "player_hitbox.h"

namespace NPC
{
    struct RenderContext
    {
        GLint modelUniform;
        GLint objectIdUniform;
        GLint bboxMinUniform;
        GLint bboxMaxUniform;
        GLint materialColorUniform;
        GLint materialSpecularUniform;
        GLint shininessUniform;
        GLint opacityUniform;
        GLint hasEmissiveTextureUniform;
        GLint shadowReceiverUniform;
        GLint fogDensityUniform;
        GLint materialColorObjectId;
        float fogDensity;
    };

    void Initialize(
        const glm::vec3& yardStart,
        const glm::vec3& corridorStart,
        const glm::vec3& endpoint,
        const RenderContext& renderContext);
    void Update(float deltaTime);
    void Draw();
    bool GetHitbox(PlayerHitbox::EllipsoidShape& hitbox);
    bool IsCustomerWaiting();
    bool GetCustomerTimeRemaining(float& seconds);
    void ResolveCustomer(bool accepted);
    void SetTestTimerAlternation(bool enabled);
    void RenderInteractionTarget(GLint modelUniform);
    void TogglePathVisibility();
}

#endif
