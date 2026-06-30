# M1 Core Editor — Implementation Plan (Completed)

**Goal:** Project system, hierarchy/inspector/gizmo, glTF import, Play-mode C# movement scripts.

**Status:** Complete (2026-06-30)

## Deliverables

- `editor/project/Project.hpp` — `.bareproj` + scene persistence
- Extended `bare::ecs::World` — names, parent/child, MeshRenderer, ScriptComponent
- `engine/asset/GltfImporter` — glTF mesh import
- `engine/render` mesh registry — `register_mesh()` + scene entity drawing
- `ScriptRuntime` + `MoveScript` — CoreCLR play-mode updates
- Tests: `EditorProjectTests`, `BareAssetTests`, `M1IntegrationTests`, `BareEditor --test-m1`

## Verification

```powershell
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
.\build\editor\Debug\BareEditor.exe --test-m1
```