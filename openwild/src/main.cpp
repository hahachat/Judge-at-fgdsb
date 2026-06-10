// OpenWild — text-frontend entry point.
// `openwild --demo` runs a scripted tour of every system (CI-friendly).
// `openwild` starts the interactive explorer (type `help`).
// This file is deliberately the only place that prints: it plays the role
// of the presentation layer a real engine integration would replace.

#include <iostream>
#include <map>
#include <sstream>

#include "game/Game.h"

using namespace ow;

namespace {

void flushLog(Game& g) {
    for (auto& line : g.drainLog()) std::cout << line << "\n";
}

void say(const std::string& s) { std::cout << "\n== " << s << " ==\n"; }

void printStatus(Game& g) {
    std::cout << "HP " << g.player.health << "/" << g.player.maxHealth
              << " | stamina " << static_cast<int>(g.stamina.current() * 100.f / g.stamina.max())
              << "% | " << moveStateName(g.controller.state())
              << " | day " << g.clock.day() << " " << static_cast<int>(g.clock.hour()) << ":00"
              << " | " << weatherName(g.weather.current())
              << " | " << biomeName(g.terrain.biomeAt(g.player.position))
              << " @ (" << static_cast<int>(g.player.position.x) << ","
              << static_cast<int>(g.player.position.y) << ","
              << static_cast<int>(g.player.position.z) << ")"
              << " | orbs " << g.upgrades.orbCount() << "\n";
}

void printMap(Game& g) {
    // Top-down ASCII map: biome glyphs, P = player, * = discovered shrine,
    // c = camp, W = waypoint.
    int w = g.terrain.widthCells(), h = g.terrain.heightCells();
    for (int z = 0; z < h; ++z) {
        for (int x = 0; x < w; ++x) {
            Vec3 cell{(x + 0.5f) * Terrain::kCellSize, 0.f, (z + 0.5f) * Terrain::kCellSize};
            char ch = static_cast<char>(g.terrain.biomeAt(cell));
            auto same = [&](const Vec3& p) {
                return static_cast<int>(p.x / Terrain::kCellSize) == x &&
                       static_cast<int>(p.z / Terrain::kCellSize) == z;
            };
            for (auto& s : g.world.shrines())
                if (s.discovered && same(s.position)) ch = '*';
            for (auto& c : g.world.camps())
                if (same(c.position)) ch = 'c';
            for (auto& wp : g.world.waypoints())
                if (same(wp.position)) ch = 'W';
            if (same(g.player.position)) ch = 'P';
            std::cout << ch;
        }
        std::cout << "\n";
    }
    std::cout << "legend: P you, * shrine, c camp, W waypoint | . plains f forest "
                 "M mountain S snow w water v village r ruins d desert\n";
}

void printInventory(Game& g) {
    for (auto& s : g.inventory.contents()) {
        std::cout << "  " << s.def->name << " x" << s.count;
        if (s.def->maxDurability > 0)
            std::cout << " (durability " << s.durability << "/" << s.def->maxDurability << ")";
        ItemStack* w = g.inventory.equippedWeapon();
        ItemStack* b = g.inventory.equippedBow();
        ItemStack* sh = g.inventory.equippedShield();
        if (&s == w || &s == b || &s == sh) std::cout << "  [equipped]";
        std::cout << "\n";
    }
}

void printQuests(Game& g) {
    for (auto& q : g.quests.all()) {
        std::cout << "  [" << (q.completed ? "DONE" : q.active ? "ACTIVE" : "available")
                  << "] " << q.id << " — " << q.title
                  << (q.isMainQuest ? " (main)" : "") << "\n";
        if (q.active)
            for (auto& o : q.objectives)
                std::cout << "      - " << o.text << " (" << o.progress << "/"
                          << o.required << ")\n";
    }
}

Vec3 dirFromName(const std::string& d) {
    if (d == "n" || d == "north") return {0.f, 0.f, -1.f};
    if (d == "s" || d == "south") return {0.f, 0.f, 1.f};
    if (d == "w" || d == "west") return {-1.f, 0.f, 0.f};
    if (d == "e" || d == "east") return {1.f, 0.f, 0.f};
    return {};
}

// Advance simulation `seconds` with a fixed input, printing events.
void simulate(Game& g, float seconds, MoveInput in = {}) {
    const float dt = 0.1f;
    for (float t = 0.f; t < seconds; t += dt) {
        g.tick(dt, in);
        // Shrine auto-check while near one keeps puzzles responsive.
        if (Shrine* s = g.world.shrineNear(g.player.position, 25.f))
            g.checkShrineSolved(*s);
    }
    flushLog(g);
}

// ---------------------------------------------------------------------------
// Scripted demo: a guided tour proving out every system end to end.
// ---------------------------------------------------------------------------
int runDemo() {
    Game g(20260610);
    g.loadWorld();
    std::cout << "OPENWILD — scripted systems demo\n";

    say("1. Spawn in the village; day/night, weather and quests are live");
    printStatus(g);
    simulate(g, 1.f);

    say("2. Talk to villagers, accept main + side quests");
    if (Npc* n = g.npcs.nearest(g.player.position, 10.f)) {
        std::cout << g.npcs.interact(*n, g.clock.hour()) << "\n";
        if (!n->questId.empty() && g.quests.accept(n->questId))
            std::cout << "  (accepted quest: " << n->questId << ")\n";
    }
    g.quests.accept("sq_boko_menace");
    printQuests(g);

    say("3. Sprint east toward the Shrine of Lifting (stamina drains)");
    MoveInput run;
    run.direction = {1.f, 0.f, 0.f};
    run.sprint = true;
    simulate(g, 6.f, run);
    printStatus(g);

    say("4. Physics puzzle: telekinesis drags the metal box into its socket");
    if (Shrine* s = g.world.shrineNear(g.player.position, 30.f)) {
        const Game::ShrineSetup* setup = g.findSetup(s->id);
        g.player.position = s->position; // step up to the pedestal
        if (setup && !setup->propIds.empty() &&
            g.abilities.useTelekinesis(setup->propIds[0], g.player.position, setup->socket))
            std::cout << "  metal box glides through the air...\n";
        g.checkShrineSolved(*s);
        flushLog(g);
    }

    say("5. Multiple solutions: solve the Shrine of Embers with a bomb instead of fire");
    g.player.position = {25.f, 4.f, 8.f};
    simulate(g, 0.5f);
    if (Shrine* s = g.world.shrineNear(g.player.position, 10.f)) {
        int bomb = g.abilities.useBomb(s->position + Vec3{3.f, 0.f, 1.f});
        std::cout << "  bomb placed (prop #" << bomb << "), waiting for the fuse...\n";
        simulate(g, 8.f); // fuse burns, blast ignites the brambles, they burn away
        g.checkShrineSolved(*s);
        flushLog(g);
    }

    say("6. Spirit Orbs -> upgrade: trade 4 orbs for a heart container");
    // Demo shortcut: top up to the 4-orb threshold.
    g.inventory.add("key_shrine_orb", 4 - g.upgrades.orbCount());
    if (g.upgrades.buyHeartContainer())
        std::cout << "  max hearts now " << g.player.maxHealth / 4 << "\n";
    flushLog(g);

    say("7. Combat at the Boko Outpost: lock-on, dodge, flurry, clear & loot the camp");
    g.player.heal(g.player.maxHealth);
    g.player.position = {80.f, 0.f, 30.f};
    simulate(g, 1.f); // camp streams in, enemies aggro
    auto everyone = g.allEntities();
    while (Entity* target = g.combat.lockOn(g.player, everyone)) {
        std::cout << "  locked on: " << target->name << "\n";
        g.combat.dodge(g.player, 0.2f); // perfect dodge -> flurry
        while (target->alive) {
            g.player.position = target->position;
            g.combat.playerMelee(g.player, *target, everyone);
        }
        flushLog(g);
        for (auto& e : g.enemies.enemies())
            if (!e.body.alive && e.body.id == target->id)
                for (auto& itemId : g.loot.grant(e.archetype, g.inventory, g.rng, 2))
                    std::cout << "  loot: " << itemId << "\n";
    }
    if (EnemyCamp* camp = g.world.campNear(g.player.position))
        for (auto& itemId : g.world.lootCampChest(*camp, g.inventory))
            std::cout << "  camp chest: " << itemId << "\n";
    flushLog(g);

    say("8. Ranged + elemental physics: fire arrow ignites a camp crate");
    g.inventory.add("arrow_fire", 3);
    g.physics.spawnProp(PropKind::WoodCrate, g.player.position + Vec3{5.f, 0.f, 0.f}, 15.f);
    everyone = g.allEntities();
    g.combat.playerShoot(g.player, g.player.position + Vec3{5.f, 0.f, 0.f}, everyone,
                         Element::Fire);
    simulate(g, 2.f); // fire spreads / burns

    say("9. Cooking: meat + mushroom = a named recipe");
    g.inventory.add("food_meat", 1);
    g.inventory.add("food_mushroom", 1);
    if (auto meal = g.cooking.cook(g.inventory, {"food_meat", "food_mushroom"})) {
        std::cout << "  cooked: " << meal->name << " (+" << meal->healHearts
                  << " quarter-hearts)\n";
        g.player.heal(meal->healHearts);
    }

    say("10. Horses: tame, mount, ride west");
    g.player.position = {41.f, 0.f, 30.f};
    if (Horse* h = g.horses.nearestWild(g.player.position)) {
        g.stamina.restore(1.f);
        if (g.horses.tryTame(*h, g.stamina, "Epona"))
            std::cout << "  tamed a wild horse: " << h->name << "\n";
        if (g.horses.mount(h->id, g.player, g.controller)) {
            MoveInput ride;
            ride.direction = {1.f, 0.f, 0.f};
            simulate(g, 3.f, ride);
            std::cout << "  rode to (" << static_cast<int>(g.player.position.x) << ", "
                      << static_cast<int>(g.player.position.z) << ")\n";
            g.horses.dismount(g.controller);
        }
    }

    say("11. Weather gameplay: a thunderstorm + metal gear = lightning magnet");
    g.weather.force(WeatherKind::Thunderstorm);
    g.inventory.add("shield_knight");
    g.inventory.equip("shield_knight");
    simulate(g, 15.f);
    printStatus(g);

    say("12. Fast travel back to a discovered shrine");
    for (auto& name : g.world.fastTravelOptions()) {
        if (auto pos = g.world.fastTravelTarget(name)) {
            g.player.position = *pos;
            std::cout << "  warped to " << name << "\n";
            break;
        }
    }

    say("13. Map with discovered markers");
    g.world.setWaypoint("next goal", {100.f, 0.f, 55.f});
    printMap(g);

    say("14. Save, wreck the state, load — everything restores");
    g.save("demo_save.owsave");
    int heartsBefore = g.player.maxHealth;
    g.player.maxHealth = g.player.health = 4;
    g.load("demo_save.owsave");
    std::cout << "  restored max health: " << g.player.maxHealth
              << " (was tampered to 4, saved value " << heartsBefore << ")\n";
    printQuests(g);

    std::cout << "\nDemo complete — all systems exercised.\n";
    return 0;
}

// ---------------------------------------------------------------------------
// Interactive explorer.
// ---------------------------------------------------------------------------
const char* kHelp = R"(commands:
  status | map | inv | quests | props        view state
  move <n|s|e|w> [secs] [sprint]             travel (auto-climbs, swims)
  glide <n|s|e|w> [secs]                     paraglide while falling
  wait <hours>                               pass time at a campfire
  talk                                       talk to nearest NPC (accepts quests)
  accept <questId>                           accept a quest by id
  lockon | attack | shoot [fire|ice|shock]   combat
  dodge                                      dodge an incoming strike
  bomb | ice                                 abilities at your position
  stasis <propId> | magnesis <propId>        abilities on world props
  hit <propId>                               whack a prop (stores impulse in stasis)
  shrine                                     check the nearby shrine puzzle
  lootcamp                                   open a cleared camp's chest
  cook <id> <id> [...]                       cook raw food ids
  eat <id>                                   eat raw food
  equip <itemId>                             equip weapon/bow/shield
  upgrade <heart|stamina>                    spend 4 Spirit Orbs
  tame | mount | whistle                     horses
  travel <location name>                     fast travel (discovered points)
  waypoint <label>                           drop a map marker here
  save [file] | load [file]                  persistence
  quit
)";

