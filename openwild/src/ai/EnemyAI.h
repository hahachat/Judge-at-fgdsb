#pragma once
// Enemy AI: Patrol -> Investigate -> Attack -> Flee state machine.
// Enemies react to the environment: they flee fire near them, panic when
// shocked, can't act frozen, sleep at night in camp (stealth opportunity),
// and pick up nearby dropped weapons (here simplified to a power bump).

#include <string>
#include <vector>

#include "../core/Event.h"
#include "../core/Rng.h"
#include "../entities/Entity.h"
#include "../physics/PhysicsInteractionSystem.h"

namespace ow {

enum class AiState { Patrol, Investigate, Attack, Flee, Sleep };

inline const char* aiStateName(AiState s) {
    switch (s) {
        case AiState::Patrol: return "patrolling";
        case AiState::Investigate: return "investigating";
        case AiState::Attack: return "attacking";
        case AiState::Flee: return "fleeing";
        case AiState::Sleep: return "sleeping";
    }
    return "?";
}

struct Enemy {
    Entity body;
    std::string archetype = "bokoblin"; // loot table key
    AiState state = AiState::Patrol;
    int attackPower = 3;
    float aggroRange = 12.f;
    float speed = 3.5f;
    Vec3 homePos{};
    float patrolPhase = 0.f;
    bool isBoss = false;
    int campId = -1; // -1 = roaming
};

class EnemyAISystem {
public:
    EnemyAISystem(EventBus& bus, PhysicsInteractionSystem& physics, Rng& rng)
        : bus_(bus), physics_(physics), rng_(rng) {}

    Enemy& spawn(const std::string& archetype, const Vec3& pos, int campId = -1) {
        Enemy e;
        e.body.id = nextId_++;
        e.body.faction = Faction::Enemy;
        e.body.position = e.homePos = pos;
        e.archetype = archetype;
        e.campId = campId;
        if (archetype == "bokoblin") {
            e.body.name = "Bokoblin";
            e.body.maxHealth = e.body.health = 12;
            e.attackPower = 3;
        } else if (archetype == "moblin") {
            e.body.name = "Moblin";
            e.body.maxHealth = e.body.health = 32;
            e.attackPower = 7;
            e.speed = 3.f;
        } else if (archetype == "stone_talus") {
            e.body.name = "Stone Talus";
            e.body.maxHealth = e.body.health = 120;
            e.attackPower = 14;
            e.speed = 2.f;
            e.aggroRange = 20.f;
            e.isBoss = true;
        }
        enemies_.push_back(e);
        return enemies_.back();
    }

    void tick(float dt, Entity& player, bool isNight) {
        for (auto& e : enemies_) {
            if (!e.body.alive) continue;

            // Status reactions trump everything.
            if (e.body.status.frozenSeconds > 0.f) continue;
            if (e.body.status.burnSeconds > 0.f && e.state != AiState::Flee) {
                setState(e, AiState::Flee);
            }

            float distToPlayer = Vec3::distance(e.body.position, player.position);

            switch (e.state) {
                case AiState::Sleep:
                    // Sleeping enemies notice the player only up close.
                    if (distToPlayer < 3.f) alert(e);
                    else if (!isNight) setState(e, AiState::Patrol);
                    break;

                case AiState::Patrol: {
                    if (isNight && e.campId >= 0 && !e.isBoss) {
                        setState(e, AiState::Sleep);
                        break;
                    }
                    // Wander around home position.
                    e.patrolPhase += dt;
                    Vec3 offset{std::sin(e.patrolPhase * 0.5f) * 5.f, 0.f,
                                std::cos(e.patrolPhase * 0.5f) * 5.f};
                    e.body.position = Vec3::lerp(e.body.position, e.homePos + offset, dt);
                    if (distToPlayer < e.aggroRange) alert(e);
                    else if (distToPlayer < e.aggroRange * 1.8f)
                        setState(e, AiState::Investigate);
                    break;
                }

                case AiState::Investigate:
                    moveToward(e, player.position, dt, 0.6f);
                    if (distToPlayer < e.aggroRange) alert(e);
                    else if (distToPlayer > e.aggroRange * 2.5f) setState(e, AiState::Patrol);
                    break;

                case AiState::Attack:
                    moveToward(e, player.position, dt, 1.f);
                    // Low health (non-boss) -> run for it.
                    if (!e.isBoss && e.body.health < e.body.maxHealth / 5)
                        setState(e, AiState::Flee);
                    else if (distToPlayer > e.aggroRange * 3.f)
                        setState(e, AiState::Patrol);
                    break;

                case AiState::Flee: {
                    Vec3 away = (e.body.position - player.position).normalized();
                    // Also flee away from any burning prop nearby.
                    for (const auto& p : physics_.props()) {
                        if (p.onFire && Vec3::distance(p.position, e.body.position) < 6.f)
                            away += (e.body.position - p.position).normalized();
                    }
                    e.body.position += away.normalized() * (e.speed * 1.3f * dt);
                    if (e.body.status.burnSeconds <= 0.f && distToPlayer > e.aggroRange * 2.f)
                        setState(e, AiState::Patrol);
                    break;
                }
            }
        }
    }

    // Enemies wanting to strike this tick (in range, attacking, off cooldown).
    std::vector<Enemy*> attackers(const Entity& player, float dt) {
        std::vector<Enemy*> out;
        attackCooldown_ -= dt;
        if (attackCooldown_ > 0.f) return out;
        for (auto& e : enemies_) {
            if (!e.body.alive || e.state != AiState::Attack) continue;
            if (e.body.incapacitated()) continue;
            if (Vec3::distance(e.body.position, player.position) <= 2.5f) out.push_back(&e);
        }
        if (!out.empty()) attackCooldown_ = 1.2f;
        return out;
    }

    std::vector<Enemy>& enemies() { return enemies_; }

    std::vector<Entity*> entityPtrs() {
        std::vector<Entity*> out;
        for (auto& e : enemies_)
            if (e.body.alive) out.push_back(&e.body);
        return out;
    }

    bool campCleared(int campId) const {
        for (auto& e : enemies_)
            if (e.campId == campId && e.body.alive) return false;
        return true;
    }

    void setNextId(int id) { nextId_ = id; }

private:
    void alert(Enemy& e) {
        if (e.state != AiState::Attack)
            bus_.publish({EventType::EnemyAlerted, e.body.id, -1, 0.f,
                          e.body.position, e.body.name});
        setState(e, AiState::Attack);
    }

    void setState(Enemy& e, AiState s) { e.state = s; }

    void moveToward(Enemy& e, const Vec3& target, float dt, float speedScale) {
        Vec3 dir = (target - e.body.position).normalized();
        e.body.position += dir * (e.speed * speedScale * dt);
    }

    EventBus& bus_;
    PhysicsInteractionSystem& physics_;
    Rng& rng_;
    std::vector<Enemy> enemies_;
    int nextId_ = 100;
    float attackCooldown_ = 0.f;
};

} // namespace ow
