# BareEngine Editor — Technical Design Document

**Version:** 0.1.0  
**Date:** 2026-06-30  
**Status:** Approved  
**Author:** BareEngine Team (solo)

---

## 1. Executive Summary

BareEngine is an **open-source, editor-first 3D game engine** optimized for creating Metin2 / Knight Online style RPG and MMORPG worlds. The primary product is **BareEngine Editor** — not a shipped game. Success is measured by whether a developer can author a playable RPG zone entirely within the editor and press **Play** to run it.

The engine follows a **genre-focused → general evolution** strategy: early milestones deliver KO/MMO toolchain features (zones, spawns, quests); later milestones add general editor capabilities (asset browser, plugin API).

### North Star

> A developer opens BareEngine Editor, imports assets, places entities in a zoned world, configures RPG data (items, quests, dialogs), presses Play, and gets a working Windows build — without Unity or Unreal.

---

## 2. Goals and Non-Goals

### Goals

| ID | Goal |
|----|------|
| G1 | Editor-first workflow: authoring is the primary user experience |
| G2 | Genre tooling for RPG/MMORPG (zones, spawns, quests, skills, dialogs) |
| G3 | High-performance C++/SIMD runtime with C# gameplay scripting |
| G4 | Learn-by-building: every subsystem documented in `learn/` |
| G5 | Scalable architecture: single-player authoring today, zone/shard MMO server tomorrow |
| G6 | Open source (license TBD: MIT or Apache 2.0) |

### Non-Goals

| ID | Non-Goal |
|----|----------|
| NG1 | Competing with Unity/Unreal commercially |
| NG2 | Building a reference game as a project deliverable |
| NG3 | AAA graphics (ray tracing, Nanite-class geometry) |
| NG4 | Full rigid-body physics engine from scratch (Jolt integration path reserved) |
| NG5 | macOS/mobile support in v0.x |
| NG6 | Commercial licensing or paid tiers |

---

## 3. Technical Decisions

| Area | Decision | Rationale |
|------|----------|-----------|
| **Primary product** | BareEngine Editor | User pivot: tool over game |
| **Editor evolution** | Genre-focused (KO/MMO) → general + plugins | Differentiation; solo-dev feasible scope |
| **Editor architecture** | Editor host process + runtime static lib | Play mode, headless server, clean separation |
| **Editor UI** | Dear ImGui + docking | Fast iteration, embedded viewport, solo-friendly |
| **Platform** | Windows first → Linux headless server (M5) | Dev on Windows; cheap MMO hosting later |
| **Scripting** | CoreCLR (editor/Play) + NativeAOT (release build) | Hot-reload in dev; predictable perf in production |
| **Renderer** | DX12 backend behind `IRenderDevice`; forward pipeline | Windows-native; Vulkan backend added later |
| **ECS** | C++ archetype ECS + C# Component facade | MMO scale + approachable scripting API |
| **Physics** | Custom lightweight behind `IPhysicsWorld`; ASM on hot paths | KO-style needs; Jolt backend optional later |
| **Networking** | Phase 2 (M5): zone/shard → interest management | Not needed until MMORPG tooling milestone |
| **Data** | JSON/YAML scene + RPG definitions | Human-readable, server-shareable schemas |
| **Team** | Solo developer | Milestones sized for 1 person |

---

## 4. System Architecture

### 4.1 Process Model

```
┌─────────────────────────────────────────────────────────┐
│                  BareEditor.exe (HOST)                   │
│  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌────────────┐ │
│  │  Shell   │ │ Viewport │ │  Panels  │ │ Genre Tools│ │
│  └────┬─────┘ └────┬─────┘ └────┬─────┘ └─────┬──────┘ │
│       │            │            │              │        │
│       └────────────┴────────────┴──────────────┘        │
│                         │                                │
│              ┌──────────▼──────────┐                    │
│              │   PlayModeHost      │                    │
│              │  (runtime lifecycle)│                    │
│              └──────────┬──────────┘                    │
└─────────────────────────┼───────────────────────────────┘
                          │ links
              ┌───────────▼───────────┐
              │   BareRuntime.lib     │
              │  core / render / ecs  │
              │  physics / scripting  │
              └───────────────────────┘
```

