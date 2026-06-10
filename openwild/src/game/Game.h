#pragma once
// Composition root. Owns every system, wires the event bus, loads assets
// (sample map + demo quests), validates shrine puzzles against the
// physics state, and implements save/load. main.cpp talks only to this
// class — it is the API a real presentation layer (Unreal/Unity scene)
// would consume.

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

#include "../ai/EnemyAI.h"
#include "../ai/Npc.h"
#include "../combat/CombatSystem.h"
#include "../core/Clock.h"
#include "../core/Event.h"
#include "../core/Rng.h"
#include "../core/SaveGame.h"
#include "../items/Cooking.h"
#include "../items/InventorySystem.h"
#include "../items/ItemDatabase.h"
#include "../items/Loot.h"
#include "../physics/PhysicsInteractionSystem.h"
#include "../player/Abilities.h"
#include "../player/Horse.h"
#include "../player/PlayerController.h"
#include "../player/Stamina.h"
#include "../progression/Upgrades.h"
#include "../quest/QuestSystem.h"
#include "../world/Terrain.h"
#include "../world/Weather.h"
#include "../world/WorldManager.h"

namespace ow {

class Game {
public:
    explicit Game(uint64_t seed = 1337, const std::string& assetDir = "assets")
        : rng(seed), clock(bus), weather(bus, rng),
          physics(bus, terrain, weather, rng),
          inventory(bus, itemDb), cooking(itemDb),
          enemies(bus, physics, rng), npcs(bus),
          combat(bus, inventory, physics, rng),
          quests(bus, inventory),
          world(bus, terrain, weather, enemies, loot, rng),
          stamina(), horses(rng),
          controller(player, stamina, terrain, weather, physics, bus),
          abilities(physics),
          upgrades(bus, player, stamina, inventory),
          assetDir_(assetDir) {
        player.id = 0;
        player.name = "Hero";
        player.faction = Faction::Player;
        player.maxHealth = player.health = 12; // 3 hearts
        subscribeLog();
    }

    // ------------------------------------------------------------------
    // World bootstrap
    // ------------------------------------------------------------------
    void loadWorld() {
        if (!terrain.loadFromFile(assetDir_ + "/maps/overworld.map")) {
            log("(!) assets/maps/overworld.map not found — using built-in fallback map");
            terrain.loadFallback();
        }

        // Named locations -------------------------------------------------
        world.addLocation("Hateno-style Village", {30.f, 0.f, 25.f}, true);
        world.addLocation("Forgotten Ruins", {120.f, 8.f, 25.f});
        world.addLocation("Summit of Echoes", {140.f, 60.f, 10.f});
        world.addLocation("Lakeside Stable", {55.f, 0.f, 45.f}, true);

        // Shrines: four puzzle archetypes, each physics-solvable ----------
        spawnShrine("Shrine of Lifting", {70.f, 0.f, 15.f}, ShrinePuzzle::MoveMetalBlock);
        spawnShrine("Shrine of Momentum", {100.f, 0.f, 55.f}, ShrinePuzzle::StasisLaunch);
        spawnShrine("Shrine of Embers", {25.f, 4.f, 8.f}, ShrinePuzzle::BurnTheBrambles);
        spawnShrine("Shrine of Still Water", {48.f, 0.f, 42.f}, ShrinePuzzle::IceBridge);

        // Enemy camps -------------------------------------------------------
        world.addCamp("Boko Outpost", {85.f, 0.f, 30.f},
                      {"bokoblin", "bokoblin", "bokoblin"});
        world.addCamp("Moblin Warband", {130.f, 8.f, 30.f},
                      {"moblin", "bokoblin", "bokoblin"});
        world.addCamp("Talus Hollow", {145.f, 60.f, 15.f}, {"stone_talus"});

        // Wild horses near the plains ----------------------------------------
        horses.spawnWild({40.f, 0.f, 30.f});
        horses.spawnWild({44.f, 0.f, 33.f});

        // Villagers with schedules --------------------------------------------
        auto& elder = npcs.add("Elder Maza", {30.f, 0.f, 25.f},
                               "The shrines hold the old power. Bring me proof of four.");
        elder.questId = "mq_awakening";
        elder.schedule = {{6.f, {30.f, 0.f, 25.f}, "work"},
                          {20.f, {28.f, 0.f, 24.f}, "sleep"}};

        auto& smith = npcs.add("Smith Korin", {32.f, 0.f, 26.f},
                               "Bokoblins raid our orchards every dawn. Thin them out?");
        smith.questId = "sq_boko_menace";
        smith.isShopkeeper = true;
        smith.schedule = {{8.f, {32.f, 0.f, 26.f}, "work"},
                          {18.f, {33.f, 0.f, 27.f}, "stroll"},
                          {22.f, {32.f, 0.f, 25.f}, "sleep"}};

        auto& cookNpc = npcs.add("Chef Pelli", {55.f, 0.f, 45.f},
                                 "A hot meal beats a raw mushroom. Bring me meat and I'll teach you.");
        cookNpc.questId = "sq_field_kitchen";
        cookNpc.schedule = {{7.f, {55.f, 0.f, 45.f}, "work"},
                            {21.f, {54.f, 0.f, 44.f}, "sleep"}};

        // Quests: load data-driven demo quests, fall back to built-ins -------
        if (!loadQuestsFromFile(assetDir_ + "/quests/demo_quests.txt"))
            addBuiltInQuests();

        // Starting kit ----------------------------------------------------------
        inventory.add("sword_rusty");
        inventory.add("bow_wood");
        inventory.add("shield_pot_lid");
        inventory.add("arrow_plain", 10);
        inventory.add("food_apple", 3);
        inventory.add("key_paraglider");
        inventory.equip("sword_rusty");
        inventory.equip("bow_wood");
        inventory.equip("shield_pot_lid");
        controller.setHasParaglider(true);

        player.position = {30.f, 0.f, 25.f}; // start at the village
    }

