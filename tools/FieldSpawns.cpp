// Lays out a field's monster spawn points (GameServer/Field/<stage>.spp) on the floor its players can walk to.
// Runs in the server directory:
//
//   PristonFieldSpawns <field> <output.spp> [--grid units] [--frame units] [--spacing units] [--clear units]
//                      [--width units] [--height units] [--rise units] [--walk file]
//
// From the field's anchors (its centre, start points and warp gates, and every warp gate exit that leads into it)
// the floor is walked as a player walks it (Stage::CheckNextMove with the player's Stage::stepHeight, --frame units at
// a time to the next cell --grid away in eight directions, an actor of --width and --height). The points are
// reachable places on level floor that is the top floor where they stand, from the lowest anchor floor less --rise to
// the highest more, at least --spacing apart (widened until they fit the server's STG_START_POINT_MAX), none within
// --clear of an anchor, so monsters do not appear on arrivals. A field without such a place gets no file. --walk also
// writes the walked places ("x z y" in world units, a line each) and the anchors ("anchor x z"), to review a layout.
#include "core/AngleTables.h"
#include "game/world/Stage.h"
#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "game/world/field.h"
#include "Server/onserver.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
struct Place
{
    int x, y, z;
};

struct Options
{
    int grid = 32;
    int frame = 4;
    int spacing = 250;
    int clear = 600;
    int width = 20;
    int height = 150;
    int rise = 250;
};

constexpr std::size_t WALK_MOST = 4'000'000;
constexpr double WIDEN = 1.15;

std::int64_t CellKey(const Place &place, int grid)
{
    const auto cell = [grid](int fixed) { return static_cast<std::int64_t>(std::floor(fixed / double(grid * fONE))); };
    return ((cell(place.x) & 0x1FFFFF) << 42) | ((cell(place.z) & 0x1FFFFF) << 21) | (cell(place.y) & 0x1FFFFF);
}

// The field's anchors: where players stand when they arrive or start, a gate's height when it has one.
std::vector<Place> Anchors(const sFIELD &field)
{
    constexpr int unknown = Priston::World::Stage::noHeight;
    std::vector<Place> anchors{{field.cX * fONE, unknown, field.cZ * fONE}};
    for (int index = 0; index < field.StartPointCnt; ++index)
        anchors.push_back({field.StartPoint[index].x * fONE, unknown, field.StartPoint[index].y * fONE});
    for (int gate = 0; gate < field.WarpGateCount; ++gate)
        anchors.push_back({field.WarpGate[gate].x, field.WarpGate[gate].y, field.WarpGate[gate].z});
    for (int other = 0; other < FIELD_MAX && sField[other].szName[0]; ++other)
        for (int gate = 0; gate < sField[other].WarpGateCount; ++gate)
            for (int out = 0; out < sField[other].WarpGate[gate].OutGateCount; ++out)
            {
                const sFGATE &exit = sField[other].WarpGate[gate].OutGate[out];
                if (exit.lpsField == &field)
                    anchors.push_back({exit.x, exit.y, exit.z});
            }
    return anchors;
}

// The floor under an anchor: the highest under its height, or the stage's highest where it has none (where a player
// arriving there is placed); noHeight when there is no floor.
int AnchorFloor(Priston::World::Stage &stage, const Place &anchor, const Options &options)
{
    if (anchor.y != Priston::World::Stage::noHeight)
    {
        const int floor = stage.GetFloorHeight(anchor.x, anchor.y + options.height * fONE, anchor.z, options.height * fONE);
        if (floor != Priston::World::Stage::noHeight)
            return floor;
    }
    const int top = stage.GetHeight(anchor.x, anchor.z);
    return top == Priston::World::Stage::noFloor ? Priston::World::Stage::noHeight : top;
}

