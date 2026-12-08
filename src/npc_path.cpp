#include "npc_path.h"

#include <algorithm>

#include <glm/geometric.hpp>

namespace
{
    const float DOOR_CROSSING_T = 0.6f;

    const glm::vec3 DOOR_OPENING_MIN(6.721f, 0.0f, -3.600f);
    const glm::vec3 DOOR_OPENING_MAX(7.077f, 2.0f, -2.648f);
    const float BUILDING_EAST_WALL_X = 7.076509f;
    const float BUILDING_SOUTH_WALL_Z = -5.510645f;
    const float BUILDING_FRONT_WALL_SOUTH_EDGE_Z = -5.497626f;
    const float WALL_CLEARANCE = 0.7f;
    const float YARD_DOOR_CROSSING_PARAMETER = 0.6f;
    const float CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER = 0.4f;
    const float YARD_P0P1_LOCKED_OFFSET = -0.3f;
    const float YARD_P3P2_LOCKED_OFFSET = 1.9f;
    const float CORRIDOR_SEGMENT1_P0P1_LOCKED_OFFSET = 2.3f;
    const float CORRIDOR_SEGMENT1_P3P2_LOCKED_OFFSET = 1.1f;
    const float CORRIDOR_SEGMENT2_P0P1_LOCKED_OFFSET = -0.4f;
    const float CORRIDOR_SEGMENT2_P3P2_LOCKED_OFFSET = 3.0f;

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

    NPCPath::CubicBezier MakeContinuousConnection(
        const glm::vec3& start,
        const glm::vec3& end,
        const NPCPath::CubicBezier& followingCurve)
    {
        const glm::vec3 connection = end - start;
        const float connectionLength = glm::length(connection);
        const glm::vec3 routeTangent =
            followingCurve.control1 - followingCurve.start;
        const float tangentLength = glm::length(routeTangent);
        glm::vec3 normalizedTangent(1.0f, 0.0f, 0.0f);
        if (tangentLength > 1e-4f)
            normalizedTangent = routeTangent / tangentLength;
        else if (connectionLength > 1e-4f)
            normalizedTangent = connection / connectionLength;

        const float handleLength =
            std::min(connectionLength / 3.0f, 1.0f);
        return MakeCurve(
            start,
            start + connection / 3.0f,
            end - normalizedTangent * handleLength,
            end);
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
        const glm::vec3& startingPoint,
        const glm::vec3& start,
        const glm::vec3& endpoint)
    {
        const glm::vec3 doorPoint = GetDoorPoint(start, endpoint);
        const glm::vec3 wAxis = glm::normalize(doorPoint - endpoint);
        const float inverse = 1.0f - YARD_DOOR_CROSSING_PARAMETER;
        const float startWeight =
            inverse * inverse * inverse +
            3.0f * inverse * inverse * YARD_DOOR_CROSSING_PARAMETER;
        const float control1Weight =
            3.0f * inverse * inverse * YARD_DOOR_CROSSING_PARAMETER;
        const float control2Weight =
            3.0f * inverse * YARD_DOOR_CROSSING_PARAMETER *
            YARD_DOOR_CROSSING_PARAMETER;
        const float endpointWeight =
            YARD_DOOR_CROSSING_PARAMETER *
            YARD_DOOR_CROSSING_PARAMETER *
            YARD_DOOR_CROSSING_PARAMETER;

        const float baseControl2Distance =
            (BUILDING_EAST_WALL_X -
             startWeight * start.x -
             (control2Weight + endpointWeight) * endpoint.x) /
            (control2Weight * wAxis.x);
        const glm::vec3 baseControl2 =
            endpoint + baseControl2Distance * wAxis;
        const float baseControl1Distance =
            (startWeight * start.z +
             control2Weight * baseControl2.z +
             endpointWeight * endpoint.z -
             doorPoint.z) /
            control1Weight;

        const glm::vec3 control1(
            start.x,
            start.y,
            start.z - baseControl1Distance - YARD_P0P1_LOCKED_OFFSET);
        const glm::vec3 control2 =
            endpoint + (baseControl2Distance + YARD_P3P2_LOCKED_OFFSET) * wAxis;

        const CubicBezier route =
            MakeCurve(start, control1, control2, endpoint);
        std::vector<CubicBezier> path;
        path.push_back(
            MakeContinuousConnection(startingPoint, start, route));
        path.push_back(route);
        return path;
    }

