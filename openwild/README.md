# OpenWild

A complete, modular, open-world action-adventure **game systems core** in
C++17, inspired by *The Legend of Zelda: Breath of the Wild*. Every gameplay
system is implemented and runnable today through a text frontend; the
architecture is engine-agnostic so a 3D presentation layer (Unreal/Unity,
including a Switch-class target) binds on top without touching game logic.
See [`docs/PORTING.md`](docs/PORTING.md) for exactly how.

```
cmake -B build && cmake --build build
./build/openwild --demo     # scripted tour of every system
./build/openwild            # interactive explorer (type `help`)
ctest --test-dir build      # the demo doubles as an integration test
```

No dependencies beyond a C++17 compiler and CMake ≥ 3.16.

## What's implemented

| Requirement | Where | Notes |
|---|---|---|
| Open world, non-linear | `world/Terrain.h`, `world/WorldManager.h` | Seamless biome grid streamed by chunk; locations discovered by proximity; quests track in any order |
| Player controller | `player/PlayerController.h` | Run / sprint / jump / climb / swim / glide state machine |
| Stamina system | `player/Stamina.h` | Drains per activity, exhaustion lockout, vessel upgrades |
| Combat | `combat/CombatSystem.h` | Lock-on, melee, bow + arrow types, dodge with perfect-dodge flurry, shield block |
| Durability | `items/InventorySystem.h` | Per-instance weapon/bow/shield wear; breakage events |
| Inventory & equipment | `items/` | Stackables vs. durables, equip slots, arrow selection by element |
| Crafting / cooking | `items/Cooking.h` | Named recipes + generic meals, buffs carry through |
| Quests + side quests | `quest/QuestSystem.h` | Data-driven (`assets/quests/`), auto-tracked via event bus, ordered or free-form objectives, rewards |
| Save / load | `core/SaveGame.h`, `Game::save/load` | Human-readable saves: position, vitals, inventory w/ durability, quests, discovery, weather, clock |
| Physics interactions | `physics/PhysicsInteractionSystem.h` | Gravity, impulses, fire spread, ice, electricity conduction (metal), explosions, updrafts |
| Dynamic weather | `world/Weather.h` | Rain doubles climb drain + slips + douses fire; storms strike lightning at metal gear |
| Day/night | `core/Clock.h` | NPC schedules, enemies sleep at night (stealth), time-skip |
| Hidden shrines | `WorldManager` + `Game::checkShrineSolved` | 4 puzzle archetypes validated against live physics state — any approach that produces the end state counts |
| Enemy camps & bosses | `ai/EnemyAI.h` | Camps stream in, garrison spawns, chest unlocks on clear; Stone Talus boss |
| Abilities | `player/Abilities.h` | Telekinesis (metal), Stasis (banked impulses), Bombs, Ice Pillar — all thin wrappers over the physics sim |
| Horses | `player/Horse.h` | Taming (stamina-gated), riding, whistling, stables |
| AI | `ai/EnemyAI.h` | Patrol → investigate → attack → flee; reacts to fire/shock/frozen; sleeps at night |
| Loot | `items/Loot.h` | Weighted tables per enemy archetype / chest type |
| Upgrades | `progression/Upgrades.h` | 4 Spirit Orbs → heart container or stamina vessel |
| Procedural events | `WorldManager::rollProceduralEvents` | Ambushes, travellers, forage spots while roaming |
| NPC schedules | `ai/Npc.h` | Hour-based timetables; shops shut outside work blocks |
| Fast travel | `WorldManager` | To discovered shrines + flagged locations |
| Map + waypoints | `WorldManager`, ASCII renderer in `main.cpp` | Discovery fog, player marker, custom waypoints |

## Design: freedom & multiple solutions

The core rule: **abilities, combat and puzzles all poke the same physics
simulation**, so solutions compose instead of being scripted:

- *Shrine of Embers* ("burn the brambles") falls to fire arrows, a
  Flameblade swing, a bomb, or a grass fire that spreads in.
- *Shrine of Lifting* ("metal box into socket") accepts telekinesis, a
  stasis-launch, or brute-force shoving.
- A big fire creates an **updraft** you can glide on — so "bomb + dry
  grass + paraglider" is a legitimate way to gain altitude.
- A thunderstorm is a hazard (unequip metal!) and a weapon (shock
  conducts through metal boxes and wet enemies).

Quest objectives auto-track through the event bus (`core/Event.h`):
the quest system never asks *how* you killed three Bokoblins — sword,
bomb, lightning, or luring them into a campfire all publish the same
`EntityKilled` event.

## Repository layout

```
openwild/
├── CMakeLists.txt
├── README.md                 ← you are here
├── docs/
│   ├── ARCHITECTURE.md       ← system-by-system deep dive
│   ├── BUILDING.md           ← build & run instructions
│   └── PORTING.md            ← binding to Unreal/Unity + Switch-class targets
├── assets/
│   ├── maps/overworld.map    ← sample map (ASCII biome grid, hand-editable)
│   ├── quests/demo_quests.txt← demo quests (data-driven format)
│   └── models/PLACEHOLDERS.md← low-poly placeholder asset manifest
└── src/
    ├── main.cpp              ← text presentation layer (demo + interactive)
    ├── core/                 ← math, events, clock, RNG, save files
    ├── entities/             ← shared entity state + elemental status
    ├── physics/              ← PhysicsInteractionSystem
    ├── player/               ← PlayerController, Stamina, Abilities, Horse
    ├── combat/               ← CombatSystem
    ├── items/                ← items, inventory, cooking, loot
    ├── ai/                   ← EnemyAI, NPCs with schedules
    ├── quest/                ← QuestSystem
    ├── world/                ← Terrain, Weather, WorldManager
    ├── progression/          ← Upgrades
    └── game/                 ← Game (composition root)
```

## Scope honesty

This repo is the **gameplay simulation layer** — the part of a BotW-like
that is actually code architecture rather than content production. What it
deliberately does *not* contain: a 3D renderer, animation, audio, or
Nintendo SDK integration (the Switch toolchain is NDA-licensed and cannot
be redistributed). `docs/PORTING.md` maps each module to its engine-side
counterpart for teams taking it to a real device target.
