#pragma once
// Tiny pub/sub event bus. Systems communicate through events instead of
// direct references wherever possible, which keeps the modules swappable
// (e.g. replacing the text renderer with an Unreal presentation layer).

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Math.h"

namespace ow {

enum class EventType {
    // Combat
    EntityDamaged, EntityKilled, WeaponBroke, PerfectDodge,
    // World / physics
    ObjectIgnited, ObjectFrozen, ObjectShocked, ExplosionTriggered,
    WeatherChanged, TimeOfDayTick, LightningStrike,
    // Player progress
    ItemAcquired, ShrineCompleted, QuestUpdated, QuestCompleted,
    LocationDiscovered, PlayerUpgraded,
    // Encounters
    EnemyAlerted, ProceduralEventStarted, NpcInteraction,
};

struct Event {
    EventType type;
    int entityId = -1;       // subject (entity / object / shrine id)
    int otherId = -1;        // instigator, when relevant
    float value = 0.f;       // damage amount, new hour, etc.
    Vec3 position{};
    std::string tag;         // quest id, item id, weather name...
};

class EventBus {
public:
    using Handler = std::function<void(const Event&)>;

    void subscribe(EventType type, Handler handler) {
        handlers_[type].push_back(std::move(handler));
    }

    void publish(const Event& e) {
        auto it = handlers_.find(e.type);
        if (it == handlers_.end()) return;
        for (auto& h : it->second) h(e);
    }

private:
    std::unordered_map<EventType, std::vector<Handler>> handlers_;
};

} // namespace ow
