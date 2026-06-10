#pragma once
// Spirit-orb style progression: shrines award orbs; four orbs buy either
// a heart container (+4 quarter-hearts) or a stamina vessel (+1/5 wheel).

#include "../core/Event.h"
#include "../entities/Entity.h"
#include "../items/InventorySystem.h"
#include "../player/Stamina.h"

namespace ow {

class UpgradeSystem {
public:
    static constexpr int kOrbsPerUpgrade = 4;

    UpgradeSystem(EventBus& bus, Entity& player, Stamina& stamina, InventorySystem& inv)
        : bus_(bus), player_(player), stamina_(stamina), inv_(inv) {}

    int orbCount() const { return inv_.countOf("key_shrine_orb"); }
    bool canUpgrade() const { return orbCount() >= kOrbsPerUpgrade; }

    bool buyHeartContainer() {
        if (!spendOrbs()) return false;
        player_.maxHealth += 4;
        player_.heal(player_.maxHealth);
        bus_.publish({EventType::PlayerUpgraded, player_.id, -1,
                      static_cast<float>(player_.maxHealth), {}, "heart"});
        return true;
    }

    bool buyStaminaVessel() {
        if (!spendOrbs()) return false;
        stamina_.upgrade();
        bus_.publish({EventType::PlayerUpgraded, player_.id, -1,
                      stamina_.max(), {}, "stamina"});
        return true;
    }

private:
    bool spendOrbs() {
        if (!canUpgrade()) return false;
        return inv_.consume("key_shrine_orb", kOrbsPerUpgrade);
    }

    EventBus& bus_;
    Entity& player_;
    Stamina& stamina_;
    InventorySystem& inv_;
};

} // namespace ow