    // ------------------------------------------------------------------
    // Main loop
    // ------------------------------------------------------------------
    void tick(float dt, const MoveInput& input = {}) {
        clock.tick(dt);
        weather.tick(dt);
        abilities.tick(dt);

        if (controller.state() == MoveState::Riding)
            horses.tickRiding(dt, player, input.direction);
        else
            controller.tick(dt, input);

        auto everyone = allEntities();
        physics.tick(dt, everyone);
        world.tick(dt, player.position);
        enemies.tick(dt, player, clock.isNight());
        npcs.tick(dt, clock.hour());

        // Enemies in range strike; the demo auto-blocks if a shield is up.
        for (Enemy* e : enemies.attackers(player, dt)) {
            bool blocking = inventory.equippedShield() != nullptr;
            combat.enemyAttack(e->body, player, e->attackPower, blocking);
        }

        // Lightning magnet flag follows equipment.
        player.isMetalEquipped = equippedMetal();
    }

    std::vector<Entity*> allEntities() {
        auto out = enemies.entityPtrs();
        out.push_back(&player);
        for (auto& h : horses.horses())
            if (h.body.alive) out.push_back(&h.body);
        return out;
    }

    // ------------------------------------------------------------------
    // Shrine puzzles — validated against live physics state, so any
    // approach that produces the required end state counts as a solve.
    // ------------------------------------------------------------------
    struct ShrineSetup {
        int shrineId = -1;
        std::vector<int> propIds; // puzzle props spawned at the shrine
        Vec3 socket{};            // target position for "move X here" puzzles
    };

    bool checkShrineSolved(Shrine& shrine) {
        if (shrine.completed) return false;
        const ShrineSetup* setup = findSetup(shrine.id);
        if (!setup) return false;

        switch (shrine.puzzle) {
            case ShrinePuzzle::MoveMetalBlock:
                // A metal box resting in the socket (telekinesis, stasis-
                // launch, or shoving it — all valid).
                for (const auto& p : physics.props())
                    if (p.isMetal() && Vec3::distance(p.position, setup->socket) < 2.5f)
                        return finishShrine(shrine);
                return false;

            case ShrinePuzzle::StasisLaunch:
                // Any puzzle prop moving fast enough (banked stasis impulse,
                // or a bomb blast — both work).
                for (int id : setup->propIds)
                    if (const Prop* p = constFind(id); p && p->velocity.length() > 8.f)
                        return finishShrine(shrine);
                return false;

            case ShrinePuzzle::BurnTheBrambles:
                // All bramble crates gone: fire arrows, flame blade swing,
                // bomb, or a spreading grass fire.
                for (int id : setup->propIds)
                    if (constFind(id)) return false;
                return finishShrine(shrine);

            case ShrinePuzzle::IceBridge:
                // An ice pillar standing near the shrine's water gap.
                for (const auto& p : physics.props())
                    if (p.kind == PropKind::IcePillar &&
                        Vec3::distance2D(p.position, shrine.position) < 12.f)
                        return finishShrine(shrine);
                return false;
        }
        return false;
    }

