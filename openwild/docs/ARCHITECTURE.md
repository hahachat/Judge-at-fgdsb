# OpenWild architecture

## Principles

1. **Simulation/presentation split.** Everything under `src/` except
   `main.cpp` is headless game logic. `main.cpp` is the only file that
   prints; it consumes the same API an engine scene would.
2. **One physics rulebook.** Combat elements, runes/abilities and shrine
   puzzles all act through `PhysicsInteractionSystem`. Nothing checks
   "did the player use the intended tool" — only end states are validated.
3. **Events over references.** Systems publish to `EventBus`; quest
   tracking, the UI log and cross-system reactions subscribe. Adding a
   new objective type or HUD element requires no changes to combat/world
   code.
4. **Data-driven content.** Map (`assets/maps/*.map`), quests
   (`assets/quests/*.txt`), items/loot/recipes (registry tables designed
   to be lifted into data files). Code defines *rules*, assets define
   *content*.

## Module graph

```
                 ┌────────────┐
                 │  EventBus  │◄────────── every system publishes/subscribes
                 └────────────┘
 Terrain ──► Weather ──► PhysicsInteractionSystem ◄── AbilitySystem
    │            │             ▲        ▲
    ▼            ▼             │        │
 WorldManager ◄─ EnemyAISystem │   CombatSystem ◄── InventorySystem ◄── ItemDatabase
    │                          │        ▲                  ▲
    ▼                          │        │                  │
 QuestSystem   PlayerController┘   LootSystem        CookingSystem
    ▲                ▲
    └── events ──────┴── Game (composition root, save/load)
```

## System notes

### core/
- **Math.h** — `Vec3`/`AABB`; maps 1:1 to engine types when porting.
- **Event.h** — typed pub/sub bus. Events carry subject id, instigator id,
  scalar value, position, and a string tag.
- **Clock.h** — 12-real-minute days; publishes hourly ticks; `skipTo` for
  beds/campfires.
- **Rng.h** — seeded `mt19937_64`; one stream per world for reproducible
  procedural events.
- **SaveGame.h** — line-based `key = value` + `@section row` save format.
  Diffable and debuggable; swap for binary/platform save APIs at ship.

### physics/PhysicsInteractionSystem.h
Props (`WoodCrate`, `MetalBox`, `Boulder`, `Campfire`, `IcePillar`,
`Bomb`, `Barrel`) with mass, velocity, and material flags. Per tick:
- semi-implicit Euler integration with ground collision + friction;
- fire spread between flammable props (1 s cadence, suppressed by rain),
  flammables burn to ash after 3 s;
- bomb fuses, explosions (impulse falloff, chain ignition, boulder
  mining), barrels detonate when ignited;
- stasis: frozen props bank incoming impulses and release them at once;
- lightning resolution: storm strikes target metal-equipped entities;
- elemental status on entities (burn ticks, freeze lockout + 2× shatter
  damage, shock stun).

`updraftAt()` exposes fire-driven thermal lift to the glider.

### player/
- **PlayerController.h** — `Grounded / Climbing / Gliding / Swimming /
  Riding` state machine. Stamina gates transitions; rain doubles climb
  drain and causes periodic slips; exhaustion mid-climb drops you;
  updrafts raise the glider; fall damage past a velocity threshold.
- **Abilities.h** — cooldown-gated wrappers: Telekinesis (metal-only
  grip), Stasis, Bomb, Ice Pillar (only forms on water).
- **Horse.h** — temper-based taming cost, mounting, whistle recall,
  riding moves the pair at horse speed with no player stamina cost.

### combat/CombatSystem.h
Lock-on selects nearest hostile in range. Melee reads the equipped
weapon (attack, element), wears durability, applies elements through
physics. Bow shots consume the best-matching arrow stack and land the
element at the impact point (fire arrow → grass fire). Dodge inside the
0.3 s window triggers flurry (3 crit hits); blocking subtracts shield
defense and wears the shield. Frozen targets take 2× (shatter).

### ai/
- **EnemyAI.h** — `Patrol → Investigate → Attack → Flee → Sleep`.
  Reacts to environment: flees fire, can't act frozen, sleeps in camps at
  night (stealth window), bosses never flee. Camp membership powers
  "camp cleared" chest unlocks.
- **Npc.h** — schedule blocks `(hour, location, activity)`; NPCs walk to
  their active block's location; interactions are activity-aware
  (sleeping villagers snore at you, shops shut after hours).

### world/
- **Terrain.h** — ASCII biome grid (1 cell = 10 m), analytic height
  function per biome, chunk indexing (32×32 cells) for streaming.
- **Weather.h** — Markov-ish weather fronts every 1.5–4 min; storms queue
  lightning strikes.
- **WorldManager.h** — locations/discovery, shrines, camps (lazy garrison
  spawn at 60 m — the streaming pattern), fast travel registry, waypoints,
  procedural events (ambush/traveller/forage rolls while moving).

### quest/QuestSystem.h
Quests are lists of objectives (`kill / collect / reach / shrine / talk`)
with any-order completion by default (`ordered` opt-in). Progress comes
exclusively from bus events. Rewards grant through the inventory on
completion.

### game/Game.h
Composition root: owns all systems, loads assets with built-in fallbacks,
spawns the sample world (4 shrines, 3 camps incl. a boss, 3 scheduled
NPCs, horses), validates shrine puzzles against physics state, and
implements full save/load.

## Frame loop (one `Game::tick`)

```
clock → weather → ability cooldowns → player controller (or horse)
→ physics (props, elements, lightning) → world (discovery, camp
streaming, procedural events) → enemy AI → NPC schedules → enemy attacks
```

Fixed-step friendly: the demo uses dt = 0.1 s; nothing assumes frame rate.
