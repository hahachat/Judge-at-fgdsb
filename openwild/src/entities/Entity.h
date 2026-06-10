#pragma once
// Shared entity state for the player, enemies, NPCs and horses.
// Elemental status is unified here so one code path handles "frozen
// bokoblin", "burning grass-started panic" and "shocked player drops weapon".

#include <string>

#include "../core/Math.h"

namespace ow {

enum class Faction { Player, Enemy, Neutral };

struct ElementalStatus {
    float burnSeconds = 0.f;    // taking burn ticks while > 0
    float frozenSeconds = 0.f;  // can't act; next hit deals bonus damage
    float shockSeconds = 0.f;   // stunned, dropped weapon
};

struct Entity {
    int id = -1;
    std::string name;
    Faction faction = Faction::Neutral;

    Vec3 position{};
    Vec3 velocity{};
    Vec3 facing{0.f, 0.f, 1.f};

    int maxHealth = 12;   // quarter-hearts; 12 = 3 hearts
    int health = 12;
    bool alive = true;

    ElementalStatus status;

    bool isMetalEquipped = false; // lightning magnet
    float radius = 0.5f;          // for hit/overlap checks

    void damage(int amount) {
        if (!alive) return;
        health -= amount;
        if (health <= 0) { health = 0; alive = false; }
    }
    void heal(int amount) {
        health = std::min(maxHealth, health + amount);
        if (health > 0) alive = true;
    }
    bool incapacitated() const {
        return !alive || status.frozenSeconds > 0.f || status.shockSeconds > 0.f;
    }
};

} // namespace ow