**Edit mode:** Editor owns scene document; viewport renders via runtime lib in "editor camera" mode.  
**Play mode:** Editor serializes scene snapshot → runtime loads snapshot → sim loop runs → Stop restores edit snapshot.  
**Release build:** Headless or client-only `BarePlayer.exe` loads packaged project (NativeAOT scripts).

### 4.2 Dependency Layers

```
samples/          → validation only, NOT project goals
scripting/        → C# gameplay + API facade
editor/           → primary product
engine/           → runtime subsystems
third_party/      → vendored deps
```

**Rule:** Dependencies flow downward only. C# never includes C++ headers. Cross-language boundary is **C ABI** in `engine/scripting/abi/`.

### 4.3 Repository Layout

```
BareEngine/
├── editor/
│   ├── shell/                 # Application entry, docking layout, menus
│   ├── viewport/              # Scene render target, camera, picking
│   ├── panels/                # Hierarchy, Inspector, Console, AssetBrowser
│   ├── tools/                 # Terrain, Zone, Spawn, Quest, Dialog editors
│   ├── play_mode/             # Snapshot serialize/deserialize, runtime host
│   └── CMakeLists.txt
├── engine/
│   ├── core/                  # Platform, window, input, timer, jobs, SIMD math
│   ├── render/                # IRenderDevice, DX12Backend, forward pipeline
│   ├── physics/               # IPhysicsWorld, CustomPhysics, broadphase
│   ├── ecs/                   # World, Entity, Archetype, SystemScheduler
│   ├── scripting/             # CoreCLR host, NativeAOT bridge, C ABI
│   ├── asset/                 # glTF import, texture load, mesh cache
│   └── CMakeLists.txt
├── scripting/
│   ├── BareEngine.API/        # Component base, engine bindings
│   ├── BareEngine.Runtime/    # RPG systems (combat, quest, inventory, NPC)
│   └── BareEngine.sln
├── modules/
│   └── rpg/                   # Optional editor modules (M3+)
├── samples/
│   └── rpg_zone_template/     # Template project for editor validation
├── learn/                     # Learning notes per subsystem
├── docs/
│   ├── specs/                 # TDDs (this document)
│   └── plans/                 # Implementation plans
├── third_party/
├── CMakeLists.txt             # Root build
└── README.md
```

---

## 5. Core Subsystems

### 5.1 Engine Core (`engine/core`)

**Responsibilities:** OS abstraction, memory allocators, job system, file I/O, logging, SIMD math.

**Key types:**

```cpp
namespace bare::core {
struct Vec3 { float x, y, z; };
struct Mat4  { alignas(16) float m[16]; };
struct AABB  { Vec3 min, max; };

class JobSystem {
public:
    void dispatch(uint32_t count, uint32_t batch_size,
                  void(*fn)(uint32_t start, uint32_t count, void* ctx), void* ctx);
    void wait();
};

namespace simd {
Mat4 multiply(const Mat4& a, const Mat4& b);  // AVX2 implementation
bool aabb_overlap(const AABB& a, const AABB& b);
}
}
```

**ASM/SIMD scope:** `engine/core/simd/` — mat4 multiply, quat slerp, AABB batch test (AVX2). Documented in `learn/core/simd-math.md`.

### 5.2 Renderer (`engine/render`)

**Interface:**

```cpp
namespace bare::render {

enum class Backend { DX12, Vulkan }; // Vulkan = stub until implemented

struct RenderDesc {
    void* window_handle;
    uint32_t width, height;
    Backend backend = Backend::DX12;
};

class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;
    virtual bool init(const RenderDesc& desc) = 0;
    virtual void begin_frame() = 0;
    virtual void draw_mesh(MeshHandle mesh, const Mat4& world, MaterialHandle mat) = 0;
    virtual void end_frame() = 0;
    virtual void resize(uint32_t w, uint32_t h) = 0;
};

std::unique_ptr<IRenderDevice> create_device(Backend backend);

} // namespace bare::render
```

**Pipeline:** Forward rendering only in v0.x. Single directional light + ambient. Skeletal animation skinning in `engine/render/skinning/` (SIMD).

### 5.3 Physics (`engine/physics`)

**Interface:**

