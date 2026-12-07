#include "player_hitbox.h"

namespace
{
    constexpr float CAMERA_CLEARANCE = 0.05f;

    PlayerHitbox::EllipsoidShape g_PlayerHitbox = {
        glm::vec3(0.0f),
        glm::vec3(0.24f, 0.70f, 0.24f)
    };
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
}