std::vector<Place> Walk(Priston::World::Stage &stage, const std::vector<Place> &anchors, const Options &options)
{
    std::vector<Place> reached;
    std::unordered_set<std::int64_t> seen;
    std::deque<Place> open;
    for (const Place &anchor : anchors)
    {
        const Place start{anchor.x, AnchorFloor(stage, anchor, options), anchor.z};
        if (start.y != Priston::World::Stage::noHeight && seen.insert(CellKey(start, options.grid)).second)
            open.push_back(start);
    }
    while (!open.empty() && reached.size() < WALK_MOST)
    {
        const Place place = open.front();
        open.pop_front();
        reached.push_back(place);
        for (int direction = 0; direction < 8; ++direction)
        {
            // A frame's movement at a time, so slopes and stairs climb as they do in play.
            POINT3D position{place.x, place.y, place.z}, angle{0, direction * ANGLE_45, 0}, destination{};
            int moved = 0;
            for (; moved < options.grid; moved += options.frame)
            {
                if (stage.CheckNextMove(&position, &angle, &destination, options.frame * fONE, options.width * fONE,
                        options.height * fONE) <= 0)
                    break;
                position = destination;
            }
            if (moved < options.grid)
                continue;
            const Place next{position.x, position.y, position.z};
            if (seen.insert(CellKey(next, options.grid)).second)
                open.push_back(next);
        }
    }
    return reached;
}

// Whether the floor around a place is level: within --grid either way it rises or falls at most half as much, as on
// the ground a field's monsters stand on, not a slope or rocks a player can still climb.
bool Level(Priston::World::Stage &stage, const Place &place, const Options &options)
{
    const int reach = options.grid * fONE;
    const int offsets[4][2] = {{reach, 0}, {-reach, 0}, {0, reach}, {0, -reach}};
    for (const auto &offset : offsets)
    {
        const int floor = stage.GetFloorHeight(place.x + offset[0], place.y + reach, place.z + offset[1],
            options.height * fONE);
        if (floor == Priston::World::Stage::noHeight || std::abs(floor - place.y) * 2 > reach)
            return false;
    }
    return true;
}

// Points among the level places that are the top floor where they stand (the server sets a monster on the stage's
// highest floor at its point, Stage::GetHeight), from the lowest anchor floor less --rise to the highest more (the
// field's ground, not the hills and rocks around it), spaced so that they cover the whole walk: a place is taken when
// no taken point is within the spacing, in an order that scatters the walk (its cells hashed), the spacing widened
// until they fit.
std::vector<Place> Spread(Priston::World::Stage &stage, const std::vector<Place> &places,
    const std::vector<Place> &anchors, const Options &options, int &spacing)
{
    int lowest = INT_MAX, highest = INT_MIN;
    for (const Place &anchor : anchors)
        if (const int floor = AnchorFloor(stage, anchor, options); floor != Priston::World::Stage::noHeight)
        {
            lowest = std::min(lowest, floor - options.rise * fONE);
            highest = std::max(highest, floor + options.rise * fONE);
        }
    std::vector<Place> candidates;
    for (const Place &place : places)
    {
        const bool open = std::none_of(anchors.begin(), anchors.end(), [&](const Place &anchor) {
            return std::hypot(double(place.x - anchor.x), double(place.z - anchor.z)) < double(options.clear) * fONE;
        });
        const bool top = stage.GetHeight(place.x, place.z) - place.y <= Priston::World::Stage::stepHeight;
        if (open && top && place.y >= lowest && place.y <= highest && Level(stage, place, options))
            candidates.push_back(place);
    }
    std::sort(candidates.begin(), candidates.end(), [&](const Place &a, const Place &b) {
        const auto hash = [&](const Place &place) {
            return static_cast<std::uint64_t>(CellKey(place, options.grid)) * 0x9E3779B97F4A7C15ull;
        };
        return hash(a) < hash(b);
    });
    for (spacing = options.spacing;; spacing = static_cast<int>(std::ceil(spacing * WIDEN)))
    {
        std::vector<Place> taken;
        std::unordered_map<std::int64_t, std::vector<std::size_t>> buckets;
        const auto bucket = [spacing](int x, int z) {
            return (static_cast<std::int64_t>(std::floor(x / double(spacing))) << 32) ^
                (static_cast<std::int64_t>(std::floor(z / double(spacing))) & 0xFFFFFFFF);
        };
        bool fits = true;
        for (const Place &place : candidates)
        {
            const int x = place.x / fONE, z = place.z / fONE;
            bool close = false;
            for (int dx = -1; dx <= 1 && !close; ++dx)
                for (int dz = -1; dz <= 1 && !close; ++dz)
                {
                    const auto found = buckets.find(bucket(x + dx * spacing, z + dz * spacing));
                    if (found == buckets.end())
                        continue;
                    for (std::size_t index : found->second)
                        close = close || std::hypot(double(taken[index].x - x), double(taken[index].z - z)) < spacing;
                }
            if (close)
                continue;
            if (taken.size() == STG_START_POINT_MAX)
            {
                fits = false;
                break;
            }
            buckets[bucket(x, z)].push_back(taken.size());
            taken.push_back({x, 0, z});
        }
        if (fits)
            return taken;
    }
}