```cpp
namespace bare::physics {

struct RaycastHit { Vec3 point, normal; float distance; EntityId entity; };

class IPhysicsWorld {
public:
    virtual ~IPhysicsWorld() = default;
    virtual void step(float dt) = 0;
    virtual bool raycast(const Vec3& origin, const Vec3& dir,
                         float max_dist, RaycastHit& out) = 0;
    virtual void set_capsule_position(EntityId id, const Vec3& pos) = 0;
    virtual bool capsule_vs_terrain(EntityId id) = 0;
};

std::unique_ptr<IPhysicsWorld> create_world();

} // namespace bare::physics
```

**Implementation:** Custom spatial-hash broadphase + capsule vs heightmap terrain. Optional `JoltPhysicsWorld` backend behind same interface later.

### 5.4 ECS (`engine/ecs`)

**Design:** Archetype-based ECS (SoA storage). Inspired by entt/archetype models but custom for learning.

```cpp
namespace bare::ecs {

using EntityId = uint32_t;
using ComponentTypeId = uint32_t;

struct World {
    EntityId create_entity();
    void destroy_entity(EntityId id);
    void add_component(EntityId id, ComponentTypeId type, const void* data, size_t size);
    void* get_component(EntityId id, ComponentTypeId type);
    void each(ComponentTypeId* types, uint32_t type_count,
              void(*fn)(EntityId, void** columns, uint32_t count));
};

} // namespace bare::ecs
```

**Standard components (C++ side):**

| Component | Fields |
|-----------|--------|
| `Transform` | position, rotation (quat), scale |
| `MeshRenderer` | mesh_handle, material_handle |
| `ZoneId` | uint16_t zone_id |
| `SpawnPoint` | mob_id, respawn_seconds |
| `Portal` | target_zone, target_position |
| `CapsuleCollider` | radius, height |

### 5.5 Scripting Bridge (`engine/scripting`)

**C ABI (stable across CoreCLR and NativeAOT):**

```c
// engine/scripting/abi/bare_abi.h
typedef struct bare_world bare_world_t;
typedef uint32_t bare_entity_id;

typedef void (*bare_script_init_fn)(void* script_instance, bare_entity_id entity);
typedef void (*bare_script_update_fn)(void* script_instance, float dt);

bare_world_t* bare_world_create(void);
void bare_entity_add_script(bare_world_t* w, bare_entity_id id, const char* script_type_name);
void bare_script_call_update_all(bare_world_t* w, float dt);
```

**Editor mode:** `CoreCLRHost` loads `BareEngine.API.dll` + game scripts from project `Scripts/`.  
**Release mode:** `NativeAOT` compiles scripts to `GameScripts.dll` (native); same ABI entry points.

**C# facade:**

```csharp
namespace BareEngine.API;

public abstract class Behaviour : Component
{
    protected virtual void Awake() { }
    protected virtual void Update(float deltaTime) { }
    public Entity Entity { get; internal set; }
}

public class Transform : Component
{
    public Vector3 Position { get; set; }
    public Quaternion Rotation { get; set; }
    public Vector3 Scale { get; set; } = Vector3.One;
}
```

### 5.6 Editor (`editor/`)

**Shell:** ImGui docking viewport. Default layout:

| Dock zone | Panel |
|-----------|-------|
| Center | Scene Viewport |
| Left | Hierarchy |
| Right | Inspector |
| Bottom | Console / Asset Browser (M4) |

**Play mode state machine:**

```
EDIT ──[Play]──► SNAPSHOT_SERIALIZE ──► RUNNING ──[Stop]──► SNAPSHOT_RESTORE ──► EDIT
```

Snapshot includes: entity list, all components, RNG seed, sim time = 0.

---

## 6. Data Formats

### 6.1 Project File (`.bareproj`)

```json
{
  "version": 1,
  "name": "MyRPG",
  "default_scene": "scenes/world.scene.json",
  "assets_root": "assets/",
  "scripts_root": "scripts/",
  "data_root": "data/"
}
```

### 6.2 Scene File (`.scene.json`)

```json
{
  "version": 1,
  "name": "world",
  "entities": [
    {
      "id": 1,
      "name": "PlayerSpawn",
      "components": {
        "Transform": { "position": [0, 0, 0], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1] },
        "ZoneId": { "zone_id": 1 }
      }
    }
  ]
}
```

