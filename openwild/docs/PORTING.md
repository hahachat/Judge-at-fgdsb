# Porting OpenWild to a 3D engine (and Switch-class hardware)

The simulation core is engine-agnostic by construction: no rendering,
input, audio, or platform calls outside `src/main.cpp`. Porting means
writing a **presentation layer** that (a) feeds `MoveInput` from real
input, (b) renders the state the systems already expose, and (c) swaps
two thin backends (terrain collision, save I/O).

## Honest constraints

- Nintendo Switch development requires a licensed Nintendo Developer
  Portal account; the SDK, devkits and platform APIs are under NDA and
  cannot be included or described here. The path below targets "Unreal
  with a console-capable setup" — the same code runs on PC and is what
  you'd hand to a porting team.
- This repo's C++ is standard C++17 with zero dependencies precisely so
  it compiles unmodified inside an Unreal module or a Unity native
  plugin.

## Unreal Engine binding (recommended)

1. **Drop the core in as a module.** Copy `src/` (minus `main.cpp`) into
   `Source/OpenWildCore/`. It is header-only; add the include path.
2. **One `AOpenWildGameMode`** owns a `ow::Game` instance. Call
   `game.tick(DeltaSeconds, input)` from `Tick`.
3. **Input → `ow::MoveInput`.** Map stick to `direction`, B-hold to
   `sprint`, X to `jump`, X-hold airborne to `glide`. Abilities call
   `game.abilities.*` directly.
4. **State → actors.** Spawn one actor per `ow::Prop` / `ow::Enemy` /
   `ow::Npc` / horse, keyed by id; per frame, lerp actor transforms to
   simulation positions, drive animation state from `MoveState` /
   `AiState`, spawn VFX from `EventBus` subscriptions
   (`ObjectIgnited` → fire particles, `LightningStrike` → bolt, etc.).
5. **Terrain.** Two options:
   - Keep `ow::Terrain` as ground truth and tessellate its heightfield
     into a landscape mesh per 32×32-cell chunk (matching
     `WorldManager::chunkActive` streaming), or
   - Author a real Landscape and replace `Terrain::groundHeight/isWater/
     isClimbable` with line traces + physical materials. The interface is
     4 functions; nothing else changes.
6. **Physics.** `PhysicsInteractionSystem` stays authoritative for
   gameplay-relevant props (elements, stasis, bombs); purely cosmetic
   debris can live in engine physics. If you prefer Chaos as the
   integrator, keep the *element propagation + stasis + lightning* logic
   and feed it positions from engine bodies.
7. **UI.** `drainLog()` becomes your toast feed; quest/inventory screens
   read `QuestSystem::all()` / `InventorySystem::contents()`; the map
   screen rasterizes `Terrain` + discovered `WorldManager` markers
   (exactly what `printMap` does in ASCII).
8. **Saves.** Replace `SaveFile::writeTo/readFrom` file I/O with the
   platform save-data API. The serialization itself is already complete
   in `Game::save/load`.

## Unity binding

Same shape: compile the core as a native plugin (or port mechanically to
C# — the headers are deliberately simple), one `OpenWildRunner`
MonoBehaviour ticking the sim, GameObjects mirroring sim ids, Terrain
backend swapped for `Terrain.SampleHeight` + splatmap queries.

## Performance posture (handheld-class targets)

- The sim is allocation-light at steady state (vectors reach capacity and
  stay there) and runs thousands of ticks per second on a laptop core;
  budget it on one worker thread.
- Streaming hooks exist: camps spawn at 60 m, `chunkActive` gates
  far-field ticking; LOD the *presentation*, not the sim.
- Determinism: a seeded `Rng` + fixed-step ticking make replays and
  desync-free saves practical.

## Suggested first milestone

PC build, Unreal, third-person template character driven by
`PlayerController` state, gray-box props for one shrine
(`MoveMetalBlock`), one Boko camp, the storm. That slice touches input,
rendering, physics binding, AI mirroring and UI — everything after it is
content.
