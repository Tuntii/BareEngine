# Quest and RPG Data Schema

## What problem does this solve?

BareEngine Editor needs a consistent, testable format for RPG content (items, skills, dialogs, quests, loot) that authors in the shell, persists to `data/`, and drives Play-mode systems without duplicating logic in tests.

## How does BareEngine solve it?

- **Definition I/O** in `editor/project/` (`ItemDefinition`, `SkillDefinition`, `DialogDefinition`, `QuestDefinition`, `RpgLootTable`) serializes JSON under `data/items/`, `data/skills/`, `data/dialogs/`, `data/quests/`, and `data/loot/`.
- **`RpgAuthoring`** is the shared pipeline for editor panels and `run_m3_integration_checks`.
- **`RpgPlayManager`** handles dialog sessions, quest objective tracking, reward application, and loot-on-death resolution during Play mode.

### Quest schema

```json
{
  "quest_id": "tutorial_01",
  "title": "First Blood",
  "objectives": [{ "type": "kill", "mob_id": 101, "count": 2 }],
  "rewards": {
    "xp": 100,
    "items": [{ "item_id": "potion_hp_small", "count": 3 }]
  },
  "prerequisites": []
}
```

Kill objectives use numeric `mob_id` to align with the spawn system (`SpawnPoint.mob_id`).

### Dialog graph

Dialogs are node graphs: each node has `id`, `text`, and `choices` with `text` + `next` node id. `root_node` selects the entry node. NPCs bind via the `DialogBinding` ECS component.

## Key code paths

| Path | Role |
|------|------|
| `editor/project/RpgAuthoring.cpp` | Persist/load all RPG JSON |
| `editor/play_mode/RpgPlayManager.cpp` | Play-mode dialog, quest, loot |
| `editor/tests/m3_checks.cpp` | M3 integration contract |
| `editor/shell/EditorApp.cpp` | Item/Skill/Dialog/Quest/Loot tool panels |

## Alternatives considered

- String mob ids per TDD example — rejected for spawn alignment; numeric ids used with deviation documented in plan.
- Separate C# runtime (`BareEngine.Runtime`) — deferred; C++ `RpgPlayManager` covers M3 gating.

## Further reading

- `docs/specs/2026-06-30-bareengine-editor-design.md` §6.4, §M3
- `learn/physics/spatial-hash-broadphase.md` (M2 zone/spawn foundation)