### 6.3 Zone Definition (`data/zones/zone_001.json`)

```json
{
  "zone_id": 1,
  "name": "TutorialVillage",
  "bounds": { "min": [-500, 0, -500], "max": [500, 200, 500] },
  "terrain": "assets/terrain/village_heightmap.raw",
  "spawn_tables": ["data/spawns/village_mobs.json"],
  "portals": [
    { "id": "to_forest", "position": [450, 0, 0], "target_zone": 2, "target_position": [-450, 0, 0] }
  ]
}
```

### 6.4 Quest Definition (`data/quests/quest_001.json`)

```json
{
  "quest_id": "tutorial_01",
  "title": "First Blood",
  "objectives": [
    { "type": "kill", "mob_id": "wild_dog", "count": 5 }
  ],
  "rewards": {
    "xp": 100,
    "items": [{ "item_id": "potion_hp_small", "count": 3 }]
  },
  "prerequisites": []
}
```

All schemas validated at editor load time with JSON Schema files in `docs/schemas/`.

---

## 7. Milestones and Acceptance Criteria

### M0 — Foundation Sprint (2–4 weeks)

| Deliverable | Acceptance |
|-------------|------------|
| CMake + .NET solution builds | `cmake --build build` and `dotnet build` succeed |
| Empty editor window with ImGui dock | 60 FPS empty shell |
| DX12 viewport renders grid + cube | Visual confirmation |
| ECS create 10K entities, tick systems | < 2ms system tick on dev machine |
| Scene save/load JSON | Round-trip identical entity count |
| CoreCLR: C# Behaviour logs on Play | "Hello from script" in console |
| Play/Stop restores edit state | Transform change in play not persisted after stop |

### M1 — Core Editor (4–6 weeks)

| Deliverable | Acceptance |
|-------------|------------|
| `.bareproj` open/save | New Project wizard works |
| Hierarchy CRUD | Create, delete, reparent entities |
| Inspector edits Transform | Viewport gizmo reflects changes |
| glTF import | Drag-drop model appears in viewport |
| Play mode | Imported model + C# movement script runs |

### M2 — World & Zone Tools (6–8 weeks)

| Deliverable | Acceptance |
|-------------|------------|
| Terrain heightmap import + brush | Painted terrain visible in viewport |
| Zone volume editor | Boundary wireframe overlay |
| Portal placement | Play mode: walk through portal → load zone 2 |
| Spawn point + spawn table | Mobs spawn per table config in Play |

### M3 — RPG Data Pipeline (6–8 weeks)

| Deliverable | Acceptance |
|-------------|------------|
| Item/Skill editor | JSON export/import round-trip |
| Dialog tree editor | Node graph → NPC shows dialog in Play |
| Quest graph editor | Complete quest in Play mode |
| Loot table editor | Mob death drops per table |

### M4 — General Editor Evolution (ongoing)

| Deliverable | Acceptance |
|-------------|------------|
| Asset browser with thumbnails | Browse + drag to scene |
| `IBareEditorModule` plugin API | RPG module loads as plugin |
| Undo/Redo | Transform edit undo works |
| Windows build pipeline | Build → `dist/MyRPG.exe` runs standalone |

### M5 — MMORPG Tooling (Phase 2)

| Deliverable | Acceptance |
|-------------|------------|
| Zone server config editor | Export server JSON config |
| Linux headless server build | Docker container runs zone sim |
| Channel system (CH1, CH2) | Configurable in editor |
| Interest management | Only nearby entities replicated |
| Network debug panel | Packet rate visible in editor |

---

## 8. Build System

### 8.1 C++ (CMake)

- **Minimum:** CMake 3.25+, MSVC 2022, Windows SDK 10.0.22621+
- **Targets:**
  - `BareCore`, `BareRender`, `BarePhysics`, `BareECS`, `BareScripting`, `BareAsset` (STATIC)
  - `BareRuntime` (INTERFACE or STATIC umbrella)
  - `BareEditor` (EXECUTABLE)
  - `BarePlayer` (EXECUTABLE, release client)
