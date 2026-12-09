#include "jumpscare.h"

#include <algorithm>

#include "text_rendering.h"

namespace
{
    constexpr float FlashDuration = 0.15f;

    float g_FlashRemaining = 0.0f;
}

namespace Jumpscare
{
    void Trigger()
    {
        g_FlashRemaining = FlashDuration;
    }

    void Update(float deltaTime)
    {
        if (g_FlashRemaining > 0.0f)
        {
            g_FlashRemaining = std::max(
                0.0f,
                g_FlashRemaining - deltaTime);
        }
    }

    void Render()
    {
        if (g_FlashRemaining <= 0.0f)
            return;

        TextRendering_PrintRectangle(
            -1.0f,
            -1.0f,
            1.0f,
            1.0f,
            1.0f,
            1.0f,
            1.0f,
            1.0f);
    }
}   