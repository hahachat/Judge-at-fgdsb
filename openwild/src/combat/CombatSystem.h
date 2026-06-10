#pragma once
// Combat: lock-on targeting, melee swings (durability wear, elemental
// application), bow shots (arrow consumption, element on impact), dodges
// with a perfect-dodge window that opens a flurry (free hits), and
// frozen-target bonus damage. Element application is delegated to
// PhysicsInteractionSystem so combat and puzzles share one rulebook.

#include <vector>

#include "../core/Event.h"
#include "../core/Rng.h"
#include "../entities/Entity.h"
#include "../items/InventorySystem.h"
#include "../physics/PhysicsInteractionSystem.h"

namespace ow {

class CombatSystem {
public:
    static constexpr float kMeleeRange = 2.5f;
    static constexpr float kBowRange = 40.f;
    static constexpr float kLockOnRange = 25.f;
    static constexpr float kPerfectDodgeWindow = 0.3f;
    static constexpr int kFlurryHits = 3;
    static constexpr float kFrozenBonus = 2.f; // damage multiplier on frozen targets

    CombatSystem(EventBus& bus, InventorySystem& inv,
                 PhysicsInteractionSystem& physics, Rng& rng)
        : bus_(bus), inv_(inv), physics_(physics), rng_(rng) {}

    // ---- Lock-on ----------------------------------------------------------
    Entity* lockOn(Entity& attacker, std::vector<Entity*>& candidates) {
        Entity* best = nullptr;
        float bestD = kLockOnRange;
        for (Entity* e : candidates) {
            if (!e->alive || e->faction == attacker.faction) continue;
            float d = Vec3::distance(attacker.position, e->position);
            if (d < bestD) { bestD = d; best = e; }
        }
        lockedTarget_ = best ? best->id : -1;
        return best;
    }
    int lockedTargetId() const { return lockedTarget_; }
    void releaseLock() { lockedTarget_ = -1; }

    // ---- Player melee --------------------------------------------------------
    // Returns damage dealt (0 = missed/out of range/no weapon usable).
    int playerMelee(Entity& player, Entity& target, std::vector<Entity*>& everyone) {
        if (Vec3::distance(player.position, target.position) > kMeleeRange) return 0;

        ItemStack* weapon = inv_.equippedWeapon();
        int base = weapon ? weapon->def->attack : 1; // 1 = bare fists
        Element elem = weapon ? weapon->def->element : Element::None;

        int dmg = computeDamage(base, target);
        if (flurryHitsLeft_ > 0) --flurryHitsLeft_;
        target.damage(dmg);
        publishDamage(target, player, dmg);

        if (elem != Element::None)
            physics_.applyElement(elem, target.position, everyone, 2.f);
        if (weapon) inv_.wearWeapon();
        return dmg;
    }

    // ---- Player ranged -----------------------------------------------------------
    // Fires the equipped bow with the best arrow matching `preferElement`.
    // Element lands at the impact point: shooting a fire arrow at grass works.
    int playerShoot(Entity& player, const Vec3& at, std::vector<Entity*>& everyone,
                    Element preferElement = Element::None) {
        ItemStack* bow = inv_.equippedBow();
        if (!bow) return 0;
        if (Vec3::distance(player.position, at) > kBowRange) return 0;
        ItemStack* arrows = inv_.findArrows(preferElement);
        if (!arrows) return 0;

        Element elem = arrows->def->element;
        int base = bow->def->attack + arrows->def->attack;
        inv_.consume(arrows->def->id, 1);
        inv_.wearBow();

        int total = 0;
        for (Entity* e : everyone) {
            if (!e->alive || e->faction == player.faction) continue;
            if (Vec3::distance(e->position, at) <= 1.5f) {
                int dmg = computeDamage(base, *e);
                e->damage(dmg);
                publishDamage(*e, player, dmg);
                total += dmg;
            }
        }
        if (elem != Element::None)
            physics_.applyElement(elem, at, everyone, 3.f);
        return total;
    }

    // ---- Dodging ---------------------------------------------------------------
    // Call when an enemy attack is incoming. A dodge inside the perfect
    // window negates damage and opens a flurry (next kFlurryHits melee
    // swings cost no durability-relevant time and crit).
    bool dodge(Entity& player, float reactionSeconds) {
        if (reactionSeconds <= kPerfectDodgeWindow) {
            flurryHitsLeft_ = kFlurryHits;
            bus_.publish({EventType::PerfectDodge, player.id});
            return true;
        }
        return rng_.chance(0.4f); // late dodge still sometimes works
    }
    bool flurryActive() const { return flurryHitsLeft_ > 0; }

    // ---- Enemy attacks ------------------------------------------------------------
    // Shield blocks chip damage and wears; otherwise full damage.
    void enemyAttack(Entity& enemy, Entity& player, int attackPower, bool playerBlocking) {
        if (!enemy.alive || enemy.incapacitated() || !player.alive) return;
        if (Vec3::distance(enemy.position, player.position) > kMeleeRange) return;

        int dmg = attackPower;
        if (playerBlocking) {
            if (ItemStack* shield = inv_.equippedShield()) {
                dmg = std::max(0, dmg - shield->def->defense);
                inv_.wearShield();
            }
        }
        if (dmg > 0) {
            player.damage(dmg);
            publishDamage(player, enemy, dmg);
        }
    }

private:
    int computeDamage(int base, const Entity& target) {
        float mult = 1.f;
        if (target.status.frozenSeconds > 0.f) mult *= kFrozenBonus; // shatter
        if (flurryHitsLeft_ > 0) mult *= 1.5f;                       // flurry crits
        mult *= rng_.rollFloat(0.9f, 1.1f);
        return std::max(1, static_cast<int>(base * mult));
    }

    void publishDamage(Entity& victim, Entity& attacker, int dmg) {
        bus_.publish({EventType::EntityDamaged, victim.id, attacker.id,
                      static_cast<float>(dmg), victim.position});
        if (!victim.alive)
            bus_.publish({EventType::EntityKilled, victim.id, attacker.id, 0.f,
                          victim.position, victim.name});
    }

    EventBus& bus_;
    InventorySystem& inv_;
    PhysicsInteractionSystem& physics_;
    Rng& rng_;
    int lockedTarget_ = -1;
    int flurryHitsLeft_ = 0;
};

} // namespace ow