    // ------------------------------------------------------------------
    // Save / load
    // ------------------------------------------------------------------
    bool save(const std::string& path) {
        SaveFile s;
        s.seti("version", 1);
        s.setf("clock.raw", clock.raw());
        s.seti("weather.kind", weather.rawKind());
        s.setf("weather.timer", weather.rawTimer());
        s.setf("player.x", player.position.x);
        s.setf("player.y", player.position.y);
        s.setf("player.z", player.position.z);
        s.seti("player.health", player.health);
        s.seti("player.maxHealth", player.maxHealth);
        s.setf("stamina.max", stamina.max());
        s.setf("stamina.current", stamina.current());

        for (auto& st : inventory.contents()) {
            std::ostringstream row;
            row << st.def->id << " " << st.count << " " << st.durability;
            s.pushRow("inv", row.str());
        }
        ItemStack* w = inventory.equippedWeapon();
        ItemStack* b = inventory.equippedBow();
        ItemStack* sh = inventory.equippedShield();
        s.set("equip.weapon", w ? w->def->id : "-");
        s.set("equip.bow", b ? b->def->id : "-");
        s.set("equip.shield", sh ? sh->def->id : "-");

        for (auto& q : quests.all()) {
            std::ostringstream row;
            row << q.id << " " << q.active << " " << q.completed;
            for (auto& o : q.objectives) row << " " << o.progress;
            s.pushRow("quest", row.str());
        }
        for (auto& sh2 : world.shrines()) {
            std::ostringstream row;
            row << sh2.id << " " << sh2.discovered << " " << sh2.completed;
            s.pushRow("shrine", row.str());
        }
        for (auto& l : world.locations()) {
            std::ostringstream row;
            row << l.discovered << " " << l.name;
            s.pushRow("loc", row.str());
        }
        for (auto& h : horses.horses()) {
            std::ostringstream row;
            row << h.tamed << " " << h.body.position.x << " " << h.body.position.z
                << " " << h.name;
            s.pushRow("horse", row.str());
        }
        return s.writeTo(path);
    }

    bool load(const std::string& path) {
        SaveFile s;
        if (!s.readFrom(path)) return false;

        clock.setRaw(s.getf("clock.raw"));
        weather.setRaw(s.geti("weather.kind"), s.getf("weather.timer", 60.f));
        player.position = {s.getf("player.x"), s.getf("player.y"), s.getf("player.z")};
        player.maxHealth = s.geti("player.maxHealth", 12);
        player.health = s.geti("player.health", player.maxHealth);
        player.alive = player.health > 0;
        stamina.setMax(s.getf("stamina.max", Stamina::kBaseMax));
        stamina.setCurrent(s.getf("stamina.current", stamina.max()));

        inventory.clear();
        for (auto& row : s.rows("inv")) {
            std::istringstream in(row);
            std::string id; int count, dur;
            if (in >> id >> count >> dur) {
                inventory.add(id, count);
                for (auto& st : inventory.contentsMutable())
                    if (st.def->id == id && !st.stackable()) st.durability = dur;
            }
        }
        for (auto key : {"equip.weapon", "equip.bow", "equip.shield"}) {
            std::string id = s.get(key, "-");
            if (id != "-") inventory.equip(id);
        }
        controller.setHasParaglider(inventory.countOf("key_paraglider") > 0);

        for (auto& row : s.rows("quest")) {
            std::istringstream in(row);
            std::string id; int active, completed;
            if (!(in >> id >> active >> completed)) continue;
            if (Quest* q = quests.find(id)) {
                q->active = active;
                q->completed = completed;
                for (auto& o : q->objectives)
                    if (int p; in >> p) o.progress = p;
            }
        }
        for (auto& row : s.rows("shrine")) {
            std::istringstream in(row);
            int id, disc, comp;
            if (!(in >> id >> disc >> comp)) continue;
            for (auto& sh : world.shrines())
                if (sh.id == id) { sh.discovered = disc; sh.completed = comp; }
        }
        {
            size_t i = 0;
            auto& locs = world.locations();
            for (auto& row : s.rows("loc")) {
                if (i >= locs.size()) break;
                locs[i++].discovered = (row[0] == '1');
            }
        }
        {
            size_t i = 0;
            auto& hs = horses.horses();
            for (auto& row : s.rows("horse")) {
                if (i >= hs.size()) break;
                std::istringstream in(row);
                int tamed; float x, z;
                in >> tamed >> x >> z;
                std::string name;
                std::getline(in, name);
                hs[i].tamed = tamed;
                hs[i].body.position = {x, 0.f, z};
                if (name.size() > 1) hs[i].name = hs[i].body.name = name.substr(1);
                ++i;
            }
        }
        return true;
    }

