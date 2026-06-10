#pragma once
// Inventory + equipment with weapon durability. Equipped weapon/bow/shield
// are indices into the bag so durability changes persist naturally.

#include <optional>
#include <vector>

#include "../core/Event.h"
#include "Item.h"
#include "ItemDatabase.h"

namespace ow {

class InventorySystem {
public:
    InventorySystem(EventBus& bus, const ItemDatabase& db) : bus_(bus), db_(db) {}

    // ---- Adding / removing -------------------------------------------------
    bool add(const std::string& itemId, int count = 1) {
        const ItemDef* def = db_.find(itemId);
        if (!def) return false;
        ItemStack stack{def, count, def->maxDurability};
        if (stack.stackable()) {
            for (auto& s : bag_) {
                if (s.def == def) { s.count += count; notifyAcquired(*def, count); return true; }
            }
        }
        bag_.push_back(stack);
        notifyAcquired(*def, count);
        return true;
    }

    bool consume(const std::string& itemId, int count = 1) {
        if (countOf(itemId) < count) return false;
        for (size_t i = 0; i < bag_.size() && count > 0;) {
            if (bag_[i].def->id == itemId) {
                int take = std::min(count, bag_[i].count);
                bag_[i].count -= take;
                count -= take;
                if (bag_[i].count <= 0) { removeAt(i); continue; }
            }
            ++i;
        }
        return true;
    }

    int countOf(const std::string& itemId) const {
        int total = 0;
        for (auto& s : bag_)
            if (s.def->id == itemId) total += s.count;
        return total;
    }

    // ---- Equipment -----------------------------------------------------------
    bool equip(const std::string& itemId) {
        for (size_t i = 0; i < bag_.size(); ++i) {
            if (bag_[i].def->id != itemId) continue;
            switch (bag_[i].def->category) {
                case ItemCategory::Weapon: weaponIdx_ = static_cast<int>(i); return true;
                case ItemCategory::Bow:    bowIdx_ = static_cast<int>(i); return true;
                case ItemCategory::Shield: shieldIdx_ = static_cast<int>(i); return true;
                default: return false;
            }
        }
        return false;
    }

    ItemStack* equippedWeapon() { return at(weaponIdx_); }
    ItemStack* equippedBow() { return at(bowIdx_); }
    ItemStack* equippedShield() { return at(shieldIdx_); }

    // Wear the equipped weapon by one use; breaks (and is removed) at zero.
    // Returns true if the weapon broke.
    bool wearWeapon() { return wear(weaponIdx_); }
    bool wearBow() { return wear(bowIdx_); }
    bool wearShield() { return wear(shieldIdx_); }

    // First arrow stack matching preference, falling back to plain arrows.
    ItemStack* findArrows(Element preferred = Element::None) {
        ItemStack* fallback = nullptr;
        for (auto& s : bag_) {
            if (s.def->category != ItemCategory::Arrow || s.count <= 0) continue;
            if (s.def->element == preferred) return &s;
            if (s.def->element == Element::None) fallback = &s;
        }
        return fallback;
    }

    const std::vector<ItemStack>& contents() const { return bag_; }
    std::vector<ItemStack>& contentsMutable() { return bag_; }
    void clear() { bag_.clear(); weaponIdx_ = bowIdx_ = shieldIdx_ = -1; }

private:
    ItemStack* at(int idx) {
        return (idx >= 0 && idx < static_cast<int>(bag_.size())) ? &bag_[idx] : nullptr;
    }

    bool wear(int& idx) {
        ItemStack* s = at(idx);
        if (!s || s->def->maxDurability == 0) return false;
        if (--s->durability > 0) return false;
        bus_.publish({EventType::WeaponBroke, -1, -1, 0.f, {}, s->def->id});
        removeAt(static_cast<size_t>(idx));
        idx = -1;
        return true;
    }

    void removeAt(size_t i) {
        bag_.erase(bag_.begin() + static_cast<long>(i));
        auto fix = [&](int& idx) {
            if (idx == static_cast<int>(i)) idx = -1;
            else if (idx > static_cast<int>(i)) --idx;
        };
        fix(weaponIdx_); fix(bowIdx_); fix(shieldIdx_);
    }

    void notifyAcquired(const ItemDef& def, int count) {
        bus_.publish({EventType::ItemAcquired, -1, -1, static_cast<float>(count), {}, def.id});
    }

    EventBus& bus_;
    const ItemDatabase& db_;
    std::vector<ItemStack> bag_;
    int weaponIdx_ = -1, bowIdx_ = -1, shieldIdx_ = -1;
};

} // namespace ow
