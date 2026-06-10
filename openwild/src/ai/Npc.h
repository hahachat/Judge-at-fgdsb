#pragma once
// NPCs with daily schedules (advanced feature). Each NPC has a timetable
// of (hour, location, activity); the active block drives where they stand
// and what dialogue/services they offer. Shopkeepers only trade while
// their "work" block is active — arrive at night and the shop is shut.

#include <string>
#include <vector>

#include "../core/Event.h"
#include "../entities/Entity.h"

namespace ow {

struct ScheduleBlock {
    float startHour = 0.f;
    Vec3 location{};
    std::string activity; // "sleep", "work", "stroll", "tavern"
};

struct Npc {
    Entity body;
    std::string dialogue;
    std::string questId;            // quest this NPC gives, if any
    std::vector<ScheduleBlock> schedule; // sorted by startHour
    bool isShopkeeper = false;

    const ScheduleBlock* activeBlock(float hour) const {
        if (schedule.empty()) return nullptr;
        const ScheduleBlock* active = &schedule.back(); // wraps past midnight
        for (auto& b : schedule)
            if (hour >= b.startHour) active = &b;
        return active;
    }
};

class NpcSystem {
public:
    explicit NpcSystem(EventBus& bus) : bus_(bus) {}

    Npc& add(const std::string& name, const Vec3& home, std::string dialogue) {
        Npc n;
        n.body.id = nextId_++;
        n.body.name = name;
        n.body.faction = Faction::Neutral;
        n.body.position = home;
        n.dialogue = std::move(dialogue);
        npcs_.push_back(std::move(n));
        return npcs_.back();
    }

    void tick(float dt, float hour) {
        for (auto& n : npcs_) {
            const ScheduleBlock* block = n.activeBlock(hour);
            if (!block) continue;
            // Walk toward the scheduled spot.
            Vec3 to = block->location - n.body.position;
            if (to.length() > 0.5f)
                n.body.position += to.normalized() * (2.f * dt);
        }
    }

    Npc* nearest(const Vec3& pos, float range = 4.f) {
        Npc* best = nullptr;
        float bestD = range;
        for (auto& n : npcs_) {
            float d = Vec3::distance(pos, n.body.position);
            if (d < bestD) { bestD = d; best = &n; }
        }
        return best;
    }

    // Talk to an NPC: returns their line, flavoured by their current activity.
    std::string interact(Npc& npc, float hour) {
        bus_.publish({EventType::NpcInteraction, npc.body.id, -1, hour, npc.body.position,
                      npc.body.name});
        const ScheduleBlock* block = npc.activeBlock(hour);
        if (block && block->activity == "sleep") return npc.body.name + ": Zzz...";
        if (npc.isShopkeeper && (!block || block->activity != "work"))
            return npc.body.name + ": Shop's closed. Come back in the morning.";
        return npc.body.name + ": " + npc.dialogue;
    }

    std::vector<Npc>& npcs() { return npcs_; }

private:
    EventBus& bus_;
    std::vector<Npc> npcs_;
    int nextId_ = 5000;
};

} // namespace ow
