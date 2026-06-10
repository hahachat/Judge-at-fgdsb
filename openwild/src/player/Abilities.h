#pragma once
// Rune-style abilities with cooldowns. Each is a thin, validated wrapper
// over PhysicsInteractionSystem so abilities and world physics can't drift
// apart — an ability is just another way to poke the same simulation.

#include "../physics/PhysicsInteractionSystem.h"

namespace ow {

enum class AbilityKind { Telekinesis, Stasis, Bomb, IcePillar };

inline const char* abilityName(AbilityKind a) {
    switch (a) {
        case AbilityKind::Telekinesis: return "Telekinesis";
        case AbilityKind::Stasis: return "Stasis";
        case AbilityKind::Bomb: return "Bomb";
        case AbilityKind::IcePillar: return "Ice Pillar";
    }
    return "?";
}

class AbilitySystem {
public:
    explicit AbilitySystem(PhysicsInteractionSystem& physics) : physics_(physics) {}

    void tick(float dt) {
        for (auto& cd : cooldowns_) cd = std::max(0.f, cd - dt);
    }

    bool ready(AbilityKind a) const { return cooldowns_[idx(a)] <= 0.f; }
    float cooldownLeft(AbilityKind a) const { return cooldowns_[idx(a)]; }

    bool useTelekinesis(int propId, const Vec3& playerPos, const Vec3& target) {
        if (!ready(AbilityKind::Telekinesis)) return false;
        // Telekinesis only grips metal objects (classic Magnesis rule).
        Prop* p = physics_.find(propId);
        if (!p || !p->isMetal()) return false;
        if (!physics_.telekinesisMove(propId, playerPos, target)) return false;
        startCooldown(AbilityKind::Telekinesis, 1.f);
        return true;
    }

    bool useStasis(int propId) {
        if (!ready(AbilityKind::Stasis)) return false;
        if (!physics_.stasisFreeze(propId, 5.f)) return false;
        startCooldown(AbilityKind::Stasis, 8.f);
        return true;
    }

    int useBomb(const Vec3& at) {
        if (!ready(AbilityKind::Bomb)) return -1;
        int id = physics_.dropBomb(at, 3.f);
        startCooldown(AbilityKind::Bomb, 6.f);
        return id;
    }

    int useIcePillar(const Vec3& at) {
        if (!ready(AbilityKind::IcePillar)) return -1;
        int id = physics_.createIcePillar(at);
        if (id >= 0) startCooldown(AbilityKind::IcePillar, 4.f);
        return id;
    }

private:
    static size_t idx(AbilityKind a) { return static_cast<size_t>(a); }
    void startCooldown(AbilityKind a, float secs) { cooldowns_[idx(a)] = secs; }

    PhysicsInteractionSystem& physics_;
    float cooldowns_[4] = {0.f, 0.f, 0.f, 0.f};
};

} // namespace ow
