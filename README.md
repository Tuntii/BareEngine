# BareEngine

**BareEngine Editor** is an editor-first game engine toolchain for Metin2 / Knight Online style RPG/MMORPG worlds. The editor is the product — games are built with it, not shipped as part of this repository.

## Documentation

| Document | Description |
|----------|-------------|
| [Editor TDD](docs/specs/2026-06-30-bareengine-editor-design.md) | Full technical design — architecture, milestones, schemas |
| [M0 Implementation Plan](docs/plans/2026-06-30-m0-foundation.md) | Foundation sprint tasks |
| [Learning Notes](learn/README.md) | Subsystem learning documentation |

## Prerequisites

- **Windows 10+** (x64)
- **Visual Studio 2022** with *Desktop development with C++* workload (MSVC, Windows SDK)
- **CMake 3.25+**
- **.NET 8 SDK** (CoreCLR scripting)
- A **DirectX 12** capable GPU and drivers (editor viewport)

## Build

From the repository root:

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
dotnet build scripting/BareEngine.sln
```

Release builds use `--config Release` instead of `Debug`.

## Run the editor

```powershell
.\build\editor\Debug\BareEditor.exe
```

Expected: ImGui docking shell with **Hierarchy** (left), **Scene Viewport** (center), and **Inspector** (right). The viewport renders a grid overlay and colored DX12 cube at ~60 FPS (vsync).

## Run tests

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

Test executables:

| CTest target | Covers |
|--------------|--------|
| `BareCoreTests` | Vec3, AVX2 mat4 multiply |
| `BareECSTests` | Entity creation, 10K tick benchmark, scene JSON round-trip |
| `BareRenderTests` | DX12 device init (GPU required) |
| `BareScriptingTests` | CoreCLR host loads `HelloScript` |
| `EditorSnapshotTests` | Play/Stop restores edit transforms |
| `BareAssetTests` | glTF triangle fixture import |
| `EditorProjectTests` | `.bareproj` + scene hierarchy round-trip |
| `M1IntegrationTests` | M1 acceptance criteria 1–4 |

## Run script smoke test

Loads `HelloScript` via CoreCLR without opening the editor window:

```powershell
.\build\editor\Debug\BareEditor.exe --test-script
```

Expected stdout:

```
Hello from script
```

## M0 acceptance (2026-06-30)

Verified on branch `m0-foundation`.

| Deliverable | Acceptance | Result | Evidence |
|-------------|------------|--------|----------|
| CMake + .NET solution builds | `cmake --build build` and `dotnet build` succeed | **PASS** | Debug build + `dotnet build scripting/BareEngine.sln` — 0 errors |
| Empty editor window with ImGui dock | 60 FPS empty shell | **PASS** | Manual smoke — docking layout, vsync `Present(1,0)`; see `learn/editor/imgui-docking.md` |
| DX12 viewport renders grid + cube | Visual confirmation | **PASS** | Manual smoke — forward pipeline draws built-in cube; see `learn/rendering/dx12-forward-pipeline.md` |
| ECS create 10K entities, tick systems | < 2ms system tick on dev machine | **PASS** | `BareECSTests` — `ECS 10K entities tick under 2ms` |
| Scene save/load JSON | Round-trip identical entity count | **PASS** | `BareECSTests` — `Scene JSON round-trip preserves entity count and transforms` |
| CoreCLR: C# Behaviour logs on Play | "Hello from script" in console | **PASS** | `BareScriptingTests` + `BareEditor.exe --test-script` |
| Play/Stop restores edit state | Transform change in play not persisted after stop | **PASS** | `EditorSnapshotTests` — `Play snapshot restores transform after stop` |

**CTest summary:** 5/5 tests passed (Debug).

## Project layout

```
BareEngine/
├── engine/          # Runtime libs: core, ecs, render, scripting
├── editor/          # BareEditor executable, play mode, ImGui shell
├── scripting/       # BareEngine.API (.NET) + solution
├── samples/         # hello_script sample assembly
├── docs/            # TDD spec and implementation plans
├── learn/           # Subsystem learning notes
└── third_party/     # doctest, imgui, nlohmann/json
```

## Run M1 integration test

```powershell
.\build\editor\Debug\BareEditor.exe --test-m1
```

Expected stdout includes:

```
[PASS] criterion1_project_roundtrip
[PASS] criterion2_hierarchy_transform
[PASS] criterion3_gltf_mesh_entity
[PASS] criterion4_play_stop_restore
```

## M1 acceptance (2026-06-30)

| Criterion | Result | Evidence |
|-----------|--------|----------|
| `.bareproj` create/save/reopen with hierarchy + transforms | **PASS** | `EditorProjectTests`, `M1IntegrationTests` criterion1 |
| Hierarchy CRUD + Inspector/gizmo transform edits | **PASS** | `BareECSTests` hierarchy test, `M1IntegrationTests` criterion2, editor UI |
| glTF import + mesh binding + save/reload | **PASS** | `BareAssetTests`, `M1IntegrationTests` criterion3 |
| Play-mode `MoveScript` moves entity; Stop restores snapshot | **PASS** | `M1IntegrationTests` criterion4 |

**CTest summary:** 8/8 tests passed (Debug).

## Next milestone

See [M2 — World & Zone Tools](docs/specs/2026-06-30-bareengine-editor-design.md#m2--world--zone-tools-68-weeks) in the TDD.