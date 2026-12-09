#ifndef WINDOW_THREAT_H
#define WINDOW_THREAT_H

#include <glm/vec3.hpp>

namespace WindowThreat
{
    void Reset();
    void Update(float deltaTime, bool windowsOpen);
    bool ShouldCloseGame();
    bool GetMonsterPosition(glm::vec3& floorPosition);
}

#endif
