#include "window_threat.h"

#include <cstddef>
#include <random>

#include "scene.h"

namespace
{
    constexpr float WINDOW_MONSTER_SPAWN_DELAY_SECONDS = 30.0f;
    constexpr float WINDOW_MONSTER_ATTACK_TIMEOUT_SECONDS = 15.0f;
    constexpr float WINDOW_MONSTER_DISAPPEAR_AFTER_CLOSED_SECONDS = 15.0f;

    float g_OpenWindowDurationWithoutMonster = 0.0f;
    float g_WindowMonsterOpenDuration = 0.0f;
    float g_WindowMonsterClosedDuration = 0.0f;
    bool g_WindowMonsterPresent = false;
    bool g_PlayerCaughtByWindowMonster = false;
    glm::vec3 g_WindowMonsterFloorPosition(0.0f);
    std::mt19937 g_RandomEngine(std::random_device{}());
}

namespace WindowThreat
{
    void Reset()
    {
        g_OpenWindowDurationWithoutMonster = 0.0f;
        g_WindowMonsterOpenDuration = 0.0f;
        g_WindowMonsterClosedDuration = 0.0f;
        g_WindowMonsterPresent = false;
        g_PlayerCaughtByWindowMonster = false;
        g_WindowMonsterFloorPosition = glm::vec3(0.0f);
        g_RandomEngine.seed(std::random_device{}());
    }

    void Update(float deltaTime, bool windowsOpen)
    {
        if (g_PlayerCaughtByWindowMonster)
            return;

        if (!g_WindowMonsterPresent)
        {
            if (!windowsOpen)
                return;

            g_OpenWindowDurationWithoutMonster += deltaTime;
            if (g_OpenWindowDurationWithoutMonster <
                WINDOW_MONSTER_SPAWN_DELAY_SECONDS)
            {
                return;
            }

            std::uniform_int_distribution<std::size_t> windowIndex(0, 1);
            g_WindowMonsterFloorPosition =
                Scene::GetFrontWindowMonsterSpawnPoint(
                    windowIndex(g_RandomEngine));
            g_WindowMonsterPresent = true;
            g_OpenWindowDurationWithoutMonster = 0.0f;
            g_WindowMonsterOpenDuration = 0.0f;
            g_WindowMonsterClosedDuration = 0.0f;
            return;
        }

        if (windowsOpen)
        {
            g_WindowMonsterOpenDuration += deltaTime;
            g_WindowMonsterClosedDuration = 0.0f;
            if (g_WindowMonsterOpenDuration >=
                WINDOW_MONSTER_ATTACK_TIMEOUT_SECONDS)
            {
                g_PlayerCaughtByWindowMonster = true;
            }
            return;
        }

        g_WindowMonsterClosedDuration += deltaTime;
        if (g_WindowMonsterClosedDuration >=
            WINDOW_MONSTER_DISAPPEAR_AFTER_CLOSED_SECONDS)
        {
            g_WindowMonsterPresent = false;
            g_WindowMonsterOpenDuration = 0.0f;
            g_WindowMonsterClosedDuration = 0.0f;
        }
    }

    bool ShouldCloseGame()
    {
        return g_PlayerCaughtByWindowMonster;
    }

    bool GetMonsterPosition(glm::vec3& floorPosition)
    {
        if (!g_WindowMonsterPresent)
            return false;

        floorPosition = g_WindowMonsterFloorPosition;
        return true;
    }
}