int runInteractive() {
    Game g;
    g.loadWorld();
    std::cout << "OPENWILD — interactive explorer. Type `help`.\n";
    printStatus(g);

    std::string line;
    while (std::cout << "> " && std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;

        if (cmd == "quit" || cmd == "exit") break;
        else if (cmd == "help") std::cout << kHelp;
        else if (cmd == "status") printStatus(g);
        else if (cmd == "map") printMap(g);
        else if (cmd == "inv") printInventory(g);
        else if (cmd == "quests") printQuests(g);
        else if (cmd == "props") {
            for (auto& p : g.physics.props())
                std::cout << "  #" << p.id << " " << propName(p.kind) << " @ ("
                          << static_cast<int>(p.position.x) << ","
                          << static_cast<int>(p.position.z) << ")"
                          << (p.onFire ? " [burning]" : "")
                          << (p.frozen ? " [stasis]" : "") << "\n";
        } else if (cmd == "move" || cmd == "glide") {
            std::string d; float secs = 3.f; std::string mod;
            in >> d >> secs >> mod;
            MoveInput mi;
            mi.direction = dirFromName(d);
            mi.sprint = (mod == "sprint");
            mi.glide = (cmd == "glide");
            if (cmd == "move" && g.terrain.isClimbable(g.player.position))
                g.controller.tryStartClimb();
            simulate(g, secs > 0 ? secs : 3.f, mi);
            printStatus(g);
        } else if (cmd == "wait") {
            float hours = 1.f;
            in >> hours;
            g.clock.skipTo(std::fmod(g.clock.hour() + hours, 24.f));
            simulate(g, 0.5f);
            printStatus(g);
        } else if (cmd == "talk") {
            if (Npc* n = g.npcs.nearest(g.player.position, 8.f)) {
                std::cout << g.npcs.interact(*n, g.clock.hour()) << "\n";
                if (!n->questId.empty() && g.quests.accept(n->questId))
                    std::cout << "  (quest accepted: " << n->questId << ")\n";
            } else std::cout << "no one nearby.\n";
            flushLog(g);
        } else if (cmd == "accept") {
            std::string id; in >> id;
            std::cout << (g.quests.accept(id) ? "accepted.\n" : "can't accept that.\n");
        } else if (cmd == "lockon") {
            auto everyone = g.allEntities();
            Entity* t = g.combat.lockOn(g.player, everyone);
            std::cout << (t ? "locked on: " + t->name : std::string("no target in range"))
                      << "\n";
        } else if (cmd == "attack") {
            auto everyone = g.allEntities();
            Entity* t = nullptr;
            for (Entity* e : everyone)
                if (e->id == g.combat.lockedTargetId()) t = e;
            if (!t) t = g.combat.lockOn(g.player, everyone);
            if (t) {
                if (Vec3::distance(g.player.position, t->position) > CombatSystem::kMeleeRange)
                    g.player.position = t->position; // close the gap
                g.combat.playerMelee(g.player, *t, everyone);
                if (!t->alive)
                    for (auto& e : g.enemies.enemies())
                        if (e.body.id == t->id)
                            for (auto& itemId : g.loot.grant(e.archetype, g.inventory, g.rng, 2))
                                std::cout << "  loot: " << itemId << "\n";
            } else std::cout << "nothing to attack.\n";
            flushLog(g);
        } else if (cmd == "shoot") {
            std::string elem; in >> elem;
            Element e = elem == "fire" ? Element::Fire
                      : elem == "ice" ? Element::Ice
                      : elem == "shock" ? Element::Electric : Element::None;
            auto everyone = g.allEntities();
            Entity* t = nullptr;
            for (Entity* ent : everyone)
                if (ent->id == g.combat.lockedTargetId()) t = ent;
            if (!t) t = g.combat.lockOn(g.player, everyone);
            Vec3 at = t ? t->position : g.player.position + g.player.facing * 10.f;
            int dmg = g.combat.playerShoot(g.player, at, everyone, e);
            std::cout << (dmg > 0 ? "arrow hits!" : "arrow flies off...") << "\n";
            flushLog(g);
        } else if (cmd == "dodge") {
            bool ok = g.combat.dodge(g.player, 0.2f);
            std::cout << (ok ? "dodged!" : "too slow!") << "\n";
            flushLog(g);
        } else if (cmd == "bomb") {
            int id = g.abilities.useBomb(g.player.position + g.player.facing * 3.f);
            std::cout << (id >= 0 ? "bomb out (prop #" + std::to_string(id) + ")"
                                  : "bomb on cooldown") << "\n";
        } else if (cmd == "ice") {
            int id = g.abilities.useIcePillar(g.player.position + g.player.facing * 3.f);
            std::cout << (id >= 0 ? "ice pillar rises from the water"
                                  : "needs open water (or on cooldown)") << "\n";
        } else if (cmd == "stasis" || cmd == "magnesis" || cmd == "hit") {
            int id = -1; in >> id;
            if (cmd == "stasis")
                std::cout << (g.abilities.useStasis(id) ? "time stops around it...\n"
                                                        : "can't stasis that.\n");
            else if (cmd == "magnesis") {
                Vec3 target = g.player.position + g.player.facing * 5.f;
                std::cout << (g.abilities.useTelekinesis(id, g.player.position, target)
                                  ? "the metal object drifts to you.\n"
                                  : "telekinesis grips only nearby metal.\n");
            } else {
                g.physics.applyImpulse(id, g.player.facing * 600.f);
                std::cout << "whack!\n";
            }
            flushLog(g);
        } else if (cmd == "shrine") {
            if (Shrine* s = g.world.shrineNear(g.player.position, 25.f)) {
                std::cout << s->name << ": "
                          << (s->completed ? "already complete."
                              : g.checkShrineSolved(*s) ? "SOLVED!"
                                                        : "the puzzle is not yet solved.")
                          << "\n";
            } else std::cout << "no shrine nearby.\n";
            flushLog(g);
        } else if (cmd == "lootcamp") {
            if (EnemyCamp* c = g.world.campNear(g.player.position)) {
                auto items = g.world.lootCampChest(*c, g.inventory);
                if (items.empty()) std::cout << "chest locked (camp not cleared, or empty).\n";
                for (auto& itemId : items) std::cout << "  chest: " << itemId << "\n";
            } else std::cout << "no camp nearby.\n";
            flushLog(g);
        } else if (cmd == "cook") {
            std::vector<std::string> ids;
            std::string id;
            while (in >> id) ids.push_back(id);
            if (auto meal = g.cooking.cook(g.inventory, ids)) {
                std::cout << "cooked: " << meal->name << " (+" << meal->healHearts
                          << " qh)\n";
                g.player.heal(meal->healHearts);
                g.stamina.restore(meal->staminaRestore);
            } else std::cout << "those ingredients don't make a meal.\n";
        } else if (cmd == "eat") {
            std::string id; in >> id;
            const ItemDef* def = g.itemDb.find(id);
            if (def && def->category == ItemCategory::Food && g.inventory.consume(id)) {
                g.player.heal(def->healHearts);
                g.stamina.restore(def->staminaRestore);
                std::cout << "ate " << def->name << ".\n";
            } else std::cout << "can't eat that.\n";
        } else if (cmd == "equip") {
            std::string id; in >> id;
            std::cout << (g.inventory.equip(id) ? "equipped.\n" : "not in your bag.\n");
        } else if (cmd == "upgrade") {
            std::string kind; in >> kind;
            bool ok = kind == "heart" ? g.upgrades.buyHeartContainer()
                                      : g.upgrades.buyStaminaVessel();
            std::cout << (ok ? "upgraded!\n" : "need 4 Spirit Orbs.\n");
            flushLog(g);
        } else if (cmd == "tame") {
            if (Horse* h = g.horses.nearestWild(g.player.position)) {
                std::cout << (g.horses.tryTame(*h, g.stamina, "Epona")
                                  ? "tamed " + h->name : std::string("bucked off!"))
                          << "\n";
            } else std::cout << "no wild horse nearby.\n";
        } else if (cmd == "mount") {
            bool ok = false;
            for (auto& h : g.horses.horses())
                if (h.tamed && g.horses.mount(h.id, g.player, g.controller)) { ok = true; break; }
            std::cout << (ok ? "mounted.\n" : "no tame horse in reach (try `whistle`).\n");
        } else if (cmd == "whistle") {
            Horse* h = g.horses.whistle(g.player.position);
            std::cout << (h ? h->name + " gallops to you.\n"
                            : std::string("no answer to your whistle.\n"));
        } else if (cmd == "travel") {
            std::string name;
            std::getline(in, name);
            if (!name.empty()) name = name.substr(1);
            if (auto pos = g.world.fastTravelTarget(name)) {
                g.player.position = *pos;
                g.controller.setState(MoveState::Grounded);
                std::cout << "warped to " << name << ".\n";
            } else {
                std::cout << "unknown/undiscovered. options:\n";
                for (auto& n : g.world.fastTravelOptions()) std::cout << "  - " << n << "\n";
            }
        } else if (cmd == "waypoint") {
            std::string label;
            std::getline(in, label);
            g.world.setWaypoint(label.empty() ? "mark" : label.substr(1), g.player.position);
            std::cout << "waypoint set.\n";
        } else if (cmd == "save" || cmd == "load") {
            std::string file = "slot1.owsave";
            in >> file;
            bool ok = cmd == "save" ? g.save(file) : g.load(file);
            std::cout << cmd << (ok ? " ok: " : " FAILED: ") << file << "\n";
        } else if (!cmd.empty()) {
            std::cout << "unknown command (try `help`)\n";
        }
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--demo") return runDemo();
    return runInteractive();
}
