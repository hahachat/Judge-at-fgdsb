#pragma once
// WorldManager owns the macro structure of the open world:
//  - named locations (villages, ruins, peaks) discovered by proximity
//  - hidden shrines: self-contained physics puzzles awarding Spirit Orbs
//  - enemy camps (spawn tables + a chest unlocked on clearing them)
//  - fast travel to discovered shrines/villages
//  - waypoint markers on the map
//  - procedural events (random encounters rolled while travelling)
// Streaming note: entities far from the player are ticked at reduced
// rate via `chunkActive` — the seamless-world budget hook.

#include <optional>
#include <string>
#include <vector>

#include "../ai/EnemyAI.h"
#include "../core/Event.h"
#include "../core/Rng.h"
#include "../items/InventorySystem.h"
#include "../items/Loot.h"
#include "Terrain.h"
#include "Weather.h"

namespace ow {

struct Location {
    std::string name;
    Vec3 position{};
    float discoverRadius = 25.f;
    bool discovered = false;
    bool fastTravelPoint = false;
};

enum class ShrinePuzzle { MoveMetalBlock, StasisLaunch, BurnTheBrambles, IceBridge };

struct Shrine {
    int id = -1;
    std::string name;
    Vec3 position{};
    ShrinePuzzle puzzle;
    bool discovered = false;
    bool completed = false;
};

struct EnemyCamp {
    int id = -1;
    std::string name;
    Vec3 position{};
    std::vector<std::string> garrison; // archetypes to spawn
    bool spawned = false;
    bool looted = false;
};

struct Waypoint {
    std::string label;
    Vec3 position{};
};

class WorldManager {
public:
    WorldManager(EventBus& bus, Terrain& terrain, WeatherSystem& weather,
                 EnemyAISystem& enemies, LootSystem& loot, Rng& rng)
        : bus_(bus), terrain_(terrain), weather_(weather), enemies_(enemies),
          loot_(loot), rng_(rng) {}

    // ---- World population ---------------------------------------------------
    void addLocation(const std::string& name, const Vec3& pos, bool fastTravel = false) {
        locations_.push_back({name, pos, 25.f, false, fastTravel});
    }
    Shrine& addShrine(const std::string& name, const Vec3& pos, ShrinePuzzle puzzle) {
        shrines_.push_back({nextShrineId_++, name, pos, puzzle});
        return shrines_.back();
    }
    EnemyCamp& addCamp(const std::string& name, const Vec3& pos,
                       std::vector<std::string> garrison) {
        camps_.push_back({nextCampId_++, name, pos, std::move(garrison)});
        return camps_.back();
    }

    // ---- Per-frame ---------------------------------------------------------------
    void tick(float dt, const Vec3& playerPos) {
        discover(playerPos);
        spawnNearbyCamps(playerPos);
        rollProceduralEvents(dt, playerPos);
    }

    // Streaming/budget hook: is this chunk near enough to simulate fully?
    bool chunkActive(const Vec3& pos, const Vec3& playerPos) const {
        auto [pcx, pcz] = terrain_.chunkOf(playerPos);
        auto [cx, cz] = terrain_.chunkOf(pos);
        return std::abs(pcx - cx) <= 1 && std::abs(pcz - cz) <= 1;
    }

    // ---- Shrines -------------------------------------------------------------------
    Shrine* shrineNear(const Vec3& pos, float range = 10.f) {
        for (auto& s : shrines_)
            if (Vec3::distance(pos, s.position) <= range) return &s;
        return nullptr;
    }
    // The shrine's puzzle is validated by the caller (Game wires the
    // physics checks); this just finalizes completion + reward.
    void completeShrine(Shrine& s, InventorySystem& inv) {
        if (s.completed) return;
        s.completed = true;
        inv.add("key_shrine_orb", 1);
        loot_.grant("shrine_chest", inv, rng_, 1);
        bus_.publish({EventType::ShrineCompleted, s.id, -1, 0.f, s.position, s.name});
    }

    // ---- Camps -----------------------------------------------------------------------
    EnemyCamp* campNear(const Vec3& pos, float range = 30.f) {
        for (auto& c : camps_)
            if (Vec3::distance(pos, c.position) <= range) return &c;
        return nullptr;
    }
    // Clearing a camp unlocks its chest (once).
    std::vector<std::string> lootCampChest(EnemyCamp& camp, InventorySystem& inv) {
        if (camp.looted || !enemies_.campCleared(camp.id)) return {};
        camp.looted = true;
        return loot_.grant("camp_chest", inv, rng_, 2);
    }

