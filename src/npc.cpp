#include "npc.h"

#include "movement.h"
#include "npc_path.h"
#include "player_hitbox.h"
#include "project_paths.h"
#include "scene.h"
#include "jumpscare.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <queue>
#include <random>
#include <regex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace
{
    constexpr int NPC_PATH_SEGMENTS = 100;
    constexpr bool NPC_SPHERES_ENABLED = true;
    constexpr float NPC_SPHERE_SPEED = 2.25f;
    constexpr float NPC_CUSTOMER_WAIT_OPTIONS[] = { 20.0f, 15.0f, 10.0f };
    constexpr float NPC_DOOR_APPROACH_CLEARANCE = 0.3f;
    constexpr float NPC_DOOR_TURNAROUND_WAIT_SECONDS = 0.4f;
    constexpr float NPC_DOOR_OPEN_WAIT_SECONDS = 0.5f;
    constexpr int NPC_SPHERE_STACKS = 14;
    constexpr int NPC_SPHERE_SLICES = 20;
    constexpr float NPC_MONSTER_FLOOR_CHECK_INTERVAL = 2.0f;
    constexpr float NPC_NAVIGATION_CELL_SIZE = 0.25f;
    constexpr float NPC_NAVIGATION_CLEARANCE = 0.05f;

    enum class SphereState
    {
        Unloaded,
        Outbound,
        Waiting,
        Returning,
        Chasing
    };

    struct SphereAnimation
    {
        SphereState state;
        NPC::CharacterType type;
        size_t routeIndex;
        float distanceAlongRoute;
        float waitRemaining;
        glm::vec3 position;
        bool turnedBackAtClosedDoor;
        bool doorExitInProgress;
    };

    struct PathDrawRange
    {
        GLint firstVertex;
        GLsizei vertexCount;
        GLint colorIndex;
    };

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

    NPC::RenderContext g_RenderContext = {};
    bool g_PathsVisible = false;
    glm::vec3 g_YardStartingPoint(0.0f);
    glm::vec3 g_YardStart(0.0f);
    glm::vec3 g_CorridorStartingPoint(0.0f);
    glm::vec3 g_CorridorStart(0.0f);
    glm::vec3 g_Endpoint(0.0f);
    GLuint g_PathVertexArray = 0;
    GLuint g_PathVertexBuffer = 0;
    GLuint g_SphereVertexArray = 0;
    GLuint g_SphereVertexBuffer = 0;
    GLsizei g_SphereVertexCount = 0;
    size_t g_SelectedCustomerWaitIndex = 0;
    bool g_CustomerWaiting = false;
    NPC::CustomerCounters g_CustomerCounters = {};
    float g_MonsterFloorCheckTimer = 0.0f;
    bool g_MonsterFloorCheckComplete = false;
    bool g_MonsterCaughtPlayer = false;
    std::vector<glm::vec3> g_MonsterPath;
    size_t g_MonsterPathIndex = 0;
    std::vector<PathDrawRange> g_PathDrawRanges;
    std::vector<glm::vec3> g_RoutePoints[2];
    std::vector<float> g_RouteCumulativeDistances[2];
    float g_RouteLengths[2] = {};
    float g_RouteDoorOutsideDistances[2] = {};
    float g_RouteDoorEntryDistances[2] = {};
    float g_RouteDoorInsideDistances[2] = {};
    bool g_RouteHasDoorCrossing[2] = {};
    Scene::Bounds g_EntryDoorBounds = {};
    std::mt19937 g_RandomEngine;
    std::vector<NPC::StudentInfo> g_StudentRecords;
    std::vector<std::string> g_Courses;
    NPC::StudentInfo g_SourceStudentInfo;
    NPC::StudentInfo g_PresentedStudentInfo;
    bool g_HasStudentInfo = false;
    SphereAnimation g_Sphere = {
        SphereState::Unloaded,
        NPC::CharacterType::GoodNpc,
        0,
        0.0f,
        0.0f,
        glm::vec3(0.0f),
        false,
        false
    };

    bool ReadStudentField(
        const std::string& object,
        const std::string& key,
        std::string& value)
    {
        const std::regex fieldPattern(
            "\"" + key + "\"\\s*:\\s*\"([^\"\\\\]*)\"");
        std::smatch match;
        if (!std::regex_search(object, match, fieldPattern))
            return false;

        value = match[1].str();
        return true;
    }

    void LoadStudentRecords()
    {
        const std::string path =
            ProjectPaths::Resolve("data/instancias_alunos.json");
        std::ifstream input(path.c_str());
        if (!input)
        {
            throw std::runtime_error(
                "Unable to open student records: " + path);
        }

        const std::string json{
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
        if (input.bad())
        {
            throw std::runtime_error(
                "Unable to read student records: " + path);
        }

        const std::regex objectPattern(R"json(\{([^{}]*)\})json");
        g_StudentRecords.clear();
        g_Courses.clear();
        for (std::sregex_iterator object(
                 json.begin(), json.end(), objectPattern);
             object != std::sregex_iterator();
             ++object)
        {
            const std::string objectText = (*object)[1].str();
            NPC::StudentInfo record;
            if (!ReadStudentField(objectText, "Nome", record.name) ||
                !ReadStudentField(objectText, "Cartao", record.card) ||
                !ReadStudentField(objectText, "Curso", record.course) ||
                record.name.empty() ||
                record.card.empty() ||
                record.course.empty())
            {
                throw std::runtime_error(
                    "Invalid student record in " + path);
            }

            g_Courses.push_back(record.course);
            g_StudentRecords.push_back(record);
        }

        if (g_StudentRecords.empty())
        {
            throw std::runtime_error(
                "No valid student records found in " + path);
        }
    }

    const std::vector<std::string>& LowerVowels()
    {
        static const std::vector<std::string> letters = {
            "a", "e", "i", "o", "u",
            u8"á", u8"à", u8"â", u8"ã", u8"é", u8"ê", u8"í",
            u8"ó", u8"ô", u8"õ", u8"ú"
        };
        return letters;
    }

    const std::vector<std::string>& UpperVowels()
    {
        static const std::vector<std::string> letters = {
            "A", "E", "I", "O", "U",
            u8"Á", u8"À", u8"Â", u8"Ã", u8"É", u8"Ê", u8"Í",
            u8"Ó", u8"Ô", u8"Õ", u8"Ú"
        };
        return letters;
    }

    const std::vector<std::string>& LowerConsonants()
    {
        static const std::vector<std::string> letters = {
            "b", "c", "d", "f", "g", "h", "j", "k", "l", "m",
            "n", "p", "q", "r", "s", "t", "v", "w", "x", "y", "z",
            u8"ç"
        };
        return letters;
    }

    const std::vector<std::string>& UpperConsonants()
    {
        static const std::vector<std::string> letters = {
            "B", "C", "D", "F", "G", "H", "J", "K", "L", "M",
            "N", "P", "Q", "R", "S", "T", "V", "W", "X", "Y", "Z",
            u8"Ç"
        };
        return letters;
    }

    std::string NoiseName(const std::string& name)
    {
        static const std::regex letterPattern(
            u8R"json([A-Za-z]|á|à|â|ã|é|ê|í|ó|ô|õ|ú|Á|À|Â|Ã|É|Ê|Í|Ó|Ô|Õ|Ú|ç|Ç)json");
        std::vector<std::pair<size_t, std::string> > matches;
        for (std::sregex_iterator match(
                 name.begin(), name.end(), letterPattern);
             match != std::sregex_iterator();
             ++match)
        {
            matches.push_back(std::make_pair(
                static_cast<size_t>(match->position()),
                match->str()));
        }

        if (matches.empty())
            throw std::runtime_error("Student name contains no letters");

        std::uniform_int_distribution<size_t> matchDistribution(
            0, matches.size() - 1);
        const std::pair<size_t, std::string>& selected =
            matches[matchDistribution(g_RandomEngine)];
        const std::string& originalLetter = selected.second;

        const bool isVowel =
            std::find(
                LowerVowels().begin(),
                LowerVowels().end(),
                originalLetter) != LowerVowels().end() ||
            std::find(
                UpperVowels().begin(),
                UpperVowels().end(),
                originalLetter) != UpperVowels().end();
        const bool isUppercase =
            std::find(
                UpperVowels().begin(),
                UpperVowels().end(),
                originalLetter) != UpperVowels().end() ||
            std::find(
                UpperConsonants().begin(),
                UpperConsonants().end(),
                originalLetter) != UpperConsonants().end();
        const std::vector<std::string>& letterPool =
            isVowel
            ? (isUppercase ? UpperVowels() : LowerVowels())
            : (isUppercase ? UpperConsonants() : LowerConsonants());

        std::vector<std::string> alternatives;
        for (size_t index = 0; index < letterPool.size(); ++index)
        {
            if (letterPool[index] != originalLetter)
                alternatives.push_back(letterPool[index]);
        }

        std::uniform_int_distribution<size_t> replacementDistribution(
            0, alternatives.size() - 1);
        std::string noisyName = name;
        noisyName.replace(
            selected.first,
            originalLetter.size(),
            alternatives[replacementDistribution(g_RandomEngine)]);
        return noisyName;
    }

    void AssignStudentInfo()
    {
        g_HasStudentInfo = false;
        if (g_Sphere.type == NPC::CharacterType::Monster)
            return;

        std::uniform_int_distribution<size_t> recordDistribution(
            0, g_StudentRecords.size() - 1);
        g_SourceStudentInfo =
            g_StudentRecords[recordDistribution(g_RandomEngine)];
        g_PresentedStudentInfo = g_SourceStudentInfo;

        if (g_Sphere.type == NPC::CharacterType::Doppelganger)
        {
            std::uniform_int_distribution<int> noiseType(0, 1);
            if (noiseType(g_RandomEngine) == 0)
            {
                g_PresentedStudentInfo.name =
                    NoiseName(g_SourceStudentInfo.name);
            }
            else
            {
                std::vector<std::string> alternatives;
                for (size_t index = 0; index < g_Courses.size(); ++index)
                {
                    if (g_Courses[index] != g_SourceStudentInfo.course)
                        alternatives.push_back(g_Courses[index]);
                }
                if (alternatives.empty())
                {
                    throw std::runtime_error(
                        "No alternative course is available for a "
                        "Doppelganger");
                }

                std::uniform_int_distribution<size_t> courseDistribution(
                    0, alternatives.size() - 1);
                g_PresentedStudentInfo.course =
                    alternatives[courseDistribution(g_RandomEngine)];
            }
        }

        g_HasStudentInfo = true;
    }

    void AppendVertex(
        std::vector<float>& vertices,
        const glm::vec3& position,
        const glm::vec3& normal)
    {
        vertices.push_back(position.x);
        vertices.push_back(position.y);
        vertices.push_back(position.z);
        vertices.push_back(1.0f);
        vertices.push_back(normal.x);
        vertices.push_back(normal.y);
        vertices.push_back(normal.z);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
        vertices.push_back(0.0f);
    }

    void AppendPath(
        const std::vector<NPCPath::CubicBezier>& curves,
        GLint colorIndex,
        size_t routeIndex,
        std::vector<float>& vertices)
    {
        const GLint firstVertex = static_cast<GLint>(vertices.size() / 10);
        std::vector<glm::vec3>& routePoints = g_RoutePoints[routeIndex];
        for (size_t curveIndex = 0; curveIndex < curves.size(); ++curveIndex)
        {
            const int firstSegment = curveIndex == 0 ? 0 : 1;
            for (int segment = firstSegment;
                 segment <= NPC_PATH_SEGMENTS;
                 ++segment)
            {
                const float t =
                    static_cast<float>(segment) / NPC_PATH_SEGMENTS;
                const glm::vec3 position = curves[curveIndex].Evaluate(t);
                AppendVertex(vertices, position, glm::vec3(0.0f, 1.0f, 0.0f));
                routePoints.push_back(position);
            }
        }

        g_PathDrawRanges.push_back(PathDrawRange{
            firstVertex,
            static_cast<GLsizei>(vertices.size() / 10) - firstVertex,
            colorIndex
        });

        std::vector<float>& cumulative =
            g_RouteCumulativeDistances[routeIndex];
        cumulative.push_back(0.0f);
        for (size_t point = 1; point < routePoints.size(); ++point)
        {
            cumulative.push_back(
                cumulative.back() +
                glm::length(routePoints[point] - routePoints[point - 1]));
        }
        g_RouteLengths[routeIndex] = cumulative.back();
    }

    bool IntersectsDoorBounds(
        const glm::vec3& position,
        const glm::vec3& radii)
    {
        const glm::vec3 center =
            position + glm::vec3(0.0f, radii.y, 0.0f);
        const Scene::Bounds npcBounds = { center - radii, center + radii };
        return Scene::DoBoundsIntersect(npcBounds, g_EntryDoorBounds);
    }

    float FindDoorApproachDistance(
        size_t routeIndex,
        float& entryDistance,
        float& insideDistance,
        bool& foundDoorCrossing)
    {
        foundDoorCrossing = false;
        const std::vector<glm::vec3>& points = g_RoutePoints[routeIndex];
        const std::vector<float>& cumulative =
            g_RouteCumulativeDistances[routeIndex];
        const glm::vec3 radii = PlayerHitbox::Get().radii;

        size_t firstIntersection = points.size();
        size_t lastIntersection = points.size();
        for (size_t pointIndex = 0; pointIndex < points.size(); ++pointIndex)
        {
            if (IntersectsDoorBounds(points[pointIndex], radii))
            {
                if (!foundDoorCrossing)
                    firstIntersection = pointIndex;
                lastIntersection = pointIndex;
                foundDoorCrossing = true;
            }
        }

        if (!foundDoorCrossing)
        {
            entryDistance = g_RouteLengths[routeIndex];
            insideDistance = g_RouteLengths[routeIndex];
            return g_RouteLengths[routeIndex];
        }

        float outsideDistance = 0.0f;
        if (firstIntersection > 0)
        {
            float outside = 0.0f;
            float inside = 1.0f;
            const glm::vec3& previous = points[firstIntersection - 1];
            const glm::vec3& current = points[firstIntersection];
            for (int iteration = 0; iteration < 16; ++iteration)
            {
                const float midpoint = (outside + inside) * 0.5f;
                const glm::vec3 position =
                    previous + (current - previous) * midpoint;
                if (IntersectsDoorBounds(position, radii))
                    inside = midpoint;
                else
                    outside = midpoint;
            }

            const float segmentLength =
                cumulative[firstIntersection] -
                cumulative[firstIntersection - 1];
            outsideDistance = cumulative[firstIntersection - 1] +
                outside * segmentLength;
        }
        entryDistance = outsideDistance;

        float doorExitDistance = g_RouteLengths[routeIndex];
        if (lastIntersection + 1 < points.size())
        {
            float inside = 0.0f;
            float outside = 1.0f;
            const glm::vec3& previous = points[lastIntersection];
            const glm::vec3& current = points[lastIntersection + 1];
            for (int iteration = 0; iteration < 16; ++iteration)
            {
                const float midpoint = (inside + outside) * 0.5f;
                const glm::vec3 position =
                    previous + (current - previous) * midpoint;
                if (IntersectsDoorBounds(position, radii))
                    inside = midpoint;
                else
                    outside = midpoint;
            }

            const float segmentLength =
                cumulative[lastIntersection + 1] -
                cumulative[lastIntersection];
            doorExitDistance = cumulative[lastIntersection] +
                outside * segmentLength;
        }

        insideDistance = std::min(
            doorExitDistance + NPC_DOOR_APPROACH_CLEARANCE,
            g_RouteLengths[routeIndex]);
        return std::max(
            outsideDistance - NPC_DOOR_APPROACH_CLEARANCE, 0.0f);
    }

    void UploadVertices(
        const std::vector<float>& vertices,
        GLuint& vertexArray,
        GLuint& vertexBuffer)
    {
        glGenVertexArrays(1, &vertexArray);
        glGenBuffers(1, &vertexBuffer);
        glBindVertexArray(vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(vertices.size() * sizeof(float)),
            vertices.data(),
            GL_STATIC_DRAW);

        const GLsizei stride = 10 * sizeof(float);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, stride, nullptr);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(
            1, 4, GL_FLOAT, GL_FALSE, stride,
            reinterpret_cast<void*>(4 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(
            2, 2, GL_FLOAT, GL_FALSE, stride,
            reinterpret_cast<void*>(8 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void RebuildPathVisualization()
    {
        std::vector<float> vertices;
        g_PathDrawRanges.clear();
        for (size_t routeIndex = 0; routeIndex < 2; ++routeIndex)
        {
            g_RoutePoints[routeIndex].clear();
            g_RouteCumulativeDistances[routeIndex].clear();
            g_RouteLengths[routeIndex] = 0.0f;
        }

        AppendPath(
            NPCPath::CreateYardToEndpointPath(
                g_YardStartingPoint,
                g_YardStart,
                g_Endpoint),
            0,
            0,
            vertices);
        AppendPath(
            NPCPath::CreateCorridorToEndpointPath(
                g_CorridorStartingPoint,
                g_CorridorStart,
                g_Endpoint),
            1,
            1,
            vertices);

        g_EntryDoorBounds = Scene::GetEntryDoorClosedBounds();
        for (size_t routeIndex = 0; routeIndex < 2; ++routeIndex)
        {
            g_RouteDoorOutsideDistances[routeIndex] =
                FindDoorApproachDistance(
                    routeIndex,
                    g_RouteDoorEntryDistances[routeIndex],
                    g_RouteDoorInsideDistances[routeIndex],
                    g_RouteHasDoorCrossing[routeIndex]);
        }

        if (g_PathVertexArray != 0)
            glDeleteVertexArrays(1, &g_PathVertexArray);
        if (g_PathVertexBuffer != 0)
            glDeleteBuffers(1, &g_PathVertexBuffer);
        UploadVertices(vertices, g_PathVertexArray, g_PathVertexBuffer);
    }

    void InitializePathVisualization(
        const glm::vec3& yardStartingPoint,
        const glm::vec3& yardStart,
        const glm::vec3& corridorStartingPoint,
        const glm::vec3& corridorStart,
        const glm::vec3& endpoint)
    {
        g_YardStartingPoint = yardStartingPoint;
        g_YardStart = yardStart;
        g_CorridorStartingPoint = corridorStartingPoint;
        g_CorridorStart = corridorStart;
        g_Endpoint = endpoint;
        RebuildPathVisualization();
    }

    glm::vec3 GetRoutePosition(size_t routeIndex, float distance)
    {
        const std::vector<glm::vec3>& points = g_RoutePoints[routeIndex];
        const std::vector<float>& cumulative =
            g_RouteCumulativeDistances[routeIndex];
        if (distance <= 0.0f)
            return points.front();
        if (distance >= g_RouteLengths[routeIndex])
            return points.back();

        const auto upper =
            std::lower_bound(cumulative.begin(), cumulative.end(), distance);
        const size_t upperIndex =
            static_cast<size_t>(upper - cumulative.begin());
        const float segmentLength =
            cumulative[upperIndex] - cumulative[upperIndex - 1];
        const float segmentPosition =
            (distance - cumulative[upperIndex - 1]) / segmentLength;
        return points[upperIndex - 1] +
            (points[upperIndex] - points[upperIndex - 1]) * segmentPosition;
    }

    bool GetRouteFacingDirection(
        size_t routeIndex,
        float distance,
        bool reversed,
        glm::vec3& direction)
    {
        constexpr float DirectionSampleDistance = 0.1f;
        const float routeLength = g_RouteLengths[routeIndex];
        const float sampleBefore =
            std::max(distance - DirectionSampleDistance, 0.0f);
        const float sampleAfter =
            std::min(distance + DirectionSampleDistance, routeLength);
        direction =
            GetRoutePosition(routeIndex, sampleAfter) -
            GetRoutePosition(routeIndex, sampleBefore);
        if (reversed)
            direction = -direction;
        direction.y = 0.0f;
        const float directionLength = glm::length(direction);
        if (directionLength <= 1e-4f)
            return false;

        direction /= directionLength;
        return true;
    }

    size_t GetNavigationIndex(
        const NavigationGrid& grid,
        size_t column,
        size_t row)
    {
        return row * grid.columns + column;
    }

    NavigationGrid BuildNavigationGrid()
    {
        NavigationGrid grid = {};
        grid.bounds = Scene::GetObjectBounds("the_floor");
        grid.cellSize = NPC_NAVIGATION_CELL_SIZE;
        grid.columns = static_cast<size_t>(std::ceil(
            (grid.bounds.max.x - grid.bounds.min.x) / grid.cellSize));
        grid.rows = static_cast<size_t>(std::ceil(
            (grid.bounds.max.z - grid.bounds.min.z) / grid.cellSize));
        grid.floorPositions.resize(grid.columns * grid.rows);
        grid.walkable.assign(grid.columns * grid.rows, 0);

        const glm::vec3 radii = PlayerHitbox::Get().radii;
        const float probeHeight = 1.0f;
        const float probeDistance =
            grid.bounds.max.y - grid.bounds.min.y + probeHeight + 0.1f;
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
                const glm::vec3 probe(
                    x, grid.bounds.max.y + probeHeight, z);
                glm::vec3 floorPoint;
                if (!Scene::FindFloorPointBelow(
                        probe, probeDistance, floorPoint))
                {
                    continue;
                }

                const glm::vec3 hitboxCenter =
                    floorPoint +
                    glm::vec3(
                        0.0f,
                        radii.y + NPC_NAVIGATION_CLEARANCE,
                        0.0f);
                if (Movement::IsStaticPositionBlocked(
                        hitboxCenter, radii))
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
        const int firstColumn =
            firstIndex % static_cast<int>(grid.columns);
        const int firstRow =
            firstIndex / static_cast<int>(grid.columns);
        const int secondColumn =
            secondIndex % static_cast<int>(grid.columns);
        const int secondRow =
            secondIndex / static_cast<int>(grid.columns);
        const int dx = std::abs(firstColumn - secondColumn);
        const int dz = std::abs(firstRow - secondRow);
        const int diagonalSteps = std::min(dx, dz);
        const int straightSteps = std::max(dx, dz) - diagonalSteps;
        return grid.cellSize *
            (straightSteps + diagonalSteps * 1.41421356f);
    }

    bool FindMonsterPath(
        const NavigationGrid& grid,
        const glm::vec3& startPosition,
        const glm::vec3& targetPosition,
        std::vector<glm::vec3>& path)
    {
        const int startIndex =
            FindNearestWalkableCell(grid, startPosition);
        const int targetIndex =
            FindNearestWalkableCell(grid, targetPosition);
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

        path.clear();
        path.push_back(startPosition);
        for (size_t pathIndex = 1;
             pathIndex < reversedPath.size();
             ++pathIndex)
        {
            path.push_back(
                grid.floorPositions[reversedPath[pathIndex]]);
        }
        return true;
    }

    bool MonsterOverlapsPlayer()
    {
        if (g_Sphere.type != NPC::CharacterType::Monster ||
            g_Sphere.state != SphereState::Chasing)
        {
            return false;
        }

        const PlayerHitbox::EllipsoidShape& playerHitbox =
            PlayerHitbox::Get();
        const glm::vec3 monsterCenter =
            g_Sphere.position +
            glm::vec3(0.0f, playerHitbox.radii.y, 0.0f);
        const glm::vec3 combinedRadii =
            playerHitbox.radii + playerHitbox.radii;
        const glm::vec3 normalizedDistance =
            (monsterCenter - playerHitbox.center) / combinedRadii;
        return glm::dot(normalizedDistance, normalizedDistance) <= 1.0f;
    }

    bool BeginMonsterChase(const glm::vec3& floorPoint)
    {
        NavigationGrid grid = BuildNavigationGrid();
        const glm::vec3 playerPosition =
            PlayerHitbox::Get().center;
        if (!FindMonsterPath(
                grid, floorPoint, playerPosition, g_MonsterPath))
        {
            std::fprintf(
                stderr,
                "Monster entered the_floor but no A* route to the player exists.\n");
            return false;
        }

        g_Sphere.position = floorPoint;
        g_MonsterPathIndex = g_MonsterPath.size() > 1 ? 1 : 0;
        g_Sphere.state = SphereState::Chasing;
        g_CustomerWaiting = false;
        Movement::SetPlayerMovementLocked(true);
        return true;
    }

    void UpdateMonsterBehavior(float deltaTime)
    {
        if (g_Sphere.type != NPC::CharacterType::Monster ||
            g_Sphere.state == SphereState::Unloaded ||
            g_Sphere.state == SphereState::Chasing ||
            g_MonsterFloorCheckComplete)
        {
            return;
        }

        g_MonsterFloorCheckTimer += deltaTime;
        if (g_MonsterFloorCheckTimer <
            NPC_MONSTER_FLOOR_CHECK_INTERVAL)
        {
            return;
        }
        g_MonsterFloorCheckTimer -=
            NPC_MONSTER_FLOOR_CHECK_INTERVAL;

        glm::vec3 floorPoint;
        const glm::vec3 floorProbe =
            g_Sphere.position + glm::vec3(0.0f, 0.3f, 0.0f);
        if (!Scene::FindFloorPointBelow(floorProbe, 0.4f, floorPoint))
            return;

        g_MonsterFloorCheckComplete = true;
        BeginMonsterChase(floorPoint);
    }

    void UpdateMonsterChase(float deltaTime)
    {
        float remainingDistance = NPC_SPHERE_SPEED * deltaTime;
        while (remainingDistance > 0.0f &&
               g_MonsterPathIndex < g_MonsterPath.size())
        {
            const glm::vec3 target =
                g_MonsterPath[g_MonsterPathIndex];
            const glm::vec3 offset = target - g_Sphere.position;
            const float distance = glm::length(offset);
            if (distance <= remainingDistance)
            {
                g_Sphere.position = target;
                remainingDistance -= distance;
                ++g_MonsterPathIndex;
            }
            else
            {
                g_Sphere.position +=
                    offset * (remainingDistance / distance);
                remainingDistance = 0.0f;
            }
        }

        if (MonsterOverlapsPlayer())
            g_MonsterCaughtPlayer = true;
    }

    void SpawnSphere()
    {
        std::uniform_int_distribution<int> startingPoint(0, 1);

        // Probabilidades de cada tipo de NPC.
        // GoodNpc: 60%, Doppelganger: 25%, Monster: 15%.
        std::discrete_distribution<int> characterType({
            1.0f,
            0.0f,
            0.0f
        });

        g_Sphere.routeIndex =
            static_cast<size_t>(startingPoint(g_RandomEngine));

        g_Sphere.type = static_cast<NPC::CharacterType>(
            characterType(g_RandomEngine));

        AssignStudentInfo();

        g_Sphere.distanceAlongRoute = 0.0f;
        g_Sphere.waitRemaining = 0.0f;
        g_Sphere.position = GetRoutePosition(g_Sphere.routeIndex, 0.0f);
        g_Sphere.turnedBackAtClosedDoor = false;
        g_Sphere.doorExitInProgress = false;

        g_CustomerWaiting = false;
        g_MonsterFloorCheckTimer = 0.0f;
        g_MonsterFloorCheckComplete = false;
        g_MonsterPath.clear();
        g_MonsterPathIndex = 0;

        g_Sphere.state = SphereState::Outbound;
    }

    void UpdateSphere(float deltaTime)
    {
        if (g_Sphere.state == SphereState::Unloaded)
        {
            SpawnSphere();
            return;
        }

        const float outsideDoorDistance =
            g_RouteDoorOutsideDistances[g_Sphere.routeIndex];
        const float insideDoorDistance =
            g_RouteDoorInsideDistances[g_Sphere.routeIndex];
        if (g_Sphere.state == SphereState::Outbound)
        {
            const float nextDistance =
                g_Sphere.distanceAlongRoute +
                NPC_SPHERE_SPEED * deltaTime;
            const glm::vec3 nextPosition =
                GetRoutePosition(g_Sphere.routeIndex, nextDistance);
            const bool closedDoorBlocksNextPosition =
                g_RouteHasDoorCrossing[g_Sphere.routeIndex] &&
                IntersectsDoorBounds(
                    nextPosition, PlayerHitbox::Get().radii);
            if (g_RouteHasDoorCrossing[g_Sphere.routeIndex] &&
                !Scene::IsEntryDoorOpen() &&
                ((g_Sphere.distanceAlongRoute <= outsideDoorDistance &&
                  nextDistance >= outsideDoorDistance) ||
                 closedDoorBlocksNextPosition))
            {
                g_Sphere.distanceAlongRoute =
                    g_Sphere.distanceAlongRoute <= outsideDoorDistance
                    ? outsideDoorDistance
                    : g_Sphere.distanceAlongRoute;
                g_Sphere.turnedBackAtClosedDoor = true;
                g_Sphere.doorExitInProgress = false;
                g_Sphere.waitRemaining =
                    NPC_DOOR_TURNAROUND_WAIT_SECONDS;
                g_Sphere.state = SphereState::Waiting;
            }
            else
            {
                g_Sphere.distanceAlongRoute = nextDistance;
            }

            if (g_Sphere.distanceAlongRoute >=
                    g_RouteLengths[g_Sphere.routeIndex] &&
                g_Sphere.state == SphereState::Outbound)
            {
                g_Sphere.distanceAlongRoute =
                    g_RouteLengths[g_Sphere.routeIndex];
                g_Sphere.waitRemaining =
                    NPC_CUSTOMER_WAIT_OPTIONS[g_SelectedCustomerWaitIndex];
                g_CustomerWaiting = true;
                g_Sphere.state = SphereState::Waiting;
            }
        }
        else if (g_Sphere.state == SphereState::Waiting)
        {
            if (g_CustomerWaiting)
            {
                g_Sphere.waitRemaining -= deltaTime;
                if (g_Sphere.waitRemaining <= 0.0f)
                    NPC::ResolveCustomer(false);
            }
            else
            {
                g_Sphere.waitRemaining -= deltaTime;
                if (g_Sphere.waitRemaining <= 0.0f)
                {
                    if (g_Sphere.type != NPC::CharacterType::Monster)
                        NPC::DoorReject();
                    g_Sphere.state = SphereState::Returning;
                }
            }
        }
        else if (g_Sphere.state == SphereState::Returning)
        {
            const float nextDistance =
                g_Sphere.distanceAlongRoute -
                NPC_SPHERE_SPEED * deltaTime;
            const bool beginningDoorExit =
                !g_Sphere.turnedBackAtClosedDoor &&
                !g_Sphere.doorExitInProgress &&
                g_RouteHasDoorCrossing[g_Sphere.routeIndex] &&
                g_Sphere.distanceAlongRoute > insideDoorDistance &&
                nextDistance <= insideDoorDistance;
            const bool waitingInsideClosedDoor =
                g_Sphere.doorExitInProgress &&
                !Scene::IsEntryDoorOpen() &&
                g_Sphere.distanceAlongRoute >=
                    g_RouteDoorEntryDistances[g_Sphere.routeIndex];
            if (beginningDoorExit && !Scene::IsEntryDoorOpen())
            {
                g_Sphere.distanceAlongRoute = insideDoorDistance;
                Scene::ToggleEntryDoor();
                g_Sphere.doorExitInProgress = true;
                g_Sphere.waitRemaining = NPC_DOOR_OPEN_WAIT_SECONDS;
                g_Sphere.state = SphereState::Waiting;
            }
            else if (!waitingInsideClosedDoor)
            {
                g_Sphere.distanceAlongRoute = nextDistance;
                if (beginningDoorExit)
                    g_Sphere.doorExitInProgress = true;
                if (g_Sphere.doorExitInProgress &&
                    g_Sphere.distanceAlongRoute <
                        g_RouteDoorEntryDistances[g_Sphere.routeIndex])
                {
                    g_Sphere.doorExitInProgress = false;
                }
                if (g_Sphere.distanceAlongRoute <= 0.0f)
                {
                    g_Sphere.state = SphereState::Unloaded;
                    g_CustomerWaiting = false;
                    return;
                }
            }
        }

        g_Sphere.position = GetRoutePosition(
            g_Sphere.routeIndex,
            g_Sphere.distanceAlongRoute);
    }

    glm::vec3 GetUnitSphereVertex(float latitude, float longitude)
    {
        const float horizontalRadius = std::cos(latitude);
        return glm::vec3(
            horizontalRadius * std::cos(longitude),
            std::sin(latitude),
            horizontalRadius * std::sin(longitude));
    }

    void AppendSphereTriangle(
        std::vector<float>& vertices,
        const glm::vec3& first,
        const glm::vec3& second,
        const glm::vec3& third)
    {
        AppendVertex(vertices, first, first);
        AppendVertex(vertices, second, second);
        AppendVertex(vertices, third, third);
    }

    void InitializeSphereMesh()
    {
        std::vector<float> vertices;
        const float pi = 3.14159265358979323846f;
        for (int stack = 0; stack < NPC_SPHERE_STACKS; ++stack)
        {
            const float bottom =
                -0.5f * pi + pi * static_cast<float>(stack) / NPC_SPHERE_STACKS;
            const float top =
                -0.5f * pi +
                pi * static_cast<float>(stack + 1) / NPC_SPHERE_STACKS;
            for (int slice = 0; slice < NPC_SPHERE_SLICES; ++slice)
            {
                const float left =
                    2.0f * pi * static_cast<float>(slice) / NPC_SPHERE_SLICES;
                const float right =
                    2.0f * pi * static_cast<float>(slice + 1) / NPC_SPHERE_SLICES;
                const glm::vec3 bottomLeft = GetUnitSphereVertex(bottom, left);
                const glm::vec3 bottomRight = GetUnitSphereVertex(bottom, right);
                const glm::vec3 topLeft = GetUnitSphereVertex(top, left);
                const glm::vec3 topRight = GetUnitSphereVertex(top, right);

                AppendSphereTriangle(vertices, bottomLeft, topLeft, topRight);
                AppendSphereTriangle(vertices, bottomLeft, topRight, bottomRight);
            }
        }

        g_SphereVertexCount = static_cast<GLsizei>(vertices.size() / 10);
        UploadVertices(vertices, g_SphereVertexArray, g_SphereVertexBuffer);
    }

    void DrawPaths()
    {
        if (!g_PathsVisible)
            return;

        glUniform1i(
            g_RenderContext.objectIdUniform,
            g_RenderContext.materialColorObjectId);
        glUniform3f(
            g_RenderContext.materialSpecularUniform, 0.0f, 0.0f, 0.0f);
        glUniform1f(g_RenderContext.shininessUniform, 1.0f);
        glUniform1f(g_RenderContext.opacityUniform, 1.0f);
        glUniform4f(g_RenderContext.bboxMinUniform, -1.0f, -1.0f, -1.0f, 1.0f);
        glUniform4f(g_RenderContext.bboxMaxUniform, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniform1i(g_RenderContext.hasEmissiveTextureUniform, 0);
        glUniform1i(g_RenderContext.shadowReceiverUniform, 0);
        glUniform1f(g_RenderContext.fogDensityUniform, 0.0f);
        const glm::mat4 model(1.0f);
        glUniformMatrix4fv(
            g_RenderContext.modelUniform, 1, GL_FALSE, glm::value_ptr(model));

        glBindVertexArray(g_PathVertexArray);
        const glm::vec3 colors[] = {
            glm::vec3(1.0f, 0.2f, 0.1f),
            glm::vec3(0.05f, 0.8f, 1.0f)
        };
        for (const PathDrawRange& range : g_PathDrawRanges)
        {
            const glm::vec3& color = colors[range.colorIndex];
            glUniform3f(
                g_RenderContext.materialColorUniform,
                color.r,
                color.g,
                color.b);
            glDrawArrays(
                GL_LINE_STRIP,
                range.firstVertex,
                range.vertexCount);
        }
        glBindVertexArray(0);
        glUniform1f(
            g_RenderContext.fogDensityUniform,
            g_RenderContext.fogDensity);
    }

    void DrawSphereMesh(
        const glm::vec3& center,
        const glm::vec3& radii,
        const glm::vec3& color)
    {
        glUniform1i(
            g_RenderContext.objectIdUniform,
            g_RenderContext.materialColorObjectId);
        glUniform3f(
            g_RenderContext.materialColorUniform,
            color.r,
            color.g,
            color.b);
        glUniform3f(
            g_RenderContext.materialSpecularUniform, 0.3f, 0.3f, 0.3f);
        glUniform1f(g_RenderContext.shininessUniform, 24.0f);
        glUniform1f(g_RenderContext.opacityUniform, 1.0f);
        glUniform4f(g_RenderContext.bboxMinUniform, -1.0f, -1.0f, -1.0f, 1.0f);
        glUniform4f(g_RenderContext.bboxMaxUniform, 1.0f, 1.0f, 1.0f, 1.0f);
        glUniform1i(g_RenderContext.hasEmissiveTextureUniform, 0);
        glUniform1i(g_RenderContext.shadowReceiverUniform, 0);
        glUniform1f(g_RenderContext.fogDensityUniform, 0.0f);

        glm::mat4 model(1.0f);
        model = glm::translate(model, center);
        model = glm::scale(model, radii);
        glUniformMatrix4fv(
            g_RenderContext.modelUniform, 1, GL_FALSE, glm::value_ptr(model));
        glBindVertexArray(g_SphereVertexArray);
        glDrawArrays(GL_TRIANGLES, 0, g_SphereVertexCount);
        glBindVertexArray(0);
        glUniform1f(
            g_RenderContext.fogDensityUniform,
            g_RenderContext.fogDensity);
    }

    void DrawSphere()
    {
        PlayerHitbox::EllipsoidShape hitbox;
        if (!NPC::GetHitbox(hitbox))
            return;

        glm::vec3 color;
        switch (g_Sphere.type)
        {
        case NPC::CharacterType::GoodNpc:
            color = glm::vec3(0.0f, 1.0f, 0.0f);
            break;
        case NPC::CharacterType::Doppelganger:
            color = Movement::ShowsInfoText()
                ? glm::vec3(1.0f, 1.0f, 0.0f)
                : glm::vec3(0.0f, 1.0f, 0.0f);
            break;
        case NPC::CharacterType::Monster:
            color = glm::vec3(1.0f, 0.0f, 0.0f);
            break;
        }
        DrawSphereMesh(hitbox.center, hitbox.radii, color);
    }
}

namespace NPC
{
    void Initialize(
        const glm::vec3& yardStartingPoint,
        const glm::vec3& yardStart,
        const glm::vec3& corridorStartingPoint,
        const glm::vec3& corridorStart,
        const glm::vec3& endpoint,
        const RenderContext& renderContext)
    {
        g_RenderContext = renderContext;
        g_PathsVisible = false;
        g_SelectedCustomerWaitIndex = 0;
        g_CustomerCounters = {};
        g_MonsterFloorCheckTimer = 0.0f;
        g_MonsterFloorCheckComplete = false;
        g_MonsterCaughtPlayer = false;
        g_MonsterPath.clear();
        g_MonsterPathIndex = 0;
        Movement::SetPlayerMovementLocked(false);

        InitializePathVisualization(
            yardStartingPoint,
            yardStart,
            corridorStartingPoint,
            corridorStart,
            endpoint);

        if (NPC_SPHERES_ENABLED)
        {
            LoadStudentRecords();
            g_HasStudentInfo = false;
            g_RandomEngine.seed(std::random_device()());
            InitializeSphereMesh();
        }
    }

    void ResetForNewGame()
    {
        g_PathsVisible = false;
        g_SelectedCustomerWaitIndex = 0;
        g_CustomerWaiting = false;
        g_CustomerCounters = {};
        g_MonsterFloorCheckTimer = 0.0f;
        g_MonsterFloorCheckComplete = false;
        g_MonsterCaughtPlayer = false;
        g_MonsterPath.clear();
        g_MonsterPathIndex = 0;
        g_SourceStudentInfo = StudentInfo();
        g_PresentedStudentInfo = StudentInfo();
        g_HasStudentInfo = false;
        g_RandomEngine.seed(std::random_device()());
        g_Sphere = SphereAnimation{
            SphereState::Unloaded,
            CharacterType::GoodNpc,
            0,
            0.0f,
            0.0f,
            glm::vec3(0.0f),
            false,
            false
        };
        Movement::SetPlayerMovementLocked(false);
    }

    void Update(float deltaTime)
    {
        if (!NPC_SPHERES_ENABLED)
            return;

        if (g_Sphere.state == SphereState::Chasing)
        {
            UpdateMonsterChase(deltaTime);
            return;
        }

        UpdateSphere(deltaTime);
        UpdateMonsterBehavior(deltaTime);
    }

    void Draw()
    {
        DrawPaths();
    }

  
    bool GetHitbox(PlayerHitbox::EllipsoidShape& hitbox)
    {
        if (!NPC_SPHERES_ENABLED ||
            g_Sphere.state == SphereState::Unloaded)
        {
            return false;
        }

        hitbox.radii = PlayerHitbox::Get().radii;
        hitbox.center =
            g_Sphere.position + glm::vec3(0.0f, hitbox.radii.y, 0.0f);
        return true;
    }

    bool GetFacingDirection(glm::vec3& direction)
    {
        if (!NPC_SPHERES_ENABLED ||
            g_Sphere.state == SphereState::Unloaded)
        {
            return false;
        }

        if (g_Sphere.state == SphereState::Chasing)
        {
            if (g_MonsterPathIndex < g_MonsterPath.size())
            {
                direction =
                    g_MonsterPath[g_MonsterPathIndex] - g_Sphere.position;
            }
            else if (g_MonsterPath.size() > 1)
            {
                direction =
                    g_MonsterPath.back() -
                    g_MonsterPath[g_MonsterPath.size() - 2];
            }
            else
            {
                return false;
            }

            direction.y = 0.0f;
            const float directionLength = glm::length(direction);
            if (directionLength <= 1e-4f)
                return false;
            direction /= directionLength;
            return true;
        }

        const bool returning =
            g_Sphere.state == SphereState::Returning ||
            (g_Sphere.state == SphereState::Waiting &&
             g_Sphere.doorExitInProgress);
        return GetRouteFacingDirection(
            g_Sphere.routeIndex,
            g_Sphere.distanceAlongRoute,
            returning,
            direction);
    }

    bool GetCharacterType(CharacterType& type)
    {
        if (!NPC_SPHERES_ENABLED ||
            g_Sphere.state == SphereState::Unloaded)
        {
            return false;
        }

        type = g_Sphere.type;
        return true;
    }

    bool GetStudentInfo(StudentInfo& source, StudentInfo& presented)
    {
        if (!NPC_SPHERES_ENABLED ||
            !IsCustomerWaiting() ||
            !g_HasStudentInfo)
        {
            return false;
        }

        source = g_SourceStudentInfo;
        presented = g_PresentedStudentInfo;
        return true;
    }

    CustomerCounters GetCustomerCounters()
    {
        return g_CustomerCounters;
    }

    bool ShouldCloseGame()
    {
        return IsMonsterCaughtPlayer() || IsGoodNpcRejected();
    }

    bool IsMonsterCaughtPlayer()
    {
        return g_MonsterCaughtPlayer;
    }

    bool IsGoodNpcRejected()
    {
        constexpr unsigned int REJECTION_THRESHOLD = 1;
        return g_CustomerCounters.goodNpcRejected >= REJECTION_THRESHOLD;
    }

    bool IsCustomerWaiting()
    {
        return g_CustomerWaiting &&
            g_Sphere.state == SphereState::Waiting;
    }

    bool GetCustomerTimeRemaining(float& seconds)
    {
        if (!IsCustomerWaiting())
            return false;
        seconds = std::max(g_Sphere.waitRemaining, 0.0f);
        return true;
    }

    void CycleCustomerWaitDuration()
    {
        constexpr size_t optionCount =
            sizeof(NPC_CUSTOMER_WAIT_OPTIONS) /
            sizeof(NPC_CUSTOMER_WAIT_OPTIONS[0]);

        g_SelectedCustomerWaitIndex =
            (g_SelectedCustomerWaitIndex + 1) % optionCount;
    }

    float GetSelectedCustomerWaitDuration()
    {
        return NPC_CUSTOMER_WAIT_OPTIONS[g_SelectedCustomerWaitIndex];
    }

    void ResolveCustomer(bool accepted)
    {
        if (!IsCustomerWaiting())
            return;

        if (g_Sphere.type == CharacterType::GoodNpc)
        {
            if (accepted)
                ++g_CustomerCounters.goodNpcAccepted;
            else
                ++g_CustomerCounters.goodNpcRejected;
        }
        else if (g_Sphere.type == CharacterType::Doppelganger)
        {
            if (accepted){
                ++g_CustomerCounters.doppelgangerAccepted;
                Jumpscare::Trigger();
            }
            else
                ++g_CustomerCounters.doppelgangerRejected;
        }

        g_CustomerWaiting = false;
        g_Sphere.waitRemaining = 0.0f;
        g_Sphere.state = SphereState::Returning;
        std::fprintf(
            stdout,
            "Customer %s.\n",
            accepted ? "accepted" : "rejected");
        std::fflush(stdout);
        if(g_CustomerCounters.doppelgangerAccepted  == 3){
            g_MonsterCaughtPlayer = true;
        }
    }

    void DoorReject()
    {
        ++g_CustomerCounters.goodNpcRejected;
        std::fprintf(stdout, "Customer rejected at door.\n");
        std::fflush(stdout);
    }

    void RenderInteractionTarget(GLint modelUniform)
    {
        if (!IsCustomerWaiting())
            return;

        PlayerHitbox::EllipsoidShape hitbox;
        if (!GetHitbox(hitbox))
            return;

        glm::mat4 model(1.0f);
        model = glm::translate(model, hitbox.center);
        model = glm::scale(model, hitbox.radii);
        glUniformMatrix4fv(
            modelUniform, 1, GL_FALSE, glm::value_ptr(model));
        glBindVertexArray(g_SphereVertexArray);
        glDrawArrays(GL_TRIANGLES, 0, g_SphereVertexCount);
        glBindVertexArray(0);
    }

    void TogglePathVisibility()
    {
        g_PathsVisible = !g_PathsVisible;
    }

}
