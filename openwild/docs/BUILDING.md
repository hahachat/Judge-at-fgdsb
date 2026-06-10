# Building & running

## Requirements
- C++17 compiler (GCC 9+, Clang 10+, MSVC 2019+)
- CMake ≥ 3.16

## Build

```bash
cd openwild
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Assets are copied next to the binary post-build, so run from anywhere:

```bash
./build/openwild --demo    # scripted tour of all systems (~1s, exit 0)
./build/openwild           # interactive explorer
```

## Test

The scripted demo is registered as a CTest integration test:

```bash
ctest --test-dir build --output-on-failure
```

## Interactive quickstart

```
> help                     # full command list
> talk                     # accept Elder Maza's main quest
> move e 6 sprint          # sprint east (watch stamina)
> map                      # discovered locations appear as you roam
> bomb                     # drop a bomb where you stand
> props                    # list world props with ids
> stasis 2                 # freeze prop #2, then `hit 2` a few times...
> shrine                   # check the nearby shrine puzzle
> save slot1.owsave        # human-readable save file
```

## Notes
- Saves (`*.owsave`) are plain text — open one to see exactly what
  persists.
- Delete `assets/` to see the built-in fallback map/quests kick in (the
  core never hard-depends on asset files).
- Build warnings are kept at `-Wall -Wextra`.