// A whole decimal number that is the whole argument.
bool Number(const char *text, int &value)
{
    char *end = nullptr;
    const long parsed = std::strtol(text, &end, 10);
    if (end == text || *end || parsed < INT_MIN || parsed > INT_MAX)
        return false;
    value = static_cast<int>(parsed);
    return true;
}

int Usage()
{
    std::cerr << "PristonFieldSpawns <field> <output.spp> [--grid units] [--frame units] [--spacing units] [--clear units]"
                 " [--width units] [--height units] [--rise units] [--walk file]\n";
    return 2;
}
} // namespace

int main(int argc, char **argv)
{
    int number = 0;
    if (argc < 3 || !Number(argv[1], number))
        return Usage();
    const std::string output = argv[2];
    Options options;
    std::string walkFile;
    for (int index = 3; index + 1 < argc; index += 2)
    {
        const std::string option = argv[index];
        if (option == "--walk")
        {
            walkFile = argv[index + 1];
            continue;
        }
        int value = 0;
        if (!Number(argv[index + 1], value) || value <= 0)
            return Usage();
        if (option == "--grid") options.grid = value;
        else if (option == "--frame") options.frame = value;
        else if (option == "--spacing") options.spacing = value;
        else if (option == "--clear") options.clear = value;
        else if (option == "--width") options.width = value;
        else if (option == "--height") options.height = value;
        else if (option == "--rise") options.rise = value;
        else return Usage();
    }
    if (argc % 2 == 0)
        return Usage();
    initSinCos();
    InitStageLoader();
    InitField();
    if (number < 0 || number >= FIELD_MAX || !sField[number].szName[0])
    {
        std::cerr << "field " << number << " is not configured\n";
        return 1;
    }
    Priston::World::Stage stage;
    if (!Priston::World::LoadStage(stage, sField[number].szName, {}, Priston::World::Stage::Content::CollisionOnly))
    {
        std::cerr << "the stage " << sField[number].szName << " does not load\n";
        return 1;
    }
    const std::vector<Place> anchors = Anchors(sField[number]);
    const std::vector<Place> walked = Walk(stage, anchors, options);
    int spacing = 0;
    const std::vector<Place> points = Spread(stage, walked, anchors, options, spacing);
    if (points.empty())
    {
        std::cerr << "field " << number << " " << sField[number].szName << ": no place for a spawn point ("
                  << walked.size() << " places walked); nothing written\n";
        return 1;
    }
    STG_START_POINT records[STG_START_POINT_MAX]{};
    for (std::size_t index = 0; index < points.size(); ++index)
        records[index] = {1, points[index].x, points[index].z};
    std::ofstream file(output, std::ios::binary);
    file.write(reinterpret_cast<const char *>(records), sizeof(records));
    if (!file)
    {
        std::cerr << "cannot write " << output << '\n';
        return 1;
    }
    if (!walkFile.empty())
    {
        std::ofstream walk(walkFile);
        for (const Place &place : walked)
            walk << place.x / fONE << ' ' << place.z / fONE << ' ' << place.y / fONE << '\n';
        for (const Place &anchor : anchors)
            walk << "anchor " << anchor.x / fONE << ' ' << anchor.z / fONE << '\n';
        if (!walk)
        {
            std::cerr << "cannot write " << walkFile << '\n';
            return 1;
        }
    }
    std::printf("field %d %s: %zu anchors, %zu places walked (%.1f M square units), %zu points %d apart\n", number,
        sField[number].szName, anchors.size(), walked.size(),
        walked.size() * double(options.grid) * options.grid / 1e6, points.size(), spacing);
    return 0;
}
