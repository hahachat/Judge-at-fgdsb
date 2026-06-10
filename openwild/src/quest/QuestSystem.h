#pragma once
// Quests: main + side, each a list of objectives completed in any order
// (non-linear by default; `ordered` opt-in for story beats). Objectives
// auto-track via the event bus — kill events, item pickups, shrine
// completions and location discoveries advance matching objectives, so
// quest logic never reaches into other systems.

#include <string>
#include <vector>

#include "../core/Event.h"
#include "../items/InventorySystem.h"

namespace ow {

enum class ObjectiveKind { KillEnemies, CollectItem, ReachLocation, CompleteShrine, TalkToNpc };

struct Objective {
    ObjectiveKind kind;
    std::string targetId;  // archetype / item id / location name / npc name
    int required = 1;
    int progress = 0;
    std::string text;
    bool done() const { return progress >= required; }
};

struct Quest {
    std::string id;
    std::string title;
    std::string description;
    bool isMainQuest = false;
    bool ordered = false;           // objectives must complete in sequence
    std::vector<Objective> objectives;
    std::vector<std::pair<std::string, int>> rewards; // itemId, count
    bool active = false;
    bool completed = false;

    bool allObjectivesDone() const {
        for (auto& o : objectives)
            if (!o.done()) return false;
        return true;
    }
    // First objective allowed to progress right now.
    int nextOrderedIndex() const {
        for (size_t i = 0; i < objectives.size(); ++i)
            if (!objectives[i].done()) return static_cast<int>(i);
        return -1;
    }
};

class QuestSystem {
public:
    QuestSystem(EventBus& bus, InventorySystem& inv) : bus_(bus), inv_(inv) {
        // Auto-tracking hooks.
        bus_.subscribe(EventType::EntityKilled, [this](const Event& e) {
            onProgress(ObjectiveKind::KillEnemies, e.tag);
        });
        bus_.subscribe(EventType::ItemAcquired, [this](const Event& e) {
            onProgress(ObjectiveKind::CollectItem, e.tag, static_cast<int>(e.value));
        });
        bus_.subscribe(EventType::ShrineCompleted, [this](const Event& e) {
            onProgress(ObjectiveKind::CompleteShrine, e.tag);
        });
        bus_.subscribe(EventType::LocationDiscovered, [this](const Event& e) {
            onProgress(ObjectiveKind::ReachLocation, e.tag);
        });
        bus_.subscribe(EventType::NpcInteraction, [this](const Event& e) {
            onProgress(ObjectiveKind::TalkToNpc, e.tag);
        });
    }

    void addQuest(Quest q) { quests_.push_back(std::move(q)); }

    bool accept(const std::string& id) {
        Quest* q = find(id);
        if (!q || q->active || q->completed) return false;
        q->active = true;
        bus_.publish({EventType::QuestUpdated, -1, -1, 0.f, {}, q->id});
        return true;
    }

    Quest* find(const std::string& id) {
        for (auto& q : quests_)
            if (q.id == id) return &q;
        return nullptr;
    }

    std::vector<Quest*> activeQuests() {
        std::vector<Quest*> out;
        for (auto& q : quests_)
            if (q.active && !q.completed) out.push_back(&q);
        return out;
    }

    std::vector<Quest>& all() { return quests_; }

private:
    void onProgress(ObjectiveKind kind, const std::string& targetTag, int amount = 1) {
        for (auto& q : quests_) {
            if (!q.active || q.completed) continue;
            for (size_t i = 0; i < q.objectives.size(); ++i) {
                Objective& o = q.objectives[i];
                if (o.kind != kind || o.done()) continue;
                if (!matches(o.targetId, targetTag)) continue;
                if (q.ordered && static_cast<int>(i) != q.nextOrderedIndex()) continue;
                o.progress = std::min(o.required, o.progress + amount);
                bus_.publish({EventType::QuestUpdated, -1, -1,
                              static_cast<float>(o.progress), {}, q.id});
                if (q.allObjectivesDone()) complete(q);
            }
        }
    }

    static bool matches(const std::string& objectiveTarget, const std::string& tag) {
        if (objectiveTarget == tag) return true;
        // Kill objectives match by archetype prefix ("Bokoblin" matches enemy
        // names like "Bokoblin"); keep simple case-sensitive compare + prefix.
        return !objectiveTarget.empty() && tag.rfind(objectiveTarget, 0) == 0;
    }

    void complete(Quest& q) {
        q.completed = true;
        q.active = false;
        for (auto& [itemId, count] : q.rewards) inv_.add(itemId, count);
        bus_.publish({EventType::QuestCompleted, -1, -1, 0.f, {}, q.id});
    }

    EventBus& bus_;
    InventorySystem& inv_;
    std::vector<Quest> quests_;
};

} // namespace ow
