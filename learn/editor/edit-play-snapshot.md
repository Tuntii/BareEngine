# Edit / Play Snapshot Restore

BareEngine separates **edit-time** scene authoring from **play-time** simulation. Pressing **Play** snapshots the scene; **Stop** restores the pre-play state so runtime changes never leak back into the editor.

## What problem does this solve?

During play mode, scripts and physics can move entities, spawn objects, or tweak components. Without a snapshot, those changes would persist after Stop and corrupt the authored scene. Unity-style engines solve this by cloning scene state at Play and discarding the clone on Stop.

## How BareEngine solves it

| File | Role |
|------|------|
| `editor/play_mode/Snapshot.hpp` | Capture / restore API |
| `editor/play_mode/Snapshot.cpp` | JSON clone via `SceneSerializer` |
| `editor/play_mode/PlayModeHost.hpp` | Edit ↔ Running state machine |
| `editor/play_mode/PlayModeHost.cpp` | Start, stop, and per-frame sim stub |
| `editor/shell/EditorApp.cpp` | Play / Stop menu, world tick in Running |
| `editor/tests/snapshot_test.cpp` | doctest round-trip on transform position |

### State machine

```
EDIT ──[Play]──► SNAPSHOT_SERIALIZE ──► RUNNING ──[Stop]──► SNAPSHOT_RESTORE ──► EDIT
```

1. **Play** — `Snapshot::capture` serializes the `ecs::World` to JSON (`SceneSerializer::to_json`).
2. **Running** — `PlayModeHost::update` calls `World::tick` (and will dispatch script updates later).
3. **Stop** — `Snapshot::restore` clears the world and deserializes the stored JSON.

### Snapshot implementation

```cpp
void Snapshot::capture(const bare::ecs::World& world) {
    bare::ecs::SceneSerializer ser;
    data_ = ser.to_json(world).dump();
}

void Snapshot::restore(bare::ecs::World& world) {
    bare::ecs::SceneSerializer ser;
    world.clear();
    ser.from_json(nlohmann::json::parse(data_), world);
}
```

`World::clear()` is required so restore replaces entities instead of appending duplicates.

## Key code paths

- Menu bar: **Play** visible only in `EditorMode::Edit`; **Stop** only in `EditorMode::Running`.
- `EditorApp` owns one `bare::ecs::World` for hierarchy, inspector, and simulation.
- Automated test mutates a transform after capture and asserts restore reverts `position.x`.

## Alternatives considered

- **Separate runtime world** — cleaner isolation but harder to keep entity IDs in sync with the editor UI; deferred until M1 needs dual-world picking.
- **Binary snapshot** — faster than JSON; JSON reuses existing `SceneSerializer` and is easy to debug in M0.
- **Undo stack instead of snapshot** — good for granular edits, not sufficient for full play-mode isolation.

## Manual acceptance (M0)

| Check | Expected |
|-------|----------|
| Press Play | Mode shows Running; entity positions drift via `World::tick` |
| Press Stop | Positions revert to pre-Play values |
| `EditorSnapshotTests` | `Play snapshot restores transform after stop` passes |

## Run tests

```bash
cmake --build build --target EditorSnapshotTests
ctest --test-dir build -R EditorSnapshotTests --output-on-failure
```