#include "window_behaviour.h"

#include <algorithm>

namespace
{
    constexpr float WINDOW_OPEN_DECAY_FACTOR = 0.5f;
    constexpr float WINDOW_CLOSED_DURATION_LIMIT_SECONDS = 50.0f;
    float g_ClosedDuration = 0.0f;
}

namespace WindowBehaviour
{
    void Update(float deltaTime, bool windowOpen)
    {
        if (windowOpen)
        {
            g_ClosedDuration = std::max(
                0.0f,
                g_ClosedDuration - deltaTime * WINDOW_OPEN_DECAY_FACTOR);
        }
        else
        {
            g_ClosedDuration = std::min(
                WINDOW_CLOSED_DURATION_LIMIT_SECONDS,
                g_ClosedDuration + deltaTime);
        }
    }

    void Reset()
    {
        g_ClosedDuration = 0.0f;
    }

    bool ShouldCloseGame()
    {
        return g_ClosedDuration >=
            WINDOW_CLOSED_DURATION_LIMIT_SECONDS;
    }

    float GetClosedDuration()
    {
        return g_ClosedDuration;
    }

    float GetClosedDurationLimit()
    {
        return WINDOW_CLOSED_DURATION_LIMIT_SECONDS;
    }
}
