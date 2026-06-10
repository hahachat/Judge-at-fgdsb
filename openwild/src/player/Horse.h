#pragma once
// Horse taming + riding. Wild horses spawn in plains; taming is a
// stamina-gated soothe minigame (hold on while it bucks). Registered
// horses can be boarded at village stables and whistled within range.

#include <vector>

#include "../entities/Entity.h"
#include "../player/Stamina.h"
#include "../player/PlayerController.h"
#include "../core/Rng.h"

namespace ow {

struct Horse {
    int id = -1;
    std::string name = "Wild Horse";
    Entity body;
    bool tamed = false;
    float speed = 12.f;     // much faster than sprinting
    float temper = 0.5f;    // 0 = docile, 1 = feral; soothe cost scales with it
    bool stabled = false;
};

class HorseSystem {
public:
    static constexpr float kWhistleRange = 120.f;

    HorseSystem(Rng& rng) : rng_(rng) {}

    int spawnWild(const Vec3& pos) {
        Horse h;
        h.id = nextId_++;
        h.body.id = 10000 + h.id;
        h.body.name = h.name;
        h.body.position = pos;
        h.body.maxHealth = h.body.health = 20;
        h.temper = rng_.rollFloat(0.2f, 0.9f);
        horses_.push_back(h);
        return h.id;
    }

    Horse* find(int id) {
        for (auto& h : horses_)
            if (h.id == id) return &h;
        return nullptr;
    }

    Horse* nearestWild(const Vec3& pos, float range = 15.f) {
        Horse* best = nullptr;
        float bestD = range;
        for (auto& h : horses_) {
            if (h.tamed) continue;
            float d = Vec3::distance(pos, h.body.position);
            if (d < bestD) { bestD = d; best = &h; }
        }
        return best;
    }

    // Sneak up and mount: success costs stamina proportional to temper.
    // Returns true if tamed (and the player keeps the horse forever).
    bool tryTame(Horse& horse, Stamina& stamina, const std::string& newName) {
        float cost = 0.3f + horse.temper * 0.6f;
        if (stamina.current() < cost) return false; // bucked off
        stamina.drain(cost);
        horse.tamed = true;
        horse.name = newName;
        horse.body.name = newName;
        return true;
    }

    bool mount(int horseId, Entity& player, PlayerController& controller) {
        Horse* h = find(horseId);
        if (!h || !h->tamed) return false;
        if (Vec3::distance(player.position, h->body.position) > 3.f) return false;
        ridden_ = horseId;
        controller.setState(MoveState::Riding);
        return true;
    }

    void dismount(PlayerController& controller) {
        ridden_ = -1;
        controller.setState(MoveState::Grounded);
    }

    // Whistle: a tamed, unstabled horse gallops to the player if in range.
    Horse* whistle(const Vec3& playerPos) {
        for (auto& h : horses_) {
            if (!h.tamed || h.stabled) continue;
            if (Vec3::distance(playerPos, h.body.position) <= kWhistleRange) {
                h.body.position = playerPos + Vec3{2.f, 0.f, 0.f};
                return &h;
            }
        }
        return nullptr;
    }

    // While riding, the horse carries the player. No stamina drain: that's
    // the point of a horse. Spurring past base speed would drain horse spurs
    // in a fuller implementation.
    void tickRiding(float dt, Entity& player, const Vec3& direction) {
        Horse* h = find(ridden_);
        if (!h) return;
        Vec3 step = direction.normalized() * (h->speed * dt);
        h->body.position += step;
        player.position = h->body.position;
    }

    int riddenHorse() const { return ridden_; }
    std::vector<Horse>& horses() { return horses_; }

private:
    Rng& rng_;
    std::vector<Horse> horses_;
    int nextId_ = 1;
    int ridden_ = -1;
};

} // namespace ow
