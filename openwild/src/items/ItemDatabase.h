#pragma once
// All item types in one data-driven registry. In a full production setup
// this loads from assets/items.tsv; the built-in table doubles as the
// placeholder asset set so the demo runs with zero external files.

#include <unordered_map>
#include <vector>

#include "Item.h"

namespace ow {

class ItemDatabase {
public:
    ItemDatabase() {
        auto add = [this](ItemDef d) { defs_[d.id] = std::move(d); };

        // --- Weapons ---------------------------------------------------
        add({"sword_rusty", "Rusty Sword", ItemCategory::Weapon, 4, 0, 12});
        add({"sword_traveler", "Traveler's Sword", ItemCategory::Weapon, 8, 0, 25});
        add({"sword_knight", "Knight's Broadsword", ItemCategory::Weapon, 22, 0, 40});
        add({"club_boko", "Boko Club", ItemCategory::Weapon, 3, 0, 8});
        add({"blade_flame", "Flameblade", ItemCategory::Weapon, 18, 0, 30, Element::Fire});
        add({"blade_frost", "Frostblade", ItemCategory::Weapon, 16, 0, 30, Element::Ice});
        add({"rod_thunder", "Thunder Rod", ItemCategory::Weapon, 10, 0, 20, Element::Electric});
        {
            ItemDef d{"sword_royal", "Royal Claymore", ItemCategory::Weapon, 38, 0, 50};
            d.isMetal = true;
            add(d);
        }

        // --- Bows & arrows ----------------------------------------------
        add({"bow_wood", "Wooden Bow", ItemCategory::Bow, 6, 0, 22});
        add({"bow_soldier", "Soldier's Bow", ItemCategory::Bow, 14, 0, 35});
        add({"arrow_plain", "Arrow", ItemCategory::Arrow, 2});
        add({"arrow_fire", "Fire Arrow", ItemCategory::Arrow, 6, 0, 0, Element::Fire});
        add({"arrow_ice", "Ice Arrow", ItemCategory::Arrow, 6, 0, 0, Element::Ice});
        add({"arrow_shock", "Shock Arrow", ItemCategory::Arrow, 6, 0, 0, Element::Electric});

        // --- Shields -----------------------------------------------------
        add({"shield_pot_lid", "Pot Lid", ItemCategory::Shield, 0, 1, 10});
        {
            ItemDef d{"shield_knight", "Knight's Shield", ItemCategory::Shield, 0, 12, 40};
            d.isMetal = true;
            add(d);
        }

        // --- Materials ----------------------------------------------------
        add({"mat_wood", "Wood Bundle", ItemCategory::Material});
        add({"mat_flint", "Flint", ItemCategory::Material});
        add({"mat_boko_horn", "Boko Horn", ItemCategory::Material});
        add({"mat_amber", "Amber", ItemCategory::Material});
        add({"mat_monster_part", "Monster Part", ItemCategory::Material});

        // --- Raw food ------------------------------------------------------
        {
            ItemDef d{"food_apple", "Apple", ItemCategory::Food};
            d.healHearts = 2; add(d); // quarter-hearts
            ItemDef m{"food_mushroom", "Hearty Mushroom", ItemCategory::Food};
            m.healHearts = 4; add(m);
            ItemDef p{"food_pepper", "Spicy Pepper", ItemCategory::Food};
            p.healHearts = 1; p.buff = "heat_resist"; add(p);
            ItemDef f{"food_meat", "Raw Meat", ItemCategory::Food};
            f.healHearts = 4; add(f);
            ItemDef s{"food_stamella", "Stamella Shroom", ItemCategory::Food};
            s.healHearts = 1; s.staminaRestore = 0.4f; add(s);
        }

        // --- Key items -------------------------------------------------------
        add({"key_shrine_orb", "Spirit Orb", ItemCategory::KeyItem});
        add({"key_paraglider", "Paraglider", ItemCategory::KeyItem});
    }

    const ItemDef* find(const std::string& id) const {
        auto it = defs_.find(id);
        return it == defs_.end() ? nullptr : &it->second;
    }

    std::vector<const ItemDef*> allOf(ItemCategory cat) const {
        std::vector<const ItemDef*> out;
        for (auto& [id, d] : defs_)
            if (d.category == cat) out.push_back(&d);
        return out;
    }

private:
    std::unordered_map<std::string, ItemDef> defs_;
};

} // namespace ow
