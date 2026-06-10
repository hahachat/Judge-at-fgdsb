#pragma once
// Item definitions. Weapons/bows/shields carry per-instance durability;
// materials and food are stackable. Elemental weapons feed into the
// PhysicsInteractionSystem (a flame blade ignites grass on a swing).

#include <string>

namespace ow {

enum class ItemCategory { Weapon, Bow, Shield, Arrow, Material, Food, Meal, KeyItem };

enum class Element { None, Fire, Ice, Electric };

inline const char* elementName(Element e) {
    switch (e) {
        case Element::Fire: return "fire";
        case Element::Ice: return "ice";
        case Element::Electric: return "electric";
        default: return "none";
    }
}

// Static description of an item type (shared, data-driven).
struct ItemDef {
    std::string id;          // "sword_traveler"
    std::string name;        // "Traveler's Sword"
    ItemCategory category = ItemCategory::Material;
    int attack = 0;          // weapons & arrows
    int defense = 0;         // shields
    int maxDurability = 0;   // 0 => indestructible / not applicable
    Element element = Element::None;
    int healHearts = 0;      // food: hearts restored when eaten (in quarters)
    float staminaRestore = 0.f;
    float buffSeconds = 0.f; // meals: duration of effect
    std::string buff;        // "heat_resist", "stealth", "attack_up", ...
    bool isMetal = false;    // conducts electricity, attracts lightning
};

// A concrete instance the player owns. Stackables use `count`,
// durables use `durability`.
struct ItemStack {
    const ItemDef* def = nullptr;
    int count = 1;
    int durability = 0;

    bool stackable() const {
        return def && (def->category == ItemCategory::Material ||
                       def->category == ItemCategory::Food ||
                       def->category == ItemCategory::Arrow ||
                       def->category == ItemCategory::Meal);
    }
};

} // namespace ow
