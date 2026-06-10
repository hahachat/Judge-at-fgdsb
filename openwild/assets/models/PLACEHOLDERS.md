# Asset placeholders

This directory is where real art lands when the project is bound to a
rendering engine. The simulation core never touches these files — it only
deals in the logical state defined in `src/` — so the game runs without
any of them (the text frontend renders state as ASCII).

Suggested low-poly placeholder set (all formats glTF 2.0 `.glb`):

| File | Used by | Placeholder suggestion |
|---|---|---|
| `player.glb` | PlayerController | capsule + cone "nose" for facing |
| `horse.glb` | HorseSystem | box body + 4 cylinder legs |
| `bokoblin.glb` / `moblin.glb` / `stone_talus.glb` | EnemyAISystem | colored capsules, scaled by tier |
| `npc.glb` | NpcSystem | capsule, color by schedule activity |
| `crate_wood.glb`, `box_metal.glb`, `boulder.glb`, `barrel.glb` | PhysicsInteractionSystem props | unit cube / icosphere, metal = dark gray |
| `ice_pillar.glb` | Ice Pillar ability | translucent blue prism |
| `bomb.glb` | Bomb ability | sphere + fuse cylinder |
| `shrine.glb` | WorldManager shrines | orange-glow pedestal |
| `campfire.glb` | camps | log ring + billboard flame |

Terrain comes from `assets/maps/overworld.map` (biome grid) +
`Terrain::groundHeight` (analytic heights); a renderer should tessellate
that into a heightmap mesh per 32x32-cell chunk, matching the streaming
granularity in `WorldManager::chunkActive`.