- **Third-party (v0.x):**
  - `glm` (math types, optional if custom Vec3)
  - `nlohmann/json` (scene serialization)
  - `dear imgui` + Win32 + DX12 bindings
  - `tinygltf` or `fastgltf` (glTF import)
  - `miniaudio` (audio, M2+)
  - `entt` (reference only; ECS is custom)

### 8.2 C# (.NET 8)

- `scripting/BareEngine.sln`
- Projects: `BareEngine.API`, `BareEngine.Runtime`
- Editor scripting: CoreCLR runtime hosted from C++
- Release: `dotnet publish` with NativeAOT toolchain

### 8.3 CI (future)

- GitHub Actions: Windows build + unit tests on push to `main`

---

## 9. Testing Strategy

| Layer | Framework | Scope |
|-------|-----------|-------|
| C++ unit | doctest or Catch2 | math, ECS, serialization, physics |
| C++ integration | custom test runner | scene round-trip, DX12 headless smoke |
| C# unit | xUnit | quest logic, damage calc, inventory |
| Editor smoke | script | launch editor, open project, Play/Stop |
| Golden | PNG compare | render cube at fixed camera (tolerance 1%) |

**TDD rule:** Every new subsystem starts with a failing test in its module `tests/` folder.

---

## 10. Learning Documentation (`learn/`)

Each subsystem milestone requires a `learn/<subsystem>/` document:

| Document | Written after |
|----------|---------------|
| `learn/editor/imgui-docking.md` | M0 |
| `learn/editor/edit-play-snapshot.md` | M0 |
| `learn/core/simd-math.md` | M0 |
| `learn/ecs/archetype-storage.md` | M0 |
| `learn/rendering/dx12-forward-pipeline.md` | M0 |
| `learn/physics/spatial-hash-broadphase.md` | M1 |
| `learn/rpg-data/quest-graph-schema.md` | M3 |
| `learn/networking/zone-shard-model.md` | M5 |

**Template per learn doc:**

1. What problem does this solve?
2. How does BareEngine solve it?
3. Key code paths (file references)
4. Alternatives considered
5. Benchmarks or measurements
6. Further reading

---

## 11. Phase 2 Network Draft (M5)

### 11.1 Server Model

- **Zone/shard:** Each zone runs as a separate process (or thread pool per zone on one machine).
- **Channels:** Zone instances duplicated (CH1, CH2) with independent entity sets.
- **Authority:** Server-authoritative combat and inventory; client sends input intents only.

### 11.2 Protocol Sketch

| Channel | Transport | Purpose |
|---------|-----------|---------|
| Control | TCP | Login, inventory, quest state |
| World | UDP + reliability layer | Position, combat events, AOI updates |

### 11.3 Interest Management

- Grid-based AOI within zone (64m cells default).
- Client receives entities in 3×3 cell neighborhood.
- Editor configures AOI radius per zone type (town vs wilderness).

---

## 12. Risks and Mitigations

| Risk | Impact | Mitigation |
|------|--------|------------|
| Editor scope creep toward Unity clone | Solo dev burnout | M1–M3 genre-only; M4 general features gated |
| Edit/Play desync | Data loss on Stop | Snapshot system in M0; automated round-trip tests |
| CoreCLR + NativeAOT dual pipeline | 2× scripting bugs | Stable C ABI; single `BareEngine.API` surface |
| DX12 complexity | Slow M0 | Forward pipeline only; no PBR in v0.x |
| Solo timeline slip | Motivation loss | Milestones max 8 weeks; ship visible demo each |
| ImGui visual polish | Perceived "amateur" | Functional first; theme/skin in M4 |

---

## 13. Open Questions (resolve during implementation)

| # | Question | Default if unresolved |
|---|----------|----------------------|
| 1 | License: MIT vs Apache 2.0 | MIT |
| 2 | glTF loader: fastgltf vs tinygltf | fastgltf |
| 3 | Terrain format: raw heightmap vs imported mesh | raw heightmap in M2 |
| 4 | Audio middleware timing | miniaudio in M2 |

---

## 14. References

- Metin2 / Knight Online zone and channel model
- Unity Editor play mode snapshot pattern
- Unreal Editor PIE (Play In Editor) architecture
- `entt` archetype ECS design
- Jolt Physics (future backend option)
- .NET CoreCLR hosting: `nethost.h` / `hostfxr.h`