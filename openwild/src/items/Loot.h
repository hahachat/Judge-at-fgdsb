#pragma once
// Weighted loot tables, keyed by source ("boko_camp", "shrine_chest"...).
// Enemy drops scale with the killed enemy's tier.

#include <string>
#include <vector>

#include "../core/Rng.h"
#include "InventorySystem.h"

namespace ow {

struct LootEntry {
    std::string itemId;
    int weight = 1;
    int minCount = 1, maxCount = 1;
};

class LootSystem {
public:
    LootSystem() {
        tables_["bokoblin"] = {
            {"mat_boko_horn", 5, 1, 2}, {"mat_monster_part", 3, 1, 1},
            {"club_boko", 2, 1, 1}, {"arrow_plain", 3, 2, 5},
        };
        tables_["moblin"] = {
            {"mat_monster_part", 5, 1, 3}, {"sword_traveler", 2, 1, 1},
            {"bow_soldier", 1, 1, 1}, {"arrow_fire", 1, 2, 4},
        };
        tables_["camp_chest"] = {
            {"sword_knight", 3, 1, 1}, {"shield_knight", 2, 1, 1},
            {"mat_amber", 4, 1, 3}, {"arrow_shock", 2, 3, 6},
        };
        tables_["shrine_chest"] = {
            {"blade_flame", 2, 1, 1}, {"blade_frost", 2, 1, 1},
            {"rod_thunder", 1, 1, 1}, {"sword_royal", 1, 1, 1},
            {"mat_amber", 3, 2, 4},
        };
        tables_["forage"] = {
            {"food_apple", 5, 1, 3}, {"food_mushroom", 3, 1, 2},
            {"food_pepper", 2, 1, 2}, {"food_stamella", 2, 1, 1},
            {"mat_wood", 4, 1, 2}, {"mat_flint", 2, 1, 1},
        };
    }

    // Roll `rolls` drops from a table straight into the inventory.
    // Returns ids of the items granted (for UI/log).
    std::vector<std::string> grant(const std::string& table, InventorySystem& inv,
                                   Rng& rng, int rolls = 1) {
        std::vector<std::string> granted;
        auto it = tables_.find(table);
        if (it == tables_.end()) return granted;
        const auto& entries = it->second;
        int totalWeight = 0;
        for (auto& e : entries) totalWeight += e.weight;
        for (int r = 0; r < rolls; ++r) {
            int pick = rng.rollInt(1, totalWeight);
            for (auto& e : entries) {
                pick -= e.weight;
                if (pick <= 0) {
                    int n = rng.rollInt(e.minCount, e.maxCount);
                    inv.add(e.itemId, n);
                    granted.push_back(e.itemId);
                    break;
                }
            }
        }
        return granted;
    }

private:
    std::unordered_map<std::string, std::vector<LootEntry>> tables_;
};

} // namespace ow