    // ------------------------------------------------------------------
    // Log: systems publish events; the bus feeds this human-readable feed.
    // The presentation layer (here: stdout) drains it each frame.
    // ------------------------------------------------------------------
    std::vector<std::string> drainLog() {
        auto out = std::move(log_);
        log_.clear();
        return out;
    }
    void log(std::string line) { log_.push_back(std::move(line)); }

    const ShrineSetup* findSetup(int shrineId) const {
        for (auto& s : shrineSetups_)
            if (s.shrineId == shrineId) return &s;
        return nullptr;
    }

    // ---- Systems (public: the presentation layer composes over them) ----
    EventBus bus;
    Rng rng;
    GameClock clock;
    WeatherSystem weather;
    Terrain terrain;
    ItemDatabase itemDb;
    PhysicsInteractionSystem physics;
    InventorySystem inventory;
    CookingSystem cooking;
    LootSystem loot;
    EnemyAISystem enemies;
    NpcSystem npcs;
    CombatSystem combat;
    QuestSystem quests;
    WorldManager world;
    Stamina stamina;
    HorseSystem horses;
    Entity player;
    PlayerController controller;
    AbilitySystem abilities;
    UpgradeSystem upgrades;

private:
    const Prop* constFind(int id) const {
        for (const auto& p : physics.props())
            if (p.id == id && !p.destroyed) return &p;
        return nullptr;
    }

    bool finishShrine(Shrine& shrine) {
        world.completeShrine(shrine, inventory);
        return true;
    }

    void spawnShrine(const std::string& name, const Vec3& pos, ShrinePuzzle puzzle) {
        Shrine& s = world.addShrine(name, pos, puzzle);
        ShrineSetup setup;
        setup.shrineId = s.id;
        switch (puzzle) {
            case ShrinePuzzle::MoveMetalBlock:
                setup.propIds.push_back(
                    physics.spawnProp(PropKind::MetalBox, pos + Vec3{6.f, 0.f, 0.f}, 80.f));
                setup.socket = pos + Vec3{-4.f, 0.f, 0.f};
                break;
            case ShrinePuzzle::StasisLaunch:
                setup.propIds.push_back(
                    physics.spawnProp(PropKind::Boulder, pos + Vec3{3.f, 0.f, 0.f}, 200.f));
                break;
            case ShrinePuzzle::BurnTheBrambles:
                for (int i = 0; i < 3; ++i)
                    setup.propIds.push_back(physics.spawnProp(
                        PropKind::WoodCrate, pos + Vec3{2.f + i * 2.f, 0.f, 1.f}, 15.f));
                break;
            case ShrinePuzzle::IceBridge:
                break; // the lake itself is the puzzle
        }
        shrineSetups_.push_back(std::move(setup));
    }

    // Quest asset format (assets/quests/demo_quests.txt):
    //   quest <id> [main] [ordered]
    //   title <text> / desc <text>
    //   objective <kill|collect|reach|shrine|talk> <target> <count> <text...>
    //   reward <itemId> <count>
    //   end
    bool loadQuestsFromFile(const std::string& path) {
        std::ifstream in(path);
        if (!in) return false;
        std::string line;
        Quest q;
        bool inQuest = false;
        int loaded = 0;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream ls(line);
            std::string cmd;
            ls >> cmd;
            if (cmd == "quest") {
                q = Quest{};
                ls >> q.id;
                std::string flag;
                while (ls >> flag) {
                    if (flag == "main") q.isMainQuest = true;
                    if (flag == "ordered") q.ordered = true;
                }
                inQuest = true;
            } else if (!inQuest) {
                continue;
            } else if (cmd == "title") {
                std::getline(ls, q.title);
                q.title = q.title.substr(1);
            } else if (cmd == "desc") {
                std::getline(ls, q.description);
                q.description = q.description.substr(1);
            } else if (cmd == "objective") {
                std::string kind, target;
                int count;
                ls >> kind >> target >> count;
                std::string text;
                std::getline(ls, text);
                Objective o;
                o.kind = kind == "kill" ? ObjectiveKind::KillEnemies
                       : kind == "collect" ? ObjectiveKind::CollectItem
                       : kind == "reach" ? ObjectiveKind::ReachLocation
                       : kind == "shrine" ? ObjectiveKind::CompleteShrine
                                          : ObjectiveKind::TalkToNpc;
                // Asset files use '_' for spaces in multi-word names; item
                // ids legitimately contain underscores, so only translate
                // for name-matched objective kinds.
                if (kind != "collect")
                    for (auto& c : target)
                        if (c == '_') c = ' ';
                o.targetId = target;
                o.required = count;
                o.text = text.empty() ? target : text.substr(1);
                q.objectives.push_back(std::move(o));
            } else if (cmd == "reward") {
                std::string itemId;
                int count;
                ls >> itemId >> count;
                q.rewards.emplace_back(itemId, count);
            } else if (cmd == "end") {
                quests.addQuest(q);
                ++loaded;
                inQuest = false;
            }
        }
        return loaded > 0;
    }

