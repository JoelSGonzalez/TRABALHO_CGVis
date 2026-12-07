#include "npc_path.h"

#include <algorithm>

namespace
{
    const float DOOR_CROSSING_T = 0.6f;

    const glm::vec3 DOOR_OPENING_MIN(6.721f, 0.0f, -3.600f);
    const glm::vec3 DOOR_OPENING_MAX(7.077f, 2.0f, -2.648f);
    const float BUILDING_EAST_WALL_X = 7.076509f;
    const float BUILDING_SOUTH_WALL_Z = -5.510645f;
    const float WALL_CLEARANCE = 0.7f;
    const float CORNER_TANGENT_LENGTH = 0.25f;

    NPCPath::CubicBezier MakeCurve(
        const glm::vec3& start,
        const glm::vec3& control1,
        const glm::vec3& control2,
        const glm::vec3& end)
    {
        NPCPath::CubicBezier curve;
        curve.start = start;
        curve.control1 = control1;
        curve.control2 = control2;
        curve.end = end;
        return curve;
    }

    glm::vec3 GetDoorPoint(
        const glm::vec3& start,
        const glm::vec3& endpoint)
    {
        return glm::vec3(
            (DOOR_OPENING_MIN.x + DOOR_OPENING_MAX.x) * 0.5f,
            start.y + (endpoint.y - start.y) * DOOR_CROSSING_T,
            (DOOR_OPENING_MIN.z + DOOR_OPENING_MAX.z) * 0.5f);
    }

}

namespace NPCPath
{
    glm::vec3 CubicBezier::Evaluate(float t) const
    {
        const float parameter = std::max(0.0f, std::min(1.0f, t));
        const float inverse = 1.0f - parameter;
        return inverse * inverse * inverse * start +
            3.0f * inverse * inverse * parameter * control1 +
            3.0f * inverse * parameter * parameter * control2 +
            parameter * parameter * parameter * end;
    }

    std::vector<CubicBezier> CreateYardToEndpointPath(
        const glm::vec3& start,
        const glm::vec3& endpoint)
    {
        const float outsideEastX = BUILDING_EAST_WALL_X + 1.4f;
        const glm::vec3 doorPoint = GetDoorPoint(start, endpoint);
        const glm::vec3 outsideDoorPoint(
            outsideEastX,
            doorPoint.y,
            doorPoint.z);
        const glm::vec3 westTangent(
            CORNER_TANGENT_LENGTH, 0.0f, 0.0f);

        std::vector<CubicBezier> path;
        path.push_back(MakeCurve(
            start,
            start + (outsideDoorPoint - start) / 3.0f,
            outsideDoorPoint + westTangent,
            outsideDoorPoint));
        path.push_back(MakeCurve(
            outsideDoorPoint,
            outsideDoorPoint - westTangent,
            doorPoint + westTangent,
            doorPoint));
        path.push_back(MakeCurve(
            doorPoint,
            doorPoint - westTangent,
            doorPoint + 2.0f * (endpoint - doorPoint) / 3.0f,
            endpoint));
        return path;
    }

    std::vector<CubicBezier> CreateCorridorToEndpointPath(
        const glm::vec3& start,
        const glm::vec3& endpoint)
    {
        const float outsideEastX = BUILDING_EAST_WALL_X + 1.4f;
        const glm::vec3 southEastWaypoint(
            outsideEastX,
            start.y,
            BUILDING_SOUTH_WALL_Z - WALL_CLEARANCE);
        const glm::vec3 doorPoint = GetDoorPoint(start, endpoint);
        const glm::vec3 outsideDoorPoint(
            outsideEastX,
            doorPoint.y,
            doorPoint.z);
        const glm::vec3 northTangent(
            0.0f, 0.0f, CORNER_TANGENT_LENGTH);
        const glm::vec3 westTangent(
            CORNER_TANGENT_LENGTH, 0.0f, 0.0f);

        std::vector<CubicBezier> path;
        path.push_back(MakeCurve(
            start,
            start + (southEastWaypoint - start) / 3.0f,
            southEastWaypoint - northTangent,
            southEastWaypoint));
        path.push_back(MakeCurve(
            southEastWaypoint,
            southEastWaypoint + northTangent,
            outsideDoorPoint + westTangent,
            outsideDoorPoint));
        path.push_back(MakeCurve(
            outsideDoorPoint,
            outsideDoorPoint - westTangent,
            doorPoint + westTangent,
            doorPoint));
        path.push_back(MakeCurve(
            doorPoint,
            doorPoint - westTangent,
            doorPoint + 2.0f * (endpoint - doorPoint) / 3.0f,
            endpoint));
        return path;
    }
}
