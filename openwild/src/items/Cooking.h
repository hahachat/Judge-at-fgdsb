#pragma once
// Cooking: combine up to 5 raw ingredients at a cook pot. Recipes are
// matched loosely (Zelda-style): named recipes first, otherwise a generic
// meal whose healing is the sum of ingredients with a cooked bonus.
// Buff ingredients (peppers, stamella) carry their effect into the meal.

#include <map>
#include <sstream>
#include <vector>

#include "InventorySystem.h"

namespace ow {

struct CookedMeal {
    std::string name;
    int healHearts = 0;      // quarter-hearts restored
    float staminaRestore = 0.f;
    std::string buff;
    float buffSeconds = 0.f;
};

class CookingSystem {
public:
    explicit CookingSystem(const ItemDatabase& db) : db_(db) {
        // Named recipes: exact multiset of ingredient ids -> meal name + bonus.
        namedRecipes_[{"food_apple", "food_apple", "food_apple"}] =
            {"Simmered Fruit", 10, 0.f, "", 0.f};
        namedRecipes_[{"food_meat", "food_mushroom"}] =
            {"Mushroom Skewer Deluxe", 14, 0.f, "", 0.f};
        namedRecipes_[{"food_meat", "food_pepper", "food_pepper"}] =
            {"Spicy Meat Stew", 12, 0.f, "heat_resist", 300.f};
    }

    // Consumes ingredients from the inventory; returns the cooked meal,
    // or nullopt if any ingredient was missing.
    std::optional<CookedMeal> cook(InventorySystem& inv, std::vector<std::string> ingredients) {
        if (ingredients.empty() || ingredients.size() > 5) return std::nullopt;
        for (auto& id : ingredients) {
            const ItemDef* def = db_.find(id);
            if (!def || def->category != ItemCategory::Food) return std::nullopt;
            if (inv.countOf(id) < countIn(ingredients, id)) return std::nullopt;
        }
        for (auto& id : ingredients) inv.consume(id);

        std::sort(ingredients.begin(), ingredients.end());
        if (auto it = namedRecipes_.find(ingredients); it != namedRecipes_.end())
            return it->second;

        // Generic meal: sum the parts, +50% cooked bonus, inherit strongest buff.
        CookedMeal meal{"Cooked Meal", 0, 0.f, "", 0.f};
        for (auto& id : ingredients) {
            const ItemDef* def = db_.find(id);
            meal.healHearts += def->healHearts;
            meal.staminaRestore += def->staminaRestore;
            if (!def->buff.empty() && meal.buff.empty()) {
                meal.buff = def->buff;
                meal.buffSeconds = 180.f;
            }
        }
        meal.healHearts = meal.healHearts * 3 / 2;
        return meal;
    }

private:
    static int countIn(const std::vector<std::string>& v, const std::string& id) {
        int n = 0;
        for (auto& s : v) n += (s == id);
        return n;
    }

    const ItemDatabase& db_;
    std::map<std::vector<std::string>, CookedMeal> namedRecipes_;
};

} // namespace ow