    // ---- Fast travel & map ------------------------------------------------------------
    // Fast travel works to discovered shrines and fast-travel locations.
    std::optional<Vec3> fastTravelTarget(const std::string& name) const {
        for (auto& s : shrines_)
            if (s.discovered && s.name == name) return s.position;
        for (auto& l : locations_)
            if (l.discovered && l.fastTravelPoint && l.name == name) return l.position;
        return std::nullopt;
    }
    std::vector<std::string> fastTravelOptions() const {
        std::vector<std::string> out;
        for (auto& s : shrines_)
            if (s.discovered) out.push_back(s.name);
        for (auto& l : locations_)
            if (l.discovered && l.fastTravelPoint) out.push_back(l.name);
        return out;
    }

    void setWaypoint(const std::string& label, const Vec3& pos) {
        waypoints_.push_back({label, pos});
    }
    const std::vector<Waypoint>& waypoints() const { return waypoints_; }
    std::vector<Waypoint>& waypointsMutable() { return waypoints_; }

    std::vector<Location>& locations() { return locations_; }
    std::vector<Shrine>& shrines() { return shrines_; }
    std::vector<EnemyCamp>& camps() { return camps_; }

private:
    void discover(const Vec3& playerPos) {
        for (auto& l : locations_) {
            if (!l.discovered && Vec3::distance(playerPos, l.position) <= l.discoverRadius) {
                l.discovered = true;
                bus_.publish({EventType::LocationDiscovered, -1, -1, 0.f, l.position, l.name});
            }
        }
        for (auto& s : shrines_) {
            if (!s.discovered && Vec3::distance(playerPos, s.position) <= 15.f) {
                s.discovered = true;
                bus_.publish({EventType::LocationDiscovered, s.id, -1, 0.f, s.position, s.name});
            }
        }
    }

    // Camps spawn their garrison lazily when the player gets close
    // (the seamless-world streaming pattern, minus the renderer).
    void spawnNearbyCamps(const Vec3& playerPos) {
        for (auto& c : camps_) {
            if (c.spawned || Vec3::distance(playerPos, c.position) > 60.f) continue;
            c.spawned = true;
            float angle = 0.f;
            for (auto& archetype : c.garrison) {
                Vec3 offset{std::cos(angle) * 4.f, 0.f, std::sin(angle) * 4.f};
                enemies_.spawn(archetype, c.position + offset, c.id);
                angle += 2.1f;
            }
        }
    }

    // Random encounters while travelling: wandering enemies, a traveller
    // in need, a lucky forage spot. Rolled rarely, biome-flavoured.
    void rollProceduralEvents(float dt, const Vec3& playerPos) {
        eventTimer_ -= dt;
        if (eventTimer_ > 0.f) return;
        eventTimer_ = rng_.rollFloat(45.f, 120.f);
        if (!rng_.chance(0.6f)) return;

        float r = rng_.rollFloat();
        if (r < 0.5f) {
            // Ambush! 1-2 roaming enemies spawn just out of sight.
            int n = rng_.rollInt(1, 2);
            for (int i = 0; i < n; ++i) {
                Vec3 offset{rng_.rollFloat(-15.f, 15.f), 0.f, rng_.rollFloat(-15.f, 15.f)};
                enemies_.spawn("bokoblin", playerPos + offset);
            }
            bus_.publish({EventType::ProceduralEventStarted, -1, -1,
                          static_cast<float>(n), playerPos, "ambush"});
        } else if (r < 0.8f) {
            bus_.publish({EventType::ProceduralEventStarted, -1, -1, 0.f,
                          playerPos, "traveler"});
        } else {
            bus_.publish({EventType::ProceduralEventStarted, -1, -1, 0.f,
                          playerPos, "forage_spot"});
        }
    }

    EventBus& bus_;
    Terrain& terrain_;
    WeatherSystem& weather_;
    EnemyAISystem& enemies_;
    LootSystem& loot_;
    Rng& rng_;

    std::vector<Location> locations_;
    std::vector<Shrine> shrines_;
    std::vector<EnemyCamp> camps_;
    std::vector<Waypoint> waypoints_;
    int nextShrineId_ = 1;
    int nextCampId_ = 1;
    float eventTimer_ = 60.f;
};

} // namespace ow
