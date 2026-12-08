#ifndef NPC_PATH_H
#define NPC_PATH_H

#include <glm/vec3.hpp>
#include <vector>

namespace NPCPath
{
    struct CubicBezier
    {
        glm::vec3 start;
        glm::vec3 control1;
        glm::vec3 control2;
        glm::vec3 end;

        glm::vec3 Evaluate(float t) const;
    };

    std::vector<CubicBezier> CreateYardToEndpointPath(
        const glm::vec3& start,
        const glm::vec3& endpoint);

    std::vector<CubicBezier> CreateCorridorToEndpointPath(
        const glm::vec3& start,
        const glm::vec3& endpoint);

    bool FindFloorRoute(
        const glm::vec3& start,
        const glm::vec3& target,
        const glm::vec3& agentRadii,
        std::vector<glm::vec3>& smoothedPath);
}

#endif
