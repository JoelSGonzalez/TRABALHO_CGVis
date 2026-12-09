#ifndef NPC_H
#define NPC_H

#include <string>

#include <glad/glad.h>
#include <glm/vec3.hpp>

#include "player_hitbox.h"

namespace NPC
{
    enum class CharacterType
    {
        GoodNpc,
        Doppelganger,
        Monster
    };

    struct CustomerCounters
    {
        unsigned int goodNpcAccepted;
        unsigned int goodNpcRejected;
        unsigned int doppelgangerAccepted;
        unsigned int doppelgangerRejected;
    };

    struct StudentInfo
    {
        std::string name;
        std::string card;
        std::string course;
    };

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
        const glm::vec3& yardStartingPoint,
        const glm::vec3& yardStart,
        const glm::vec3& corridorStartingPoint,
        const glm::vec3& corridorStart,
        const glm::vec3& endpoint,
        const RenderContext& renderContext);
    void ResetForNewGame();
    void Update(float deltaTime);
    void Draw();
    void DrawWindowMonster(const glm::vec3& floorPosition);
    bool GetHitbox(PlayerHitbox::EllipsoidShape& hitbox);
    bool GetCharacterType(CharacterType& type);
    bool GetStudentInfo(StudentInfo& source, StudentInfo& presented);
    CustomerCounters GetCustomerCounters();
    bool ShouldCloseGame();
    bool IsMonsterCaughtPlayer();
    bool IsGoodNpcRejected();
    void RenderInteractionTarget(GLint modelUniform);

    bool IsCustomerWaiting();
    bool GetCustomerTimeRemaining(float& seconds);
    void CycleCustomerWaitDuration();
    float GetSelectedCustomerWaitDuration();
    void ResolveCustomer(bool accepted);
    void DoorReject();

    void TogglePathVisibility();
}

#endif