    void addBuiltInQuests() {
        Quest mq;
        mq.id = "mq_awakening";
        mq.title = "The Awakening";
        mq.isMainQuest = true;
        mq.description = "Prove yourself to Elder Maza: master the old shrines.";
        mq.objectives = {
            {ObjectiveKind::CompleteShrine, "Shrine", 2, 0, "Complete any 2 shrines"},
            {ObjectiveKind::CollectItem, "key_shrine_orb", 2, 0, "Hold 2 Spirit Orbs"},
        };
        mq.rewards = {{"sword_royal", 1}};
        quests.addQuest(mq);

        Quest sq;
        sq.id = "sq_boko_menace";
        sq.title = "The Bokoblin Menace";
        sq.description = "Smith Korin wants the orchard raiders gone.";
        sq.objectives = {{ObjectiveKind::KillEnemies, "Bokoblin", 3, 0, "Defeat 3 Bokoblins"}};
        sq.rewards = {{"sword_knight", 1}, {"arrow_fire", 5}};
        quests.addQuest(sq);

        Quest cq;
        cq.id = "sq_field_kitchen";
        cq.title = "Field Kitchen";
        cq.description = "Chef Pelli wants fresh ingredients.";
        cq.objectives = {{ObjectiveKind::CollectItem, "food_meat", 2, 0, "Gather 2 Raw Meat"}};
        cq.rewards = {{"food_mushroom", 3}};
        quests.addQuest(cq);
    }

    bool equippedMetal() {
        ItemStack* w = inventory.equippedWeapon();
        ItemStack* sh = inventory.equippedShield();
        return (w && w->def->isMetal) || (sh && sh->def->isMetal);
    }

    void subscribeLog() {
        auto add = [this](std::string s) { log_.push_back(std::move(s)); };
        bus.subscribe(EventType::EntityDamaged, [this](const Event& e) {
            log("  [hit] entity #" + std::to_string(e.entityId) + " took " +
                std::to_string(static_cast<int>(e.value)) + " damage");
        });
        bus.subscribe(EventType::EntityKilled, [this](const Event& e) {
            log("  [kill] " + e.tag + " defeated");
        });
        bus.subscribe(EventType::WeaponBroke, [this](const Event& e) {
            log("  [durability] your " + e.tag + " broke!");
        });
        bus.subscribe(EventType::PerfectDodge, [this](const Event&) {
            log("  [flurry] perfect dodge — flurry rush!");
        });
        bus.subscribe(EventType::ObjectIgnited, [this](const Event& e) {
            log("  [fire] " + e.tag + " caught fire");
        });
        bus.subscribe(EventType::ExplosionTriggered, [this](const Event&) {
            log("  [boom] explosion!");
        });
        bus.subscribe(EventType::WeatherChanged, [this](const Event& e) {
            log("  [weather] the sky turns: " + e.tag);
        });
        bus.subscribe(EventType::LightningStrike, [this](const Event& e) {
            log(e.entityId >= 0 ? "  [storm] LIGHTNING strikes your metal gear!"
                                : "  [storm] lightning cracks in the distance");
        });
        bus.subscribe(EventType::ShrineCompleted, [this](const Event& e) {
            log("  [shrine] " + e.tag + " complete — Spirit Orb earned");
        });
        bus.subscribe(EventType::QuestCompleted, [this](const Event& e) {
            log("  [quest] '" + e.tag + "' COMPLETE — rewards granted");
        });
        bus.subscribe(EventType::LocationDiscovered, [this](const Event& e) {
            log("  [map] discovered: " + e.tag);
        });
        bus.subscribe(EventType::EnemyAlerted, [this](const Event& e) {
            log("  [ai] " + e.tag + " spotted you!");
        });
        bus.subscribe(EventType::ProceduralEventStarted, [this](const Event& e) {
            log("  [event] random encounter: " + e.tag);
        });
        bus.subscribe(EventType::PlayerUpgraded, [this](const Event& e) {
            log("  [upgrade] " + e.tag + " upgraded");
        });
        (void)add;
    }

    std::string assetDir_;
    std::vector<std::string> log_;
    std::vector<ShrineSetup> shrineSetups_;
};

} // namespace ow
