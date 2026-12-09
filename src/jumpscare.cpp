#include "jumpscare.h"

#include <algorithm>

#include "miniaudio.h"
#include "project_paths.h"
#include "text_rendering.h"

namespace
{
    constexpr float FlashDuration = 0.15f;

    float g_FlashRemaining = 0.0f;

    ma_engine g_AudioEngine = {};
    bool g_AudioEngineInitialized = false;

    void EnsureAudioEngine()
    {
        if (g_AudioEngineInitialized)
            return;
        ma_result result = ma_engine_init(NULL, &g_AudioEngine);
        g_AudioEngineInitialized = (result == MA_SUCCESS);
    }
}

namespace Jumpscare
{
    void Trigger()
    {
        g_FlashRemaining = FlashDuration;

        EnsureAudioEngine();
        if (g_AudioEngineInitialized)
        {
            const std::string path =
                ProjectPaths::Resolve("data/jumpscare_sound.mp3");
            ma_engine_play_sound(&g_AudioEngine, path.c_str(), NULL);
        }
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