    std::vector<CubicBezier> CreateCorridorToEndpointPath(
        const glm::vec3& startingPoint,
        const glm::vec3& start,
        const glm::vec3& endpoint)
    {
        const float outsideEastX = BUILDING_EAST_WALL_X + 1.4f;
        const glm::vec3 doorPoint = GetDoorPoint(start, endpoint);
        const float corridorWallMidpointZ =
            (BUILDING_FRONT_WALL_SOUTH_EDGE_Z + DOOR_OPENING_MIN.z) * 0.5f;
        const glm::vec3 approachPoint(
            outsideEastX,
            doorPoint.y,
            corridorWallMidpointZ);
        const float inverse = 1.0f - YARD_DOOR_CROSSING_PARAMETER;
        const float startWeight =
            inverse * inverse * inverse +
            3.0f * inverse * inverse * YARD_DOOR_CROSSING_PARAMETER;
        const float control1Weight =
            3.0f * inverse * inverse * YARD_DOOR_CROSSING_PARAMETER;
        const float control2Weight =
            3.0f * inverse * YARD_DOOR_CROSSING_PARAMETER *
            YARD_DOOR_CROSSING_PARAMETER;
        const float endpointWeight =
            YARD_DOOR_CROSSING_PARAMETER *
            YARD_DOOR_CROSSING_PARAMETER *
            YARD_DOOR_CROSSING_PARAMETER;
        const float cornerZ = BUILDING_SOUTH_WALL_Z - WALL_CLEARANCE;
        const float baseP0P1Distance =
            (BUILDING_EAST_WALL_X -
             startWeight * start.x -
             (control2Weight + endpointWeight) * approachPoint.x) /
            control1Weight;
        const float baseP3P2Distance =
            (startWeight * start.z +
             (control2Weight + endpointWeight) * approachPoint.z -
             cornerZ) /
            control2Weight;
        const glm::vec3 control1(
            start.x + baseP0P1Distance +
                CORRIDOR_SEGMENT1_P0P1_LOCKED_OFFSET,
            start.y,
            start.z);
        const glm::vec3 control2(
            approachPoint.x,
            approachPoint.y,
            approachPoint.z - baseP3P2Distance -
                CORRIDOR_SEGMENT1_P3P2_LOCKED_OFFSET);

        const CubicBezier route =
            MakeCurve(start, control1, control2, approachPoint);
        std::vector<CubicBezier> path;
        path.push_back(
            MakeContinuousConnection(startingPoint, start, route));
        path.push_back(route);

        const float segment2Inverse =
            1.0f - CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER;
        const float segment2Control1Weight =
            3.0f * segment2Inverse * segment2Inverse *
            CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER;
        const float segment2Control2Weight =
            3.0f * segment2Inverse *
            CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER *
            CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER;
        const float segment2StartWeight =
            segment2Inverse * segment2Inverse * segment2Inverse +
            segment2Control1Weight;
        const float segment2EndWeight =
            segment2Control2Weight +
            CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER *
                CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER *
                CORRIDOR_SEGMENT2_WALL_CROSSING_PARAMETER;
        const glm::vec3 wAxis = glm::normalize(doorPoint - endpoint);
        const float segment2P3P2Distance =
            (BUILDING_EAST_WALL_X -
             segment2StartWeight * approachPoint.x -
             segment2EndWeight * endpoint.x) /
            (segment2Control2Weight * wAxis.x);
        const float segment2P0P1Distance =
            (doorPoint.z -
             segment2StartWeight * approachPoint.z -
             segment2EndWeight * endpoint.z -
             segment2Control2Weight *
                 segment2P3P2Distance * wAxis.z) /
            segment2Control1Weight;
        const glm::vec3 segment2Control1(
            approachPoint.x,
            approachPoint.y,
            approachPoint.z + segment2P0P1Distance +
                CORRIDOR_SEGMENT2_P0P1_LOCKED_OFFSET);
        const glm::vec3 segment2Control2(
            endpoint + (
                segment2P3P2Distance +
                CORRIDOR_SEGMENT2_P3P2_LOCKED_OFFSET) * wAxis);
        path.push_back(MakeCurve(
            approachPoint,
            segment2Control1,
            segment2Control2,
            endpoint));
        return path;
    }
}
