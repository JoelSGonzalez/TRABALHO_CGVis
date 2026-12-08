#include "npc_path.h"

#include "movement.h"
#include "scene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <queue>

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
    constexpr float NAVIGATION_CELL_SIZE = 0.25f;
    constexpr float NAVIGATION_CLEARANCE = 0.05f;
    constexpr float FLOOR_PROBE_HEIGHT = 1.0f;

    struct NavigationGrid
    {
        Scene::Bounds bounds;
        size_t columns;
        size_t rows;
        float cellSize;
        std::vector<glm::vec3> floorPositions;
        std::vector<unsigned char> walkable;
    };

    struct NavigationNode
    {
        int index;
        float score;
    };

    struct NavigationNodeScoreGreater
    {
        bool operator()(
            const NavigationNode& first,
            const NavigationNode& second) const
        {
            return first.score > second.score;
        }
    };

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

    size_t GetNavigationIndex(
        const NavigationGrid& grid,
        size_t column,
        size_t row)
    {
        return row * grid.columns + column;
    }

    bool FindWalkableFloorPoint(
        const Scene::Bounds& floorBounds,
        float x,
        float z,
        const glm::vec3& agentRadii,
        glm::vec3& floorPoint)
    {
        const glm::vec3 probe(
            x, floorBounds.max.y + FLOOR_PROBE_HEIGHT, z);
        const float probeDistance =
            floorBounds.max.y - floorBounds.min.y +
            FLOOR_PROBE_HEIGHT + 0.1f;
        if (!Scene::FindFloorPointBelow(
                probe, probeDistance, floorPoint))
        {
            return false;
        }

        const glm::vec3 hitboxCenter =
            floorPoint +
            glm::vec3(
                0.0f,
                agentRadii.y + NAVIGATION_CLEARANCE,
                0.0f);
        return !Movement::IsStaticPositionBlocked(
            hitboxCenter, agentRadii);
    }

    NavigationGrid BuildNavigationGrid(const glm::vec3& agentRadii)
    {
        NavigationGrid grid = {};
        grid.bounds = Scene::GetObjectBounds("the_floor");
        grid.cellSize = NAVIGATION_CELL_SIZE;
        const float width = grid.bounds.max.x - grid.bounds.min.x;
        const float depth = grid.bounds.max.z - grid.bounds.min.z;
        if (width <= 0.0f || depth <= 0.0f)
            return grid;

        grid.columns = std::max(
            static_cast<size_t>(1),
            static_cast<size_t>(std::ceil(width / grid.cellSize)));
        grid.rows = std::max(
            static_cast<size_t>(1),
            static_cast<size_t>(std::ceil(depth / grid.cellSize)));
        grid.floorPositions.resize(grid.columns * grid.rows);
        grid.walkable.assign(grid.columns * grid.rows, 0);

        for (size_t row = 0; row < grid.rows; ++row)
        {
            for (size_t column = 0; column < grid.columns; ++column)
            {
                const float x = std::min(
                    grid.bounds.min.x +
                        (static_cast<float>(column) + 0.5f) * grid.cellSize,
                    grid.bounds.max.x - 1e-4f);
                const float z = std::min(
                    grid.bounds.min.z +
                        (static_cast<float>(row) + 0.5f) * grid.cellSize,
                    grid.bounds.max.z - 1e-4f);
                glm::vec3 floorPoint;
                if (!FindWalkableFloorPoint(
                        grid.bounds, x, z, agentRadii, floorPoint))
                {
                    continue;
                }

                const size_t index =
                    GetNavigationIndex(grid, column, row);
                grid.floorPositions[index] = floorPoint;
                grid.walkable[index] = 1;
            }
        }

        return grid;
    }

    int FindNearestWalkableCell(
        const NavigationGrid& grid,
        const glm::vec3& position)
    {
        int nearestIndex = -1;
        float nearestDistanceSquared =
            std::numeric_limits<float>::max();
        for (size_t index = 0; index < grid.walkable.size(); ++index)
        {
            if (grid.walkable[index] == 0)
                continue;

            const glm::vec3& cellPosition = grid.floorPositions[index];
            const float dx = cellPosition.x - position.x;
            const float dz = cellPosition.z - position.z;
            const float distanceSquared = dx * dx + dz * dz;
            if (distanceSquared < nearestDistanceSquared)
            {
                nearestDistanceSquared = distanceSquared;
                nearestIndex = static_cast<int>(index);
            }
        }
        return nearestIndex;
    }

    float NavigationHeuristic(
        const NavigationGrid& grid,
        int firstIndex,
        int secondIndex)
    {
        const int columns = static_cast<int>(grid.columns);
        const int firstColumn = firstIndex % columns;
        const int firstRow = firstIndex / columns;
        const int secondColumn = secondIndex % columns;
        const int secondRow = secondIndex / columns;
        const int dx = std::abs(firstColumn - secondColumn);
        const int dz = std::abs(firstRow - secondRow);
        const int diagonalSteps = std::min(dx, dz);
        const int straightSteps = std::max(dx, dz) - diagonalSteps;
        return grid.cellSize *
            (straightSteps + diagonalSteps * 1.41421356f);
    }

    bool FindAStarWaypoints(
        const NavigationGrid& grid,
        const glm::vec3& start,
        const glm::vec3& target,
        std::vector<glm::vec3>& waypoints)
    {
        const int startIndex = FindNearestWalkableCell(grid, start);
        const int targetIndex = FindNearestWalkableCell(grid, target);
        if (startIndex < 0 || targetIndex < 0)
            return false;

        const size_t cellCount = grid.walkable.size();
        std::vector<float> pathCost(
            cellCount, std::numeric_limits<float>::max());
        std::vector<int> previousCell(cellCount, -1);
        std::vector<unsigned char> closed(cellCount, 0);
        std::priority_queue<
            NavigationNode,
            std::vector<NavigationNode>,
            NavigationNodeScoreGreater> openCells;
        pathCost[startIndex] = 0.0f;
        openCells.push(NavigationNode{
            startIndex,
            NavigationHeuristic(grid, startIndex, targetIndex)
        });

        const int neighborOffsets[8][2] = {
            { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 },
            { -1, -1 }, { -1, 1 }, { 1, -1 }, { 1, 1 }
        };
        const int columns = static_cast<int>(grid.columns);
        const int rows = static_cast<int>(grid.rows);
        while (!openCells.empty())
        {
            const int currentIndex = openCells.top().index;
            openCells.pop();
            if (closed[currentIndex] != 0)
                continue;
            if (currentIndex == targetIndex)
                break;
            closed[currentIndex] = 1;

            const int currentColumn = currentIndex % columns;
            const int currentRow = currentIndex / columns;
            for (const auto& offset : neighborOffsets)
            {
                const int nextColumn = currentColumn + offset[0];
                const int nextRow = currentRow + offset[1];
                if (nextColumn < 0 || nextColumn >= columns ||
                    nextRow < 0 || nextRow >= rows)
                {
                    continue;
                }

                const size_t nextIndex = GetNavigationIndex(
                    grid,
                    static_cast<size_t>(nextColumn),
                    static_cast<size_t>(nextRow));
                if (grid.walkable[nextIndex] == 0 ||
                    closed[nextIndex] != 0)
                {
                    continue;
                }

                if (offset[0] != 0 && offset[1] != 0)
                {
                    const size_t horizontalIndex = GetNavigationIndex(
                        grid,
                        static_cast<size_t>(nextColumn),
                        static_cast<size_t>(currentRow));
                    const size_t verticalIndex = GetNavigationIndex(
                        grid,
                        static_cast<size_t>(currentColumn),
                        static_cast<size_t>(nextRow));
                    if (grid.walkable[horizontalIndex] == 0 ||
                        grid.walkable[verticalIndex] == 0)
                    {
                        continue;
                    }
                }

                const bool diagonal =
                    offset[0] != 0 && offset[1] != 0;
                const float stepCost =
                    grid.cellSize * (diagonal ? 1.41421356f : 1.0f);
                const float candidateCost =
                    pathCost[currentIndex] + stepCost;
                if (candidateCost >= pathCost[nextIndex])
                    continue;

                pathCost[nextIndex] = candidateCost;
                previousCell[nextIndex] = currentIndex;
                openCells.push(NavigationNode{
                    static_cast<int>(nextIndex),
                    candidateCost + NavigationHeuristic(
                        grid,
                        static_cast<int>(nextIndex),
                        targetIndex)
                });
            }
        }

        if (startIndex != targetIndex &&
            previousCell[targetIndex] == -1)
        {
            return false;
        }

        std::vector<int> reversedPath;
        for (int currentIndex = targetIndex;
             currentIndex != -1;
             currentIndex = previousCell[currentIndex])
        {
            reversedPath.push_back(currentIndex);
            if (currentIndex == startIndex)
                break;
        }
        if (reversedPath.back() != startIndex)
            return false;
        std::reverse(reversedPath.begin(), reversedPath.end());

        waypoints.clear();
        waypoints.push_back(start);
        for (size_t pathIndex = 1;
             pathIndex < reversedPath.size();
             ++pathIndex)
        {
            waypoints.push_back(
                grid.floorPositions[reversedPath[pathIndex]]);
        }
        return true;
    }

    bool AppendBezierSamples(
        const NPCPath::CubicBezier& curve,
        const NavigationGrid& grid,
        const glm::vec3& agentRadii,
        std::vector<glm::vec3>& path)
    {
        const float controlLength =
            glm::length(curve.control1 - curve.start) +
            glm::length(curve.control2 - curve.control1) +
            glm::length(curve.end - curve.control2);
        const int sampleCount = std::max(
            2,
            static_cast<int>(std::ceil(
                controlLength / (grid.cellSize * 0.25f))));
        std::vector<glm::vec3> samples;
        samples.reserve(static_cast<size_t>(sampleCount));
        for (int sample = 1; sample <= sampleCount; ++sample)
        {
            const float t =
                static_cast<float>(sample) / sampleCount;
            const glm::vec3 point = curve.Evaluate(t);
            glm::vec3 floorPoint;
            if (!FindWalkableFloorPoint(
                    grid.bounds,
                    point.x,
                    point.z,
                    agentRadii,
                    floorPoint))
            {
                return false;
            }
            samples.push_back(floorPoint);
        }

        path.insert(path.end(), samples.begin(), samples.end());
        return true;
    }

    bool CreateBezierSmoothedPath(
        const NavigationGrid& grid,
        const glm::vec3& agentRadii,
        const std::vector<glm::vec3>& waypoints,
        std::vector<glm::vec3>& path)
    {
        if (waypoints.empty())
            return false;

        path.clear();
        glm::vec3 startPoint;
        if (!FindWalkableFloorPoint(
                grid.bounds,
                waypoints.front().x,
                waypoints.front().z,
                agentRadii,
                startPoint))
        {
            return false;
        }
        path.push_back(startPoint);

        for (size_t segment = 0; segment + 1 < waypoints.size(); ++segment)
        {
            const glm::vec3& start = waypoints[segment];
            const glm::vec3& end = waypoints[segment + 1];
            const glm::vec3& previous =
                segment == 0 ? start : waypoints[segment - 1];
            const glm::vec3& next =
                segment + 2 < waypoints.size()
                ? waypoints[segment + 2]
                : end;
            const glm::vec3 control1 =
                start + (end - previous) / 6.0f;
            const glm::vec3 control2 =
                end - (next - start) / 6.0f;
            const NPCPath::CubicBezier curve =
                MakeCurve(start, control1, control2, end);

            if (AppendBezierSamples(
                    curve, grid, agentRadii, path))
            {
                continue;
            }

            const glm::vec3 offset = end - start;
            const NPCPath::CubicBezier straightCurve = MakeCurve(
                start,
                start + offset / 3.0f,
                start + 2.0f * offset / 3.0f,
                end);
            if (!AppendBezierSamples(
                    straightCurve, grid, agentRadii, path))
            {
                path.clear();
                return false;
            }
        }

        return true;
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

        std::vector<CubicBezier> path;
        path.push_back(MakeCurve(start, control1, control2, endpoint));
        return path;
    }

    std::vector<CubicBezier> CreateCorridorToEndpointPath(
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

        std::vector<CubicBezier> path;
        path.push_back(MakeCurve(start, control1, control2, approachPoint));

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

    bool FindFloorRoute(
        const glm::vec3& start,
        const glm::vec3& target,
        const glm::vec3& agentRadii,
        std::vector<glm::vec3>& smoothedPath)
    {
        smoothedPath.clear();
        const NavigationGrid grid = BuildNavigationGrid(agentRadii);
        std::vector<glm::vec3> waypoints;
        if (!FindAStarWaypoints(grid, start, target, waypoints))
            return false;

        return CreateBezierSmoothedPath(
            grid, agentRadii, waypoints, smoothedPath);
    }
}
